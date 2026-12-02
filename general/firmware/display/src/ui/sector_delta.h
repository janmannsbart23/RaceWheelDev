/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * sector_delta.h - sector delta to the best lap, from the live delta (0x207) and the current sector (0x20C)
 *
 * The display computes it itself: sector delta = delta at sector end - delta at sector start. The reference is the
 * lap the live delta refers to (SimHub script CAN_0x207.js, e.g. personal best).
 *
 * Colours per sector:
 *   BEST     new sector best: faster than the reference lap's sector AND than every sector since start
 *   FASTER   faster than the reference lap's sector
 *   SLOWER   slower than the reference lap's sector
 *   INVALID  lap invalid (does not count for BEST)
 * States: EMPTY (not driven yet), LIVE (in progress), DONE (finished, this lap),
 * OLD (from the previous lap, until the sector is finished in this lap).
 *
 * If a lap is finished with all sectors valid and a negative total delta, it becomes the new
 * reference lap: the stored best values are converted to it (best_new = min(best_old - d, 0)).
 *
 * Plain C without LVGL (host test: tests/host/test_sectors.cpp).
 */
#ifndef SECTOR_DELTA_H
#define SECTOR_DELTA_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SECTOR_MAX 3

enum { SECTOR_EMPTY = 0, SECTOR_LIVE, SECTOR_DONE, SECTOR_OLD };
enum { SECTOR_C_NONE = 0, SECTOR_C_BEST, SECTOR_C_FASTER, SECTOR_C_SLOWER, SECTOR_C_INVALID };

typedef struct {
	int32_t delta_ms;
	uint8_t state;   /* SECTOR_EMPTY .. SECTOR_OLD */
	uint8_t color;   /* SECTOR_C_* */
} sector_view_t;

typedef struct {
	bool visible;                      /* false = no sector data -> hide the bar */
	uint8_t count;                     /* sectors of the track (1..3) */
	sector_view_t view[SECTOR_MAX];

	/* intern */
	uint8_t cur;                       /* 0-based, 0xFF = unknown */
	int32_t start_ms[SECTOR_MAX];      /* delta at sector start */
	int32_t best_ms[SECTOR_MAX];       /* best sector delta since start, relative to the reference lap */
	int32_t last_delta_ms;             /* delta at the previous call (before the reset at the line) */
	bool lap_invalid;
	bool partial;                      /* current sector not seen from the start */
	uint8_t done_mask;                 /* sectors finished in this lap */
} sector_delta_t;

void sector_delta_reset(sector_delta_t *s);

/*
 * present:     sector data fresh (0x20C) and telemetry present
 * sector:      current sector 1..count, 0 = unknown
 * count:       sectors of the track (1..3, otherwise bar off)
 * delta_ms:    live delta to the reference lap
 * lap_invalid: current lap invalid
 */
void sector_delta_update(sector_delta_t *s, bool present, uint8_t sector, uint8_t count, int32_t delta_ms,
                         bool lap_invalid);

#ifdef __cplusplus
}
#endif

#endif
