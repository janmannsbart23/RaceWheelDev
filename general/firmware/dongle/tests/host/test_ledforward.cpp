/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test SimHub LEDs to the wheel ESP (dongle 5.3.0): HID reports -> ESP-NOW binary packets
//   ./build.sh && ./build/test_ledforward
#include "../../src/SimHubLedForward.hpp"
#include <Lib/Bussystems/Wireless/EspNowLedFrame.hpp>
#include <cstdio>
#include <cstring>
#include <vector>

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::vector<std::vector<uint8_t>> g_sent;
static bool g_sendOk = true;

static bool Send(const uint8_t *d, size_t n) {
	g_sent.push_back(std::vector<uint8_t>(d, d + n));
	return g_sendOk;
}

// SimHub: n LEDs in reports of 20 LEDs, the last one with flag 1
static void SimHub(CSimHubLedForward &f, int n, uint32_t color, uint32_t now, int flagLast = 1) {
	for (int start = 0; start < n; start += 20) {
		int cnt = n - start > 20 ? 20 : n - start;
		uint8_t r[63] = { (uint8_t) start, (uint8_t) cnt, (uint8_t) (start + cnt >= n ? flagLast : 0) };
		for (int k = 0; k < cnt; k++) {
			r[3 + 3 * k] = (uint8_t) (color >> 16);
			r[4 + 3 * k] = (uint8_t) (color >> 8);
			r[5 + 3 * k] = (uint8_t) (color + start + k);   // different per LED
		}
		f.OnHidReport(r, sizeof(r), now);
	}
}

static void Run(CSimHubLedForward &f, uint32_t &now, uint32_t ms) {
	for (uint32_t t = 0; t < ms; t++)
		f.Cyclic(++now);
}

int main() {
	CSimHubLedForward f(Send);
	uint32_t now = 1000;
	f.Cyclic(now);
	CHECK(g_sent.empty() && !f.Active());

	// 91 LEDs (AdvancedGT3) -> 2 packets (81 + 10), the second with LAST
	SimHub(f, 91, 0x102000, now);
	CHECK(f.Active() && f.LedCount() == 91);
	Run(f, now, 20);
	CHECK(g_sent.size() == 2);
	SLedFramePacket a, b;
	CHECK(LedFrameParse(g_sent[0].data(), g_sent[0].size(), a) && LedFrameParse(g_sent[1].data(), g_sent[1].size(), b));
	CHECK(a.start == 0 && a.count == 81 && !(a.flags & LEDFRAME_FLAG_LAST));
	CHECK(b.start == 81 && b.count == 10 && (b.flags & LEDFRAME_FLAG_LAST) && a.frame == b.frame);
	CHECK(b.rgb[0] == 0x10 && b.rgb[1] == 0x20 && b.rgb[2] == 81);

	// same frame again: repeated only after 250 ms
	g_sent.clear();
	SimHub(f, 91, 0x102000, now);
	Run(f, now, 100);
	CHECK(g_sent.empty());
	Run(f, now, 200);
	CHECK(g_sent.size() == 2);

	// change: immediately (next cycle), but at most every SIMHUB_FWD_MIN_PERIOD_MS
	g_sent.clear();
	SimHub(f, 91, 0x00FF00, now);
	f.Cyclic(++now);
	CHECK(g_sent.size() == 2);
	SimHub(f, 91, 0x0000FF, now);
	f.Cyclic(++now);
	CHECK(g_sent.size() == 2);   // < SIMHUB_FWD_MIN_PERIOD_MS after the last frame
	Run(f, now, SIMHUB_FWD_MIN_PERIOD_MS - 2);
	CHECK(g_sent.size() == 2);
	Run(f, now, 2);
	CHECK(g_sent.size() == 4);

	// send failed -> again in the next cycle
	g_sent.clear();
	g_sendOk = false;
	SimHub(f, 91, 0x111111, now);
	Run(f, now, SIMHUB_FWD_MIN_PERIOD_MS + 1);
	size_t afterFail = g_sent.size();
	Run(f, now, 50);
	CHECK(g_sent.size() == afterFail);   // after an error a 100 ms pause (otherwise blocks the loop)
	g_sendOk = true;
	Run(f, now, 60);
	CHECK(g_sent.size() == afterFail + 2 && f.SendErrors() >= 1);

	// SimHub disconnects (flag 3): 3x OFF
	g_sent.clear();
	uint8_t off[63] = { 0, 0, 3 };
	f.OnHidReport(off, sizeof(off), now);
	Run(f, now, 100);
	CHECK(!f.Active() && g_sent.size() == 3);
	SLedFramePacket o;
	CHECK(LedFrameParse(g_sent[0].data(), g_sent[0].size(), o) && (o.flags & LEDFRAME_FLAG_OFF) && o.count == 0);
	Run(f, now, 2000);
	CHECK(g_sent.size() == 3);

	// SimHub crashed: OFF after 6 s without a report
	SimHub(f, 14, 0x0000FF, now);
	Run(f, now, 20);
	g_sent.clear();
	for (int i = 0; i < 7; i++)
		Run(f, now, 1000);
	CHECK(!f.Active());
	int offs = 0;
	for (auto &p : g_sent)
		offs += (LedFrameParse(p.data(), p.size(), o) && (o.flags & LEDFRAME_FLAG_OFF));
	CHECK(offs == 3);

	printf("%d ok, %d failed\n", g_ok, g_fail);
	return g_fail ? 1 : 0;
}
