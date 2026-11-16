/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * LegacyTelemetry.hpp - old telemetry struct for displays and flags
 *
 * Until 2026 every receiver (wheels, display ESPs, flags) got the struct
 * telemetryData_t from the dongle via ESP-NOW. The wheels now get CAN frames (wireless CAN), the
 * other receivers are unchanged. So the dongle rebuilds the struct from the
 * telemetry frames 0x201..0x208 of the SimHub plugin and sends it as a broadcast
 * (one packet, no retries, reaches every old receiver in range).
 *
 * Not contained in the CAN frames: pitSpeedLimit (-1 = unknown). Gear is a single character.
 * Testable without hardware (tests/host/test_legacy.cpp).
 */
#ifndef LEGACYTELEMETRY_HPP_
#define LEGACYTELEMETRY_HPP_

#include <stdint.h>
#include <string.h>
#include <RaceWheelCan.h>

// 1:1 as before (display ESPs and flags recognise the packet by its length)
typedef struct
{
  int rpm;
  int speed;
  bool limiter;
  char gear[2];
  int f_black;
  int f_blue;
  int f_checkered;
  int f_green;
  int f_white;
  int f_yellow;
  int absActive;
  int absLevel;
  int tcActive;
  int tcLevel;
  int bbalLevel;
  float tireFLpres;
  float tireFRpres;
  float tireRLpres;
  float tireRRpres;
  float brakeFLtmp;
  float brakeFRtmp;
  float brakeRLtmp;
  float brakeRRtmp;
  float fuelRemainingLaps;
  float fuelLiters;
  int position;
  int lap;
  float timeDelta;
  int engineMap;
  int brakePres;
  int throtPres;
  float timeLastLap;
  float timeFastestLap;
  float rpmAbs;
  float airTemp;
  float roadTemp;
  bool isInPitLane;
  float pitSpeedLimit;
} telemetryData_t;

/** Take a frame; true = it was a telemetry frame (0x201..0x208) */
inline bool LegacyTelemetryUpdate(telemetryData_t &t, uint32_t id, const uint8_t *d8, uint8_t dlc)
{
  uint8_t d[8] = {0};
  memcpy(d, d8, dlc > 8 ? 8 : dlc);
  switch (id)
  {
  case RW_CAN_STATUS:
    t.tcLevel = d[1];
    t.absLevel = d[2];
    t.tcActive = d[3] & 0x01;
    t.absActive = (d[3] >> 1) & 0x01;
    t.limiter = (d[4] & 0x01) != 0;
    t.isInPitLane = (d[4] & 0x02) != 0;
    t.engineMap = d[5];
    t.f_black = d[6] & 0x01;
    t.f_blue = (d[6] >> 1) & 0x01;
    t.f_checkered = (d[6] >> 2) & 0x01;
    t.f_green = (d[6] >> 3) & 0x01;
    t.f_white = (d[6] >> 4) & 0x01;
    t.f_yellow = (d[6] >> 5) & 0x01;
    t.rpm = d[7];
    return true;
  case RW_CAN_TELEMETRY_1:
    t.speed = RwGetU16(&d[0]);
    t.rpmAbs = RwGetU16(&d[2]);
    t.bbalLevel = d[4];
    t.position = d[5];
    t.lap = d[6];
    t.gear[0] = (char)d[7];
    t.gear[1] = 0;
    return true;
  case RW_CAN_TELEMETRY_2:
    t.tireFLpres = RwGetS16(&d[0]) / 100.0f;
    t.tireFRpres = RwGetS16(&d[2]) / 100.0f;
    t.tireRLpres = RwGetS16(&d[4]) / 100.0f;
    t.tireRRpres = RwGetS16(&d[6]) / 100.0f;
    return true;
  case RW_CAN_TELEMETRY_3:
    t.brakeFLtmp = RwGetS16(&d[0]);
    t.brakeFRtmp = RwGetS16(&d[2]);
    t.brakeRLtmp = RwGetS16(&d[4]);
    t.brakeRRtmp = RwGetS16(&d[6]);
    return true;
  case RW_CAN_TELEMETRY_4:
    t.throtPres = d[4];
    t.brakePres = d[5];
    return true;
  case RW_CAN_TELEMETRY_5:
    t.fuelRemainingLaps = RwGetS16(&d[0]) / 10.0f;
    t.fuelLiters = RwGetS16(&d[2]) / 10.0f;
    t.airTemp = RwGetS16(&d[4]) / 10.0f;
    t.roadTemp = RwGetS16(&d[6]) / 10.0f;
    return true;
  case RW_CAN_TELEMETRY_6:
    t.timeDelta = (int32_t)RwGetU32(&d[0]) / 1000.0f;
    return true;
  case RW_CAN_TELEMETRY_7:
    t.timeLastLap = RwGetU32(&d[0]) / 1000.0f;
    t.timeFastestLap = RwGetU32(&d[4]) / 1000.0f;
    return true;
  default:
    return false;
  }
}

inline void LegacyTelemetryInit(telemetryData_t &t)
{
  memset(&t, 0, sizeof(t));
  t.gear[0] = 'N';
  t.pitSpeedLimit = -1;
}

#endif /* LEGACYTELEMETRY_HPP_ */
