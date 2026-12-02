/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelLedIntro.hpp"
#include <math.h>
#include <string.h>

namespace
{
    // --------------------------------------------------------------- Helpers
    float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

    // 0..1 between a and b (linear, clamped)
    float Ramp(float t, float a, float b) { return Clamp01((t - a) / (b - a)); }

    // smooth (S-curve)
    float Smooth(float x)
    {
        x = Clamp01(x);
        return x * x * (3.0f - 2.0f * x);
    }

    uint32_t Scale(uint32_t c, float f)
    {
        f = Clamp01(f);
        uint32_t r = (uint32_t)(((c >> 16) & 0xFF) * f + 0.5f);
        uint32_t g = (uint32_t)(((c >> 8) & 0xFF) * f + 0.5f);
        uint32_t b = (uint32_t)((c & 0xFF) * f + 0.5f);
        return (r << 16) | (g << 8) | b;
    }

    uint32_t Mix(uint32_t a, uint32_t b, float f)
    {
        f = Clamp01(f);
        uint32_t out = 0;
        for (int s = 16; s >= 0; s -= 8)
        {
            float va = (float)((a >> s) & 0xFF), vb = (float)((b >> s) & 0xFF);
            out |= ((uint32_t)(va + (vb - va) * f + 0.5f) & 0xFF) << s;
        }
        return out;
    }

    uint32_t Max(uint32_t a, uint32_t b)
    {
        uint32_t out = 0;
        for (int s = 16; s >= 0; s -= 8)
        {
            uint32_t va = (a >> s) & 0xFF, vb = (b >> s) & 0xFF;
            out |= (va > vb ? va : vb) << s;
        }
        return out;
    }

    const uint32_t C_GREEN = 0x005500;
    const uint32_t C_YELLOW = 0x553800;
    const uint32_t C_RED = 0x550000;
    const uint32_t C_BLUE = 0x0000AA;
    const uint32_t C_WHITE = 0x383838;
    const uint32_t C_MID = 0x2A002A;     // base colour of the middle encoder (like WheelLeds::DrawMode)
    const uint32_t C_RING_L = 0x000055;  // large encoders in position 0 (TC / ABS)
    const uint32_t C_RING_R = 0x005500;

    // shift light colour by position 0..1 (green -> yellow -> red)
    uint32_t ShiftColor(float x)
    {
        if (x < 0.45f)
        {
            return C_GREEN;
        }
        if (x < 0.75f)
        {
            return C_YELLOW;
        }
        return C_RED;
    }

