/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef Diagnostics_H
#define Diagnostics_H

// UDS diagnostics of the wheel ESP (ESP32_Library: UDS server, ISO-TP, heartbeat, error memory)
//
//   PC (UDS Tool, SLCAN) -- USB -- Dongle -- ESP-NOW -- WirelessCom -- Diagnostics
//
// device: type 0x06 (RACEWHEEL_ESP), number 1
//   UDS request 0x11440601, response 0x11440641, heartbeat 0x1144F601 (every second)
// Standard DIDs (0x0001 bootloader version, 0x0002 FW version, ...) come from the library,
// own DIDs are in Diagnostics.cpp (UDS_EXPOSE...).
//
// Update: "10 02" -> UDS bootloader (partition factory), which flashes this app to ota_0.
// A new app must confirm itself (ran error-free for CONFIRM_APP_MS), otherwise the
// ESP bootloader discards it on the next start and the UDS bootloader stays reachable.
// The dongle MAC is stored in NVS ("wheel"/"dongleMac") so the bootloader can answer right away.
//
//   Diagnostics diag;
//   diag.Begin(wirelessCom);                       // once at startup
//   if (!diag.Process(msg)) { ... }                // offer every CAN message from the dongle
//   diag.Cyclic();                                 // every 1..10 ms

#include <driver/twai.h>
#include "WirelessCom.hpp"

class CEspDiagNode;
class CWirelessCanBus;

class Diagnostics
{
public:
    void Begin(WirelessCom &wirelessCom);
    // true = the message was for this ESP's diagnostics (do not forward)
    bool Process(const twai_message_t &msg);
    void Cyclic();

private:
    static const uint32_t CONFIRM_APP_MS = 10000;

    void StoreDongleMac();

    WirelessCom *_com = nullptr;
    CWirelessCanBus *_bus = nullptr;
    CEspDiagNode *_node = nullptr;
    uint8_t _storedDongleMac[6] = {0};
    bool _appConfirmed = false;
};

#endif
