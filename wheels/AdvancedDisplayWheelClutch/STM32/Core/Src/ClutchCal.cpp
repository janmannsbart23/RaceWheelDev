/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ClutchCal.cpp - see ClutchCal.hpp
 */
#include "stm32g4xx_hal.h"
#include "ClutchCal.hpp"
#include <cstring>
#include <Lib/Bussystems/CAN/CCANSTM32G4.hpp>
#include <Lib/System/CNVStore.hpp>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>

// CAN IDs and commands as in general/common/include/RaceWheelCan.h (RW_CAN_CLUTCH_*)
#define CAN_CLUTCH_LIVE 0x19Au
#define CAN_CLUTCH_CAL 0x19Cu
#define CMD_SESSION 0x01u
#define CMD_SET_ENDPOINT 0x02u
#define CMD_SET_DEADZONE 0x03u
#define CMD_RESET_AUTO 0x04u
#define FLAG_CAL_LEFT 0x01u
#define FLAG_CAL_RIGHT 0x02u
#define FLAG_SAVE_PENDING 0x04u
#define FLAG_SAVED 0x08u

#define NV_ID_CLUTCH_CAL 0x0101   // CNVStore ID (0x0100 = side LEDs)
#define SESSION_TIMEOUT_MS 1000
#define LIVE_PERIOD_MS 50
#define SAVE_DELAY_MS 1000        // write to flash once nothing changed for this long

static SClutchCalData s_cal;                 // read in the ADC interrupt
static volatile uint32_t s_smooth[2];        // raw << 4, exponential average
static volatile bool s_smoothInit;

// written by the CAN receive handler, used by ClutchCalCyclic (both in CAN tasks of the system part)
static volatile uint32_t s_sessionMs;
static volatile bool s_session;
static volatile bool s_dirty;
static volatile uint32_t s_changedMs;
static volatile bool s_resetPending;
static bool s_savedInSession;

static void RegisterDids();

void ClutchCalInit() {
	SClutchCalData c;
	memset(&c, 0, sizeof(c));
	CNVStore::Instance().Get(NV_ID_CLUTCH_CAL, c);
	if (c.deadzone > CLUTCH_MAX_DEADZONE) {
		c.deadzone = 0;
	}
	__disable_irq();
	s_cal = c;
	__enable_irq();
	RegisterDids();
}

void ClutchCalOnAdc(uint16_t rawLeft, uint16_t rawRight) {
	const uint32_t in[2] = { rawLeft, rawRight };
	if (!s_smoothInit) {
		s_smooth[0] = in[0] << 4;
		s_smooth[1] = in[1] << 4;
		s_smoothInit = true;
		return;
	}
	for (int i = 0; i < 2; i++) {
		// 1/8 per sample: smooths ADC noise, follows the lever within a few ms
		s_smooth[i] = s_smooth[i] - (s_smooth[i] >> 3) + ((in[i] << 4) >> 3);
	}
}

static uint16_t Raw(int lever) {
	return (uint16_t) ((s_smooth[lever] + 8) >> 4);
}

int ClutchCalPercent(int lever) {
	if (lever < 0 || lever > 1) {
		return -1;
	}
	return ClutchPercentOf(s_cal, lever, Raw(lever));   // called from the ADC interrupt
}

static void Change(const SClutchCalData &c, uint32_t nowMs) {
	__disable_irq();
	s_cal = c;
	__enable_irq();
	s_changedMs = nowMs;
	s_dirty = true;
}

static uint16_t Be16(const uint8_t *p) {
	return (uint16_t) ((p[0] << 8) | p[1]);
}

