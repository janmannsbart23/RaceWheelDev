/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Telemetry.hpp - convert CAN frames from the wheel CAN into dash_data_t
 *
 * The display sits on the wheel CAN (500 kbit/s) and only listens. Every 50 ms the wheel ESP sends
 * the complete telemetry set 0x201..0x209 (schema: ../Common/RaceWheelCan.h), the STM32 sends 0x200.
 *
 * Telemetry_OnFrame() runs in the CAN task, Telemetry_Snapshot() in the GUI task (spinlock in between).
 */
#pragma once

#include <stdint.h>
#include "ui/ui.h"

/* no frame for this long -> "WHEEL CAN" red (ms) */
#define TELEMETRY_CAN_TIMEOUT_MS     500u
/* 0x201 older than this -> radio/telemetry flags count as off (ms) */
#define TELEMETRY_STATUS_TIMEOUT_MS  300u
/* 0x20C (sector) older than this -> no sector display (ms) */
#define TELEMETRY_SECTOR_TIMEOUT_MS  1500u
/* 0x20E (gaps, session time) older than this -> not shown (ms) */
#define TELEMETRY_RACE_INFO_TIMEOUT_MS 3000u
/* 0x20A (F1) older than this -> F1 displays grey (ms) */
#define TELEMETRY_F1_TIMEOUT_MS      1500u
/* Limiter bit blinks (old scripts without bit 2): counts as on for this long after the last 1 (ms) */
#define TELEMETRY_LIMITER_HOLD_MS    700u
#define TELEMETRY_UPDATE_TIMEOUT_MS  3000u     /* 0x230 missing -> update screen off */
/* Wheel ESP updates itself: in its UDS bootloader it sends nothing at all (not even 0x201). The update screen
 * stays as long as the ESP is quiet (an update over the radio takes several minutes), at most
 * TELEMETRY_UPDATE_ESP_MAX_MS. Is the ESP back (0x201) without reporting a result -> off after
 * TELEMETRY_UPDATE_ESP_BACK_MS. Up to 1.6.1 there was a fixed 180 s, shorter than a 1 MB update. */
#define TELEMETRY_UPDATE_ESP_MAX_MS  900000u
#define TELEMETRY_UPDATE_ESP_BACK_MS 10000u
#define TELEMETRY_ESP_QUIET_MS       1500u     /* no 0x201 for this long = wheel ESP not running */
#define TELEMETRY_CLUTCH_TIMEOUT_MS  1000u     /* 0x199 missing -> no analog clutch levers */
#define TELEMETRY_CLUTCH_LIVE_TIMEOUT_MS 400u  /* 0x19A missing -> no raw values (session not running) */
#define TELEMETRY_INFO_TIMEOUT_MS    3000u     /* 0x19D / 0x232 / STM32 heartbeat missing -> shown as not available */

void Telemetry_OnFrame(uint32_t id, const uint8_t *data, uint8_t dlc, uint32_t nowMs);
void Telemetry_Snapshot(dash_data_t *out, uint32_t nowMs);

/* Page selection in NVS: restore at startup, the main program stores it on change */
void Telemetry_RestorePage(uint8_t page, uint8_t hubPage);
bool Telemetry_TakePageToSave(uint8_t *page, uint8_t *hubPage);

/* clutch page: next command for 0x19B (CAN task), false = none */
bool Telemetry_TakeClutchCmd(uint8_t out[8]);

/* statistics for the serial output */
uint32_t Telemetry_FrameCount(void);
