/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// SimHubLedForward.hpp - SimHub LEDs directly to the wheel ESP (dongle 5.3.0)
//
// SimHub sends the colours as HID report 0x68 (up to 20 LEDs per report, flag 1 = frame complete).
// The dongle collects the frame and sends it as ESP-NOW binary packet(s) (EspNowLedFrame.hpp, up to
// 81 LEDs per packet) to the wheel; there the ESP32 drives the WS28 chain (WheelLeds).
//
//   - send only on change, at most every SIMHUB_FWD_MIN_PERIOD_MS
//   - while SimHub runs, repeat the frame every SIMHUB_FWD_REFRESH_MS (lost packets)
//   - SimHub stopped (flag 3 or nothing for SIMHUB_FWD_HID_TIMEOUT_MS): packet with LEDFRAME_FLAG_OFF
//     (3x), the wheel shows its own display again
//
// Portable (host test): sending goes through a function (EspNowCanBus::sendPacket).

#ifndef SIMHUB_LED_FORWARD_HPP
#define SIMHUB_LED_FORWARD_HPP

#include <stddef.h>
#include <stdint.h>
#include <functional>

#define SIMHUB_FWD_MAX_LEDS 128
#define SIMHUB_FWD_MIN_PERIOD_MS 16   // at most ~60 frames/s (before 5.5.0: 10 ms)
#define SIMHUB_FWD_REFRESH_MS 250     // repeat without change
#define SIMHUB_FWD_HID_TIMEOUT_MS 6000 // SimHub sends at least every 5 s
#define SIMHUB_FWD_OFF_REPEAT 3
#define SIMHUB_FWD_FAIL_BACKOFF_MS 100 // send failed (wheel off): wait this long

class CSimHubLedForward
{
public:
    using SendFn = std::function<bool(const uint8_t *data, size_t len)>;
    explicit CSimHubLedForward(SendFn send) : _send(send) {}

    /** HID report 0x68 without report ID: [0] first LED [1] count [2] flag [3..] RGB */
    void OnHidReport(const uint8_t *data, uint16_t len, uint32_t nowMs);
    void Cyclic(uint32_t nowMs);

    bool Active() const { return _active; }
    uint16_t LedCount() const { return _ledCount; }
    uint32_t FramesSent() const { return _framesSent; }
    uint32_t SendErrors() const { return _sendErrors; }

private:
    SendFn _send;
    uint8_t _work[SIMHUB_FWD_MAX_LEDS * 3] = {}; // filled by SimHub
    uint8_t _frame[SIMHUB_FWD_MAX_LEDS * 3] = {};
    uint8_t _sent[SIMHUB_FWD_MAX_LEDS * 3] = {};
    uint16_t _workMax = 0;   // highest LED + 1 in the current frame
    uint16_t _ledCount = 0;  // LEDs in the last complete frame
    bool _active = false;
    bool _pending = false;   // new frame not sent yet
    bool _sentValid = false;
    bool _lastFailed = false;
    uint32_t _lastHidMs = 0;
    uint32_t _lastSendMs = 0;
    uint8_t _frameNo = 0;
    uint8_t _offToSend = 0;
    uint32_t _framesSent = 0;
    uint32_t _sendErrors = 0;

    bool SendFrame(uint32_t nowMs);
    void SendOff();

public:
    /** Treat the frame as new (e.g. another wheel learned): send the next frame completely */
    void ResetFrame();
};

#endif