void ClutchCalOnCmd(const SCANMessage &msg, void*) {
	const uint8_t *d = msg.data;
	const uint32_t now = HAL_GetTick();
	SClutchCalData c = s_cal;
	switch (d[0]) {
	case CMD_SESSION:
		if (!s_session) {
			s_savedInSession = false;
		}
		s_session = true;
		s_sessionMs = now;
		break;
	case CMD_SET_ENDPOINT: {
		uint8_t lever = d[1], which = d[2];
		uint16_t v = Be16(&d[3]);
		if (lever > 1 || which > 1 || v > 4095) {
			return;
		}
		(which == 0 ? c.released : c.pulled)[lever] = v;
		Change(c, now);
		break;
	}
	case CMD_SET_DEADZONE: {
		uint16_t v = Be16(&d[3]);
		c.deadzone = (uint8_t) (v > CLUTCH_MAX_DEADZONE ? CLUTCH_MAX_DEADZONE : v);
		Change(c, now);
		break;
	}
	case CMD_RESET_AUTO:
		memset(&c, 0, sizeof(c));
		Change(c, now);
		s_resetPending = true;
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------ UDS (desktop app, docs/settings-dids.md)
// Same effect as the 0x19B commands of the display page: change in RAM, flash 1 s later (ClutchCalCyclic).
// Write access needs SecurityAccess. The handlers run in the CAN task, like ClutchCalOnCmd.
// Registered in ClutchCalInit with plain functions (smaller than UDS_EXPOSE_* with lambdas: this
// wheel's flash is almost full; size-optimised even in the Debug build).
#pragma GCC push_options
#pragma GCC optimize("Os")
static bool SetEndpoint(int lever, int which, uint16_t v) {
	if (v > 4095) {
		return false;   // 0 = not set (lever falls back to automatic learning)
	}
	SClutchCalData c = s_cal;
	(which == 0 ? c.released : c.pulled)[lever] = v;
	Change(c, HAL_GetTick());
	return true;
}
static uint16_t GetLeftRel() { return s_cal.released[CLUTCH_LEFT]; }
static uint16_t GetLeftPull() { return s_cal.pulled[CLUTCH_LEFT]; }
static uint16_t GetRightRel() { return s_cal.released[CLUTCH_RIGHT]; }
static uint16_t GetRightPull() { return s_cal.pulled[CLUTCH_RIGHT]; }
static bool SetLeftRel(uint16_t v) { return SetEndpoint(CLUTCH_LEFT, 0, v); }
static bool SetLeftPull(uint16_t v) { return SetEndpoint(CLUTCH_LEFT, 1, v); }
static bool SetRightRel(uint16_t v) { return SetEndpoint(CLUTCH_RIGHT, 0, v); }
static bool SetRightPull(uint16_t v) { return SetEndpoint(CLUTCH_RIGHT, 1, v); }
static uint8_t GetDeadzone() { return s_cal.deadzone; }
static bool SetDeadzone(uint8_t v) {
	if (v > CLUTCH_MAX_DEADZONE) {
		return false;
	}
	SClutchCalData c = s_cal;
	c.deadzone = v;
	Change(c, HAL_GetTick());
	return true;
}
static bool GetResetAuto() { return false; }
static bool SetResetAuto(bool v) {
	if (v) {   // like CMD_RESET_AUTO: forget both levers, remove from flash
		SClutchCalData c;
		memset(&c, 0, sizeof(c));
		Change(c, HAL_GetTick());
		s_resetPending = true;
	}
	return true;
}
static uint16_t GetRawLeft() { return Raw(CLUTCH_LEFT); }
static uint16_t GetRawRight() { return Raw(CLUTCH_RIGHT); }

static void RegisterDids() {
	CUdsDidRegistry &r = UdsDids();
	r.GetSet(0x2010, "cl_left_rel", &GetLeftRel, &SetLeftRel);
	r.GetSet(0x2011, "cl_left_pull", &GetLeftPull, &SetLeftPull);
	r.GetSet(0x2012, "cl_right_rel", &GetRightRel, &SetRightRel);
	r.GetSet(0x2013, "cl_right_pull", &GetRightPull, &SetRightPull);
	r.GetSet(0x2014, "cl_deadzone", &GetDeadzone, &SetDeadzone);
	r.GetSet(0x2015, "cl_reset_auto", &GetResetAuto, &SetResetAuto);
	r.Getter(0x2018, "cl_raw_left", &GetRawLeft);
	r.Getter(0x2019, "cl_raw_right", &GetRawRight);
}
#pragma GCC pop_options

static void Put16(uint8_t *p, uint16_t v) {
	p[0] = (uint8_t) (v >> 8);
	p[1] = (uint8_t) v;
}

void ClutchCalCyclic(CCANSTM32G4 *can, uint32_t nowMs) {
	// write to flash 1 s after the last change (spares the flash while the user turns the encoder)
	if (s_dirty && nowMs - s_changedMs >= SAVE_DELAY_MS) {
		s_dirty = false;
		CNVStore &nv = CNVStore::Instance();
		bool ok;
		if (s_resetPending) {
			s_resetPending = false;
			ok = nv.Remove(NV_ID_CLUTCH_CAL) || !nv.Contains(NV_ID_CLUTCH_CAL);
		} else {
			SClutchCalData c = s_cal;
			ok = nv.Set(NV_ID_CLUTCH_CAL, c);
		}
		if (ok) {
			nv.Commit();   // CNVStore::Persist() in the CAN task of the system part writes it
			s_savedInSession = true;
		} else {
			s_dirty = true;            // storage full or busy: try again later
			s_changedMs = nowMs;
		}
	}

	if (s_session && nowMs - s_sessionMs > SESSION_TIMEOUT_MS) {
		s_session = false;
	}
	static uint32_t lastLive;
	if (!s_session || nowMs - lastLive < LIVE_PERIOD_MS) {
		return;
	}
	lastLive = nowMs;
	const SClutchCalData c = s_cal;

	SCANMessage live;
	live.id = CAN_CLUTCH_LIVE;
	live.dlc = 8;
	live.brs = false;
	live.isFD = false;
	uint16_t rawL = Raw(CLUTCH_LEFT), rawR = Raw(CLUTCH_RIGHT);
	int pl = ClutchPercentOf(c, CLUTCH_LEFT, rawL), pr = ClutchPercentOf(c, CLUTCH_RIGHT, rawR);
	Put16(&live.data[0], rawL);
	Put16(&live.data[2], rawR);
	live.data[4] = pl < 0 ? 0xFF : (uint8_t) pl;
	live.data[5] = pr < 0 ? 0xFF : (uint8_t) pr;
	live.data[6] = (ClutchLeverValid(c, CLUTCH_LEFT) ? FLAG_CAL_LEFT : 0)
			| (ClutchLeverValid(c, CLUTCH_RIGHT) ? FLAG_CAL_RIGHT : 0)
			| ((s_dirty || CNVStore::Instance().CommitPending()) ? FLAG_SAVE_PENDING : 0)
			| (s_savedInSession ? FLAG_SAVED : 0);
	live.data[7] = c.deadzone;
	can->SendMessage(&live);

	SCANMessage cal;
	cal.id = CAN_CLUTCH_CAL;
	cal.dlc = 8;
	cal.brs = false;
	cal.isFD = false;
	Put16(&cal.data[0], c.released[CLUTCH_LEFT]);
	Put16(&cal.data[2], c.pulled[CLUTCH_LEFT]);
	Put16(&cal.data[4], c.released[CLUTCH_RIGHT]);
	Put16(&cal.data[6], c.pulled[CLUTCH_RIGHT]);
	can->SendMessage(&cal);
}
