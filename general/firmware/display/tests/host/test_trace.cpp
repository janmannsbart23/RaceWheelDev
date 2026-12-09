/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test of the pedal trace (src/ui/pedal_trace.c)
#include <cstdio>
#include <cstring>
#include "pedal_trace.h"

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static pt_t T;
static dash_data_t D;
static uint32_t now;

/* one 0x205 frame every 50 ms, GUI cycle every 25 ms */
static void frame(int thr, int brk) {
	D.throttle = (uint8_t) thr;
	D.brake = (uint8_t) brk;
	D.pedal_seq++;
	now += 25;
	pt_update(&T, &D, now);
	now += 25;
	pt_update(&T, &D, now);   /* no new frame: no sample */
}

int main() {
	memset(&D, 0, sizeof(D));
	pt_reset(&T);
	pt_update(&T, &D, now);          /* first call: reference only */
	CHECK(pt_count(&T) == 0);

	for (int i = 0; i < 10; i++) frame(100, 0);
	CHECK(pt_count(&T) == 10);
	CHECK(pt_throttle(&T, 0) == 100 && pt_brake(&T, 9) == 0);
	CHECK(!T.have_zone && pt_live_peak(&T) == 0);
	{ uint8_t pk; uint32_t age; CHECK(!pt_peak(&T, &pk, &age)); }   // no zone yet

	// brake zone: 0.1 s overlap, up to 90 % in 0.15 s, released over 0.5 s
	frame(40, 30);                   // start (overlap)
	frame(0, 60);
	frame(0, 80);
	frame(0, 90);                    // peak, 150 ms after the start
	CHECK(pt_live_peak(&T) == 90);
	{ uint8_t pk = 0; uint32_t age = 9; CHECK(pt_peak(&T, &pk, &age) && pk == 90 && age == 0); }   // zone in progress
	for (int b = 75; b >= 15; b -= 15) frame(0, b);   // 75 60 45 30 15
	frame(20, 1);                    // end: 300 ms after the peak
	CHECK(T.have_zone);
	CHECK(T.zone.peak == 90);
	CHECK(T.zone.to_peak_ms == 150);
	CHECK(T.zone.release_ms == 300);
	CHECK(T.zone.overlap_ms == 0);   // the first sample only starts the zone, no time yet
	CHECK(T.total - 1 - T.zone.peak_sample == 6);   // peak was 6 samples ago
	{   // pt_peak: last completed zone, age in samples (used by page 8 and the RACE tiles)
		uint8_t pk = 0; uint32_t age = 0;
		CHECK(pt_peak(&T, &pk, &age) && pk == 90 && age == 6);
	}

	// short tap (< 150 ms) is ignored, the last zone stays
	frame(0, 50);
	frame(0, 1);
	CHECK(T.zone.peak == 90);

	// overlap inside a zone
	frame(0, 50);
	frame(30, 50);
	frame(30, 40);
	frame(0, 20);
	frame(0, 0);
	CHECK(T.zone.peak == 50 && T.zone.overlap_ms == 100);

	// ring buffer: only the last PT_SAMPLES, oldest first
	for (int i = 0; i < 250; i++) frame(i % 101, 0);
	CHECK(pt_count(&T) == PT_SAMPLES);
	CHECK(pt_throttle(&T, PT_SAMPLES - 1) == 249 % 101);
	CHECK(pt_throttle(&T, 0) == 50 % 101);

	// several frames between two GUI cycles: catch up (max 4)
	uint32_t before = T.total;
	D.pedal_seq += 3;
	now += 25;
	pt_update(&T, &D, now);
	CHECK(T.total == before + 3);
	D.pedal_seq += 20;
	now += 25;
	pt_update(&T, &D, now);
	CHECK(T.total == before + 7);

	printf("%s pedal trace (samples, brake zone, overlap, ring buffer)\n", g_fail ? "FAIL" : "ok  ");
	printf("%d ok, %d failed\n", g_ok, g_fail);
	return g_fail ? 1 : 0;
}
