/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test LEDs on the wheel ESP: LED table, colour order, SimHub frame via the dongle path
// (SimHubLedForward -> ESP-NOW packet -> WheelLeds -> CWS2812Strip), own display, multiswitch,
// adjustable colours (WheelLedColors).
//   ./build.sh   (builds and tests all three wheels)
#include "../../src/WheelLeds.hpp"
#include "../../src/WheelLedIntro.hpp"
#include "../../src/WheelLedColors.hpp"
#include "../../../dongle/src/SimHubLedForward.hpp"
#include <Lib/Peripheral/Light/CWS2812Strip.hpp>
#include <Lib/Bussystems/Wireless/EspNowLedFrame.hpp>
#include <cstdio>
#include <cstring>
#include <vector>

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const SWheelLedMap &M = WHEEL_LED_MAP;

// LED belongs to an encoder with a fixed colour (SimHub has no influence there)
static const SLedSegment *FixedSeg(int i) {
	for (int s = 0; s < M.segmentCount; s++) {
		const SLedSegment &g = M.segments[s];
		if ((g.group == eLedGroup::ENCODER || g.group == eLedGroup::RING) && i >= g.start && i < g.start + g.count)
			return &g;
	}
	return nullptr;
}

static const SLedSegment *Seg(const char *name) {
	for (int s = 0; s < M.segmentCount; s++)
		if (strcmp(M.segments[s].name, name) == 0)
			return &M.segments[s];
	return nullptr;
}

static bool IsRgb(int i) {
	for (int r = 0; r < M.rgbRunCount; r++)
		if (i >= M.rgbRuns[r].start && i < M.rgbRuns[r].start + M.rgbRuns[r].count)
			return true;
	return false;
}

static void TestTable() {
	std::vector<int> cover(M.ledCount, 0);
	for (int s = 0; s < M.segmentCount; s++) {
		const SLedSegment &g = M.segments[s];
		CHECK(g.count > 0 && g.start + g.count <= M.ledCount);
		for (int i = 0; i < g.count; i++)
			cover[g.start + i]++;
	}
	bool once = true;
	for (int c : cover)
		once = once && c == 1;
	CHECK(once);   // every LED belongs to exactly one range
	for (int r = 0; r < M.rgbRunCount; r++)
		CHECK(M.rgbRuns[r].start + M.rgbRuns[r].count <= M.ledCount);
	CHECK(M.midStart + 8 * M.midLedsPerSlot <= M.ledCount);
}

struct SRig {
	CWS2812Strip strip;
	WheelLeds leds;
	CSimHubLedForward fwd;
	uint32_t now = 1000;
	std::vector<std::vector<uint8_t>> air;
	SRig() : strip(48, M.ledCount), leds(&strip, M), fwd([this](const uint8_t *d, size_t n) {
		air.push_back(std::vector<uint8_t>(d, d + n));
		return true;
	}) {
		for (int r = 0; r < M.rgbRunCount; r++)
			strip.SetColorOrder(M.rgbRuns[r].start, M.rgbRuns[r].count, eColorOrder::RGB);
		strip.Begin();
	}
	void Step(uint32_t ms) {
		for (uint32_t t = 0; t < ms; t++) {
			now++;
			fwd.Cyclic(now);
			for (auto &p : air)
				leds.OnPacket(p.data(), p.size(), now);
			air.clear();
			if (leds.Update(now))
				strip.Show();
		}
	}
	void SimHubAll(uint32_t color, uint8_t flagLast = 1) {
		for (int start = 0; start < M.ledCount; start += 20) {
			int cnt = M.ledCount - start > 20 ? 20 : M.ledCount - start;
			uint8_t r[63] = { (uint8_t) start, (uint8_t) cnt, (uint8_t) (start + cnt >= M.ledCount ? flagLast : 0) };
			for (int k = 0; k < cnt; k++) {
				r[3 + 3 * k] = (uint8_t) (color >> 16);
				r[4 + 3 * k] = (uint8_t) (color >> 8);
				r[5 + 3 * k] = (uint8_t) color;
			}
			fwd.OnHidReport(r, sizeof(r), now);
		}
	}
	// bytes on the wire for LED i
	uint32_t Wire(int i) {
		const uint8_t *w = strip.GetWireBytes() + 3 * i;
		return (uint32_t) w[0] << 16 | (uint32_t) w[1] << 8 | w[2];
	}
};

