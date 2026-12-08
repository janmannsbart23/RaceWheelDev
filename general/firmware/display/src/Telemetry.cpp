/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Telemetry.cpp - see Telemetry.hpp
 *
 * Fixed compared to the old sketch:
 *   - last lap showed the fastest lap
 *   - lap times without leading zeros ("1:5.34")
 *   - engine map popup showed "Map - 256"
 *   - flags in 0x201 byte 0 (telemetry fresh / radio) are used for "Waiting for data"
 *
 * Page selection (dash_data_t.page): encoder on the wheel (0x205 byte 6) or selection in SimHub (0x211 byte 0),
 * the most recently changed one wins. The selection is stored in NVS (main.cpp) and restored at
 * startup. SimHub sends its value cyclically - only a change counts, so the last
 * SimHub value is in NVS too (otherwise every restart would overwrite the encoder choice).
 */
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "RaceWheelCan.h"
#include "Telemetry.hpp"

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static dash_data_t s_data;
static uint32_t s_lastFrameMs;
static uint32_t s_lastStatusMs;
static uint32_t s_lastSectorMs;
static uint32_t s_lastLimiterMs;
static bool s_anyLimiter, s_limiterSteadySeen, s_limiterSteady;
static uint32_t s_lastF1Ms;
static bool s_anyF1;
static bool s_anySector;
static uint32_t s_lastRaceInfoMs;
static bool s_anyRaceInfo;
static bool s_anyFrame;
static bool s_anyStatus;
static uint32_t s_frames;
static uint32_t s_lastUpdMs;
static uint32_t s_lastClutchInMs, s_lastClutchLiveMs;
static bool s_anyClutchIn, s_anyClutchLive;
static uint32_t s_lastButtonsMs, s_lastEspInfoMs, s_lastStmHbMs;
static bool s_anyButtons, s_anyEspInfo, s_anyStmHb;
static uint32_t s_rateMs, s_rateFrames;    /* CAN frames per second */
static uint16_t s_canRate;

static_assert(DASH_BTN_JOY_L == RW_BTN_JOY_L_A && DASH_BTN_JOY_R == RW_BTN_JOY_R_A && DASH_BTN_SHIFT_L_1 == RW_BTN_SHIFT_L_1 &&
              DASH_BTN_AUX_R == RW_BTN_AUX_R && DASH_BTN_ENC_LEFT == RW_BTN_ENC_LEFT_PUSH &&
              DASH_BTN_ENC_RIGHT == RW_BTN_ENC_RIGHT_PUSH && DASH_BTN_COUNT == RW_BTN_COUNT, "0x19D");

/* clutch page -> 0x19B: small queue, filled by the GUI task, emptied by the CAN task */
#define CLUTCH_CMD_QUEUE 16
static uint8_t s_cmdQ[CLUTCH_CMD_QUEUE][5];
static uint8_t s_cmdHead, s_cmdTail;

static_assert(DASH_CLUTCH_CMD_SESSION == RW_CLUTCH_CMD_SESSION && DASH_CLUTCH_CMD_SET_ENDPOINT == RW_CLUTCH_CMD_SET_ENDPOINT &&
              DASH_CLUTCH_CMD_SET_DEADZONE == RW_CLUTCH_CMD_SET_DEADZONE && DASH_CLUTCH_CMD_RESET_AUTO == RW_CLUTCH_CMD_RESET_AUTO &&
              DASH_CLUTCH_CMD_SET_BITE == RW_CLUTCH_CMD_SET_BITE && DASH_CLUTCH_CAL_LEFT == RW_CLUTCH_FLAG_CAL_LEFT &&
              DASH_CLUTCH_CAL_RIGHT == RW_CLUTCH_FLAG_CAL_RIGHT && DASH_CLUTCH_SAVE_PENDING == RW_CLUTCH_FLAG_SAVE_PENDING &&
              DASH_CLUTCH_SAVED == RW_CLUTCH_FLAG_SAVED, "0x19A/0x19B");

extern "C" void ui_clutch_cmd(uint8_t cmd, uint8_t lever, uint8_t which, uint16_t value) {
	portENTER_CRITICAL(&s_mux);
	uint8_t next = (uint8_t) ((s_cmdHead + 1) % CLUTCH_CMD_QUEUE);
	if (next != s_cmdTail) {   /* full: drop (the page repeats keep-alives, values are sent again on turning) */
		uint8_t *q = s_cmdQ[s_cmdHead];
		q[0] = cmd;
		q[1] = lever;
		q[2] = which;
		q[3] = (uint8_t) (value >> 8);
		q[4] = (uint8_t) value;
		s_cmdHead = next;
	}
	portEXIT_CRITICAL(&s_mux);
}

