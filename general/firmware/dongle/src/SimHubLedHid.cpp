/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "SimHubLedHid.hpp"

static const uint8_t _desc[] = {
    0x06, 0x00, 0xFF,       // Usage Page (Vendor 0xFF00)
    0x09, SIMHUB_HID_USAGE, // usage (set per wheel in _onGetDescriptor, byte 4)
    0xA1, 0x01,             // Collection (Application)
    0x85, SIMHUB_HID_REPORT_ID, //   Report ID (0x68)
    0x09, 0x02,             //   Usage (0x02)
    0x15, 0x00,             //   Logical Minimum (0)
    0x26, 0xFF, 0x00,       //   Logical Maximum (255)
    0x75, 0x08,             //   Report Size (8)
    0x95, SIMHUB_HID_REPORT_LEN, // Report Count (63) -> 64 bytes with report ID
    0x91, 0x02,             //   Output (Data,Var,Abs)
    0xC0,                   // End Collection
};

SimHubLedHid SimHubLeds;

SimHubLedHid::SimHubLedHid()
{
  static bool added = false;
  if (!added)
  {
    added = true;
    _hid.addDevice(this, sizeof(_desc));
  }
}

uint16_t SimHubLedHid::_onGetDescriptor(uint8_t *buffer)
{
  memcpy(buffer, _desc, sizeof(_desc));
  buffer[4] = _usage; // usage of the application collection
  return sizeof(_desc);
}

void SimHubLedHid::push(uint8_t report_id, const uint8_t *buffer, uint16_t len)
{
  if (report_id != SIMHUB_HID_REPORT_ID || len == 0)
  {
    return;
  }
  if (len == SIMHUB_HID_REPORT_LEN + 1 && buffer[0] == SIMHUB_HID_REPORT_ID)
  {
    buffer++; // report ID still in front (depends on the path through TinyUSB)
    len--;
  }
  if (len > SIMHUB_HID_REPORT_LEN)
  {
    len = SIMHUB_HID_REPORT_LEN;
  }
  portENTER_CRITICAL(&_mux);
  uint8_t next = (uint8_t)((_head + 1) % QUEUE);
  if (next == _tail)
  {
    _tail = (uint8_t)((_tail + 1) % QUEUE); // loop() cannot keep up: drop the oldest report
    _dropped = _dropped + 1;
  }
  memcpy(_q[_head], buffer, len);
  _qLen[_head] = len;
  _head = next;
  portEXIT_CRITICAL(&_mux);
}

// interrupt OUT endpoint (WriteFile)
void SimHubLedHid::_onOutput(uint8_t report_id, const uint8_t *buffer, uint16_t len)
{
  push(report_id, buffer, len);
}

// SET_REPORT via the control endpoint (HidD_SetOutputReport): the core passes output reports
// with a report ID on as "feature"
void SimHubLedHid::_onSetFeature(uint8_t report_id, const uint8_t *buffer, uint16_t len)
{
  push(report_id, buffer, len);
}

bool SimHubLedHid::take(uint8_t out[SIMHUB_HID_REPORT_LEN], uint16_t &len)
{
  bool ok = false;
  portENTER_CRITICAL(&_mux);
  if (_tail != _head)
  {
    len = _qLen[_tail];
    memcpy(out, _q[_tail], len);
    _tail = (uint8_t)((_tail + 1) % QUEUE);
    ok = true;
  }
  portEXIT_CRITICAL(&_mux);
  return ok;
}