    bool StartsWith(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

    // horizontal position of an LED 0 (left) .. 1 (right), from group and name
    float PosX(const SLedSegment &seg, int i)
    {
        float k = seg.count > 1 ? (float)i / (float)(seg.count - 1) : 0.5f;
        if (seg.group == eLedGroup::SHIFT)
        {
            return 0.2f + 0.6f * k;
        }
        if (seg.group == eLedGroup::FLAG)
        {
            size_t n = strlen(seg.name);
            if (n && seg.name[n - 1] == '1')
            {
                return 0.1f;
            }
            if (n && seg.name[n - 1] == '2')
            {
                return 0.9f;
            }
            return 0.3f + 0.4f * k;
        }
        if (StartsWith(seg.name, "left"))
        {
            return seg.group == eLedGroup::RING ? 0.25f : 0.08f;
        }
        if (StartsWith(seg.name, "right"))
        {
            return seg.group == eLedGroup::RING ? 0.75f : 0.92f;
        }
        return 0.5f;
    }

    // comet in the ring: head at head (in LEDs, may be > count), tail of tail LEDs
    float Comet(int i, int count, float head, float tail)
    {
        float d = fmodf(head - (float)i, (float)count);
        if (d < 0.0f)
        {
            d += (float)count;
        }
        if (d > tail)
        {
            return 0.0f;
        }
        float f = 1.0f - d / tail;
        return f * f;
    }

    // --------------------------------------------------------------- 1 ignition (2600 ms)
    uint32_t Ignition(const SLedSegment &seg, int i, float t)
    {
        const float fadeOut = 1.0f - Smooth(Ramp(t, 1900.0f, 2600.0f));
        uint32_t c = 0;
        switch (seg.group)
        {
        case eLedGroup::SHIFT:
        {
            float k = seg.count > 1 ? (float)i / (float)(seg.count - 1) : 0.0f;
            if (t < 1050.0f)
            {
                // runs up from the left, each LED fades in within 70 ms
                float on = Ramp(t, 250.0f + 750.0f * k, 320.0f + 750.0f * k);
                c = Scale(ShiftColor(k), on);
            }
            else if (t < 1550.0f)
            {
                // blink blue twice (shift point)
                bool lit = (t < 1170.0f) || (t >= 1290.0f && t < 1430.0f);
                c = lit ? C_BLUE : 0;
            }
            else
            {
                c = Scale(ShiftColor(k), Ramp(t, 1550.0f, 1700.0f));
            }
            break;
        }
        case eLedGroup::FLAG:
            c = Scale(C_WHITE, sinf(3.14159f * Ramp(t, 1050.0f, 1550.0f)));
            break;
        case eLedGroup::RING:
        {
            // one revolution, left and right in opposite directions, then full in the position colours
            bool left = StartsWith(seg.name, "left");
            float head = 1.25f * seg.count * Smooth(Ramp(t, 150.0f, 1300.0f));
            int idx = left ? i : (seg.count - 1 - i);
            float f = t < 1300.0f ? Comet(idx, seg.count, head, 4.0f) : 0.0f;
            uint32_t base = left ? C_RING_L : C_RING_R;
            c = Max(Scale(base, f * 1.6f), Scale(base, Smooth(Ramp(t, 1100.0f, 1500.0f))));
            break;
        }
        case eLedGroup::MIDDLE:
        {
            float head = 2.0f * seg.count * Smooth(Ramp(t, 300.0f, 1400.0f));
            float f = t < 1400.0f ? Comet(i, seg.count, head, seg.count * 0.4f) : 0.0f;
            c = Max(Scale(WHEEL_LEDS_INTRO_COLOR, f), Scale(C_MID, Ramp(t, 1250.0f, 1550.0f)));
            break;
        }
        default: // buttons, labels, joysticks, thumb/side encoders
        {
            // fade in from the outside in
            float x = PosX(seg, i);
            float edge = fabsf(x - 0.5f) * 2.0f; // 1 = outside
            float start = 200.0f + 400.0f * (1.0f - edge);
            c = Scale(WHEEL_LEDS_INTRO_COLOR, 0.5f * Smooth(Ramp(t, start, start + 500.0f)));
            break;
        }
        }
        return Scale(c, fadeOut);
    }

    // --------------------------------------------------------------- 2 wave (2400 ms)
    uint32_t Wave(const SLedSegment &seg, int i, float t)
    {
        float x = PosX(seg, i);
        if (seg.group == eLedGroup::RING || seg.group == eLedGroup::MIDDLE)
        {
            // fan the rings out slightly so the wave visibly runs through
            float a = 6.2832f * (float)i / (float)seg.count;
            x += 0.06f * cosf(a);
        }
        // forth (0..1100 ms) and back (1100..2000 ms), head from -0.25 to 1.25
        float h = t < 1100.0f ? -0.25f + 1.5f * Smooth(t / 1100.0f) : 1.25f - 1.5f * Smooth((t - 1100.0f) / 900.0f);
        float d = (x - h) / 0.16f;
        float f = expf(-d * d);
        uint32_t col = seg.group == eLedGroup::SHIFT ? Mix(WHEEL_LEDS_INTRO_COLOR, 0x5A5A5A, 0.35f) : WHEEL_LEDS_INTRO_COLOR;
        float tail = 1.0f - Smooth(Ramp(t, 1900.0f, 2400.0f));
        return Scale(col, f * tail);
    }

    // --------------------------------------------------------------- 3 breathe (2400 ms)
    uint32_t Breathe(const SLedSegment &seg, int i, float t)
    {
        float f = t < 1500.0f ? Smooth(Ramp(t, 0.0f, 900.0f)) : 1.0f - Smooth(Ramp(t, 1500.0f, 2400.0f));
        f *= f; // looks more even (brightness is not perceived linearly)
        uint32_t c;
        switch (seg.group)
        {
        case eLedGroup::SHIFT:
            c = ShiftColor(seg.count > 1 ? (float)i / (float)(seg.count - 1) : 0.0f);
            break;
        case eLedGroup::FLAG:
            c = C_WHITE;
            break;
        case eLedGroup::RING:
            c = StartsWith(seg.name, "left") ? C_RING_L : C_RING_R;
            break;
        case eLedGroup::MIDDLE:
            c = C_MID;
            break;
        default:
            c = Scale(WHEEL_LEDS_INTRO_COLOR, 0.5f);
            break;
        }
        return Scale(c, f);
    }

    // --------------------------------------------------------------- 9 wiring test
    bool WiringTest(ILEDStrip *strip, const SWheelLedMap &map, uint32_t tMs)
    {
        static const uint32_t colors[3] = {0x200000, 0x002000, 0x000020};
        uint32_t step = tMs / 4;
        strip->SetAllLeds((uint32_t)0);
        if (step >= 3u * map.ledCount)
        {
            return false;
        }
        strip->SetLed((int)(step % map.ledCount), colors[step / map.ledCount]);
        return true;
    }
}

namespace WheelLedIntro
{
    uint32_t Duration(uint8_t style, const SWheelLedMap &map)
    {
        switch (style)
        {
        case 1:
            return 2600;
        case 2:
        case 3:
            return 2400;
        case 9:
            return 4u * 3u * map.ledCount;
        default:
            return 0;
        }
    }

    bool Draw(ILEDStrip *strip, const SWheelLedMap &map, uint32_t tMs, uint8_t style)
    {
        if (style == 9)
        {
            return WiringTest(strip, map, tMs);
        }
        strip->SetAllLeds((uint32_t)0);
        if (tMs >= Duration(style, map))
        {
            return false;
        }
        float t = (float)tMs;
        for (uint8_t s = 0; s < map.segmentCount; s++)
        {
            const SLedSegment &seg = map.segments[s];
            for (int i = 0; i < seg.count; i++)
            {
                uint32_t c = 0;
                if (style == 1)
                {
                    c = Ignition(seg, i, t);
                }
                else if (style == 2)
                {
                    c = Wave(seg, i, t);
                }
                else if (style == 3)
                {
                    c = Breathe(seg, i, t);
                }
                strip->SetLed(seg.start + i, c);
            }
        }
        return true;
    }
}