bool Telemetry_TakeClutchCmd(uint8_t out[8]) {
	bool ok = false;
	portENTER_CRITICAL(&s_mux);
	if (s_cmdTail != s_cmdHead) {
		memset(out, 0, 8);
		memcpy(out, s_cmdQ[s_cmdTail], 5);
		s_cmdTail = (uint8_t) ((s_cmdTail + 1) % CLUTCH_CMD_QUEUE);
		ok = true;
	}
	portEXIT_CRITICAL(&s_mux);
	return ok;
}

/* Page selection: the most recently changed source wins (encoder via 0x205 or SimHub via 0x211) */
static uint8_t s_encPage = 0xFF;      /* last value from 0x205 byte 6 */
static bool s_encSeen;
static uint8_t s_hubPage = 0xFF;      /* last value from 0x211 byte 0 (also from NVS) */
static bool s_saveRequest;

void Telemetry_OnFrame(uint32_t id, const uint8_t *d, uint8_t dlc, uint32_t nowMs) {
	uint8_t b[8] = { 0 };
	memcpy(b, d, dlc > 8 ? 8 : dlc);

	portENTER_CRITICAL(&s_mux);
	s_lastFrameMs = nowMs;
	s_anyFrame = true;
	s_frames++;

	/* heartbeat of the STM32 0x1144F5NN, any device number (1.8.1: up to 1.8.0 only number 1):
	 * [1] bit 4 bootloader, [4..6] version */
	if ((id & 0xFFFFFF00u) == RW_HEARTBEAT_ID(RW_DEVICE_TYPE_STM, 0) && dlc >= 7) {
		s_lastStmHbMs = nowMs;
		s_anyStmHb = true;
		s_data.stm_boot = (b[1] & 0x10) != 0;
		s_data.stm_version = ((uint32_t) b[4] << 16) | ((uint32_t) b[5] << 8) | b[6];
		s_data.stm_nr = (uint8_t) (id & 0xFFu);
	}
	if (id > 0x7FFu && (id & 0xFFFFF000u) == 0x1144F000u) {
		s_data.hb_seen |= (uint16_t) (1u << ((id >> 8) & 0x0Fu));   /* INFO tab: heartbeats seen per device type */
	}

	switch (id) {
	case RW_CAN_ENCODER_STATUS:     /* 0x200 from the STM32 */
		s_data.mode = b[5];
		/* setup page controls (since 1.7.1): left large encoder - turn (steps since the last frame, 127 = none)
		 * and its push button (byte 7 bit 2), one physical encoder for both */
		s_data.enc_count = (uint16_t) (s_data.enc_count + (int16_t) ((int) b[4] - 127));
		s_data.enc_push = (b[7] & 0x04) != 0;
		/* button test: all encoders (byte 5 is the absolute multiswitch position) and the push buttons */
		for (int i = 0; i < 7; i++) {
			if (i != 5) {
				s_data.enc_sum[i] = (int16_t) (s_data.enc_sum[i] + ((int) b[i] - 127));
			}
		}
		s_data.enc_push_bits = dlc >= 8 ? (uint8_t) (b[7] & 0x07) : 0;
		break;
	case RW_CAN_ANALOG_IN:          /* 0x199 from the STM32 with analog clutch levers */
		s_lastClutchInMs = nowMs;
		s_anyClutchIn = true;
		s_data.clutch_right_pct = b[0];
		s_data.clutch_left_pct = b[1];
		break;
	case RW_CAN_CLUTCH_LIVE:        /* 0x19A: only during the calibration session */
		s_lastClutchLiveMs = nowMs;
		s_anyClutchLive = true;
		s_data.clutch_raw[0] = RwGetU16(&b[0]);
		s_data.clutch_raw[1] = RwGetU16(&b[2]);
		s_data.clutch_cal_pct[0] = b[4];
		s_data.clutch_cal_pct[1] = b[5];
		s_data.clutch_flags = b[6];
		s_data.clutch_deadzone = b[7];
		break;
	case RW_CAN_CLUTCH_CAL:         /* 0x19C: stored end points */
		s_data.clutch_released[0] = RwGetU16(&b[0]);
		s_data.clutch_pulled[0] = RwGetU16(&b[2]);
		s_data.clutch_released[1] = RwGetU16(&b[4]);
		s_data.clutch_pulled[1] = RwGetU16(&b[6]);
		break;
	case RW_CAN_STATUS:             /* 0x201 */
		s_lastStatusMs = nowMs;
		s_anyStatus = true;
		s_data.telemetry_ok = (b[0] & RW_CAN_STATUS_FLAG_TELEMETRY) != 0;
		s_data.link_ok = (b[0] & RW_CAN_STATUS_FLAG_LINK) != 0;
		s_data.tc = b[1];
		s_data.abs = b[2];
		s_data.tc_active = (b[3] & 0x01) != 0;
		s_data.abs_active = (b[3] & 0x02) != 0;
		/* Limiter: bit 0 blinks (CAN_0x201.js toggles it for the LEDs), bit 2 = steady on (since script
		 * 1.4.1). If the script does not know bit 2 yet, the limiter counts as on while bit 0 was recently 1. */
		if (b[4] & RW_CAN_STATUS_LIMITER_STEADY) {
			s_limiterSteadySeen = true;
		}
		s_limiterSteady = (b[4] & RW_CAN_STATUS_LIMITER_STEADY) != 0;
		if (b[4] & RW_CAN_STATUS_LIMITER_BLINK) {
			s_lastLimiterMs = nowMs;
			s_anyLimiter = true;
		}
		s_data.in_pit = (b[4] & 0x02) != 0;
		s_data.map = b[5];
		s_data.flags = b[6];          /* bit order matches DASH_FLAG_* 1:1 */
		s_data.rpm_pct = b[7] > 100 ? 100 : b[7];
		break;
	case RW_CAN_TELEMETRY_1:        /* 0x202 */
		s_data.speed = RwGetU16(&b[0]);
		s_data.rpm = RwGetU16(&b[2]);
		s_data.bbal = b[4];
		s_data.position = b[5];
		s_data.lap = b[6];
		s_data.gear = (char) b[7];
		break;
	case RW_CAN_TELEMETRY_2:        /* 0x203 tyre pressure x100 */
		for (int i = 0; i < 4; i++) s_data.tyre_press_c[i] = RwGetU16(&b[2 * i]);
		break;
	case RW_CAN_TELEMETRY_3:        /* 0x204 brake temperature */
		for (int i = 0; i < 4; i++) s_data.brake_temp[i] = RwGetU16(&b[2 * i]);
		break;
	case RW_CAN_TELEMETRY_4:        /* 0x205 */
		s_data.throttle = b[4] > 100 ? 100 : b[4];
		s_data.brake = b[5] > 100 ? 100 : b[5];
		s_data.pedal_seq++;         /* pedal trace: one sample per frame */
		/* Page from the encoder: the first value after start is only the reference (otherwise the
		 * stored selection would be lost), after that every change counts */
		if (!s_encSeen) {
			s_encSeen = true;
			s_encPage = b[6];
		} else if (b[6] != s_encPage) {
			s_encPage = b[6];
			if (b[6] < DASH_PAGE_COUNT) {
				s_data.page = b[6];
				s_saveRequest = true;
			}
		}
		break;
	case RW_CAN_DISPLAY_PAGE:       /* 0x211 from SimHub: [0] page 0..8, 0xFF = select on the wheel */
		if (b[0] != s_hubPage) {
			s_hubPage = b[0];
			if (b[0] < DASH_PAGE_COUNT) {
				s_data.page = b[0];
			}
			s_saveRequest = true;
		}
		break;
	case RW_CAN_TELEMETRY_5:        /* 0x206 each x10 */
		s_data.fuel_laps_d = RwGetU16(&b[0]);
		s_data.fuel_l_d = RwGetU16(&b[2]);
		s_data.air_temp_d = RwGetS16(&b[4]);
		s_data.road_temp_d = RwGetS16(&b[6]);
		break;
	case RW_CAN_TELEMETRY_6:        /* 0x207 Delta ms (int32) */
		s_data.delta_ms = (int32_t) RwGetU32(&b[0]);
		break;
	case RW_CAN_TELEMETRY_7:        /* 0x208 */
		s_data.last_lap_ms = RwGetU32(&b[0]);
		s_data.best_lap_ms = RwGetU32(&b[4]);
		break;
	case RW_CAN_TELEMETRY_8:        /* 0x209 from the wheel ESP */
		s_data.clutch = b[2];
		s_data.bitepoint = b[3];
		break;
	case RW_CAN_F1_HYBRID:          /* 0x20A from SimHub (F1 25), byte 0 maps 1:1 to DASH_F1_* */
		static_assert(RW_F1_REG_2026 == DASH_F1_REG_2026 && RW_F1_AERO_PARTIAL == DASH_F1_AERO_PARTIAL &&
		              RW_F1_OT_ACTIVE == DASH_F1_OT_ACTIVE && RW_F1_DRS_OPEN == DASH_F1_DRS_OPEN,
		              "0x20A-Bits");
		s_lastF1Ms = nowMs;
		s_anyF1 = true;
		s_data.f1_flags = b[0];
		s_data.ers_pct = (uint8_t) ((b[1] > 200 ? 200 : b[1]) / 2u);
		s_data.deploy_mode = b[2] > 3 ? 0 : b[2];
		s_data.ers_deployed_pct = b[3] > 100 ? 100 : b[3];
		s_data.ers_harvest_pct = b[4] > 100 ? 100 : b[4];
		s_data.aero_dist_m = RwGetU16(&b[5]);
		s_data.ot_dist_m = (uint16_t) (b[7] * 10u);
		break;
	case RW_CAN_TYRE_TEMP_FRONT:    /* 0x20B from SimHub: tyre temperature °C FL inner/middle/outer, FR inner/middle/outer */
		memcpy(s_data.tyre_temp[0], &b[0], 3);
		memcpy(s_data.tyre_temp[1], &b[3], 3);
		break;
	case RW_CAN_TYRE_TEMP_REAR:     /* 0x20D: same for RL, RR */
		memcpy(s_data.tyre_temp[2], &b[0], 3);
		memcpy(s_data.tyre_temp[3], &b[3], 3);
		break;
	case RW_CAN_SECTOR:             /* 0x20C from SimHub: [0] sector 1..n [1] count [2] flags */
		s_lastSectorMs = nowMs;
		s_anySector = true;
		s_data.sector = b[0];
		s_data.sector_count = b[1];
		s_data.lap_invalid = (b[2] & RW_SECTOR_FLAG_LAP_INVALID) != 0;
		break;
	case RW_CAN_RACE_INFO:          /* 0x20E from SimHub: gaps ahead / behind, session time and laps left */
		static_assert(RW_RACE_INFO_NONE == DASH_GAP_NONE && RW_RACE_LAPS_NONE == DASH_LAPS_NONE, "0x20E");
		s_lastRaceInfoMs = nowMs;
		s_anyRaceInfo = true;
		s_data.gap_ahead_cs = RwGetU16(&b[0]);
		s_data.gap_behind_cs = RwGetU16(&b[2]);
		s_data.session_left_s = RwGetU16(&b[4]);
		s_data.session_laps_left = b[6];
		break;
	case RW_CAN_BUTTONS:            /* 0x19D from the STM32: button state for the button test */
		s_lastButtonsMs = nowMs;
		s_anyButtons = true;
		s_data.buttons = (uint64_t) b[0] | ((uint64_t) b[1] << 8) | ((uint64_t) b[2] << 16) | ((uint64_t) b[3] << 24) |
		                 ((uint64_t) b[4] << 32);
		break;
	case RW_CAN_WHEEL_STATUS:       /* 0x232 from the wheel ESP: version, CAN state, radio, uptime */
		s_lastEspInfoMs = nowMs;
		s_anyEspInfo = true;
		s_data.esp_version = ((uint32_t) b[0] << 16) | ((uint32_t) b[1] << 8) | b[2];
		s_data.esp_can_state = b[3];
		s_data.esp_tx_fail_pm = b[4];
		s_data.esp_rx_rate = b[5];
		s_data.esp_uptime_min = RwGetU16(&b[6]);
		break;
	case RW_CAN_UPDATE_STATUS:      /* 0x230 from the wheel ESP: target, phase, %, error, KB/s x10, s left */
		s_lastUpdMs = nowMs;
		if (b[0] != s_data.upd_target) {
			s_data.upd_old_version = s_data.upd_new_version = 0;
		}
		s_data.upd_target = b[0];
		s_data.upd_phase = b[1];
		s_data.upd_percent = b[2] > 100 ? 100 : b[2];
		s_data.upd_error = b[3];
		s_data.upd_kbps10 = RwGetU16(&b[4]);
		s_data.upd_seconds_left = RwGetU16(&b[6]);
		break;
	case RW_CAN_UPDATE_VERSION:     /* 0x231: target, old version, new version */
		if (b[0] == s_data.upd_target) {
			s_data.upd_old_version = ((uint32_t) b[1] << 16) | ((uint32_t) b[2] << 8) | b[3];
			s_data.upd_new_version = ((uint32_t) b[4] << 16) | ((uint32_t) b[5] << 8) | b[6];
		}
		break;
	default:
		break;
	}
	portEXIT_CRITICAL(&s_mux);
}

