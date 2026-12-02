/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CMemoryPool.hpp"
#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static SemaphoreHandle_t intGuard = NULL;

CMemoryPool *CMemoryPool::_instance = 0;

CMemoryPool::CMemoryPool()
{
  intGuard = xSemaphoreCreateMutex();

  EEPROM.begin(sizeof(int) * MAX_MEMORY_INTS);

  memset(_IntMemory, 0x0, sizeof(int) * MAX_MEMORY_INTS);

  for (int i = 0; i < MAX_MEMORY_INTS; i++)
  {
    EEPROM.get(i * sizeof(int), _IntMemory[i]);
  }
}

CMemoryPool *CMemoryPool::Instance()
{
  if (!_instance)
  {
    _instance = new CMemoryPool();
  }
  return _instance;
}

void CMemoryPool::SetData(eIntMemory data, int value)
{
  xSemaphoreTake(intGuard, portMAX_DELAY);
  _IntMemory[data] = value;
  EEPROM.put(data * sizeof(int), value);
  xSemaphoreGive(intGuard);
}

void CMemoryPool::SaveData()
{
  xSemaphoreTake(intGuard, portMAX_DELAY);
  EEPROM.commit();
  xSemaphoreGive(intGuard);
}

void CMemoryPool::Reload()
{
  memset(_IntMemory, 0x0, sizeof(int) * MAX_MEMORY_INTS);

  for (int i = 0; i < MAX_MEMORY_INTS; i++)
  {
    EEPROM.get(i * sizeof(int), _IntMemory[i]);
  }
}

int CMemoryPool::GetData(eIntMemory data)
{
  xSemaphoreTake(intGuard, portMAX_DELAY);
  int tmp = _IntMemory[data];
  xSemaphoreGive(intGuard);
  return tmp;
}