static void TestSimHubRed() {
	SRig r;
	r.leds.SetMode(0xFF);   // no multiswitch display
	r.SimHubAll(0xFF0000);
	r.Step(30);
	CHECK(r.leds.SimHubActive(r.now) && r.leds.FrameCount() >= 1);
	bool ok = true;
	for (int i = 0; i < M.ledCount; i++)
		if (!FixedSeg(i))
			ok = ok && r.Wire(i) == (IsRgb(i) ? 0xFF0000u : 0x00FF00u);   // red: RGB chip R first, WS2812B G first
	CHECK(ok);
	for (int i = 0; i < M.ledCount; i++) {
		const SLedSegment *f = FixedSeg(i);
		ok = ok && r.strip.GetLed(i) == (!f ? 0xFF0000u : f->group == eLedGroup::ENCODER ? f->fixedColor : 0u);
	}
	CHECK(ok);   // fixed encoders: own colour, large encoders off without a known position
}

static void TestIdleAndMode() {
	SRig r;
	r.leds.SetMode(1);
	r.Step(10);
	CHECK(!r.leds.SimHubActive(r.now));
	// position 1 -> slot 7
	uint32_t slot7 = r.strip.GetLed(M.midStart + 7 * M.midLedsPerSlot);
	uint32_t slot0 = r.strip.GetLed(M.midStart);
	CHECK(slot7 == 0x00002Au && slot0 == 0x2A002Au);
	// buttons dimmed white, shift light off
	for (int s = 0; s < M.segmentCount; s++) {
		const SLedSegment &g = M.segments[s];
		if (g.group == eLedGroup::BUTTON)
			CHECK(r.strip.GetLed(g.start) == (uint32_t) WHEEL_LEDS_IDLE_COLOR);
		if (g.group == eLedGroup::SHIFT)
			CHECK(r.strip.GetLed(g.start) == 0u);
	}
	// SimHub on: the middle keeps showing the position (overlay), the rest is SimHub
	r.SimHubAll(0x0000FF);
	r.Step(30);
	CHECK(r.strip.GetLed(M.midStart + 7 * M.midLedsPerSlot) == 0x00002Au);
	CHECK(r.strip.GetLed(M.midStart) == 0x2A002Au);
	CHECK(r.strip.GetLed(0) == 0x0000FFu);
	// position changes -> redraw immediately
	r.leds.SetMode(0);
	r.Step(5);
	CHECK(r.strip.GetLed(M.midStart) == 0x00002Au);
	// SimHub disconnects -> own display
	uint8_t off[63] = { 0, 0, 3 };
	r.fwd.OnHidReport(off, sizeof(off), r.now);
	r.Step(50);
	CHECK(!r.leds.SimHubActive(r.now) && r.strip.GetLed(0) == 0u);
	// SimHub back, then radio gone (no more packets): own display after 2 s
	r.SimHubAll(0x00FF00);
	r.Step(30);
	CHECK(r.leds.SimHubActive(r.now) && r.strip.GetLed(0) == 0x00FF00u);
	uint32_t pk = r.leds.PacketCount();
	for (int i = 0; i < 2100; i++) {   // drop packets
		r.now++;
		r.fwd.Cyclic(r.now);
		r.air.clear();
		if (r.leds.Update(r.now))
			r.strip.Show();
	}
	CHECK(r.leds.PacketCount() == pk && !r.leds.SimHubActive(r.now) && r.strip.GetLed(0) == 0u);
}

static uint32_t RingLed(SRig &r, const char *name, int i) {
	return r.strip.GetLed(Seg(name)->start + i);
}

