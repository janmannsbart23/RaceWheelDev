/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// UsbIdentity.hpp - USB device and SimHub channel per wheel (dongle 5.4.1)
//
// Joystick and COM port always stay the same (fixed VID/PID/name/serial number) so games and
// tools see the dongle as the same device with every wheel. Per wheel only
// the SimHub LED channel differs: HID usage (usage page 0xFF00) = 0x10 + variant. So in SimHub you
// create a separate device per wheel (same VID/PID, different usage, own LED count).
//
// If the dongle learns a wheel with a different variant (0x401 byte 4), it stores it and restarts
// (the HID descriptor is only read on enumeration); the button on the dongle clears the wheel and
// assignment (restart, usage 0x01).

#ifndef USB_IDENTITY_HPP
#define USB_IDENTITY_HPP

#include <stdint.h>

// fixed for all wheels (as up to 5.3.0: Espressif VID, the board's PID)
#define USB_IDENTITY_VID 0x303A
#define USB_IDENTITY_PID 0x1001
#define USB_IDENTITY_PRODUCT "RaceWheel"
#define USB_IDENTITY_MANUFACTURER "RaceWheel"

// SimHub LED channel: usage per wheel
#define SIMHUB_USAGE_NONE 0x01 // no wheel assigned
#define SIMHUB_USAGE_BASE 0x10 // + variant: 0x11 BasicGT3, 0x12 AdvancedGT3, 0x13 AdvancedDisplay

// variant 1..3 = known wheel
inline bool UsbIdentityKnown(uint8_t variant)
{
    return variant >= 1 && variant <= 3;
}

inline uint8_t SimHubUsageFor(uint8_t variant)
{
    return UsbIdentityKnown(variant) ? (uint8_t)(SIMHUB_USAGE_BASE + variant) : (uint8_t)SIMHUB_USAGE_NONE;
}

#endif
