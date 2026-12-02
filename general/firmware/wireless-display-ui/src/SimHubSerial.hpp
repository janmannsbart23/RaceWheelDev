/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * SimHubSerial.hpp - SimHub's own "Standard Serial protocol" (device side).
 *
 * Reimplemented from SimHub's reference firmware (installed locally at
 * "SimHub\_Addons\Arduino\ProMicroSimhubStandardDriver\protocol.h") rather than SimHub's limited
 * "Custom Serial Device" feature or a C# plugin: SimHub's own Device Definition editor can poll
 * this device (proto/dname/...) and push arbitrary "vendor messages" to it, driven purely by JS
 * formulas in the device definition (Hardware communication tab -> Advanced -> vendor messages) -
 * no plugin code on the PC side. We only implement what our device actually has: no LEDs/matrix/
 * fans/motors, so those always report zero/empty; "vendo" (PC -> device, arbitrary payload) is the
 * one we care about - see WirelessDisplay_UI's main.cpp for what we do with it (feeds the
 * dashboard's telemetry/track map, reusing RwSlcan's line format as the payload content).
 *
 * Runs over the chip's regular UART0 (-> the board's CH340 -> COM port), NOT native USB: this
 * board's P4 native USB-OTG pins turned out not to reach the connector at all (confirmed on real
 * hardware - no device ever enumerates, with or without a replug). That also means no USB HID
 * joystick is possible here, so button presses aren't wired to anything yet (WdwGamepad.hpp is
 * unused for now) - and this protocol now owns the UART, so there is no separate Serial.println
 * debug channel left on this board while it's running.
 */
#ifndef SimHubSerial_H
#define SimHubSerial_H

#include <Arduino.h>

class SimHubSerial
{
public:
    typedef void (*VendorCallback)(const uint8_t *data, size_t len);

    void begin(unsigned long baud = 115200);
    // Call often (e.g. every few ms); parses incoming commands and dispatches
    void poll();
    void setVendorCallback(VendorCallback cb) { _vendorCb = cb; }

private:
    VendorCallback _vendorCb = nullptr;

    // header-detection state (six 0xFF bytes), then a 5-char command
    int _headerCount = 0;
    char _command[6] = {0};
    size_t _commandLen = 0;

    uint8_t ReadByteBlocking();
    void HandleCommand();
    void SkipUntilTerminator(); // sleds/smatx/sfans/smoto payloads we don't act on - still must drain them
    void HandleVendorMessage();
};

extern SimHubSerial SimHubLink;

#endif
