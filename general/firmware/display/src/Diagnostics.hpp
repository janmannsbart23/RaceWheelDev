/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Diagnostics.hpp - UDS diagnostics and flashing of the display over the wheel CAN (ESP32_Library)
 *
 *   PC (UDS tool / SimHub plugin, SLCAN) -- USB -- dongle -- ESP-NOW -- wheel ESP -- CAN -- display
 *
 * The wheel ESP forwards all 0x1144xxxx frames between radio and CAN (as for the STM32),
 * nothing needs to be configured on the display for this.
 *
 * device: type 0x08 (RW_DEVICE_TYPE_DISPLAY), number 1
 *   UDS request 0x11440801, response 0x11440841, heartbeat 0x1144F801 (every second)
 * Update: "10 02" -> restart into the UDS bootloader (partition factory, ESP32_Library/UdsBootloader,
 * env racewheel_display), which flashes firmware.bin to ota_0. A new app must confirm itself within
 * CONFIRM_APP_MS, otherwise the ESP bootloader discards it and the UDS bootloader starts.
 */
#pragma once

#include <stdint.h>

class CCanTwai;

namespace Diagnostics {

/* Start CAN (TWAI, normal with ACK) and create the UDS node. false = CAN does not start */
bool Begin(int txPin, int rxPin);

/* Cyclic from the CAN task (every 1..5 ms): fetch frames, UDS/heartbeat, pass on telemetry */
void Cyclic(uint32_t nowMs);

CCanTwai &Can();

} // namespace Diagnostics
