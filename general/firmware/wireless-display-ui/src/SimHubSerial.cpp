/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */
#include "SimHubSerial.hpp"

#ifndef WDW_DEVICE_NAME
#define WDW_DEVICE_NAME "WirelessDisplay"
#endif
#ifndef WDW_DEVICE_BRAND
#define WDW_DEVICE_BRAND "RaceWheel"
#endif
#ifndef WDW_DEVICE_PICTURE_URL
#define WDW_DEVICE_PICTURE_URL ""
#endif

#define VENDOR_MESSAGE_MAX 512 // generous for a few CAN/SLCAN-style lines; adjust if needed

SimHubSerial SimHubLink;

void SimHubSerial::begin(unsigned long baud)
{
    Serial.setRxBufferSize(2048);
    Serial.begin(baud);
}

uint8_t SimHubSerial::ReadByteBlocking()
{
    while (!Serial.available())
    {
        // Must yield here, not busy-spin: this runs in its own task, but a tight loop with no
        // FreeRTOS yield still starves that core's idle task, which trips the task watchdog and
        // reboots the chip - right back into the same wait, so it looks like a permanent crash
        // loop the moment SimHub pauses even briefly mid-frame.
        delay(1);
    }
    return (uint8_t)Serial.read();
}

void SimHubSerial::SkipUntilTerminator()
{
    uint8_t window[3] = {0, 0, 0};
    for (;;)
    {
        window[0] = window[1];
        window[1] = window[2];
        window[2] = ReadByteBlocking();
        if (window[0] == 0xFF && window[1] == 0xFE && window[2] == 0xFD)
        {
            return;
        }
    }
}

void SimHubSerial::HandleVendorMessage()
{
    uint32_t len = ((uint32_t)ReadByteBlocking() << 8) | (uint32_t)ReadByteBlocking();
    static uint8_t buf[VENDOR_MESSAGE_MAX];
    uint32_t n = len > VENDOR_MESSAGE_MAX ? VENDOR_MESSAGE_MAX : len;
    for (uint32_t i = 0; i < n; i++)
    {
        buf[i] = ReadByteBlocking();
    }
    for (uint32_t i = n; i < len; i++)
    {
        ReadByteBlocking(); // drain the rest if it didn't fit
    }
    if (_vendorCb)
    {
        _vendorCb(buf, n);
    }
}

void SimHubSerial::HandleCommand()
{
    if (!strcmp(_command, "proto"))
    {
        Serial.println("SIMHUB_1.4");
    }
    else if (!strcmp(_command, "dname"))
    {
        Serial.println(WDW_DEVICE_NAME);
    }
    else if (!strcmp(_command, "bname"))
    {
        Serial.println(WDW_DEVICE_BRAND);
    }
    else if (!strcmp(_command, "dpict"))
    {
        Serial.println(WDW_DEVICE_PICTURE_URL);
    }
    else if (!strcmp(_command, "ddete"))
    {
        Serial.println(1); // autodetect allowed
    }
    else if (!strcmp(_command, "sdete"))
    {
        Serial.println(0); // no screen/LED relation to declare
    }
    else if (!strcmp(_command, "dtype"))
    {
        Serial.println(0); // DEVICETYPE_UNSPECIFIED
    }
    else if (!strcmp(_command, "ulock"))
    {
        Serial.print(0); // upload protection disabled
        Serial.print(",");
        Serial.println(0);
    }
    else if (!strcmp(_command, "snumb") || !strcmp(_command, "rnumb"))
    {
        Serial.println("WDW-0001"); // fixed - single-instance device for now
    }
    else if (!strcmp(_command, "ledsc") || !strcmp(_command, "matxc") || !strcmp(_command, "fansc") || !strcmp(_command, "motoc"))
    {
        Serial.println(0); // no LEDs, matrix, fans or motors
    }
    else if (!strcmp(_command, "ledsl") || !strcmp(_command, "butdc"))
    {
        Serial.println(""); // empty layout / default colors
    }
    else if (!strcmp(_command, "sleds") || !strcmp(_command, "smatx") || !strcmp(_command, "sfans") || !strcmp(_command, "smoto"))
    {
        SkipUntilTerminator(); // nothing to apply this to, but must still drain the framed payload
    }
    else if (!strcmp(_command, "vendo"))
    {
        HandleVendorMessage();
    }
    else if (!strcmp(_command, "unloc"))
    {
        // upload protection is already disabled - nothing to do
    }
}

void SimHubSerial::poll()
{
    while (Serial.available())
    {
        uint8_t c = (uint8_t)Serial.read();

        if (_headerCount < 6)
        {
            if (c == 0xFF)
            {
                _headerCount++;
            }
            else
            {
                _headerCount = 0;
            }
            continue;
        }

        // header seen - this and the next bytes (unless also 0xFF, which just extends the
        // header) form the 5-character command, matching the reference firmware exactly
        if (c == 0xFF)
        {
            continue;
        }
        _commandLen = 0;
        _command[_commandLen++] = (char)c;
        while (_commandLen < 5)
        {
            _command[_commandLen++] = (char)ReadByteBlocking();
        }
        _command[5] = '\0';

        HandleCommand();
        _headerCount = 0;
    }
}
