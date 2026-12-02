/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test SimHub LEDs (dongle 5.1.0): CSimHubLeds against a real UDS server of the library
// (same ISO-TP/UDS/seed-key logic as the STM32) with the LED DIDs from SideLeds.cpp.
//   ./build.sh && ./build/test_simhub
#include "../../src/SimHubLeds.hpp"
#include <Lib/Bussystems/CAN/ICanBus.hpp>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include <Lib/System/CEspDiagNode.hpp>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <vector>

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const uint8_t SECRET[16] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F };

// ------------------------------------------------------------------ "STM32": LED DIDs as in SideLeds.cpp
static uint32_t g_color[14];
static bool g_has[14];
static int g_saveCmd = 0;
static int g_writes = 0;

static bool SetColor(int i, uint32_t v) {
	if (!g_has[i] || v > 0xFFFFFF)
		return false;   // missing DID -> NRC 0x31 as on the STM
	g_color[i] = v;
	g_writes++;
	return true;
}
#define LED_DID(n) UDS_EXPOSE_GETSET(0x1110 + n, "led" #n, []() { return g_color[n]; }, [](uint32_t v) { return SetColor(n, v); })
LED_DID(0);
LED_DID(1);
LED_DID(2);
LED_DID(3);
LED_DID(4);
LED_DID(5);
LED_DID(6);
LED_DID(7);
LED_DID(8);
LED_DID(9);
LED_DID(10);
LED_DID(11);
LED_DID(12);
LED_DID(13);
UDS_EXPOSE_GETSET(0x111F, "led_colors_save", []() { return (uint8_t) 0; }, [](uint8_t v) {
	g_saveCmd = v;
	if (v == 2)
		for (auto &c : g_color)
			c = 0x111111;   // "stored colours"
	return v >= 1 && v <= 3;
});

// ------------------------------------------------------------------ Radio (two ends)
class CTestBus: public ICanBus {
public:
	CTestBus *peer = nullptr;
	std::deque<SCANMessage> rx;
	bool drop = false;
	int lossPercent = 0;   // random packet loss (radio)
	uint32_t tx = 0, lost = 0;
	eCanError::eCanError SendMessage(SCANMessage *msg) override {
		tx++;
		if (lossPercent > 0 && rand() % 100 < lossPercent) {
			lost++;
			return eCanError::NO_ERROR;
		}
		if (!drop)
			peer->rx.push_back(*msg);
		return eCanError::NO_ERROR;
	}
	eCanError::eCanError TryGetMessage(SCANMessage *msg) override {
		if (rx.empty())
			return eCanError::NO_MESSAGE_RECEIVED;
		*msg = rx.front();
		rx.pop_front();
		return eCanError::NO_ERROR;
	}
	bool IsReady() const override { return true; }
	uint32_t TxCount() const override { return tx; }
	uint32_t RxCount() const override { return 0; }
};

