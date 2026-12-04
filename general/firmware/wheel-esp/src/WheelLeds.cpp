/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WheelLeds.hpp"
#include <string.h>
#include <Lib/Bussystems/Wireless/EspNowLedFrame.hpp>

WheelLeds::WheelLeds(ILEDStrip *strip, const SWheelLedMap &map) : _strip(strip), _map(map)
{
}

bool WheelLeds::OnPacket(const uint8_t *data, size_t len, uint32_t nowMs)
{
    SLedFramePacket p;
    if (!LedFrameParse(data, len, p))
    {
        return false;
    }
    _packets++;
    _lastPacketMs = nowMs;
    _simSeen = true;
    if (p.flags & LEDFRAME_FLAG_OFF)
    {
        _simOff = true; // SimHub stopped
        _dirty = true;
        return true;
    }
    _simOff = false;
    for (int k = 0; k < p.count; k++)
    {
        int i = p.start + k;
        if (i < _map.ledCount && i < WHEEL_LEDS_MAX)
        {
            memcpy(&_sim[i * 3], &p.rgb[k * 3], 3);
        }
    }
    if (p.flags & LEDFRAME_FLAG_LAST)
    {
        _frames++;
        _dirty = true;
    }
    return true;
}

void WheelLeds::SetMode(uint8_t mode)
{
    if (mode != _mode)
    {
        _mode = mode;
        _dirty = true;
    }
}

void WheelLeds::SetTelemetry(bool connected, uint8_t tc, uint8_t abs, uint8_t engineMap)
{
    if (connected != _telConnected || tc != _tc || abs != _abs || engineMap != _engineMap)
    {
        _telConnected = connected;
        _tc = tc;
        _abs = abs;
        _engineMap = engineMap;
        _dirty = true;
    }
}

void WheelLeds::SetPage(uint8_t page, uint8_t pageCount)
{
    if (page != _page || pageCount != _pageCount)
    {
        _page = page;
        _pageCount = pageCount;
        _dirty = true;
    }
}

bool WheelLeds::SimHubActive(uint32_t nowMs) const
{
    return _simSeen && !_simOff && (uint32_t)(nowMs - _lastPacketMs) <= WHEEL_LEDS_SIMHUB_TIMEOUT_MS;
}

// colour of LED i of a button/joystick/label/encoder segment (adjustable since 1.8.0)
uint32_t WheelLeds::StaticColor(const SLedSegment &seg, int i) const
{
    uint32_t c;
    if (_colors && _colors->LedColor((uint8_t)(seg.start + i), c))
    {
        return c;
    }
    return seg.group == eLedGroup::ENCODER && WHEEL_LEDS_FIXED_ENCODERS ? seg.fixedColor : (uint32_t)WHEEL_LEDS_IDLE_COLOR;
}

void WheelLeds::DrawIdle()
{
    _strip->SetAllLeds(0);
    for (uint8_t s = 0; s < _map.segmentCount; s++)
    {
        const SLedSegment &seg = _map.segments[s];
        switch (seg.group)
        {
        case eLedGroup::ENCODER:
            if (WHEEL_LEDS_FIXED_ENCODERS)
            {
                break; // DrawFixedEncoders
            }
            // fall through
        case eLedGroup::BUTTON:
        case eLedGroup::JOYSTICK:
        case eLedGroup::TITLE:
            for (int i = 0; i < seg.count; i++)
            {
                _strip->SetLed(seg.start + i, StaticColor(seg, i));
            }
            break;
        default:
            break;
        }
    }
}

// "override": adjustable colours also while SimHub runs (buttons, joysticks, labels)
void WheelLeds::DrawOverride()
{
    for (uint8_t s = 0; s < _map.segmentCount; s++)
    {
        const SLedSegment &seg = _map.segments[s];
        if (seg.group == eLedGroup::BUTTON || seg.group == eLedGroup::JOYSTICK || seg.group == eLedGroup::TITLE ||
            (seg.group == eLedGroup::ENCODER && !WHEEL_LEDS_FIXED_ENCODERS))
        {
            for (int i = 0; i < seg.count; i++)
            {
                _strip->SetLed(seg.start + i, StaticColor(seg, i));
            }
        }
    }
}

// multiswitch position as in the STM32 code: ring purple, position blue
void WheelLeds::DrawMode()
{
    if (_mode > 7)
    {
        return;
    }
    int slots = 8 * _map.midLedsPerSlot;
    for (int i = 0; i < slots; i++)
    {
        _strip->SetLed(_map.midStart + i, 42, 0, 42);
    }
    int slot = (8 - _mode) % 8;
    for (int i = 0; i < _map.midLedsPerSlot; i++)
    {
        _strip->SetLed(_map.midStart + slot * _map.midLedsPerSlot + i, 0, 0, 42);
    }
}

