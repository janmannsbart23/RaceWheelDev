/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once
#include <Arduino.h>
#include "ITask.hpp"
#include <ArduinoJson.h>
#include "queue"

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
    bool isInPitLane;    // new field
    float pitSpeedLimit; // new field
} telemetryData_t;

class CWirelessTask : public ITask
{

public:
    CWirelessTask();
    virtual ~CWirelessTask();

    void StartTask();

private:
    void Task();
    static void StartTaskImpl(void *_this);
    void ReadMacAddress();
    void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len);

    static void OnDataRecvStatic(const uint8_t *mac, const uint8_t *incomingData, int len);

    unsigned long _lastTimeUdpDataWasReceived;

    static CWirelessTask *_instance;

    telemetryData_t telemetryData;
};
