/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef CImpulsEncoder_h
#define CImpulsEncoder_h

#include "Arduino.h"

namespace eEncoderImpuls
{
  enum eEncoderImpuls
  {
    NONE,
    LEFT,
    RIGHT
  };
}

class CImpulsEncoder
{
public:
  CImpulsEncoder(unsigned int minPressTime);
  eEncoderImpuls::eEncoderImpuls Loop(int newPos);
  eEncoderImpuls::eEncoderImpuls GetCurrentImpuls();


private:
  int _oldPos;
  unsigned long _timeImpulsChanged;
  unsigned int _minPressTime;
  eEncoderImpuls::eEncoderImpuls _currentImpuls;
};

#endif