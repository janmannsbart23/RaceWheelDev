/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * notify.h - notifications from the telemetry (no LVGL, tested on the PC: tests/host/test_notify.cpp)
 *
 * nt_update() compares the values with the previous call and queues messages; ui_notify.c shows them
 * one after another as a banner. What is reported is set on the settings page (dash_settings_t):
 *   lap time / new best lap   last lap changes (0x208); evaluated 600 ms later so the best lap has arrived
 *   low fuel                  fuel laps (0x206) at or below the threshold, again at 1 lap; re-armed by refuelling
 *   lap invalid               0x20C bit 0 rises
 *   position                  position (0x202) changed and stable for 1.5 s
 *   tyres / brakes hot        hottest tyre (0x20B/0x20D) / brake (0x204) above the limit, re-armed below it
 *   flags                     a flag bit (0x201 byte 6) rises
 *   link lost                 telemetry or radio drops after it was there for 5 s
 */
#ifndef ADW_NOTIFY_H
#define ADW_NOTIFY_H

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	NT_LAP, NT_BEST, NT_FUEL, NT_FUEL_CRIT, NT_INVALID, NT_POSITION, NT_TYRES, NT_BRAKES, NT_FLAG, NT_LINK,
} nt_kind_t;

typedef struct {
	nt_kind_t kind;
	uint32_t color;      /* accent 0xRRGGBB */
	char title[24];
	char text[24];       /* large */
	char value[16];      /* large, right, in the accent colour (may be empty) */
	uint32_t value_color;
} nt_msg_t;

#define NT_QUEUE 6
#define NT_LAP_SETTLE_MS 600u
#define NT_POS_STABLE_MS 1500u
#define NT_LINK_ARM_MS   5000u

typedef struct {
	nt_msg_t q[NT_QUEUE];
	uint8_t head, count;
	bool init;
	/* previous values */
	uint32_t last_lap_ms, best_ms;
	uint32_t lap_changed_ms;
	bool lap_pending;
	uint8_t lap_no;
	bool fuel_warned, fuel_crit_warned;
	bool invalid_prev;
	uint8_t pos_shown, pos_cand;
	uint32_t pos_since;
	bool tyre_warned, brake_warned;
	uint8_t flags_prev;
	bool tel_prev, link_prev;
	uint32_t tel_since, link_since;
} notify_t;

void nt_reset(notify_t *n);
void nt_update(notify_t *n, const dash_data_t *d, const dash_settings_t *s, uint32_t now);
bool nt_pop(notify_t *n, nt_msg_t *out);
/* example banner for a field of the settings page (preview while changing it) */
void nt_preview(notify_t *n, nt_kind_t kind);

#ifdef __cplusplus
}
#endif

#endif
