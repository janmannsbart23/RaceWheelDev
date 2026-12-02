/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_MEMORYPOOL_HPP
#define C_MEMORYPOOL_HPP

#include <EEPROM.h>

#define MAX_MEMORY_INTS lastIntMemory

enum eIntMemory
{
  BOOTCOUNTER,
  ROTARY_ENCODER_DOWN_LEFT_COLOR,
  ROTARY_ENCODER_DOWN_RIGHT_COLOR,
  JOYSTICK_LEFT_COLOR,
  JOYSTICK_RIGHT_COLOR,
  INPUT_BRIGHTNESS,
  lastIntMemory
};

class CMemoryPool
{
public:
  static CMemoryPool *Instance();

  void SetData(eIntMemory data, int value);
  int GetData(eIntMemory data);
  void SaveData();
  void Reload();


private:
  CMemoryPool();

  static CMemoryPool *_instance;

  unsigned int _IntMemory[MAX_MEMORY_INTS];

};

#endif
