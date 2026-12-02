/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * UartLink.hpp - UART bridge to the ESP32-C6 radio (WirelessDisplay_Radio), SLCAN lines
 * (RwSlcan.h), schema RaceWheelCan.h. The radio builds 0x220/0x221 (HID) itself from the button
 * mask this class sends it - see WirelessDisplay_Radio/src/main.cpp.
 */
#pragma once

#include <Arduino.h>
#include <stdint.h>

// A few telemetry values (RW_CAN_STATUS 0x201, RW_CAN_TELEMETRY_1 0x202) for the dashboard;
// extend as needed.
typedef struct
{
    uint16_t speedKmh;
    uint16_t rpm;
    char gear;
    uint8_t tcLevel;
    uint8_t absLevel;
    bool tcActive;
    bool absActive;
    uint32_t lastUpdateMs;
} WdwTelemetry;

class UartLink
{
public:
    void Begin(int rxPin, int txPin, unsigned long baud = 230400);
    // Call often (e.g. every LVGL tick); reads and dispatches incoming lines
    void Poll();
    // Feed bytes from elsewhere (e.g. a SimHub vendor message payload) through the same
    // SLCAN-line parser as Poll() - lets this class double as a pure telemetry decoder with no
    // UART involved at all.
    void FeedBytes(const uint8_t *data, size_t len);

    // Touch UI -> radio: whole button mask, bit (N-1) = button N (RW_CAN_HID_BUTTONS)
    void SetButtonMask(uint64_t mask);
    void SetButton(int button1based, bool pressed);

    const WdwTelemetry &GetTelemetry() const { return _telemetry; }
    // true = a telemetry frame (0x201..0x20D) arrived within the last timeoutMs
    bool IsConnected(uint32_t timeoutMs = 2000) const;

private:
    HardwareSerial _uart{1};
    uint64_t _buttonMask = 0;
    char _lineBuf[32];
    size_t _lineLen = 0;
    WdwTelemetry _telemetry = {};
    uint32_t _lastRxMs = 0;

    void HandleLine(const char *line, size_t len);
    void SendButtonMask();
    void ProcessByte(char c);
};
