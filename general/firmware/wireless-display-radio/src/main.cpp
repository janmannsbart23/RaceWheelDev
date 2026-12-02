/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * WirelessDisplay_Radio - ESP32-C6 radio gateway, see platformio.ini for the architecture.
 *
 * Two independent directions, both CAN frames (RaceWheelCan.h):
 *   - P4 -> here (UART, SLCAN line) -> ESP-NOW: only 0x220 (button mask) is expected from the P4;
 *     this ESP builds 0x221 (state: variant/FW version, no clutch) itself and re-sends both on the
 *     same schedule a real wheel uses (RwRadioThrottle), so the dongle's HID timeout never trips.
 *   - ESP-NOW -> here -> P4 (UART, SLCAN line): every other frame (telemetry 0x201-0x20D etc.) is
 *     passed straight through; the P4 decides what to do with it.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <Lib/Bussystems/Wireless/EspNowCanBus.hpp>
#include "RaceWheelCan.h"
#include "RwRadioThrottle.h"
#include "RwSlcan.h"

#define FW_VERSION_MAJOR 1
#define FW_VERSION_MINOR 0
#define FW_VERSION_BUGFIX 0

// RW_DID_WHEEL_VARIANT (RaceWheelCan.h): 1 BasicGT3, 2 AdvancedGT3, 3 AdvancedDisplay, 4 this device
#define WHEEL_VARIANT_WIRELESS_DISPLAY 4

#ifndef ESPNOW_TX_POWER
#define ESPNOW_TX_POWER WIFI_POWER_19_5dBm
#endif

#define UART_LINK_BAUD 230400      // CN5 (U0TXD/U0RXD) to two free P4 GPIOs
// Read from the vendor schematic (5-Schematic/5_ESP32-C6.png): TXD0/RXD0 share their net with the
// hosted-SDIO lines SD2_D3/SD2_D2, which the ESPHome config (esp-display-panel.yaml) assigns to
// GPIO17/GPIO16. Not used for SDIO here (this firmware replaces the hosted link), so they are free,
// but double-check against your actual board/schematic before relying on this - if the link does not
// come up, try swapping or probing CN5 pins 3/4 with a multimeter against the C6 module's own pinout.
#ifndef LINK_UART_RX_PIN
#define LINK_UART_RX_PIN 16 // C6 RXD0 / CN5 pin 4
#endif
#ifndef LINK_UART_TX_PIN
#define LINK_UART_TX_PIN 17 // C6 TXD0 / CN5 pin 3
#endif
#define RADIO_POLL_MS 10
#define RADIO_BUTTONS_REFRESH_MS 100 // 0x220 without change (dongle releases all buttons after 200 ms)
#define RADIO_STATE_REFRESH_MS 1000  // 0x221 without change (variant/version)
#define DONGLE_LOST_MS 5000          // the dongle sends 0x222 every 500 ms; relearn if that stops

static HardwareSerial LinkUart(0);
static EspNowCanBus s_espNowCan(32);
static RwRadioThrottle<2> s_radioTx;
static uint64_t s_buttonMask = 0;

// ------------------------------------------------------------------ UART link to the P4 (SLCAN lines)
static char s_lineBuf[RW_SLCAN_MAX_LINE + 1];
static size_t s_lineLen = 0;

static void HandleLinkLine(const char *line, size_t len)
{
    RwCanFrame f;
    if (!RwSlcanParse(line, len, &f))
    {
        return;
    }
    if (!f.ext && f.id == RW_CAN_HID_BUTTONS)
    {
        uint64_t mask = 0;
        for (int i = 0; i < 8 && i < f.dlc; i++)
        {
            mask |= (uint64_t)f.data[i] << (8 * i);
        }
        s_buttonMask = mask;
    }
    // other lines from the P4 (future use) are ignored for now
}

static void PollLinkUart()
{
    while (LinkUart.available())
    {
        char c = (char)LinkUart.read();
        if (c == '\r' || c == '\n')
        {
            if (s_lineLen > 0)
            {
                HandleLinkLine(s_lineBuf, s_lineLen);
            }
            s_lineLen = 0;
            continue;
        }
        if (s_lineLen < RW_SLCAN_MAX_LINE)
        {
            s_lineBuf[s_lineLen++] = c;
        }
        else
        {
            s_lineLen = 0; // overflow: drop the line
        }
    }
}

static void ForwardToP4(const twai_message_t &msg)
{
    RwCanFrame f;
    RwCanFrameInit(&f, msg.identifier, msg.data, msg.data_length_code);
    f.ext = msg.extd;
    char line[RW_SLCAN_MAX_LINE];
    size_t n = RwSlcanFormat(&f, line);
    LinkUart.write((const uint8_t *)line, n);
}

// ------------------------------------------------------------------ ESP-NOW (dongle learning + HID out)
static void PollEspNow()
{
    // learned dongle no longer reports (off/replaced): accept from everyone again
    if (s_espNowCan.hasPeer() && (uint32_t)(millis() - s_espNowCan.getLastRxTime()) > DONGLE_LOST_MS)
    {
        s_espNowCan.clearPeer();
    }

    twai_message_t rx;
    uint8_t mac[6];
    while (s_espNowCan.receiveMessage(rx, mac))
    {
        if (!s_espNowCan.hasPeer() && !rx.extd && !rx.rtr && rx.identifier == RW_CAN_DONGLE_STATUS)
        {
            s_espNowCan.setPeer(mac);
        }
        if (rx.extd || rx.rtr || (rx.identifier != RW_CAN_HID_BUTTONS && rx.identifier != RW_CAN_HID_STATE))
        {
            ForwardToP4(rx); // telemetry, LED config, diagnostics, ... - let the P4 sort it out
        }
    }
}

static void SendHidFrames(uint32_t now)
{
    twai_message_t buttons = {};
    buttons.identifier = RW_CAN_HID_BUTTONS;
    buttons.data_length_code = 8;
    for (int i = 0; i < 8; i++)
    {
        buttons.data[i] = (uint8_t)(s_buttonMask >> (8 * i));
    }
    if (s_radioTx.Due(0, buttons.data, 8, now, RADIO_BUTTONS_REFRESH_MS) && s_espNowCan.sendMessage(buttons))
    {
        s_radioTx.Sent(0, buttons.data, 8, now);
    }

    twai_message_t state = {};
    state.identifier = RW_CAN_HID_STATE;
    state.data_length_code = 8;
    state.data[6] = WHEEL_VARIANT_WIRELESS_DISPLAY; // RwHidState::variant
    state.data[7] = 0;
    if (s_radioTx.Due(1, state.data, 8, now, RADIO_STATE_REFRESH_MS) && s_espNowCan.sendMessage(state))
    {
        s_radioTx.Sent(1, state.data, 8, now);
    }
}

void setup()
{
    LinkUart.begin(UART_LINK_BAUD, SERIAL_8N1, LINK_UART_RX_PIN, LINK_UART_TX_PIN);

    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(ESPNOW_TX_POWER);
    s_espNowCan.setPeerMode(ePeerMode::FIXED); // broadcast until the dongle's 0x222 sets the peer
    s_espNowCan.initialize();
}

void loop()
{
    PollLinkUart();
    PollEspNow();
    SendHidFrames(millis());
    vTaskDelay(pdMS_TO_TICKS(RADIO_POLL_MS));
}
