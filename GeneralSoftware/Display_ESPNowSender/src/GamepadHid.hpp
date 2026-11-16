/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef GamepadHid_H
#define GamepadHid_H

#include <Arduino.h>
#include "USB.h"
#include "USBHID.h"

// Report ID of the joystick. Since 5.1.0 the HID interface has two channels (joystick + SimHub LEDs),
// so every report needs an ID.
#define GAMEPAD_HID_REPORT_ID 1

// Custom USB HID gamepad (60 buttons + 1 axis) - replaces the wheel's old Bluetooth HID
// gamepad. The built-in USBHIDGamepad (arduino-esp32 core) only supports 32 buttons, which
// isn't enough for BasicGT3's up-to-45-button scheme, hence a hand-rolled report descriptor
// instead of that convenience class. Values arrive over ESP-NOW (see main.cpp) and are just
// forwarded here - no decoding happens on this device. Note: Windows' classic "Game
// Controllers" test panel (joy.cpl) only ever draws 32 button lights regardless of the
// descriptor - that's a display limitation of that panel, not proof the other buttons aren't
// working (see the button-14 self-test in main.cpp).
class GamepadHid : public USBHIDDevice
{
public:
    GamepadHid();
    void begin();
    bool send(uint64_t buttons, uint8_t axis, uint32_t timeoutMs = 100); // false = not sent
    uint16_t _onGetDescriptor(uint8_t *buffer);

private:
    // USBHID has no global/shared instance in this core version (see USBHIDGamepad, which
    // follows the same pattern) - every HID device on the bus owns its own USBHID and
    // registers itself into it via addDevice().
    USBHID _hid;
    bool _begun = false;
};

extern GamepadHid RaceWheelGamepad;

#endif
