/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelLedColors_H
#define WheelLedColors_H

// Adjustable colours of the "static" LEDs of the chain (since 1.8.0), for all wheels from the LED table
// (WheelLedMap.hpp). Colour slots in chain order:
//   BUTTON    one slot per LED (each button backlight on its own)
//   ENCODER   one slot per encoder (thumb/side encoders, the "fixed colour")
//   JOYSTICK  one slot per joystick
//   TITLE     one slot per label
// Shift/flag LEDs and the large/middle encoders are not adjustable (telemetry/multiswitch).
//
// Defaults = behaviour before 1.8.0: buttons/joysticks/labels WHEEL_LEDS_IDLE_COLOR (off),
// encoders their fixedColor. "Override": 0 = the colours apply when SimHub does not drive the LEDs,
// 1 = always (SimHub colours for these LEDs are ignored). Encoders with WHEEL_LEDS_FIXED_ENCODERS
// always show their colour.
//
// Portable (host test). UDS DIDs and NVS: WheelLedConfig.cpp.

#include <stdint.h>
#include <stddef.h>
#include "WheelLedMap.hpp"

#ifndef WHEEL_LEDS_IDLE_COLOR
#define WHEEL_LEDS_IDLE_COLOR 0x000000
#endif
#define WHEEL_LED_COLOR_SLOTS 32
#define WHEEL_LED_COLOR_WHOLE 0xFF // SLedColorSlot::index: whole segment

struct SLedColorSlot
{
    uint8_t segment; // index in WheelLedMap.segments
    uint8_t index;   // LED in the segment, WHEEL_LED_COLOR_WHOLE = all LEDs of the segment
};

/** stored state (NVS blob, byte-copyable) */
struct SLedColorBlob
{
    uint8_t version;
    uint8_t count;
    uint8_t override;
    uint8_t reserved;
    uint32_t color[WHEEL_LED_COLOR_SLOTS];
};
#define WHEEL_LED_COLOR_BLOB_VERSION 1

class WheelLedColors
{
public:
    explicit WheelLedColors(const SWheelLedMap &map);

    const SWheelLedMap &Map() const { return _map; }
    uint8_t SlotCount() const { return _count; }
    const SLedColorSlot &Slot(uint8_t slot) const { return _slots[slot]; }
    /** UDS name, e.g. "led_leftButtonsTop_2" or "led_leftThumbEncoder" */
    void SlotName(uint8_t slot, char *out, size_t size) const;

    uint32_t Get(uint8_t slot) const { return slot < _count ? _color[slot] : 0; }
    /** false = slot or colour (> 0xFFFFFF) invalid */
    bool Set(uint8_t slot, uint32_t rgb);
    uint32_t Default(uint8_t slot) const;
    void ResetToDefaults();

    bool Override() const { return _override; }
    void SetOverride(bool on);

    /** configured colour of LED i; false = LED has no adjustable colour */
    bool LedColor(uint8_t led, uint32_t &rgb) const;
    /** group of LED i (only valid if LedColor() is true) */
    eLedGroup::eLedGroup LedGroup(uint8_t led) const;
    /** changes with every change (WheelLeds redraws) */
    uint32_t Revision() const { return _revision; }

    void ToBlob(SLedColorBlob &b) const;
    /** false = blob from another table/version, nothing changed */
    bool FromBlob(const SLedColorBlob &b);
    /** true = the state differs from b (unsaved changes) */
    bool DiffersFrom(const SLedColorBlob &b) const;

private:
    const SWheelLedMap &_map;
    SLedColorSlot _slots[WHEEL_LED_COLOR_SLOTS];
    uint8_t _count = 0;
    volatile uint32_t _color[WHEEL_LED_COLOR_SLOTS] = {};
    volatile bool _override = false;
    volatile uint32_t _revision = 1;
    uint8_t _ledSlot[256]; // LED -> slot, 0xFF = none
};

#endif
