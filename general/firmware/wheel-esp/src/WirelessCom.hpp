/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef WirelessCom_H
#define WirelessCom_H

#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <esp_wifi.h>
#include <driver/twai.h>
#include <freertos/FreeRTOS.h>
#include <Lib/Bussystems/Wireless/EspNowCanBus.hpp>

// Learn the dongle MAC (platformio.ini: -DWHEEL_LEARN_DONGLE=1, default):
// Until a dongle is known, messages are accepted from everyone and sent as broadcast. The first
// sender of a dongle status message (0x222) becomes the peer: after that unicast with
// receive confirmation (the radio chip retries itself) and only messages from this dongle.
// If nothing arrives for WHEEL_DONGLE_LOST_MS (dongle off/replaced), it learns again.
// 0 = broadcast in both directions as before.
#ifndef WHEEL_LEARN_DONGLE
#define WHEEL_LEARN_DONGLE 1
#endif
#ifndef WHEEL_DONGLE_LOST_MS
#define WHEEL_DONGLE_LOST_MS 5000 // the dongle sends 0x222 every 500 ms
#endif
#define WHEEL_DONGLE_STATUS_ID 0x222

typedef struct
{
    int rpm;
    int speed;
    bool limiter;
    char gear[2];
    int f_black;
    int f_blue;
    int f_checkered;
    int f_green;
    int f_white;
    int f_yellow;
    int absActive;
    int absLevel;
    int tcActive;
    int tcLevel;
    int bbalLevel;
    float tireFLpres;
    float tireFRpres;
    float tireRLpres;
    float tireRRpres;
    float brakeFLtmp;
    float brakeFRtmp;
    float brakeRLtmp;
    float brakeRRtmp;
 //   float tireWearFL;
 //   float tireWearFR;
 //   float tireWearRL;
 //   float tireWearRR;
    float fuelRemainingLaps;
    float fuelLiters;
    int position;
    int lap;
    float timeDelta;
    int engineMap;
    int brakePres;
    int throtPres;
    float timeLastLap;
    float timeFastestLap;
    float rpmAbs;
    float airTemp;
    float roadTemp;
    bool isInPitLane;
    float pitSpeedLimit;
} telemetryData_t;

namespace eWirelessComMode
{
    enum eWirelessComMode
    {
        ESP_NOW,
        WIFI,
        NONE,
    };
}

// Radio to the dongle: ESP-NOW (CAN messages as SLCAN lines, EspNowCanBus from ESP32_Library,
// broadcast) or Wi-Fi access point for ArduinoOTA.
// Telemetry 0x201..0x208 from the PC is cached when fetched (ReceiveCanMessage) and
// read with GetTelemetryFrame; ReceiveCanMessage returns all other messages.
class WirelessCom
{
private:
    EspNowCanBus _espNowCan;
    unsigned long _lastTimeEspDataWasReceived = 0;
    unsigned long _espNowMsgCnt = 0;
    uint8_t _baseMac[6] = {0};
    eWirelessComMode::eWirelessComMode _currentMode = eWirelessComMode::NONE;

    // Telemetry 0x201..0x208 from the PC: latest state per message (byte format as on CAN)
    uint8_t _telemetry[8][8] = {{0}}; // 0x201..0x208
    portMUX_TYPE _telemetryLock = portMUX_INITIALIZER_UNLOCKED;

    // Dongle MAC: sender of the last message (for the UDS bootloader in NVS)
    uint8_t _dongleMac[6] = {0};
    bool _hasDongleMac = false;

public:
    WirelessCom(); // Konstruktor
    void Initialize(eWirelessComMode::eWirelessComMode startMode);
    bool GetEspNowMsgCnt();
    // true = telemetry from the PC received within the last timeout ms
    bool IsEspNowConnected(int timeout);
    // true = anything received from the dongle within the last timeout ms (alive signal 0x222 every 500 ms,
    // also without SimHub) - radio link independent of telemetry
    bool IsDongleConnected(uint32_t timeout);
    // Copy telemetry message 0x201..0x208 (latest state, otherwise zeros) to data
    static const uint32_t TELEMETRY_FIRST_ID = 0x201;
    static const uint32_t TELEMETRY_FRAMES = 8; // 0x201..0x208
    void GetTelemetryFrame(uint32_t id, uint8_t data[8]);
    // next other CAN message from the dongle; false = none available.
    // Call regularly (every few ms), otherwise telemetry stalls too.
    bool ReceiveCanMessage(twai_message_t &msg);
    unsigned long GetLastTimeEspDataWasReceived();
    void ReadMacAddress();
    bool ChangeMode(eWirelessComMode::eWirelessComMode targetMode);
    void Loop();

    // Fetch a binary packet from the dongle (e.g. LED data, EspNowLedFrame.hpp). buf at least
    // EspNowCanBus::MAX_PACKET bytes. false = none available
    bool ReceivePacket(uint8_t *buf, size_t &len);

    // Send a CAN message via ESP-NOW (broadcast or to the learned dongle). Only in
    // ESP_NOW mode. true = sent
    bool SendCanMessage(const twai_message_t &msg);

    // true = dongle learned (unicast), see WHEEL_LEARN_DONGLE
    bool HasLearnedDongle() const { return _espNowCan.hasPeer(); }

    bool HasDongleMac() { return _hasDongleMac; }
    const uint8_t *GetDongleMac() { return _dongleMac; }
    EspNowCanBus &GetEspNowCan() { return _espNowCan; } // Counters (diagnostics)
};

#endif
