/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "WirelessCom.hpp"
#include <Arduino.h>

// EspNowCanBus: queue for 128 messages (flashing the STM: long CF sequences), broadcast
WirelessCom::WirelessCom()
    : _espNowCan(128)
{
    _currentMode = eWirelessComMode::NONE;
}

void WirelessCom::Initialize(eWirelessComMode::eWirelessComMode startMode)
{
    ChangeMode(startMode);
}

bool WirelessCom::ReceiveCanMessage(twai_message_t &msg)
{
#if WHEEL_LEARN_DONGLE
    // learned dongle no longer reports (off/replaced): accept from everyone again
    if (_espNowCan.hasPeer() && (uint32_t)(millis() - _espNowCan.getLastRxTime()) > WHEEL_DONGLE_LOST_MS)
    {
        _espNowCan.clearPeer();
        Serial.println("Dongle lost - relearning");
    }
#endif
    uint8_t mac[6];
    while (_espNowCan.receiveMessage(msg, mac))
    {
        // remember the sender (dongle MAC for the UDS bootloader)
        memcpy(_dongleMac, mac, 6);
        _hasDongleMac = true;

#if WHEEL_LEARN_DONGLE
        // recognise the dongle by its status message (other wheels do not send it)
        if (!_espNowCan.hasPeer() && !msg.extd && msg.identifier == WHEEL_DONGLE_STATUS_ID)
        {
            _espNowCan.setPeer(mac);
            Serial.printf("Dongle learned: %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        }
#endif

        if (!msg.extd && !msg.rtr && msg.identifier >= TELEMETRY_FIRST_ID && msg.identifier < TELEMETRY_FIRST_ID + TELEMETRY_FRAMES)
        {
            // telemetry from the PC: remember it, TASK_CANTx sends it cyclically to the STM32
            portENTER_CRITICAL(&_telemetryLock);
            memset(_telemetry[msg.identifier - TELEMETRY_FIRST_ID], 0, 8);
            memcpy(_telemetry[msg.identifier - TELEMETRY_FIRST_ID], msg.data, msg.data_length_code);
            portEXIT_CRITICAL(&_telemetryLock);
            _espNowMsgCnt++;
            _lastTimeEspDataWasReceived = millis();
            continue;
        }
        return true;
    }
    return false;
}

void WirelessCom::GetTelemetryFrame(uint32_t id, uint8_t data[8])
{
    if (id < TELEMETRY_FIRST_ID || id >= TELEMETRY_FIRST_ID + TELEMETRY_FRAMES)
    {
        memset(data, 0, 8);
        return;
    }
    portENTER_CRITICAL(&_telemetryLock);
    memcpy(data, _telemetry[id - TELEMETRY_FIRST_ID], 8);
    portEXIT_CRITICAL(&_telemetryLock);
}

bool WirelessCom::ReceivePacket(uint8_t *buf, size_t &len)
{
    return _espNowCan.receivePacket(buf, len);
}

bool WirelessCom::SendCanMessage(const twai_message_t &msg)
{
    if (_currentMode != eWirelessComMode::ESP_NOW)
    {
        return false;
    }
    return _espNowCan.sendMessage(msg);
}

bool WirelessCom::GetEspNowMsgCnt()
{
    return _espNowMsgCnt;
}

bool WirelessCom::IsEspNowConnected(int timeout)
{
    if (millis() - _lastTimeEspDataWasReceived > timeout)
    {
        return false;
    }
    else
    {
        return true;
    }
}

bool WirelessCom::IsDongleConnected(uint32_t timeout)
{
    uint32_t last = _espNowCan.getLastRxTime(); // 0 = nothing received yet
    return last != 0 && (uint32_t)(millis() - last) <= timeout;
}

unsigned long WirelessCom::GetLastTimeEspDataWasReceived()
{
    return _lastTimeEspDataWasReceived;
}

void WirelessCom::ReadMacAddress()
{

    esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, _baseMac);
    if (ret == ESP_OK)
    {
        // Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
        //               baseMac[0], baseMac[1], baseMac[2],
        //               baseMac[3], baseMac[4], baseMac[5]);
    }
    else
    {
        Serial.println("Failed to read MAC address");
    }
}

bool WirelessCom::ChangeMode(eWirelessComMode::eWirelessComMode targetMode)
{

    if (targetMode == _currentMode)
    {

        return true; // Already in the target mode
    }

    if (targetMode == eWirelessComMode::ESP_NOW)
    {

        // stop wifi (only if Wi-Fi is already running, e.g. access point for OTA before;
        // otherwise core 3.x reports ESP_ERR_WIFI_NOT_INIT)
        if (WiFi.getMode() != WIFI_MODE_NULL)
        {
            WiFi.disconnect();
            WiFi.mode(WIFI_OFF);
            delay(1000); // Wait for Wi-Fi to turn off
        }

        // initialise Wi-Fi and ESP-NOW
        WiFi.mode(WIFI_STA);
#if WHEEL_LEARN_DONGLE
        // FIXED without a peer = like broadcast; ReceiveCanMessage (0x222) sets the peer
        _espNowCan.setPeerMode(ePeerMode::FIXED);
#endif
        if (!_espNowCan.initialize())
        {
            Serial.println("ESP-NOW init failed");
            return false;
        }

        // read the MAC directly from the Wi-Fi driver: WiFi.macAddress() in core 3.x returns
        // 00:00:00:00:00:00 right after start
        ReadMacAddress();
        Serial.printf("ESP32 MAC address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                      _baseMac[0], _baseMac[1], _baseMac[2], _baseMac[3], _baseMac[4], _baseMac[5]);

        _currentMode = eWirelessComMode::ESP_NOW;
        return true;
    }
    else if (targetMode == eWirelessComMode::WIFI)
    {

        // stop espnow
        _espNowCan.deinitialize();

        delay(1000); // Wait for ESP-NOW to turn off
        WiFi.mode(WIFI_AP);
        // Serial.println("Starting access point...");
        WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD);

        // set the hostname for the access point
        WiFi.softAPsetHostname(DEVICE_NAME);

        // Serial.print("Access point IP address: ");

        ArduinoOTA.setHostname(DEVICE_NAME);

        // No authentication by default
        ArduinoOTA.setPassword(OTA_PASSWORD);

        ArduinoOTA
            .onStart([]()
                     {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH) {
        type = "sketch";
      } else {  // U_SPIFFS
        type = "filesystem";
      }

      // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
      Serial.println("Start updating " + type); })
            .onEnd([]()
                   { Serial.println("\nEnd"); })
            .onProgress([](unsigned int progress, unsigned int total)
                        { Serial.printf("Progress: %u%%\r", (progress / (total / 100))); })
            .onError([](ota_error_t error)
                     {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) {
        Serial.println("Auth Failed");
      } else if (error == OTA_BEGIN_ERROR) {
        Serial.println("Begin Failed");
      } else if (error == OTA_CONNECT_ERROR) {
        Serial.println("Connect Failed");
      } else if (error == OTA_RECEIVE_ERROR) {
        Serial.println("Receive Failed");
      } else if (error == OTA_END_ERROR) {
        Serial.println("End Failed");
      } });

        ArduinoOTA.begin();

        _currentMode = eWirelessComMode::WIFI;
    }
    else
    {

        return false;
    }
    return false;
}

void WirelessCom::Loop()
{

    switch (_currentMode)
    {
    case eWirelessComMode::ESP_NOW:

        break;
    case eWirelessComMode::WIFI:
        ArduinoOTA.handle();
        break;
    }
}