struct SRig {
	CTestBus dongleSide, wheelSide;
	CEspDiagNode *node = nullptr;
	CSimHubLeds leds;
	uint32_t now;
	std::vector<SCANMessage> toPc;
	bool heartbeats = false;   // after the first Heartbeat() one every second (like the STM32)
	uint32_t lastHb = 0;
	int airSkew = 0;   // OnAirFrame gets a millis() value read later (as in main.cpp)
	explicit SRig(const uint8_t *secret = SECRET, uint32_t start = 1000) : leds(&dongleSide, secret), now(start) {
		dongleSide.peer = &wheelSide;
		wheelSide.peer = &dongleSide;
		NewWheel();
	}
	~SRig() { delete node; }
	void NewWheel() {   // STM32 (re)started: default session, locked
		delete node;
		node = new CEspDiagNode();
		SEspDiagConfig cfg;
		cfg.deviceType = 0x05;
		cfg.deviceNumber = 0x01;
		cfg.secret = SECRET;
		cfg.updateViaBootloader = false;
		node->Begin(&wheelSide, cfg);
	}
	void Run(uint32_t ms, uint32_t step = 2) {
		for (uint32_t t = 0; t < ms; t += step) {
			now += step;
			if (heartbeats && now - lastHb >= 1000)
				Heartbeat();
			SCANMessage m;
			while (wheelSide.TryGetMessage(&m) == eCanError::NO_ERROR)
				node->Process(m);
			node->Cyclic();
			while (dongleSide.TryGetMessage(&m) == eCanError::NO_ERROR)
				if (!leds.OnAirFrame(m, now + airSkew))
					toPc.push_back(m);
			leds.Cyclic(now);
		}
	}
	void Heartbeat() {
		heartbeats = true;
		lastHb = now;
		SCANMessage hb;
		CanInitFrame(hb, 0x1144F501, 8);
		leds.OnAirFrame(hb, now);
	}
	void Hid(uint8_t start, std::vector<uint32_t> rgb, uint8_t flag = 1) {
		uint8_t r[63] = { start, (uint8_t) rgb.size(), flag };
		for (size_t k = 0; k < rgb.size(); k++) {
			r[3 + 3 * k] = (uint8_t) (rgb[k] >> 16);
			r[4 + 3 * k] = (uint8_t) (rgb[k] >> 8);
			r[5 + 3 * k] = (uint8_t) rgb[k];
		}
		leds.OnHidReport(r, sizeof(r), now);
	}
	int PcResponses() const {
		int n = 0;
		for (auto &m : toPc)
			n += (m.id == 0x11440541);
		return n;
	}
};

// this is how the colour must arrive at the STM32 (all LEDs GRB: R and G swapped)
static uint32_t Grb(uint32_t rgb) {
	return ((rgb >> 8) & 0xFF) << 16 | ((rgb >> 16) & 0xFF) << 8 | (rgb & 0xFF);
}

// encoders (index 0..3, WS2812B) without swap, buttons (WS2811, RGB order) with swap
static uint32_t Expect(int i, uint32_t rgb) {
	return i >= 4 ? Grb(rgb) : rgb;
}

static std::vector<uint32_t> Rainbow() {
	std::vector<uint32_t> v;
	for (int i = 0; i < 14; i++)
		v.push_back(0x100000u * (i + 1) + 0x000200u * i + 0x03u);
	return v;
}

static void TestApplyAndRestore() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Hid(0, Rainbow());
	r.Run(300);
	CHECK(r.leds.SimHubActive() && !r.leds.HasWheel() && g_writes == 0);   // nothing without heartbeat

	r.Heartbeat();
	g_writes = 0;
	r.Run(1500);
	CHECK(r.leds.Unlocked());
	CHECK(r.leds.stats.unlocks == 1);
	CHECK(g_writes == 14);
	auto rb = Rainbow();
	for (int i = 0; i < 14; i++)
		CHECK(g_color[i] == Expect(i, rb[i]));
	CHECK(r.PcResponses() == 0);   // our own responses do not go to the PC

	// only one LED changes -> exactly one write
	g_writes = 0;
	r.Hid(5, { 0x00FF00 });
	r.Run(300);
	CHECK(g_writes == 1 && g_color[5] == 0xFF0000);   // SimHub gruen -> GRB

	// same colours again (keep-alive from SimHub) -> nothing
	g_writes = 0;
	r.Hid(0, {}, 1);
	r.Run(300);
	CHECK(g_writes == 0);

	// alive signal (22 F186 every 2 s): session is kept, SimHub keep-alive every 5 s
	uint32_t tx0 = r.dongleSide.tx;
	r.Run(4500, 10);
	r.Hid(0, {}, 1);
	r.Run(4500, 10);
	r.Hid(0, {}, 1);
	r.Run(100);
	CHECK(r.dongleSide.tx - tx0 >= 4);
	CHECK(r.leds.Unlocked() && r.leds.stats.unlocks == 1);

	// SimHub disconnects -> stored colours, default session
	g_saveCmd = 0;
	r.Hid(0, {}, 3);
	r.Run(500);
	CHECK(!r.leds.SimHubActive());
	CHECK(g_saveCmd == 2 && g_color[0] == 0x111111);
	CHECK(r.leds.stats.restores == 1);
	CHECK(!r.leds.Unlocked());
	r.Run(2000);
	CHECK(r.leds.stats.restores == 1);   // only once
}

