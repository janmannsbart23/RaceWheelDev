/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// SimHubLedHid.hpp - HID channel for SimHub LEDs ("SimHub Standard HID", LED report 0x68)
//
// Part of the dongle's HID interface (next to the joystick, report ID 1). SimHub finds the channel
// via usage page 0xFF00 / usage 0x01 and writes 64-byte output reports:
//   [0] 0x68  [1] first LED  [2] count  [3] flag (0 more packets, 1 last, 2 connect,
//   3 disconnect)  [4..63] RGB per LED (max. 20 LEDs per packet)
// Reports arrive in the TinyUSB task and are put into a small queue for loop().
#ifndef SIMHUB_LED_HID_H
#define SIMHUB_LED_HID_H

#include <Arduino.h>
#include "USB.h"
#include "USBHID.h"

#define SIMHUB_HID_REPORT_ID 0x68
#define SIMHUB_HID_REPORT_LEN 63 // without report ID
#define SIMHUB_HID_USAGE_PAGE 0xFF00
#define SIMHUB_HID_USAGE 0x01 // default; per wheel via SetUsage (UsbIdentity.hpp)

class SimHubLedHid : public USBHIDDevice
{
public:
  SimHubLedHid();
  /** HID usage of the channel (before USB.begin(), distinguishes the wheels in SimHub) */
  void SetUsage(uint8_t usage) { _usage = usage; }
  /** fetch the next report (without report ID), false = none available */
  bool take(uint8_t out[SIMHUB_HID_REPORT_LEN], uint16_t &len);
  uint32_t dropped() const { return _dropped; }

  uint16_t _onGetDescriptor(uint8_t *buffer) override;
  void _onOutput(uint8_t report_id, const uint8_t *buffer, uint16_t len) override;
  void _onSetFeature(uint8_t report_id, const uint8_t *buffer, uint16_t len) override;

private:
  static const int QUEUE = 8;
  USBHID _hid;
  uint8_t _usage = SIMHUB_HID_USAGE;
  uint8_t _q[QUEUE][SIMHUB_HID_REPORT_LEN];
  uint16_t _qLen[QUEUE];
  volatile uint8_t _head = 0, _tail = 0;
  volatile uint32_t _dropped = 0;
  portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
  void push(uint8_t report_id, const uint8_t *buffer, uint16_t len);
};

extern SimHubLedHid SimHubLeds;

#endif
