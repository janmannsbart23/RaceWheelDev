/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test: settings DIDs of the wheel ESP (WheelSettings.cpp, docs/settings-dids.md)
#include <cstdio>
#include <Preferences.h>
#include <Lib/Protocols/UDS/CUdsDidRegistry.hpp>
#include "Gamepad.hpp"
#include "WheelSettings.hpp"

Gamepad gamepad;

static int s_ok = 0, s_fail = 0;
#define CHECK(c) do { if (c) s_ok++; else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static bool Write(uint16_t did, uint32_t v) {
	const SUdsDidEntry *e = UdsDids().Find(did);
	if (!e) return false;
	uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
	return UdsDids().Write(*e, b) == Uds::Nrc::None;
}
static uint32_t Read(uint16_t did) {
	const SUdsDidEntry *e = UdsDids().Find(did);
	uint8_t b[8] = { 0 };
	UdsDids().Read(*e, b);
	return b[0] | (b[1] << 8);
}

int main() {
	for (uint16_t d : { 0x2000, 0x2001, 0x2002, 0x2003 }) {
		const SUdsDidEntry *e = UdsDids().Find(d);
		CHECK(e != nullptr && e->CanWrite() && e->WriteNeedsSecurity());
	}
	CHECK(UdsDids().Find(0x2002)->Size() == 2);

	// defaults without NVS
	WheelSettings::Load();
	CHECK(WheelSettings::LedIntro() == WHEEL_LEDS_STARTUP_ANIM);
	CHECK(WheelSettings::LedMaxCurrentMa() == WHEEL_LED_MAX_CURRENT_MA);
	CHECK(WheelSettings::LedPeakCurrentMa() == WHEEL_LED_PEAK_CURRENT_MA);

	// bite point
	CHECK(Write(0x2000, 63) && gamepad.GetBitepoint() == 63 && Read(0x2000) == 63);
	CHECK(!Write(0x2000, 101) && gamepad.GetBitepoint() == 63);

	// startup animation: valid styles only, stored in NVS
	CHECK(Write(0x2001, 3) && WheelSettings::LedIntro() == 3);
	CHECK(!Write(0x2001, 4) && !Write(0x2001, 8) && WheelSettings::LedIntro() == 3);
	CHECK(Write(0x2001, 0) && Write(0x2001, 9));

	// current limit: 0 or 500..3000, applied once by the LED task
	WheelSettings::TakeLedLimitChanged();
	CHECK(Write(0x2002, 1000) && WheelSettings::LedMaxCurrentMa() == 1000);
	CHECK(WheelSettings::TakeLedLimitChanged() && !WheelSettings::TakeLedLimitChanged());
	CHECK(WheelSettings::LedPeakCurrentMa() == 1000u * WHEEL_LED_PEAK_CURRENT_MA / WHEEL_LED_MAX_CURRENT_MA);
	CHECK(!Write(0x2002, 499) && !Write(0x2002, 3001) && WheelSettings::LedMaxCurrentMa() == 1000);
	CHECK(Write(0x2002, 0) && WheelSettings::LedPeakCurrentMa() == 0);
	CHECK(Write(0x2002, 2500));

	// page
	CHECK(Write(0x2003, WHEEL_PAGE_COUNT - 1) && gamepad.GetActivePage() == WHEEL_PAGE_COUNT - 1);
	CHECK(!Write(0x2003, WHEEL_PAGE_COUNT));

	// after a restart the LED values come from NVS
	CHECK(Preferences::Store()["wheel/ledIntro"][0] == 9);
	WheelSettings::Load();
	CHECK(WheelSettings::LedIntro() == 9 && WheelSettings::LedMaxCurrentMa() == 2500);

	printf("%d checks OK, %d failed\n", s_ok, s_fail);
	return s_fail ? 1 : 0;
}
