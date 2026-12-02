/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelUpdateLeds.hpp"
#include <math.h>
#include <string.h>

namespace
{
    uint32_t Scale(uint32_t c, float f)
    {
        if (f <= 0)
            return 0;
        if (f > 1)
            f = 1;
        uint32_t r = (uint32_t)(((c >> 16) & 0xFF) * f), g = (uint32_t)(((c >> 8) & 0xFF) * f), b = (uint32_t)((c & 0xFF) * f);
        return (r << 16) | (g << 8) | b;
    }

    // which ring belongs to which target
    uint8_t RingTarget(const SLedSegment &seg)
    {
        if (seg.group == eLedGroup::MIDDLE)
            return RW_DEVICE_TYPE_STM;
        if (seg.group == eLedGroup::RING)
            return strncmp(seg.name, "left", 4) == 0 ? RW_DEVICE_TYPE_ESP : RW_DEVICE_TYPE_DISPLAY;
        if (seg.group == eLedGroup::TITLE)
            return strncmp(seg.name, "left", 4) == 0 ? RW_DEVICE_TYPE_ESP : strncmp(seg.name, "middle", 6) == 0 ? RW_DEVICE_TYPE_STM : RW_DEVICE_TYPE_DISPLAY;
        return 0;
    }
}

uint32_t WheelUpdateLeds::TargetColor(uint8_t type)
{
    switch (type)
    {
    case RW_DEVICE_TYPE_ESP:
        return 0x3B82F6;
    case RW_DEVICE_TYPE_STM:
        return 0xF5A524;
    case RW_DEVICE_TYPE_DISPLAY:
        return 0xD946EF;
    default:
        return WHEEL_UPD_WHITE;
    }
}

void WheelUpdateLeds::MakeBootMap(const SWheelLedMap &map, SBootLedMap &out)
{
    memset(&out, 0, sizeof(out));
    out.version = BOOT_LEDMAP_VERSION;
    out.ledCount = map.ledCount;
    for (int g = 0; g < map.segmentCount; g++)
    {
        const SLedSegment &seg = map.segments[g];
        if (seg.group == eLedGroup::SHIFT && out.shift.count == 0)
            out.shift = {seg.start, seg.count};
        else if (seg.group == eLedGroup::FLAG && out.flagCount < 4)
            out.flags[out.flagCount++] = {seg.start, seg.count};
        else if (seg.group == eLedGroup::RING && RingTarget(seg) == RW_DEVICE_TYPE_ESP)
            out.ring = {seg.start, seg.count};
    }
    for (int r = 0; r < map.rgbRunCount && out.rgbRunCount < 8; r++)
        out.rgbRuns[out.rgbRunCount++] = {map.rgbRuns[r].start, map.rgbRuns[r].count};
}

void WheelUpdateLeds::Draw(ILEDStrip *strip, const SWheelLedMap &map, const SUpdateState &s, uint32_t nowMs)
{
    const bool failed = s.phase == RW_UPD_FAILED;
    const bool done = s.phase == RW_UPD_DONE;
    const float pct = s.percent / 100.0f;
    const bool blink = (nowMs / 350) % 2 == 0;
    const float pulse = 0.55f + 0.45f * sinf(nowMs / 260.0f);
    const uint32_t tcol = TargetColor(s.target);

    // joysticks: one bar over both (left first)
    int joyTotal = 0;
    for (int g = 0; g < map.segmentCount; g++)
        if (map.segments[g].group == eLedGroup::JOYSTICK)
            joyTotal += map.segments[g].count;
    const int joyLit = (int)(pct * joyTotal + 0.5f);
    int joyBase = 0;

    for (int g = 0; g < map.segmentCount; g++)
    {
        const SLedSegment &seg = map.segments[g];
        const int n = seg.count;
        for (int i = 0; i < n; i++)
        {
            uint32_t c = 0;
            switch (seg.group)
            {
            case eLedGroup::SHIFT:
                if (failed)
                    c = i < (int)(pct * n + 0.5f) ? WHEEL_UPD_RED : 0;
                else if (done)
                    c = WHEEL_UPD_GREEN;
                else if (s.phase == RW_UPD_ERASE)
                {
                    int pos = (int)((sinf(nowMs / 180.0f) * 0.5f + 0.5f) * (n - 1) + 0.5f);
                    c = i == pos ? WHEEL_UPD_CYAN : 0;
                }
                else if (s.phase == RW_UPD_TRANSFER)
                {
                    int full = (int)(pct * n);
                    c = (i < full || (i == full && blink)) ? WHEEL_UPD_CYAN : 0;
                }
                else if (s.phase == RW_UPD_VERIFY || s.phase == RW_UPD_RESTART)
                    c = blink ? WHEEL_UPD_WHITE : WHEEL_UPD_CYAN;
                break;
            case eLedGroup::FLAG:
                c = failed ? (blink ? WHEEL_UPD_RED : 0) : done ? WHEEL_UPD_GREEN : Scale(WHEEL_UPD_WHITE, pulse);
                break;
            case eLedGroup::RING:
            case eLedGroup::MIDDLE:
            {
                const bool mine = RingTarget(seg) == s.target;
                if (done)
                    c = WHEEL_UPD_GREEN;
                else if (mine && failed)
                    c = WHEEL_UPD_RED;
                else if (mine)
                {
                    const int head = (int)((nowMs * (uint32_t)n / 720) % n); // one turn in 720 ms
                    const int width = n > 8 ? (n * 3 + 7) / 8 : 3;
                    c = (i - head + n) % n < width ? tcol : 0;
                }
                break;
            }
            case eLedGroup::JOYSTICK:
            {
                const int idx = joyBase + i;
                if (failed)
                    c = idx < joyLit ? WHEEL_UPD_RED : 0;
                else if (done)
                    c = WHEEL_UPD_GREEN;
                else if (s.phase >= RW_UPD_TRANSFER && idx < joyLit)
                    c = WHEEL_UPD_CYAN;
                break;
            }
            case eLedGroup::TITLE:
                if (RingTarget(seg) == s.target)
                    c = failed ? WHEEL_UPD_RED : done ? WHEEL_UPD_GREEN : tcol;
                else
                    c = 0x060606;
                break;
            default: // buttons, thumb/side encoders
                c = done ? WHEEL_UPD_DIM_DONE : WHEEL_UPD_DIM;
                break;
            }
            strip->SetLed(seg.start + i, c);
        }
        if (seg.group == eLedGroup::JOYSTICK)
            joyBase += n;
    }
}
