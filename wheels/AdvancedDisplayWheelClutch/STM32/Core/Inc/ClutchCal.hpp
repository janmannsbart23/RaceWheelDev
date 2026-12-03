/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ClutchCal.hpp - calibration of the two analog clutch levers, stored in flash (CNVStore)
 *
 * The display page "CLUTCH" (ADW_Display) runs a wizard and sends the end points over the wheel CAN
 * (schema: general/common/include/RaceWheelCan.h, RW_CAN_CLUTCH_*):
 *   0x19B display -> STM32  command (SESSION, SET_ENDPOINT, SET_DEADZONE, RESET_AUTO)
 *   0x19A STM32 -> display  raw values, %, flags, dead zone   (every 50 ms while a session runs)
 *   0x19C STM32 -> display  stored end points                 (every 50 ms while a session runs)
 * Changes are written to flash 1 s after the last change.
 * The desktop app reaches the same values over UDS (docs/settings-dids.md, since 1.5.0):
 *   0x2010/0x2011 left released/pulled, 0x2012/0x2013 right released/pulled (u16 raw, 0 = not set),
 *   0x2014 dead zone (u8 %), 0x2015 write 1 = back to automatic learning, 0x2018/0x2019 raw left/right (read)
 * A lever without a valid calibration keeps the old automatic learning (CAnalogInput).
 *
 *   ClutchCalInit();                          // after CWheelSystem::Init (loads from CNVStore)
 *   wheel.CanRx().On(0x19B, ClutchCalOnCmd);  // before CWheelSystem::Init
 *   ClutchCalOnAdc(rawLeft, rawRight);        // ADC callback (ISR)
 *   int pct = ClutchCalPercent(lever);        // 0..100 pulled, -1 = not calibrated
 *   ClutchCalCyclic(can, nowMs);              // CAN task, every ~10 ms
 */
#ifndef CLUTCHCAL_HPP_
#define CLUTCHCAL_HPP_

#include <cstdint>

#define CLUTCH_LEFT  0
#define CLUTCH_RIGHT 1
#define CLUTCH_MIN_SPAN 150        // raw counts between released and pulled, otherwise invalid
#define CLUTCH_MAX_DEADZONE 20     // %

/** Stored calibration (byte-copyable for CNVStore). 0 = end point not set */
struct SClutchCalData {
	uint16_t released[2];
	uint16_t pulled[2];
	uint8_t deadzone;              // % at both ends
	uint8_t reserved[3];
};

/** End points form a usable range */
inline bool ClutchLeverValid(const SClutchCalData &c, int lever) {
	if (lever < 0 || lever > 1 || c.released[lever] == 0 || c.pulled[lever] == 0) {
		return false;
	}
	int32_t span = (int32_t) c.pulled[lever] - (int32_t) c.released[lever];
	return span >= CLUTCH_MIN_SPAN || span <= -CLUTCH_MIN_SPAN;
}

/** 0..100 % pulled (works in both directions), -1 = lever not calibrated */
inline int ClutchPercentOf(const SClutchCalData &c, int lever, uint16_t raw) {
	if (!ClutchLeverValid(c, lever)) {
		return -1;
	}
	int32_t rel = c.released[lever], span = (int32_t) c.pulled[lever] - rel;
	int32_t p = ((int32_t) raw - rel) * 1000 / span;      // 0..1000
	if (p < 0) p = 0;
	if (p > 1000) p = 1000;
	int32_t dz = (c.deadzone > CLUTCH_MAX_DEADZONE ? CLUTCH_MAX_DEADZONE : c.deadzone) * 10;
	p = (p - dz) * 100 / (1000 - 2 * dz);
	if (p < 0) p = 0;
	if (p > 100) p = 100;
	return (int) p;
}

#ifndef CLUTCHCAL_HOST_TEST
struct SCANMessage;
class CCANSTM32G4;

void ClutchCalInit();
void ClutchCalOnAdc(uint16_t rawLeft, uint16_t rawRight);
int ClutchCalPercent(int lever);
void ClutchCalOnCmd(const SCANMessage &msg, void *ctx);
void ClutchCalCyclic(CCANSTM32G4 *can, uint32_t nowMs);
#endif

#endif /* CLUTCHCAL_HPP_ */