static void TestFixedEncoders() {
	SRig r;
	// thumb/side encoders: fixed colours as on the STM32 (left blue, right green, side white)
	r.leds.SetMode(0);
	r.SimHubAll(0xFF0000);
	r.Step(30);
	CHECK(r.leds.SimHubActive(r.now));
	CHECK(r.strip.GetLed(Seg("leftThumbEncoder")->start) == 0x0000FFu);
	CHECK(r.strip.GetLed(Seg("rightThumbEncoder")->start + 2) == 0x00FF00u);
	if (Seg("leftSideEncoder"))
		CHECK(r.strip.GetLed(Seg("leftSideEncoder")->start) == 0xFFFFFFu && r.strip.GetLed(Seg("rightSideEncoder")->start) == 0xFFFFFFu);
	// position 0 without telemetry: TC encoder full blue, ABS encoder full green (despite SimHub red)
	CHECK(RingLed(r, "leftEncoder", 0) == 0x000055u && RingLed(r, "leftEncoder", 7) == 0x000055u);
	CHECK(RingLed(r, "rightEncoder", 3) == 0x005500u);
	// with telemetry: TC 3 -> LEDs 0, 7, 6 bright, rest base colour; ABS 1 -> only LED 0
	r.leds.SetTelemetry(true, 3, 1, 0);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 0) == 0x000055u && RingLed(r, "leftEncoder", 7) == 0x000055u &&
	      RingLed(r, "leftEncoder", 6) == 0x000055u && RingLed(r, "leftEncoder", 5) == 0x00000Bu);
	CHECK(RingLed(r, "rightEncoder", 0) == 0x005500u && RingLed(r, "rightEncoder", 7) == 0x000B00u);
	r.leds.SetTelemetry(true, 200, 0, 0);   // nonsense -> at most all 8
	r.Step(5);
	bool all = true;
	for (int i = 0; i < 8; i++)
		all = all && RingLed(r, "leftEncoder", i) == 0x000055u;
	CHECK(all);
	// position 1: map bar left red, right yellow
	r.leds.SetTelemetry(true, 0, 0, 2);
	r.leds.SetMode(1);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 0) == 0x550000u && RingLed(r, "leftEncoder", 7) == 0x550000u &&
	      RingLed(r, "leftEncoder", 6) == 0x0B0000u);
	CHECK(RingLed(r, "rightEncoder", 4) == 0x555500u);
	// positions 2..5 (display wheels: 5 = page/bite point, FUN3/FUN4 dropped)
	static const uint32_t L[4] = { 0x005555, 0x003300, 0x550055, 0x224400 };
	static const uint32_t R[4] = { 0x552A00, 0x330019, 0x000033, 0x3B5522 };
	for (int m = 2; m <= 5; m++) {
		r.leds.SetMode(m);
		r.Step(5);
#if WHEEL_VARIANT == WHEEL_ADVANCEDDISPLAY
		if (m == 5) {
			CHECK(RingLed(r, "leftEncoder", 1) == 0x202020u && RingLed(r, "rightEncoder", 5) == 0x0E1420u);
			continue;
		}
#endif
		CHECK(RingLed(r, "leftEncoder", 1) == L[m - 2] && RingLed(r, "rightEncoder", 5) == R[m - 2]);
	}
#if WHEEL_VARIANT == WHEEL_ADVANCEDDISPLAY
	// display wheels: 6 clutch setup, 7 settings; page dot on position 5
	r.leds.SetMode(6);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 0) == 0x003344u && RingLed(r, "rightEncoder", 0) == 0u);   // only the used encoder
	r.leds.SetMode(7);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 0) == 0x332200u && RingLed(r, "rightEncoder", 0) == 0u);
	r.leds.SetMode(5);
	r.leds.SetPage(3, 8);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 3) == 0x555555u && RingLed(r, "leftEncoder", 0) == 0x060606u);
	r.leds.SetPage(0, 8);
#else
	// position 6: AdvancedGT3 only (page/bite point), otherwise off; 7 always off
	r.leds.SetMode(6);
	r.Step(5);
	if (M.ringModes > 6)
		CHECK(RingLed(r, "leftEncoder", 0) == 0x202020u && RingLed(r, "rightEncoder", 0) == 0x0E1420u);
	else
		CHECK(RingLed(r, "leftEncoder", 0) == 0u && RingLed(r, "rightEncoder", 0) == 0u);
	// with more than 2 pages: the left ring shows the page as a dot (page p = LED p)
	if (M.ringModes > 6) {
		r.leds.SetPage(0, 8);
		r.Step(5);
		CHECK(RingLed(r, "leftEncoder", 0) == 0x555555u && RingLed(r, "leftEncoder", 1) == 0x060606u &&
		      RingLed(r, "rightEncoder", 0) == 0x0E1420u);
		r.leds.SetPage(3, 8);
		r.Step(5);
		CHECK(RingLed(r, "leftEncoder", 3) == 0x555555u && RingLed(r, "leftEncoder", 0) == 0x060606u);
		r.leds.SetPage(7, 8);
		r.Step(5);
		CHECK(RingLed(r, "leftEncoder", 7) == 0x555555u && RingLed(r, "leftEncoder", 1) == 0x060606u);
		r.leds.SetPage(1, 2);   // 2 pages: full as before
		r.Step(5);
		CHECK(RingLed(r, "leftEncoder", 0) == 0x202020u);
	}
	r.leds.SetMode(7);
	r.Step(5);
	CHECK(RingLed(r, "leftEncoder", 0) == 0u);
