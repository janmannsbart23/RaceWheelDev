/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelSettings_H
#define WheelSettings_H

// Settings of the wheel ESP that the desktop app changes via UDS (docs/settings-dids.md):
//
//   0x2000 set_bitepoint   u8   0..100 %          gamepad, stored by main (SaveBitepointIfChanged)
//   0x2001 set_led_intro   u8   0/1/2/3/9         startup animation (WheelLedIntro.hpp), NVS "wheel"/"ledIntro"
//   0x2002 set_led_max_ma  u16  0 or 500..3000 mA continuous LED current, NVS "wheel"/"ledMaxMa"
//   0x2003 set_page        u8   0..WHEEL_PAGE_COUNT-1  gamepad, stored by main (SavePageIfChanged)
//
// Write access needs SecurityAccess (UdsAccess::ReadWrite). Without a stored value the compile-time
// defaults apply (WHEEL_LEDS_STARTUP_ANIM, WHEEL_LED_MAX_CURRENT_MA).
//
//   WheelSettings::Load();                          // in setup, before the LED task starts
//   if (WheelSettings::TakeLedLimitChanged()) ...   // LED task: apply a new current limit

#include <stdint.h>

namespace WheelSettings
{
    void Load();
    uint8_t LedIntro();
    uint16_t LedMaxCurrentMa();
    /** peak current that goes with LedMaxCurrentMa (same ratio as the compile-time defaults) */
    uint16_t LedPeakCurrentMa();
    /** true once after the current limit was changed via UDS */
    bool TakeLedLimitChanged();
}

#endif
