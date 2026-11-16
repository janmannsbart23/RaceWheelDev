/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelUpdateLeds_H
#define WheelUpdateLeds_H

// LED display of a running firmware update (UpdateMonitor), replaces the normal display:
//   shift light   cyan scanner while erasing, fills with the transfer, blinks while verifying,
//                 green = done, red = stopped (frozen at the reached percentage)
//   flags         pulse white, green = done, red blinking = stopped
//   encoder rings the target spins in its colour: left = wheel ESP32 (blue), middle = STM32 (amber),
//                 right = display (magenta)
//   joysticks     (AdvancedGT3) second bar, left fills first
//   labels        (AdvancedDisplayWheel) the target's label glows in its colour
//   buttons       dimmed
//
// Portable (host test): time comes from outside, output goes to an ILEDStrip.

#include <stdint.h>
#include <Lib/Peripheral/Light/ILEDStrip.hpp>
#include "WheelLedMap.hpp"
#include "UpdateMonitor.hpp"
#include <Lib/System/BootLedMap.hpp>

#define WHEEL_UPD_FRAME_MS 30

#define WHEEL_UPD_CYAN 0x19C3E6
#define WHEEL_UPD_GREEN 0x22C55E
#define WHEEL_UPD_RED 0xEF4444
#define WHEEL_UPD_WHITE 0xF4F6F8
#define WHEEL_UPD_DIM 0x0C0C0C
#define WHEEL_UPD_DIM_DONE 0x002A10

namespace WheelUpdateLeds
{
    /** colour of a target type (RW_DEVICE_TYPE_*) */
    uint32_t TargetColor(uint8_t type);
    /** Draw the frame for the state (without Show) */
    void Draw(ILEDStrip *strip, const SWheelLedMap &map, const SUpdateState &s, uint32_t nowMs);
    /** LED layout for the UDS bootloader (stored in NVS, BootLedMap.hpp): shift, flags, left ring */
    void MakeBootMap(const SWheelLedMap &map, SBootLedMap &out);
}

#endif