#endif
	// without SimHub the fixed colours stay
	uint8_t off[63] = { 0, 0, 3 };
	r.fwd.OnHidReport(off, sizeof(off), r.now);
	r.leds.SetMode(3);
	r.Step(50);
	CHECK(!r.leds.SimHubActive(r.now));
	CHECK(r.strip.GetLed(Seg("leftThumbEncoder")->start) == 0x0000FFu && RingLed(r, "rightEncoder", 0) == 0x330019u);
}

// Startup animations: end after Duration() with all LEDs off, stay dark enough, use the groups
static void TestIntro() {
	for (uint8_t style : { 1, 2, 3, 9 }) {
		CWS2812Strip strip(48, M.ledCount);
		strip.Begin();
		uint32_t dur = WheelLedIntro::Duration(style, M);
		int maxch = 0;
		bool shiftLit = false, ringLit = false;
		uint32_t t = 0;
		for (; t < dur; t += WHEEL_LEDS_INTRO_FRAME_MS) {
			CHECK(WheelLedIntro::Draw(&strip, M, t, style));
			for (int i = 0; i < M.ledCount; i++) {
				uint32_t c = strip.GetLed(i);
				for (int s = 0; s < 24; s += 8)
					if ((int)((c >> s) & 0xFF) > maxch)
						maxch = (c >> s) & 0xFF;
			}
			if (Seg("shiftlights") && strip.GetLed(Seg("shiftlights")->start) != 0u)
				shiftLit = true;
			if (strip.GetLed(Seg("leftEncoder")->start) != 0u)
				ringLit = true;
		}
		CHECK(!WheelLedIntro::Draw(&strip, M, dur, style));
		bool off = true;
		for (int i = 0; i < M.ledCount; i++)
			off = off && strip.GetLed(i) == 0u;
		CHECK(off);
		CHECK(maxch > 0 && maxch <= 0xAA);
		if (style != 9)
			CHECK(ringLit);
		if (style == 1 || style == 3)
			CHECK(shiftLit);
		CHECK(dur > 0 && dur <= 3000);
	}
	CHECK(WheelLedIntro::Duration(0, M) == 0);
}

