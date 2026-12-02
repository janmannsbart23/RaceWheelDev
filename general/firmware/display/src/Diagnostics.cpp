/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Diagnostics.cpp - see Diagnostics.hpp
 */
#include <Arduino.h>
#include <Lib/Bussystems/CAN/CCanTwai.hpp>
#include <Lib/System/CEspDiagNode.hpp>
#include <Lib/System/CEspBoot.hpp>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include "RaceWheelCan.h"
#include "Diagnostics.hpp"
#include "Telemetry.hpp"

#ifndef ADW_FW_MAJOR
#define ADW_FW_MAJOR 1
#define ADW_FW_MINOR 1
#define ADW_FW_BUGFIX 0
#endif

#define CONFIRM_APP_MS 10000u

// SecurityAccess key (16 bytes), same as in the UDS tool, the UDS bootloader and the wheel ESP
static const uint8_t UDS_SECRET[16] = {0xBD, 0xD0, 0xD8, 0x9C, 0x87, 0xCC, 0x8A, 0x0B,
                                       0x61, 0x33, 0x8F, 0x95, 0x44, 0xDA, 0xE2, 0x51};

// Keep a new app only once it has confirmed itself (CEspBoot::ConfirmApp in Cyclic).
// extern "C", otherwise it does not replace the Arduino core's weak function.
extern "C" bool verifyRollbackLater() {
	return true;
}

static CCanTwai s_can;
static CEspDiagNode s_node;
static bool s_started;
static bool s_confirmed;
static uint32_t s_lastCanCyclic;

// ------------------------------------------------------------------ own DIDs (0x1000..)
static dash_data_t SnapshotNow() {
	dash_data_t d;
	Telemetry_Snapshot(&d, millis());
	return d;
}
UDS_EXPOSE_GETTER(0x1000, "telemetry_ok", []() { return (uint8_t) SnapshotNow().telemetry_ok; });
UDS_EXPOSE_GETTER(0x1001, "active_page", []() { return (uint8_t) SnapshotNow().page; });
UDS_EXPOSE_GETTER(0x1002, "can_frames", []() { return (uint32_t) Telemetry_FrameCount(); });
UDS_EXPOSE_GETTER(0x1003, "can_state", []() { return (uint8_t) s_can.State(); });

namespace Diagnostics {

CCanTwai &Can() {
	return s_can;
}

bool Begin(int txPin, int rxPin) {
	CEspBoot::Begin();   // boot counter, detect rollback, device profile from NVS
	if (!s_can.Begin(txPin, rxPin, 500000)) {
		return false;
	}
	SEspDiagConfig cfg;
	cfg.deviceType = RW_DEVICE_TYPE_DISPLAY;
	cfg.deviceNumber = 0x01;
	cfg.versionMajor = ADW_FW_MAJOR;
	cfg.versionMinor = ADW_FW_MINOR;
	cfg.versionBugfix = ADW_FW_BUGFIX;
	cfg.secret = UDS_SECRET;
	cfg.updateViaBootloader = true;   // "10 02" -> UDS-Bootloader
	s_node.Begin(&s_can, cfg);
	s_node.SendHeartbeat();
	s_started = true;
	Serial.printf("UDS 0x%08lX, Heartbeat 0x%08lX, Bootloader %s\n", (unsigned long) s_node.UdsRequestId(),
	              (unsigned long) s_node.HeartbeatId(), CEspBoot::BootloaderVersion() ? "present" : "MISSING");
	return true;
}

void Cyclic(uint32_t nowMs) {
	if (!s_started) {
		return;
	}
	SCANMessage m;
	int budget = 64;
	while (budget-- > 0 && s_can.TryGetMessage(&m) == eCanError::NO_ERROR) {
		if (s_node.Process(m)) {
			continue;   // UDS/broadcast for this display
		}
		Telemetry_OnFrame(m.id, m.data, m.dlc, nowMs);
	}
	s_node.Cyclic();

	/* clutch page -> STM32/wheel ESP (0x19B) */
	uint8_t cmd[8];
	while (Telemetry_TakeClutchCmd(cmd)) {
		SCANMessage out;
		out.id = RW_CAN_CLUTCH_CMD;
		out.dlc = 8;
		out.brs = false;
		out.isFD = false;
		memcpy(out.data, cmd, 8);
		s_can.SendMessage(&out);
	}

	if (nowMs - s_lastCanCyclic >= 100) {
		s_lastCanCyclic = nowMs;
		s_can.Cyclic(nowMs);   // bus-off -> recovery, stuck -> restart the driver
	}
	// running stable -> keep the new app (cancel rollback)
	if (!s_confirmed && nowMs >= CONFIRM_APP_MS) {
		CEspBoot::ConfirmApp();
		s_confirmed = true;
	}
}

} // namespace Diagnostics
