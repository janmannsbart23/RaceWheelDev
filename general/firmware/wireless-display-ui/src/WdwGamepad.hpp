/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * WdwGamepad.hpp - native USB HID joystick for the dashboard's on-screen buttons (see
 * general/firmware/dongle/src/GamepadHid.hpp for the pattern this is adapted from: a hand-rolled HID
 * report descriptor, since USBHIDGamepad in arduino-esp32 tops out at 32 buttons - we only need a
 * handful, but a hand-rolled descriptor keeps the two devices' code consistent).
 *
 * This is a SEPARATE, standalone joystick - not the RW_CAN_HID_BUTTONS/ESP-NOW path. Bind its
 * buttons in SimHub/the game like any other controller.
 */
#ifndef WdwGamepad_H
#define WdwGamepad_H

#include <Arduino.h>
#include "USB.h"
#include "USBHID.h"

#define WDW_GAMEPAD_HID_REPORT_ID 1
#define WDW_GAMEPAD_BUTTON_COUNT 8

class WdwGamepad : public USBHIDDevice
{
public:
    WdwGamepad();
    void begin();
    bool send(uint8_t buttons, uint32_t timeoutMs = 100); // false = not sent
    uint16_t _onGetDescriptor(uint8_t *buffer);

private:
    USBHID _hid;
    bool _begun = false;
};

extern WdwGamepad DashboardGamepad;

#endif
