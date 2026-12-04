/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelLedConfig_H
#define WheelLedConfig_H

// UDS DIDs and NVS for the adjustable LED colours (WheelLedColors.hpp, docs/settings-dids.md):
//
//   0x2030 set_led_override  u8   0 = colours only without SimHub, 1 = always (RAM)
//   0x2031 led_colors_save   u8   write: 1 = save to NVS, 2 = back to the saved state, 3 = defaults (RAM)
//                                 read:  1 = unsaved changes, 0 = RAM = NVS
//   0x2040 + n               u32  colour of slot n, 0x00RRGGBB (RAM, visible right away);
//                                 name from the LED table, e.g. "led_leftButtonsTop_2"
//
// Like the side LEDs on the BasicGT3 STM32 (SideLeds.cpp): changes are live, NVS only on 0x2031 = 1.
// Write access needs SecurityAccess. NVS: namespace "wheel", key "ledCol" (SLedColorBlob).
//
//   WheelLedConfig::Init(ledColors);   // in setup, before the LED task (loads NVS, registers the DIDs)

#include "WheelLedColors.hpp"

#define WHEEL_LED_DID_OVERRIDE 0x2030
#define WHEEL_LED_DID_SAVE 0x2031
#define WHEEL_LED_DID_FIRST 0x2040

namespace WheelLedConfig
{
    void Init(WheelLedColors &colors);
    /** 1 = save, 2 = back to NVS (or defaults), 3 = defaults; false = invalid or NVS error */
    bool Command(uint8_t cmd);
    bool Unsaved();
}

#endif
