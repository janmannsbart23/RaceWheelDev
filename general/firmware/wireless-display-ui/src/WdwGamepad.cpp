/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */
#include "WdwGamepad.hpp"

static const uint8_t _hidReportDescriptor[] = {
    0x05, 0x01,                       // Usage Page (Generic Desktop)
    0x09, 0x05,                       // Usage (Game Pad)
    0xA1, 0x01,                       // Collection (Application)
    0x85, WDW_GAMEPAD_HID_REPORT_ID,  // Report ID
    0x05, 0x09,                       //   Usage Page (Button)
    0x19, 0x01,                       //   Usage Minimum (Button 1)
    0x29, WDW_GAMEPAD_BUTTON_COUNT,   //   Usage Maximum (Button N)
    0x15, 0x00,                       //   Logical Minimum (0)
    0x25, 0x01,                       //   Logical Maximum (1)
    0x75, 0x01,                       //   Report Size (1)
    0x95, WDW_GAMEPAD_BUTTON_COUNT,   //   Report Count (N) - exactly 1 byte at N=8
    0x81, 0x02,                       //   Input (Data,Var,Abs)
    0xC0,                             // End Collection
};

WdwGamepad DashboardGamepad;

WdwGamepad::WdwGamepad()
{
    static bool added = false;
    if (!added)
    {
        added = true;
        _hid.addDevice(this, sizeof(_hidReportDescriptor));
    }
}

uint16_t WdwGamepad::_onGetDescriptor(uint8_t *buffer)
{
    memcpy(buffer, _hidReportDescriptor, sizeof(_hidReportDescriptor));
    return sizeof(_hidReportDescriptor);
}

void WdwGamepad::begin()
{
    if (_begun)
    {
        return;
    }
    _begun = true;
    _hid.begin();
}

bool WdwGamepad::send(uint8_t buttons, uint32_t timeoutMs)
{
    if (!_hid.ready())
    {
        return false;
    }
    return _hid.SendReport(WDW_GAMEPAD_HID_REPORT_ID, &buttons, sizeof(buttons), timeoutMs);
}
