/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C4BitEncoder_h
#define C4BitEncoder_h

#include "Arduino.h"

class C4BitEncoder
{
public:
  C4BitEncoder(unsigned int minPressTime);
  int Loop(int oldPos, int newPos);

private:
  unsigned long _timeImpulsChanged;
  unsigned int _minPressTime;
  int _currentPosition;
};

#endif