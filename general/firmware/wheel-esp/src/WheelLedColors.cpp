/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelLedColors.hpp"
#include <stdio.h>
#include <string.h>

static bool Adjustable(eLedGroup::eLedGroup g)
{
    return g == eLedGroup::BUTTON || g == eLedGroup::ENCODER || g == eLedGroup::JOYSTICK || g == eLedGroup::TITLE;
}

WheelLedColors::WheelLedColors(const SWheelLedMap &map) : _map(map)
{
    memset(_ledSlot, 0xFF, sizeof(_ledSlot));
    for (uint8_t s = 0; s < map.segmentCount; s++)
    {
        const SLedSegment &seg = map.segments[s];
        if (!Adjustable(seg.group))
        {
            continue;
        }
        const bool perLed = seg.group == eLedGroup::BUTTON;
        const int n = perLed ? seg.count : 1;
        for (int k = 0; k < n && _count < WHEEL_LED_COLOR_SLOTS; k++)
        {
            _slots[_count] = {s, perLed ? (uint8_t)k : (uint8_t)WHEEL_LED_COLOR_WHOLE};
            for (int i = 0; i < seg.count; i++)
            {
                if (!perLed || i == k)
                {
                    _ledSlot[(uint8_t)(seg.start + i)] = _count;
                }
            }
            _count++;
        }
    }
    ResetToDefaults();
}

void WheelLedColors::SlotName(uint8_t slot, char *out, size_t size) const
{
    if (slot >= _count || size == 0)
    {
        if (size)
        {
            out[0] = 0;
        }
        return;
    }
    const SLedColorSlot &sl = _slots[slot];
    const char *seg = _map.segments[sl.segment].name;
    if (sl.index == WHEEL_LED_COLOR_WHOLE)
    {
        snprintf(out, size, "led_%s", seg);
    }
    else
    {
        snprintf(out, size, "led_%s_%u", seg, (unsigned)(sl.index + 1));
    }
}

bool WheelLedColors::Set(uint8_t slot, uint32_t rgb)
{
    if (slot >= _count || rgb > 0xFFFFFF)
    {
        return false;
    }
    _color[slot] = rgb;
    _revision = _revision + 1;
    return true;
}

uint32_t WheelLedColors::Default(uint8_t slot) const
{
    if (slot >= _count)
    {
        return 0;
    }
    const SLedSegment &seg = _map.segments[_slots[slot].segment];
    return seg.group == eLedGroup::ENCODER ? seg.fixedColor : (uint32_t)WHEEL_LEDS_IDLE_COLOR;
}

void WheelLedColors::ResetToDefaults()
{
    for (uint8_t s = 0; s < _count; s++)
    {
        _color[s] = Default(s);
    }
    _override = false;
    _revision = _revision + 1;
}

void WheelLedColors::SetOverride(bool on)
{
    _override = on;
    _revision = _revision + 1;
}

bool WheelLedColors::LedColor(uint8_t led, uint32_t &rgb) const
{
    uint8_t s = _ledSlot[led];
    if (s == 0xFF)
    {
        return false;
    }
    rgb = _color[s];
    return true;
}

eLedGroup::eLedGroup WheelLedColors::LedGroup(uint8_t led) const
{
    uint8_t s = _ledSlot[led];
    return s == 0xFF ? eLedGroup::SHIFT : _map.segments[_slots[s].segment].group;
}

void WheelLedColors::ToBlob(SLedColorBlob &b) const
{
    memset(&b, 0, sizeof(b));
    b.version = WHEEL_LED_COLOR_BLOB_VERSION;
    b.count = _count;
    b.override = _override ? 1 : 0;
    for (uint8_t s = 0; s < _count; s++)
    {
        b.color[s] = _color[s];
    }
}

bool WheelLedColors::FromBlob(const SLedColorBlob &b)
{
    if (b.version != WHEEL_LED_COLOR_BLOB_VERSION || b.count != _count)
    {
        return false;
    }
    for (uint8_t s = 0; s < _count; s++)
    {
        if (b.color[s] > 0xFFFFFF)
        {
            return false;
        }
    }
    for (uint8_t s = 0; s < _count; s++)
    {
        _color[s] = b.color[s];
    }
    _override = b.override != 0;
    _revision = _revision + 1;
    return true;
}

bool WheelLedColors::DiffersFrom(const SLedColorBlob &b) const
{
    SLedColorBlob now;
    ToBlob(now);
    return memcmp(&now, &b, sizeof(now)) != 0;
}
