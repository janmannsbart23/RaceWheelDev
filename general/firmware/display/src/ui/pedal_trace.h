/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * pedal_trace.h - throttle/brake history and brake zone analysis for the page TRACE
 * (no LVGL, tested on the PC: tests/host/test_trace.cpp)
 *
 * One sample per received 0x205 (dash_data_t.pedal_seq), the last PT_SAMPLES are kept. Runs every GUI cycle,
 * also while another page is shown, so the trace is complete when the page appears.
 *
 * Brake zone: starts when the brake reaches PT_BRAKE_ON %, ends when it drops below PT_BRAKE_OFF %.
 * Zones shorter than PT_MIN_ZONE_MS (a tap) are ignored. Result of the last zone:
 *   peak       highest brake %
 *   to_peak    time from the start of the zone to the peak
 *   release    time from the peak to the end of the zone (how long the brake is trailed off)
 *   overlap    time within the zone with throttle and brake both above PT_OVERLAP_ON %
 */
#ifndef ADW_PEDAL_TRACE_H
#define ADW_PEDAL_TRACE_H

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PT_SAMPLES       200u    /* 10 s at the 50 ms cycle of 0x205 */
#define PT_BRAKE_ON      5u      /* % */
#define PT_BRAKE_OFF     2u
#define PT_OVERLAP_ON    5u
#define PT_MIN_ZONE_MS   150u

typedef struct {
	uint8_t peak;
	uint16_t to_peak_ms;
	uint16_t release_ms;
	uint16_t overlap_ms;
	uint32_t peak_sample;        /* sample number of the peak (see pt_t.total) */
} pt_zone_t;

typedef struct {
	uint8_t thr[PT_SAMPLES];
	uint8_t brk[PT_SAMPLES];
	uint16_t head;               /* next write position */
	uint32_t total;              /* samples taken since start (wraps after years) */
	uint16_t last_seq;
	bool seq_init;
	uint32_t last_ms;
	/* zone in progress */
	bool in_zone;
	uint32_t zone_start_ms;
	uint32_t zone_peak_ms;
	uint8_t zone_peak;
	uint32_t zone_peak_sample;
	uint32_t zone_overlap_ms;
	/* last completed zone */
	bool have_zone;
	pt_zone_t zone;
} pt_t;

void pt_reset(pt_t *t);
void pt_update(pt_t *t, const dash_data_t *d, uint32_t now);
/* number of stored samples (0..PT_SAMPLES) */
uint16_t pt_count(const pt_t *t);
/* sample i, 0 = oldest of the stored ones */
uint8_t pt_throttle(const pt_t *t, uint16_t i);
uint8_t pt_brake(const pt_t *t, uint16_t i);
/* zone in progress: peak so far (0 = none) */
uint8_t pt_live_peak(const pt_t *t);
/* brake peak to mark in the trace: the zone in progress, otherwise the last completed one.
   *age = samples since the peak (0 = newest). false = none, or older than the stored samples */
bool pt_peak(const pt_t *t, uint8_t *peak, uint32_t *age);

#ifdef __cplusplus
}
#endif

#endif