static void TestSimHubTimeout() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	CHECK(r.leds.Unlocked());
	g_saveCmd = 0;
	r.Run(6500, 10);   // SimHub crashes: no more reports
	CHECK(!r.leds.SimHubActive());
	CHECK(g_saveCmd == 2);
}

static void TestUnsupportedAndVariant() {
	for (auto &h : g_has)
		h = true;
	g_has[1] = g_has[3] = g_has[8] = g_has[13] = false;   // BasicGT3
	SRig r;
	r.Heartbeat();
	r.leds.SetVariant(1);
	r.Hid(0, Rainbow());
	g_writes = 0;
	r.Run(1500);
	CHECK(r.leds.UnsupportedMask() == ((1u << 1) | (1u << 3) | (1u << 8) | (1u << 13)));
	CHECK(g_writes == 10);
	auto rb = Rainbow();
	CHECK(g_color[11] == Grb(rb[11]) && g_color[12] == Grb(rb[12]));
	uint32_t nrcs = r.leds.stats.nrcs;
	r.Run(2000);
	CHECK(r.leds.stats.nrcs == nrcs);   // missing DIDs are not retried
	for (auto &h : g_has)
		h = true;
}

static void TestPcHasPriority() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	CHECK(r.leds.Unlocked());
	// UDS tool queries the wheel
	r.leds.OnPcFrame(0x11440501, r.now);
	CHECK(r.leds.Paused(r.now) && !r.leds.Unlocked());
	g_writes = 0;
	r.Hid(0, { 0x0000FF });
	r.Run(3000);
	CHECK(g_writes == 0);
	// responses to the PC are passed through during the pause
	SCANMessage rsp;
	CanInitFrame(rsp, 0x11440541, 8);
	CHECK(!r.leds.OnAirFrame(rsp, r.now));
	// telemetry does not pause
	r.Run(8000, 10);
	r.Hid(0, {}, 1);
	r.leds.OnPcFrame(0x201, r.now);
	CHECK(!r.leds.Paused(r.now));
	r.Run(1500);
	CHECK(r.leds.Unlocked() && g_color[0] == Grb(0x0000FF));
}

static void TestWheelReset() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	CHECK(r.leds.stats.unlocks == 1);
	r.NewWheel();   // STM32 restarted (colours from flash again, locked)
	for (auto &c : g_color)
		c = 0x111111;
	r.Run(4000, 5);
	CHECK(r.leds.stats.unlocks == 2);
	CHECK(g_color[0] == Rainbow()[0]);
}

static void TestRadioLoss() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.wheelSide.drop = true;   // responses get lost
	r.Run(2000);
	CHECK(r.leds.stats.timeouts >= 1 && !r.leds.Unlocked());
	r.wheelSide.drop = false;
	r.Run(3000);
	CHECK(r.leds.Unlocked() && g_color[13] != 0);
}

static void TestWheelOff() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	CHECK(r.leds.Unlocked());
	r.heartbeats = false;   // wheel off
	r.Run(4000);
	r.Hid(0, {}, 1);
	uint32_t tx0 = r.dongleSide.tx;
	r.Run(4000);
	r.Hid(0, { 0x123456 }, 1);
	r.Run(1000);
	CHECK(r.dongleSide.tx == tx0);   // no radio traffic without heartbeat
	CHECK(!r.leds.Unlocked());
	r.Heartbeat();   // back again
	r.Run(1500);
	CHECK(r.leds.Unlocked() && g_color[0] == 0x123456);
}

