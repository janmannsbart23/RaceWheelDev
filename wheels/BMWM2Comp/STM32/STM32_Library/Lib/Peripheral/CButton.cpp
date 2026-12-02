/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CButton.hpp"

CButton::CButton(int longPressMinDuration)
{
  _longPressMinDuration = longPressMinDuration;

  _lastState = 0;
  _counter = 0;
}

eButtonEvent::eButtonEvent CButton::Loop(bool newValue, bool inverted)
{
  if (inverted)
  {
    newValue = !newValue;
  }

  if (_lastState != newValue)
  {
    if (newValue == false)
    {
      if (_counter <= _longPressMinDuration)
      {
        _lastState = newValue;
        _counter = 0;
        return eButtonEvent::SHORT_PRESS;
      }
    }
  }
  if (newValue == true)
  {

    _counter += 100;
    if (_counter == _longPressMinDuration)
    {
      _lastState = newValue;
      return eButtonEvent::LONG_PRESS;
    }
  }
  else if (newValue == false)
  {
    _counter = 0;
  }

  _lastState = newValue;
  return eButtonEvent::NO_PRESS;
}
