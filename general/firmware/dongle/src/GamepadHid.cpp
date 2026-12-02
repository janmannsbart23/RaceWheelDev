/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "GamepadHid.hpp"

// Standard HID Gamepad usage page (60 real buttons + 4 constant padding bits to stay
// byte-aligned) plus one extra byte axis on the Simulation Controls "Brake" usage (repurposed
// here as BasicGT3's combined clutch, 0-255) - there's no generic "clutch" HID usage, so
// reusing an existing simulation-controls usage is the common trick for an unnamed auxiliary
// axis. Report layout stays 8 bytes button bitmask (60 meaningful bits + 4 padding) + 1 byte
// axis = 9 bytes, matching gamepadHidReport_t exactly.
static const uint8_t _hidReportDescriptor[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x05,       // Usage (Game Pad)
    0xA1, 0x01,       // Collection (Application)
    0x85, GAMEPAD_HID_REPORT_ID, // Report ID (1) - needed since the SimHub LED channel (0x68) was added
    0x05, 0x09,       //   Usage Page (Button)
    0x19, 0x01,       //   Usage Minimum (Button 1)
    0x29, 0x3C,       //   Usage Maximum (Button 60)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x01,       //   Logical Maximum (1)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x3C,       //   Report Count (60)
    0x81, 0x02,       //   Input (Data,Var,Abs)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x04,       //   Report Count (4) - padding to reach 64 bits
    0x81, 0x03,       //   Input (Const,Var,Abs)
    0x05, 0x02,       //   Usage Page (Simulation Controls)
    0x09, 0xC5,       //   Usage (Brake) - repurposed as combined clutch
    0x15, 0x00,       //   Logical Minimum (0)
    0x26, 0xFF, 0x00, //   Logical Maximum (255)
    0x75, 0x08,       //   Report Size (8)
    0x95, 0x01,       //   Report Count (1)
    0x81, 0x02,       //   Input (Data,Var,Abs)
    0xC0,             // End Collection
};

#pragma pack(push, 1)
typedef struct
{
    uint64_t buttons;
    uint8_t axis;
} gamepadHidReport_t;
#pragma pack(pop)

GamepadHid RaceWheelGamepad;

GamepadHid::GamepadHid()
{
    static bool added = false;
    if (!added)
    {
        added = true;
        _hid.addDevice(this, sizeof(_hidReportDescriptor));
    }
}

uint16_t GamepadHid::_onGetDescriptor(uint8_t *buffer)
{
    memcpy(buffer, _hidReportDescriptor, sizeof(_hidReportDescriptor));
    return sizeof(_hidReportDescriptor);
}

void GamepadHid::begin()
{
    if (_begun)
    {
        return;
    }
    _begun = true;
    _hid.begin();
}

bool GamepadHid::send(uint64_t buttons, uint8_t axis, uint32_t timeoutMs)
{
    if (!_hid.ready())
    {
        return false;
    }
    gamepadHidReport_t report;
    report.buttons = buttons;
    report.axis = axis;
    return _hid.SendReport(GAMEPAD_HID_REPORT_ID, &report, sizeof(report), timeoutMs);
}