// adjustable colours (WheelLedColors, since 1.8.0)
static void TestColors() {
	WheelLedColors c(M);
	// slots: one per button LED, one per encoder/joystick/label segment, in chain order
	int expect = 0;
	for (int s = 0; s < M.segmentCount; s++) {
		const SLedSegment &g = M.segments[s];
		if (g.group == eLedGroup::BUTTON) expect += g.count;
		else if (g.group == eLedGroup::ENCODER || g.group == eLedGroup::JOYSTICK || g.group == eLedGroup::TITLE) expect++;
	}
	CHECK(c.SlotCount() == expect && c.SlotCount() <= WHEEL_LED_COLOR_SLOTS);
	printf("  %d colour slots\n", c.SlotCount());
	bool ordered = true, named = true;
	for (int n = 1; n < c.SlotCount(); n++) {
		const SLedColorSlot &a = c.Slot(n - 1), &b = c.Slot(n);
		ordered = ordered && (a.segment < b.segment || (a.segment == b.segment && a.index < b.index));
	}
	for (int n = 0; n < c.SlotCount(); n++) {
		char name[32];
		c.SlotName(n, name, sizeof(name));
		named = named && strncmp(name, "led_", 4) == 0 && strlen(name) < 32;
		for (int m = 0; m < n; m++) {
			char other[32];
			c.SlotName(m, other, sizeof(other));
			named = named && strcmp(name, other) != 0;
		}
	}
	CHECK(ordered && named);
	char name[32];
	c.SlotName(0, name, sizeof(name));
	int firstBtn = -1;
	for (int n = 0; n < c.SlotCount() && firstBtn < 0; n++)
		if (M.segments[c.Slot(n).segment].group == eLedGroup::BUTTON) firstBtn = n;
	CHECK(firstBtn >= 0);
	c.SlotName(firstBtn, name, sizeof(name));
	char want[32];
	snprintf(want, sizeof(want), "led_%s_1", M.segments[c.Slot(firstBtn).segment].name);
	CHECK(strcmp(name, want) == 0);

	// defaults = behaviour before 1.8.0
	for (int n = 0; n < c.SlotCount(); n++) {
		const SLedSegment &g = M.segments[c.Slot(n).segment];
		CHECK(c.Get(n) == (g.group == eLedGroup::ENCODER ? g.fixedColor : (uint32_t) WHEEL_LEDS_IDLE_COLOR));
	}
	CHECK(!c.Override());
	CHECK(!c.Set(0, 0x1000000) && !c.Set(c.SlotCount(), 1));
	uint32_t col;
	CHECK(!c.LedColor(M.midStart, col) && !c.LedColor(Seg("leftEncoder")->start, col));

	// LED -> slot: every LED of a button has its own colour, an encoder shares one
	const SLedSegment *btn = &M.segments[c.Slot(firstBtn).segment];
	CHECK(c.Set(firstBtn, 0x112233));
	CHECK(c.LedColor(btn->start, col) && col == 0x112233u);
	if (btn->count > 1)
		CHECK(c.LedColor(btn->start + 1, col) && col == (uint32_t) WHEEL_LEDS_IDLE_COLOR);
	const SLedSegment *enc = Seg("leftThumbEncoder");
	int encSlot = -1;
	for (int n = 0; n < c.SlotCount(); n++)
		if (&M.segments[c.Slot(n).segment] == enc) encSlot = n;
	CHECK(encSlot >= 0 && c.Slot(encSlot).index == WHEEL_LED_COLOR_WHOLE);

	// blob: round trip, other tables rejected
	SLedColorBlob b;
	c.SetOverride(true);
	c.ToBlob(b);
	WheelLedColors d(M);
	CHECK(d.DiffersFrom(b) && d.FromBlob(b) && !d.DiffersFrom(b) && d.Override() && d.Get(firstBtn) == 0x112233u);
	SLedColorBlob bad = b;
	bad.count++;
	CHECK(!d.FromBlob(bad));
	bad = b;
	bad.color[0] = 0x01000000;
	CHECK(!d.FromBlob(bad) && d.Get(0) == b.color[0]);
	uint32_t rev = d.Revision();
	d.ResetToDefaults();
	CHECK(d.Revision() != rev && !d.Override() && d.Get(firstBtn) == (uint32_t) WHEEL_LEDS_IDLE_COLOR);

	// on the strip: without SimHub the configured colours, live
	SRig r;
	WheelLedColors lc(M);
	r.leds.SetColors(&lc);
	r.leds.SetMode(0xFF);
	r.Step(10);
	CHECK(r.strip.GetLed(btn->start) == (uint32_t) WHEEL_LEDS_IDLE_COLOR);
	CHECK(r.strip.GetLed(enc->start) == enc->fixedColor);
	lc.Set(firstBtn, 0x00A0FF);
	lc.Set(encSlot, 0xFF8000);
	r.Step(2);   // redrawn right away, not only after the refresh
	CHECK(r.strip.GetLed(btn->start) == 0x00A0FFu);
	CHECK(r.strip.GetLed(enc->start) == 0xFF8000u && r.strip.GetLed(enc->start + enc->count - 1) == 0xFF8000u);
	// wire order still right (RGB button driver vs GRB encoder)
	CHECK(r.Wire(btn->start) == (IsRgb(btn->start) ? 0x00A0FFu : 0xA000FFu));
	// SimHub: buttons from SimHub, encoder keeps its colour
	r.SimHubAll(0x0000FF);
	r.Step(30);
	CHECK(r.leds.SimHubActive(r.now));
	CHECK(r.strip.GetLed(btn->start) == 0x0000FFu && r.strip.GetLed(enc->start) == 0xFF8000u);
	CHECK(r.strip.GetLed(0) == 0x0000FFu || FixedSeg(0));
	// override: configured colours also with SimHub (shift/flags stay SimHub)
	lc.SetOverride(true);
	r.Step(2);
	CHECK(r.strip.GetLed(btn->start) == 0x00A0FFu);
	if (btn->count > 1)
		CHECK(r.strip.GetLed(btn->start + 1) == (uint32_t) WHEEL_LEDS_IDLE_COLOR);
	const SLedSegment *shift = Seg("shiftlights");
	CHECK(r.strip.GetLed(shift->start) == 0x0000FFu);
	lc.SetOverride(false);
	r.Step(2);
	CHECK(r.strip.GetLed(btn->start) == 0x0000FFu);
}

int main() {
	printf("Wheel %s, %d LEDs\n", M.wheel, M.ledCount);
	TestTable();
	TestSimHubRed();
	TestIdleAndMode();
	TestFixedEncoders();
	TestIntro();
	TestColors();
	printf("%d ok, %d failed\n", g_ok, g_fail);
	return g_fail ? 1 : 0;
}
