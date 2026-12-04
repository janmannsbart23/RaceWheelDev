/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WheelLeds_H
#define WheelLeds_H

// Wheel LEDs driven directly by the ESP32 (WS28 chain on ESP32_WS28 = GPIO48, solder bridge "ESP32_WS"
// instead of STM32). Colours come from SimHub: SimHub -> dongle (HID 0x68) -> ESP-NOW binary packet
// (EspNowLedFrame.hpp) -> here. SimHub LED number = position in the chain (WheelLedMap.hpp).
//
// Without SimHub (no packet for WHEEL_LEDS_SIMHUB_TIMEOUT_MS or SimHub stopped): own display -
// shift/flag LEDs off, buttons/joysticks/labels in their adjustable colour (WheelLedColors, since 1.8.0;
// default WHEEL_LEDS_IDLE_COLOR = off). With "override" these colours also apply while SimHub runs.
// Middle encoder: shows the multiswitch position (as the STM32 did before), with
// WHEEL_LEDS_MODE_OVERLAY=1 also while SimHub runs (otherwise SimHub controls these LEDs too).
// Fixed encoder colours (WHEEL_LEDS_FIXED_ENCODERS=1, as in the STM32 code; the colour shows which
// joystick buttons the encoder sends in the current position) - always, also while SimHub runs:
//   thumb/side encoders: colour per encoder (WheelLedColors, default WheelLedMap fixedColor)
//   large encoders left/right: colour per multiswitch position; in position 0 (TC/ABS) and
//   1 (map) with telemetry as a bar (TC, ABS, engine map), without telemetry full.
//
// Portable (host test): the chain is an ILEDStrip, time comes from outside.

#include <stdint.h>
#include <stddef.h>
#include <Lib/Peripheral/Light/ILEDStrip.hpp>
#include "WheelLedMap.hpp"
#include "WheelLedColors.hpp"

#ifndef WHEEL_LEDS_SIMHUB_TIMEOUT_MS
#define WHEEL_LEDS_SIMHUB_TIMEOUT_MS 2000 // the dongle repeats the frame every 250 ms
#endif
#ifndef WHEEL_LEDS_MODE_OVERLAY
#define WHEEL_LEDS_MODE_OVERLAY 1
#endif
#ifndef WHEEL_LEDS_IDLE_COLOR
#define WHEEL_LEDS_IDLE_COLOR 0x000000 // without SimHub: buttons/joysticks/labels (0 = off)
#endif
#ifndef WHEEL_LEDS_FIXED_ENCODERS
#define WHEEL_LEDS_FIXED_ENCODERS 1
#endif
#define WHEEL_LEDS_REFRESH_MS 250         // resend even without a change (glitches, keep the current limit up to date)
#define WHEEL_LEDS_MAX 128

class WheelLeds
{
public:
    WheelLeds(ILEDStrip *strip, const SWheelLedMap &map);

    /** Offer an ESP-NOW binary packet; true = it was an LED packet */
    bool OnPacket(const uint8_t *data, size_t len, uint32_t nowMs);
    /** multiswitch position (0x200 byte 5 from the STM32) */
    void SetMode(uint8_t mode);
    /** telemetry for the large encoders (0x201: connected, TC, ABS, engine map) */
    void SetTelemetry(bool connected, uint8_t tc, uint8_t abs, uint8_t engineMap);
    /** active page (PAGE encoder); with more than 2 pages the left ring shows the page in position 6 */
    void SetPage(uint8_t page, uint8_t pageCount);
    /** Compose the frame; true = strip->Show() needed */
    bool Update(uint32_t nowMs);

    /** adjustable colours (null = WHEEL_LEDS_IDLE_COLOR / fixedColor as before 1.8.0) */
    void SetColors(const WheelLedColors *colors)
    {
        _colors = colors;
        _dirty = true;
    }

    /** redraw everything with the next Update (after another display used the chain) */
    void Invalidate() { _dirty = true; }
    bool SimHubActive(uint32_t nowMs) const;
    uint32_t PacketCount() const { return _packets; }
    uint32_t FrameCount() const { return _frames; }

private:
    ILEDStrip *_strip;
    const SWheelLedMap &_map;
    const WheelLedColors *_colors = nullptr;
    uint32_t _colorRev = 0;
    uint8_t _sim[WHEEL_LEDS_MAX * 3] = {};
    bool _simSeen = false;
    bool _simOff = true;
    uint32_t _lastPacketMs = 0;
    bool _dirty = true;
    uint8_t _mode = 0xFF;
    bool _telConnected = false;
    uint8_t _tc = 0, _abs = 0, _engineMap = 0;
    uint8_t _page = 0, _pageCount = 0;
    uint32_t _lastShowMs = 0;
    bool _wasActive = false;
    uint32_t _packets = 0;
    uint32_t _frames = 0;

    void DrawIdle();
    void DrawOverride();
    uint32_t StaticColor(const SLedSegment &seg, int i) const;
    void DrawMode();
    void DrawFixedEncoders();
    void DrawRing(const SLedSegment &seg, bool left);
};

#endif
