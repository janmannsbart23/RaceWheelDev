/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Arduino.h>

#include "CWirelessTask.hpp"
#include "CWheelHandlerTask.hpp"


void setup()
{

  Serial.begin(115200);

  CWirelessTask *wirelessTask = new CWirelessTask();
  wirelessTask->StartTask();
  CWheelHandlerTask *wheelHandlerTask = new CWheelHandlerTask();
  wheelHandlerTask->StartTask();

}


void loop()
{
    vTaskDelay(5000);
    taskYIELD();
}