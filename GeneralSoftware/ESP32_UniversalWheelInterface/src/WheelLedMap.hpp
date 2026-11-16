/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelLedMap_H
#define WheelLedMap_H

// LED chains of the wheels (WS2812/WS2811 on ESP32_WS28 = GPIO48), per WHEEL_VARIANT.
//
// Source: schematics SCH_BasicGT3Wheel / SCH_BMWGT3_RGB / SCH_DisplayWheelAdvanced (2026-10-18,
// chain traced from DIGITAL_LEDS) and the CVirtualLedStrip ranges in the wheels' STM32 code
// (main.cpp). The SimHub LED number is the position in the chain (0 = first LED).
//
// Colour order: WS2812B (4020/2020) = GRB, WS2811 drivers of the buttons (SOP-8) and the 5 mm LEDs
// WS2812D-F5 (shift/flag LEDs) = RGB. If a group shows swapped colours (red <-> green),
// change it here in rgbRuns.

#include <stdint.h>
#include "Config.hpp"

namespace eLedGroup
{
    enum eLedGroup : uint8_t
    {
        SHIFT,    // Schaltlicht
        FLAG,     // flags
        BUTTON,   // button backlight
        ENCODER,  // thumb/side encoders
        RING,     // large encoders left/right
        MIDDLE,   // middle encoder (multiswitch position)
        JOYSTICK, // Joysticks
        TITLE,    // labels
    };
}

struct SLedSegment
{
    const char *name;
    uint8_t start;
    uint8_t count;
    eLedGroup::eLedGroup group;
    uint32_t fixedColor; // ENCODER with WHEEL_LEDS_FIXED_ENCODERS: fixed colour 0xRRGGBB (like STM32 SideLeds)
};

struct SLedRun
{
    uint8_t start;
    uint8_t count;
};

struct SWheelLedMap
{
    const char *wheel;
    uint8_t ledCount;
    const SLedSegment *segments;
    uint8_t segmentCount;
    const SLedRun *rgbRuns; // LEDs with RGB colour order (all others GRB)
    uint8_t rgbRunCount;
    // middle encoder: 8 positions, position m is in slot (8 - m) % 8 (as in the STM32 code)
    uint8_t midStart;
    uint8_t midLedsPerSlot;
    // large encoders left/right: colours per multiswitch position 0..ringModes-1 (as in the STM32 code),
    // AdvancedGT3 additionally has position 6 (page/bite point), AdvancedDisplay all 8 (WheelMsRole)
    uint8_t ringModes;
};

#if WHEEL_VARIANT == WHEEL_BASICGT3
// 55 LEDs
static const SLedSegment WHEEL_LED_SEGMENTS[] = {
    {"flagLights1", 0, 3, eLedGroup::FLAG},
    {"shiftlights", 3, 11, eLedGroup::SHIFT},
    {"flagLights2", 14, 3, eLedGroup::FLAG},
    {"leftButtonsTop", 17, 3, eLedGroup::BUTTON},
    {"leftThumbEncoder", 20, 3, eLedGroup::ENCODER, 0x0000FF},
    {"leftButtonsBot", 23, 1, eLedGroup::BUTTON},
    {"leftEncoder", 24, 8, eLedGroup::RING},
    {"midEnc", 32, 8, eLedGroup::MIDDLE},
    {"rightEncoder", 40, 8, eLedGroup::RING},
    {"rightButtonsBot", 48, 1, eLedGroup::BUTTON},
    {"rightThumbEncoder", 49, 3, eLedGroup::ENCODER, 0x00FF00},
    {"rightButtonsTop", 52, 3, eLedGroup::BUTTON},
};
static const SLedRun WHEEL_LED_RGB_RUNS[] = {{0, 17}, {17, 3}, {23, 1}, {48, 1}, {52, 3}};
static const SWheelLedMap WHEEL_LED_MAP = {"BasicGT3", 55, WHEEL_LED_SEGMENTS, 12, WHEEL_LED_RGB_RUNS, 5, 32, 1, 6};

#elif WHEEL_VARIANT == WHEEL_ADVANCEDGT3
// 91 LEDs (BMW GT3 RGB)
static const SLedSegment WHEEL_LED_SEGMENTS[] = {
    {"shiftlights", 0, 9, eLedGroup::SHIFT},
    {"flagLights", 9, 6, eLedGroup::FLAG},
    {"leftThumbEncoder", 15, 3, eLedGroup::ENCODER, 0x0000FF},
    {"leftButtonsTop", 18, 5, eLedGroup::BUTTON},
    {"leftSideEncoder", 23, 2, eLedGroup::ENCODER, 0xFFFFFF},
    {"leftJoystick", 25, 8, eLedGroup::JOYSTICK},
    {"leftEncoder", 33, 8, eLedGroup::RING},
    {"rightEncoder", 41, 8, eLedGroup::RING},
    {"midEnc", 49, 24, eLedGroup::MIDDLE},
    {"rightJoystick", 73, 8, eLedGroup::JOYSTICK},
    {"rightSideEncoder", 81, 2, eLedGroup::ENCODER, 0xFFFFFF},
    {"rightButtonsTop", 83, 5, eLedGroup::BUTTON},
    {"rightThumbEncoder", 88, 3, eLedGroup::ENCODER, 0x00FF00},
};
static const SLedRun WHEEL_LED_RGB_RUNS[] = {{0, 15}, {18, 5}, {83, 5}};
static const SWheelLedMap WHEEL_LED_MAP = {"AdvancedGT3", 91, WHEEL_LED_SEGMENTS, 13, WHEEL_LED_RGB_RUNS, 3, 49, 3, 7};

#elif WHEEL_VARIANT == WHEEL_ADVANCEDDISPLAY
// 74 LEDs
static const SLedSegment WHEEL_LED_SEGMENTS[] = {
    {"shiftlights", 0, 13, eLedGroup::SHIFT},
    {"flagLights", 13, 6, eLedGroup::FLAG},
    {"leftThumbEncoder", 19, 3, eLedGroup::ENCODER, 0x0000FF},
    {"leftButtonsTop", 22, 3, eLedGroup::BUTTON},
    {"leftSideEncoder", 25, 3, eLedGroup::ENCODER, 0xFFFFFF},
    {"leftButtonsBot", 28, 2, eLedGroup::BUTTON},
    {"leftTitle", 30, 3, eLedGroup::TITLE},
    {"leftEncoder", 33, 8, eLedGroup::RING},
    {"middleTitle", 41, 3, eLedGroup::TITLE},
    {"midEnc", 44, 8, eLedGroup::MIDDLE},
    {"rightTitle", 52, 3, eLedGroup::TITLE},
    {"rightEncoder", 55, 8, eLedGroup::RING},
    {"rightButtonsBot", 63, 2, eLedGroup::BUTTON},
    {"rightSideEncoder", 65, 3, eLedGroup::ENCODER, 0xFFFFFF},
    {"rightButtonsTop", 68, 3, eLedGroup::BUTTON},
    {"rightThumbEncoder", 71, 3, eLedGroup::ENCODER, 0x00FF00},
};
static const SLedRun WHEEL_LED_RGB_RUNS[] = {{0, 19}, {22, 3}, {28, 2}, {63, 2}, {68, 3}};
static const SWheelLedMap WHEEL_LED_MAP = {"AdvancedDisplay", 74, WHEEL_LED_SEGMENTS, 16, WHEEL_LED_RGB_RUNS, 5, 44, 1, 8};
#endif

#endif
