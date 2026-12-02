/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * WirelessDisplay_C6Flasher - see platformio.ini. Serial protocol (to tools/flash_c6.py), all over
 * the normal USB/CH340 port (same one used to flash/monitor the P4 itself):
 *
 *   P4 prints status lines (free text, lines starting with "ERR " are failures) and finally
 *   "READY\n" once the ESP-Hosted link to the C6 is up.
 *   PC sends: 4 bytes little-endian = total firmware size, then that many bytes of firmware.bin in
 *   chunks of at most CHUNK_SIZE. After each chunk the P4 sends one byte 'K' (ok) or 'E' (write
 *   failed, abort) - the PC waits for it before sending the next chunk (simple stop-and-wait).
 *   After the last chunk: P4 prints "END <ok/fail>\n", then waits for a single byte from the PC:
 *   'A' = activate (reboots the C6 into the new firmware), anything else = abort without activating.
 */
#include <Arduino.h>
#include "esp32-hal-hosted.h"
extern "C" {
#include "esp_hosted_ota.h" // lacks its own extern "C" guard
}
#include "esp_err.h"
#include "esp_log.h"

// ESP-Hosted SDIO pins of this board (vendor's esp-display-panel.yaml / schematic) - the same ones
// WirelessDisplay_Radio's firmware does NOT use, since it talks to the C6 over UART (CN5) instead.
#define HOSTED_SDIO_CLK 18
#define HOSTED_SDIO_CMD 19
#define HOSTED_SDIO_D0 14
#define HOSTED_SDIO_D1 15
#define HOSTED_SDIO_D2 16
#define HOSTED_SDIO_D3 17
#define HOSTED_SDIO_RESET 54

#define CHUNK_SIZE 1400
#define SERIAL_BAUD 460800
#define BYTE_TIMEOUT_MS 5000 // a stalled PC side aborts rather than hanging forever

static bool ReadExact(uint8_t *buf, size_t len)
{
    size_t got = 0;
    uint32_t start = millis();
    while (got < len)
    {
        int n = Serial.available();
        if (n > 0)
        {
            int r = Serial.readBytes((char *)buf + got, (size_t)n < (len - got) ? (size_t)n : (len - got));
            got += r;
            start = millis();
        }
        else if (millis() - start > BYTE_TIMEOUT_MS)
        {
            return false;
        }
    }
    return true;
}

void setup()
{
    Serial.setRxBufferSize(16384); // must be called before begin(); default (256) is too small for 1400-byte chunk bursts
    Serial.begin(SERIAL_BAUD);
    delay(300);
    esp_log_level_set("*", ESP_LOG_VERBOSE);
    Serial.println("WirelessDisplay_C6Flasher");

    if (!hostedSetPins(HOSTED_SDIO_CLK, HOSTED_SDIO_CMD, HOSTED_SDIO_D0, HOSTED_SDIO_D1, HOSTED_SDIO_D2, HOSTED_SDIO_D3, HOSTED_SDIO_RESET))
    {
        Serial.println("ERR hostedSetPins failed");
        return;
    }
    if (!hostedInitWiFi())
    {
        Serial.println("ERR hostedInitWiFi failed - is the C6 still running its original ESP-Hosted firmware?");
        return;
    }
    uint32_t maj, min_, pat;
    hostedGetSlaveVersion(&maj, &min_, &pat);
    Serial.printf("C6 slave firmware currently: %u.%u.%u\n", (unsigned)maj, (unsigned)min_, (unsigned)pat);
    Serial.println("READY");

    delay(50); // let any reset-pulse line noise arrive, then...
    while (Serial.available())
    {
        Serial.read(); // ...discard it, so the size header below cannot be misaligned by a stray byte
    }

    uint8_t sizeBuf[4];
    if (!ReadExact(sizeBuf, 4))
    {
        Serial.println("ERR timeout waiting for size header");
        return;
    }
    uint32_t total = (uint32_t)sizeBuf[0] | ((uint32_t)sizeBuf[1] << 8) | ((uint32_t)sizeBuf[2] << 16) | ((uint32_t)sizeBuf[3] << 24);
    Serial.printf("Expecting %lu bytes\n", (unsigned long)total);

    esp_err_t err = esp_hosted_slave_ota_begin();
    Serial.printf("esp_hosted_slave_ota_begin -> %s\n", esp_err_to_name(err));
    if (err != ESP_OK)
    {
        Serial.println("ERR hostedBeginUpdate failed");
        return;
    }

    static uint8_t chunk[CHUNK_SIZE];
    uint32_t received = 0;
    bool ok = true;
    while (received < total && ok)
    {
        uint32_t n = total - received;
        if (n > CHUNK_SIZE)
        {
            n = CHUNK_SIZE;
        }
        if (!ReadExact(chunk, n))
        {
            Serial.println("ERR timeout waiting for data chunk");
            ok = false;
            break;
        }
        err = esp_hosted_slave_ota_write(chunk, n);
        ok = (err == ESP_OK);
        if (!ok)
        {
            Serial.printf("\nesp_hosted_slave_ota_write -> %s (at byte %lu, n=%lu)\n", esp_err_to_name(err), (unsigned long)received, (unsigned long)n);
        }
        Serial.write(ok ? 0x06 : 0x15); // ACK/NAK (control bytes, not letters - debug text may contain 'K'/'E')
        received += n;
    }

    if (ok && received == total)
    {
        err = esp_hosted_slave_ota_end();
        ok = (err == ESP_OK);
        Serial.printf("esp_hosted_slave_ota_end -> %s\n", esp_err_to_name(err));
        Serial.printf("END %s\n", ok ? "ok" : "fail");
    }
    else
    {
        Serial.println("END fail");
    }

    if (ok)
    {
        Serial.println("Send 'A' to activate (reboots the C6 into the new firmware), anything else to abort.");
        uint8_t confirm = 0;
        if (ReadExact(&confirm, 1) && confirm == 'A')
        {
            bool activated = hostedActivateUpdate();
            Serial.printf("ACTIVATE %s\n", activated ? "ok" : "fail");
        }
        else
        {
            Serial.println("ACTIVATE skipped");
        }
    }
}

void loop()
{
    delay(1000);
}