// colours of the large encoders per multiswitch role (WheelMsRole, STM32 main.cpp), {left, right}
static const uint32_t RING_COLORS[eMsRole::COUNT][2] = {
    {0x000055, 0x005500}, // TC / ABS (with telemetry: base colour 0x00000B / 0x000B00 + bar)
    {0x550000, 0x555500}, // brake balance / map (left with telemetry: 0x0B0000 + bar)
    {0x005555, 0x552A00}, // view
    {0x003300, 0x330019}, // wiper / lights
    {0x550055, 0x000033}, // FUN1 / FUN2
    {0x224400, 0x3B5522}, // FUN3 / FUN4
    {0x202020, 0x0E1420}, // page / bite point
    {0x000000, 0x000000}, // ESP-NOW (off)
    {0x003344, 0x000000}, // clutch setup (display wheels): only the left encoder is used there
    {0x332200, 0x000000}, // settings (display wheels): only the left encoder
};

// bar as in the STM32 code: level 1 = LED 0, level i >= 2 = LED 9 - i (8-LED ring)
static void DrawBar(ILEDStrip *strip, const SLedSegment &seg, uint8_t level, uint32_t base, uint32_t bar)
{
    for (int i = 0; i < seg.count; i++)
    {
        strip->SetLed(seg.start + i, base);
    }
    for (int i = 1; i <= level && i <= seg.count; i++)
    {
        int led = (i == 1) ? 0 : (seg.count + 1 - i);
        strip->SetLed(seg.start + led, bar);
    }
}

void WheelLeds::DrawRing(const SLedSegment &seg, bool left)
{
    if (_mode >= _map.ringModes)
    {
        for (int i = 0; i < seg.count; i++)
        {
            _strip->SetLed(seg.start + i, (uint32_t)0); // as on the STM32: off in the other positions
        }
        return;
    }
    const uint8_t role = WheelMsRole(_mode);
    if (role >= eMsRole::COUNT)
    {
        return;
    }
    uint32_t full = RING_COLORS[role][left ? 0 : 1];
    if (_telConnected && role == eMsRole::TC_ABS)
    {
        DrawBar(_strip, seg, left ? _tc : _abs, left ? 0x00000B : 0x000B00, full);
        return;
    }
    if (_telConnected && role == eMsRole::MAP_BBAL && left)
    {
        DrawBar(_strip, seg, _engineMap, 0x0B0000, full);
        return;
    }
    if (role == eMsRole::PAGE && left && _pageCount > 2)
    {
        // page as a dot in the ring: page p = LED p, follows the encoder's direction of rotation
        for (int i = 0; i < seg.count; i++)
        {
            _strip->SetLed(seg.start + i, (uint32_t)0x060606);
        }
        int p = _page < _pageCount ? _page : _pageCount - 1;
        int led = p;
        if (led >= 0 && led < seg.count)
        {
            _strip->SetLed(seg.start + led, (uint32_t)0x555555);
        }
        else
        {
            // more pages than ring LEDs (display 1.8.0: page 8 = pedal trace): whole ring a little brighter
            for (int i = 0; i < seg.count; i++)
            {
                _strip->SetLed(seg.start + i, (uint32_t)0x202020);
            }
        }
        return;
    }
    for (int i = 0; i < seg.count; i++)
    {
        _strip->SetLed(seg.start + i, full);
    }
}

void WheelLeds::DrawFixedEncoders()
{
    for (uint8_t s = 0; s < _map.segmentCount; s++)
    {
        const SLedSegment &seg = _map.segments[s];
        if (seg.group == eLedGroup::ENCODER)
        {
            for (int i = 0; i < seg.count; i++)
            {
                _strip->SetLed(seg.start + i, StaticColor(seg, i));
            }
        }
        else if (seg.group == eLedGroup::RING)
        {
            DrawRing(seg, strncmp(seg.name, "left", 4) == 0);
        }
    }
}

bool WheelLeds::Update(uint32_t nowMs)
{
    bool active = SimHubActive(nowMs);
    if (active != _wasActive)
    {
        _wasActive = active;
        _dirty = true; // switch SimHub <-> own display
    }
    if (_colors && _colors->Revision() != _colorRev)
    {
        _colorRev = _colors->Revision();
        _dirty = true; // colour changed via UDS
    }
    if (!_dirty && (uint32_t)(nowMs - _lastShowMs) < WHEEL_LEDS_REFRESH_MS)
    {
        return false;
    }
    if (active)
    {
        for (int i = 0; i < _map.ledCount; i++)
        {
            _strip->SetLed(i, _sim[i * 3], _sim[i * 3 + 1], _sim[i * 3 + 2]);
        }
        if (_colors && _colors->Override())
        {
            DrawOverride();
        }
        if (WHEEL_LEDS_MODE_OVERLAY)
        {
            DrawMode();
        }
    }
    else
    {
        DrawIdle();
        DrawMode();
    }
    if (WHEEL_LEDS_FIXED_ENCODERS)
    {
        DrawFixedEncoders();
    }
    _dirty = false;
    _lastShowMs = nowMs;
    return true;
}