void Telemetry_Snapshot(dash_data_t *out, uint32_t nowMs) {
	portENTER_CRITICAL(&s_mux);
	*out = s_data;
	bool canOk = s_anyFrame && (nowMs - s_lastFrameMs) < TELEMETRY_CAN_TIMEOUT_MS;
	bool statusOk = s_anyStatus && (nowMs - s_lastStatusMs) < TELEMETRY_STATUS_TIMEOUT_MS;
	bool sectorOk = s_anySector && (nowMs - s_lastSectorMs) < TELEMETRY_SECTOR_TIMEOUT_MS;
	bool f1Ok = s_anyF1 && (nowMs - s_lastF1Ms) < TELEMETRY_F1_TIMEOUT_MS;
	bool raceInfoOk = s_anyRaceInfo && (nowMs - s_lastRaceInfoMs) < TELEMETRY_RACE_INFO_TIMEOUT_MS;
	out->clutch_present = s_anyClutchIn && (nowMs - s_lastClutchInMs) < TELEMETRY_CLUTCH_TIMEOUT_MS;
	out->clutch_live_ok = s_anyClutchLive && (nowMs - s_lastClutchLiveMs) < TELEMETRY_CLUTCH_LIVE_TIMEOUT_MS;
	out->buttons_ok = s_anyButtons && (nowMs - s_lastButtonsMs) < TELEMETRY_INFO_TIMEOUT_MS;
	out->esp_info_ok = s_anyEspInfo && (nowMs - s_lastEspInfoMs) < TELEMETRY_INFO_TIMEOUT_MS;
	out->stm_ok = s_anyStmHb && (nowMs - s_lastStmHbMs) < TELEMETRY_INFO_TIMEOUT_MS;
	if (nowMs - s_rateMs >= 1000u) {
		uint32_t dt = nowMs - s_rateMs;
		s_canRate = (uint16_t) ((s_frames - s_rateFrames) * 1000u / (dt ? dt : 1u));
		s_rateMs = nowMs;
		s_rateFrames = s_frames;
	}
	out->can_rate = s_canRate;
	if (out->upd_phase != DASH_UPD_IDLE) {
		/* the wheel ESP restarting into its own bootloader goes quiet: keep the screen up longer */
		bool espBoot = out->upd_target == DASH_DEV_ESP && out->upd_phase <= DASH_UPD_BOOTLOADER;
		bool espQuiet = !s_anyStatus || (nowMs - s_lastStatusMs) >= TELEMETRY_ESP_QUIET_MS;
		uint32_t hold = !espBoot ? TELEMETRY_UPDATE_TIMEOUT_MS
		                         : (espQuiet ? TELEMETRY_UPDATE_ESP_MAX_MS : TELEMETRY_UPDATE_ESP_BACK_MS);
		if (nowMs - s_lastUpdMs >= hold) {
			s_data.upd_phase = out->upd_phase = DASH_UPD_IDLE;
		}
	}
	out->limiter = s_limiterSteadySeen ? s_limiterSteady
	                                   : (s_anyLimiter && (nowMs - s_lastLimiterMs) < TELEMETRY_LIMITER_HOLD_MS);
	portEXIT_CRITICAL(&s_mux);

	out->sector_ok = sectorOk;
	out->f1_ok = f1Ok;
	out->race_info_ok = raceInfoOk;

	out->can_ok = canOk;
	if (!statusOk) {
		out->link_ok = false;
		out->telemetry_ok = false;
	}
}

void Telemetry_RestorePage(uint8_t page, uint8_t hubPage) {
	portENTER_CRITICAL(&s_mux);
	s_data.page = page < DASH_PAGE_COUNT ? page : DASH_PAGE_ORIG_MAIN;
	s_hubPage = hubPage;
	portEXIT_CRITICAL(&s_mux);
}

bool Telemetry_TakePageToSave(uint8_t *page, uint8_t *hubPage) {
	portENTER_CRITICAL(&s_mux);
	bool req = s_saveRequest;
	s_saveRequest = false;
	*page = s_data.page;
	*hubPage = s_hubPage;
	portEXIT_CRITICAL(&s_mux);
	return req;
}

uint32_t Telemetry_FrameCount(void) {
	return s_frames;
}
