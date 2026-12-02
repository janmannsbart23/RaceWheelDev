/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */
#include "UartLink.hpp"
#include "RaceWheelCan.h"
#include "RwSlcan.h"

void UartLink::Begin(int rxPin, int txPin, unsigned long baud)
{
    _uart.begin(baud, SERIAL_8N1, rxPin, txPin);
}

void UartLink::SetButtonMask(uint64_t mask)
{
    if (mask == _buttonMask)
    {
        return;
    }
    _buttonMask = mask;
    SendButtonMask();
}

void UartLink::SetButton(int button1based, bool pressed)
{
    if (button1based < 1 || button1based > 64)
    {
        return;
    }
    uint64_t bit = (uint64_t)1 << (button1based - 1);
    uint64_t mask = pressed ? (_buttonMask | bit) : (_buttonMask & ~bit);
    SetButtonMask(mask);
}

void UartLink::SendButtonMask()
{
    RwCanFrame f;
    uint8_t data[8];
    for (int i = 0; i < 8; i++)
    {
        data[i] = (uint8_t)(_buttonMask >> (8 * i));
    }
    RwCanFrameInit(&f, RW_CAN_HID_BUTTONS, data, 8);
    char line[RW_SLCAN_MAX_LINE];
    size_t n = RwSlcanFormat(&f, line);
    _uart.write((const uint8_t *)line, n);
}

void UartLink::HandleLine(const char *line, size_t len)
{
    RwCanFrame f;
    if (!RwSlcanParse(line, len, &f) || f.ext)
    {
        return;
    }
    if (f.id == RW_CAN_STATUS && f.dlc >= 4)
    {
        _telemetry.tcLevel = f.data[1];
        _telemetry.absLevel = f.data[2];
        _telemetry.tcActive = (f.data[3] & 0x01) != 0;
        _telemetry.absActive = (f.data[3] & 0x02) != 0;
        _telemetry.lastUpdateMs = millis();
    }
    if (f.id == RW_CAN_TELEMETRY_1 && f.dlc >= 7)
    {
        _telemetry.speedKmh = RwGetU16(&f.data[0]);
        _telemetry.rpm = RwGetU16(&f.data[2]);
        _telemetry.gear = (char)f.data[7];
        _telemetry.lastUpdateMs = millis();
    }
    if (f.id >= RW_CAN_STATUS && f.id <= RW_CAN_TYRE_TEMP_REAR)
    {
        _lastRxMs = millis(); // any telemetry frame counts as "link alive"
    }
}

void UartLink::ProcessByte(char c)
{
    if (c == '\r' || c == '\n')
    {
        if (_lineLen > 0)
        {
            HandleLine(_lineBuf, _lineLen);
        }
        _lineLen = 0;
        return;
    }
    if (_lineLen < sizeof(_lineBuf) - 1)
    {
        _lineBuf[_lineLen++] = c;
    }
    else
    {
        _lineLen = 0; // overflow: drop the line
    }
}

void UartLink::Poll()
{
    while (_uart.available())
    {
        ProcessByte((char)_uart.read());
    }
}

void UartLink::FeedBytes(const uint8_t *data, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        ProcessByte((char)data[i]);
    }
    if (_lineLen > 0)
    {
        // a vendor message is a complete, self-contained payload - flush a trailing line that
        // had no terminator
        HandleLine(_lineBuf, _lineLen);
        _lineLen = 0;
    }
}

bool UartLink::IsConnected(uint32_t timeoutMs) const
{
    return _lastRxMs != 0 && (uint32_t)(millis() - _lastRxMs) <= timeoutMs;
}