static void TestClockSkewAndWrap() {
	for (auto &h : g_has)
		h = true;
	SRig r(SECRET, 0xFFFFF000u);   // millis() is about to wrap
	r.airSkew = 3;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(3000);
	CHECK(r.leds.Unlocked() && r.leds.stats.unlocks == 1 && r.leds.stats.timeouts == 0);
	CHECK(g_color[13] != 0x111111 && !r.leds.Paused(r.now));
}

static void TestWrongKey() {
	for (auto &h : g_has)
		h = true;
	static const uint8_t WRONG[16] = { 1, 2, 3 };
	SRig r(WRONG);
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(2500);
	r.Hid(0, {}, 1);
	r.Run(2500);
	r.Hid(0, {}, 1);
	CHECK(r.leds.SecurityBlocked() && !r.leds.Unlocked());
	uint32_t tx0 = r.dongleSide.tx;
	for (int i = 0; i < 5; i++) {   // SimHub keeps running (keep-alive every 5 s)
		r.Run(2500, 10);
		r.Hid(0, {}, 1);
	}
	CHECK(r.dongleSide.tx == tx0);   // no more attempts
	r.Hid(0, {}, 2);                 // SimHub reconnected -> try again
	r.Run(100);
	CHECK(!r.leds.SecurityBlocked());
}

// Packet loss in both directions: single losses cost only that one LED (no re-setup),
// the blinking LED follows, everything is right at the end
static void TestLossyBlink() {
	for (auto &h : g_has)
		h = true;
	srand(1234);
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	CHECK(r.leds.Unlocked());
	r.dongleSide.lossPercent = 10;
	r.wheelSide.lossPercent = 10;
	uint32_t unlocks = r.leds.stats.unlocks;
	int shown = 0, blinks = 0;
	for (int i = 0; i < 40; i++) {   // LED 4 blinks at 4 Hz (125 ms on/off), SimHub keep-alive in between
		uint32_t c = (i & 1) ? 0xFF0000 : 0x000000;
		r.Hid(4, { c });
		r.Run(125);
		blinks++;
		shown += (g_color[4] == Grb(c));
	}
	CHECK(r.dongleSide.lost + r.wheelSide.lost >= 5);
	CHECK(shown >= blinks * 8 / 10);   // at least 80 % of the blink states arrived in time
	CHECK(r.leds.stats.unlocks - unlocks <= 1);   // single losses: no re-setup
	r.dongleSide.lossPercent = r.wheelSide.lossPercent = 0;
	r.Hid(0, Rainbow());
	r.Run(1000);
	auto rb = Rainbow();
	bool all = true;
	for (int i = 0; i < 14; i++)
		all = all && g_color[i] == Expect(i, rb[i]);
	CHECK(all);
	printf("  Blinking with 10 %% loss per direction: %d/%d states, %u timeouts, %u unlocks\n", shown, blinks,
			r.leds.stats.timeouts, r.leds.stats.unlocks);
}

// the most recently changed LED is written first
static void TestPriority() {
	for (auto &h : g_has)
		h = true;
	SRig r;
	r.Heartbeat();
	r.Hid(0, Rainbow());
	r.Run(1000);
	std::vector<uint32_t> all(14, 0x010101);
	r.Hid(0, all);       // all of them change ...
	r.Hid(9, { 0x00FF00 });   // ... and right after that LED 9 once more
	g_writes = 0;
	for (int i = 0; i < 200 && g_writes == 0; i++)
		r.Run(1, 1);
	CHECK(g_writes == 1 && g_color[9] == Grb(0x00FF00));
}

int main() {
	TestApplyAndRestore();
	TestSimHubTimeout();
	TestUnsupportedAndVariant();
	TestPcHasPriority();
	TestWheelReset();
	TestRadioLoss();
	TestWheelOff();
	TestClockSkewAndWrap();
	TestWrongKey();
	TestLossyBlink();
	TestPriority();
	printf("%d ok, %d failed\n", g_ok, g_fail);
	return g_fail ? 1 : 0;
}
