/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CWirelessTask.hpp"
#include <Arduino.h>

#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include "CDataPool.hpp"
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

#define DATA_TIMEOUT 4000

#define HOSTNAME "RaceWheel"

CWirelessTask *CWirelessTask::_instance = nullptr;

CWirelessTask::CWirelessTask()
{
    _lastTimeUdpDataWasReceived = 0;

    _instance = this;
}

CWirelessTask::~CWirelessTask()
{
}

void CWirelessTask::StartTask()
{
    xTaskCreatePinnedToCore(this->StartTaskImpl, "wifi", 12288, this, 1, NULL, 0);
}

void CWirelessTask::ReadMacAddress()
{
    uint8_t baseMac[6];
    esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
    if (ret == ESP_OK)
    {
        // Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
        //               baseMac[0], baseMac[1], baseMac[2],
        //               baseMac[3], baseMac[4], baseMac[5]);

        CDataPool::Instance()->SetData(MAC_1, baseMac[0]);
        CDataPool::Instance()->SetData(MAC_2, baseMac[1]);
        CDataPool::Instance()->SetData(MAC_3, baseMac[2]);
        CDataPool::Instance()->SetData(MAC_4, baseMac[3]);
        CDataPool::Instance()->SetData(MAC_5, baseMac[4]);
        CDataPool::Instance()->SetData(MAC_6, baseMac[5]);
    }
    else
    {
        Serial.println("Failed to read MAC address");
    }
}

// callback handling received data
void CWirelessTask::OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    memcpy(&telemetryData, incomingData, sizeof(telemetryData));

    CDataPool::Instance()->SetData(RPM, telemetryData.rpm);
    CDataPool::Instance()->SetData(GEAR, telemetryData.gear[0]);
    CDataPool::Instance()->SetData(SPEED, telemetryData.speed);
    CDataPool::Instance()->SetData(LIMITER, telemetryData.limiter);
    CDataPool::Instance()->SetData(FLAG_BLACK, telemetryData.f_black);
    CDataPool::Instance()->SetData(FLAG_BLUE, telemetryData.f_blue);
    CDataPool::Instance()->SetData(FLAG_CHECKERED, telemetryData.f_checkered);
    CDataPool::Instance()->SetData(FLAG_GREEN, telemetryData.f_green);
    CDataPool::Instance()->SetData(FLAG_WHITE, telemetryData.f_white);
    CDataPool::Instance()->SetData(FLAG_YELLOW, telemetryData.f_yellow);
    CDataPool::Instance()->SetData(TC_ACTIVE, telemetryData.tcActive);
    CDataPool::Instance()->SetData(TC_LEVEL, telemetryData.tcLevel);
    CDataPool::Instance()->SetData(ABS_ACTIVE, telemetryData.absActive);
    CDataPool::Instance()->SetData(ABS_LEVEL, telemetryData.absLevel);
    CDataPool::Instance()->SetData(IS_WS_CONNECTED, true);
    CDataPool::Instance()->SetData(ESP_NOW_MSG_CNT, CDataPool::Instance()->GetData(ESP_NOW_MSG_CNT) + 1);
    _lastTimeUdpDataWasReceived = millis();
}

// static callback function
void CWirelessTask::OnDataRecvStatic(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    if (_instance != nullptr)
    {
        _instance->OnDataRecv(mac, incomingData, len); // forward to the instance
    }
}

void CWirelessTask::Task()
{

    // Initialisiere Wi-Fi und ESP-NOW
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW init failed");
        return;
    }

    // register the receive callback
    esp_now_register_recv_cb(OnDataRecvStatic);

    bool initDone = false;

    while (1)
    {

        if (CDataPool::Instance()->GetData(IS_FW_UPDATE_MODE_ACTIVE))
        {
            // FW update mode
            esp_now_deinit();
            Serial.println("Starte Access Point...");
            WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD);

            // set the hostname for the access point
            WiFi.softAPsetHostname(HOSTNAME);

            Serial.print("Access Point IP-Adresse: ");
            Serial.println(WiFi.softAPIP());
            WiFi.printDiag(Serial);

            ArduinoOTA.setHostname("Racewheel");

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

            while (CDataPool::Instance()->GetData(IS_FW_UPDATE_MODE_ACTIVE))
            {
                ArduinoOTA.handle();
                vTaskDelay(200 / portTICK_PERIOD_MS);
                taskYIELD();
            }
        }
        else
        {
            // No fw update
            WiFi.softAPdisconnect(true);
            delay(1000);
            //  Initialisiere Wi-Fi und ESP-NOW
            WiFi.mode(WIFI_STA);
            if (esp_now_init() != ESP_OK)
            {
                Serial.println("ESP-NOW init failed");
                return;
            }

            // register the receive callback
            esp_now_register_recv_cb(OnDataRecvStatic);

            while (!CDataPool::Instance()->GetData(IS_FW_UPDATE_MODE_ACTIVE))
            {
                ReadMacAddress();
                if ((millis() - _lastTimeUdpDataWasReceived) > DATA_TIMEOUT)
                {
                    CDataPool::Instance()->SetData(IS_WS_CONNECTED, false);
                }
                vTaskDelay(200 / portTICK_PERIOD_MS);
                taskYIELD();
            }
        }
    }
}

void CWirelessTask::StartTaskImpl(void *_this)
{
    static_cast<CWirelessTask *>(_this)->Task();
}