/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test of the sector deltas (src/ui/sector_delta.c)
#include <cstdio>
#include "ui/sector_delta.h"

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static sector_delta_t S;
static void U(int sec, int delta, bool inval = false, bool present = true) {
	sector_delta_update(&S, present, (uint8_t) sec, 3, delta, inval);
}

int main() {
	sector_delta_reset(&S);

	// no data -> invisible
	U(0, 0);
	CHECK(!S.visible);

	// joined in the middle of S2: S2 does not count (grey), S1/S3 empty
	U(2, 50);
	CHECK(S.visible && S.view[1].state == SECTOR_LIVE && S.view[0].state == SECTOR_EMPTY);
	U(2, 120);
	CHECK(S.view[1].delta_ms == 70 && S.view[1].color == SECTOR_C_SLOWER);
	U(3, 130);
	CHECK(S.view[1].state == SECTOR_DONE && S.view[1].color == SECTOR_C_INVALID);

	// S3 from 130 to 30 (last value before the line), at the line the delta jumps to 0
	U(3, 30);
	U(1, 0);
	CHECK(S.view[2].state == SECTOR_OLD && S.view[2].delta_ms == -100 && S.view[2].color == SECTOR_C_BEST);
	CHECK(S.view[1].state == SECTOR_OLD);
	CHECK(S.view[0].state == SECTOR_LIVE && S.view[0].delta_ms == 0);

	// lap 1 complete: S1 -150 (purple), S2 +40 (yellow), S3 +300 (yellow), sum +190 -> reference stays
	U(1, -150);
	U(2, -150);
	CHECK(S.view[0].state == SECTOR_DONE && S.view[0].color == SECTOR_C_BEST && S.view[0].delta_ms == -150);
	CHECK(S.view[1].state == SECTOR_LIVE && S.view[2].state == SECTOR_OLD);
	U(2, -110);
	U(3, -110);
	CHECK(S.view[1].color == SECTOR_C_SLOWER && S.view[1].delta_ms == 40);
	U(3, 190);
	U(1, 0);
	CHECK(S.view[2].delta_ms == 300 && S.view[2].color == SECTOR_C_SLOWER);

	// lap 2: S1 -142 (green, -150 was better), S2 -60 (purple)
	U(1, -142);
	U(2, -142);
	CHECK(S.view[0].color == SECTOR_C_FASTER && S.view[0].delta_ms == -142);
	U(3, -202);
	CHECK(S.view[1].color == SECTOR_C_BEST && S.view[1].delta_ms == -60);
	// live in S3, then invalid -> grey, does not count
	U(3, -148);
	CHECK(S.view[2].state == SECTOR_LIVE && S.view[2].delta_ms == 54 && S.view[2].color == SECTOR_C_SLOWER);
	U(3, -300, true);
	CHECK(S.view[2].color == SECTOR_C_INVALID);
	U(3, -400);   // flag gone, lap stays invalid
	CHECK(S.view[2].color == SECTOR_C_INVALID);
	U(1, 0, true); // flag still set at the line: new lap valid anyway
	CHECK(S.view[2].state == SECTOR_OLD && S.view[2].color == SECTOR_C_INVALID);
	U(1, -10);
	CHECK(S.view[0].color == SECTOR_C_FASTER);

	// lap 3 valid and faster than the reference: S1 -100, S2 -50, S3 -20 -> new reference lap
	// best values before (old reference): S1 -150, S2 -60, S3 -100
	U(1, -100);
	U(2, -100);
	U(3, -150);
	U(3, -170);
	U(1, 0);
	CHECK(S.best_ms[0] == -50 && S.best_ms[1] == -10 && S.best_ms[2] == -80);
	// new lap against the new reference: S1 -40 is green (best -50), -60 would be purple
	U(1, -40);
	U(2, -40);
	CHECK(S.view[0].color == SECTOR_C_FASTER);

	// jump (e.g. session restart in S1 after S2): lap discarded, everything empty
	U(1, 0);
	CHECK(S.view[1].state == SECTOR_EMPTY && S.view[2].state == SECTOR_EMPTY && S.view[0].state == SECTOR_LIVE);

	// gap in the data: invisible, then joins as new
	U(1, 0, false, false);
	CHECK(!S.visible);
	U(2, 0);
	CHECK(S.visible && S.view[1].state == SECTOR_LIVE);

	// different sector count: bar off if > 3
	sector_delta_update(&S, true, 1, 5, 0, false);
	CHECK(!S.visible);

	printf("%d ok, %d failed\n", g_ok, g_fail);
	return g_fail ? 1 : 0;
}
