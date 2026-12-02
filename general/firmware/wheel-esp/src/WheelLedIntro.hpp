/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelLedIntro_H
#define WheelLedIntro_H

// Startup animation of the wheel LEDs (before WheelLeds' normal display), for all three wheels.
// Works on the groups of the LED table (WheelLedMap.hpp), not on the chain order:
// shift light, flags, large encoders, middle encoder, buttons/labels/joysticks/thumb encoders.
//
//   WHEEL_LEDS_STARTUP_ANIM  0 = none
//                            1 = ignition: shift light runs up and blinks blue, encoder rings turn
//                                one revolution, buttons fade in, then everything fades out smoothly (default)
//                            2 = wave: soft light wave from left to right and back
//                            3 = breathe: everything fades in in its colours and out again
//                            9 = wiring test (one LED red, green, blue through the chain, as before)
//
// Portable (host test): time comes from outside, output goes to an ILEDStrip.

#include <stdint.h>
#include <Lib/Peripheral/Light/ILEDStrip.hpp>
#include "WheelLedMap.hpp"

#ifndef WHEEL_LEDS_STARTUP_ANIM
#define WHEEL_LEDS_STARTUP_ANIM 1
#endif
#ifndef WHEEL_LEDS_INTRO_COLOR
#define WHEEL_LEDS_INTRO_COLOR 0x0C30A0 // base colour of the animation (buttons, rings, wave)
#endif
#define WHEEL_LEDS_INTRO_FRAME_MS 15

namespace WheelLedIntro
{
    /** duration of the animation in ms (0 = none) */
    uint32_t Duration(uint8_t style, const SWheelLedMap &map);
    /** Draw the frame at time tMs (without Show); false = animation over, chain is off */
    bool Draw(ILEDStrip *strip, const SWheelLedMap &map, uint32_t tMs, uint8_t style);
}

#endif
