/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef CMPSMode_h
#define CMPSMode_h

#include "Arduino.h"

namespace eSwitchRotaryColor
{
  enum eSwitchRotaryColor
  {
    OFF = 0,
    RED = 1,
    GREEN = 2,
    ORANGE = 3,
    YELLOW = 4,
    PINK = 5,
    MAGENTA = 6,
    BLUE = 7,
    WHITE = 8,
    CYAN = 9,
    BROWN = 10,
    LIME = 11,
    TEAL = 12,
    NAVY = 13,
    SILVER = 14,
    GOLD = 15
  };
}

class CMPSMode
{
public:
  CMPSMode(const char *modeName, bool hasButtonsMapped, int gamepadButtonMinues,
           int gamepadButtonPlus,
           bool drawInactiveScreen, eSwitchRotaryColor::eSwitchRotaryColor color, bool hasCustomFunction, bool hasSetBothColor,  bool hasPrintModeName);

  const char *GetModeName()
  {
    return _modeName;
  };

  bool GetHasButtonsMapped()
  {
    return _hasButtonsMapped;
  }

  int GetGamepadButtonMinus()
  {
    return _gamepadButtonMinues;
  }

  int GetGamepadButtonPlus()
  {
    return _gamepadButtonPlus;
  }

  bool GetDrawInactiveScreen()
  {
    return _drawInactiveScreen;
  }

  eSwitchRotaryColor::eSwitchRotaryColor GetColor()
  {
    return _color;
  }

  bool GetHasCustomFunction()
  {
    return _hasCustomFunction;
  }

  bool GetHasSetBothColors()
  {
    return _hasSetBothColor;
  }

  bool GetHasPrintModeName()
  {
    return _hasPrintModeName;
  }

private:
  const char *_modeName;
  bool _hasButtonsMapped;
  int _gamepadButtonMinues;
  int _gamepadButtonPlus;
  bool _drawInactiveScreen;
  eSwitchRotaryColor::eSwitchRotaryColor _color;
  bool _hasCustomFunction;
  bool _hasSetBothColor;
  bool _hasPrintModeName;
};

#endif