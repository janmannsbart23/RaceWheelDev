/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "IButton.hpp"

class CButton : public IButton
{
public:
  CButton(int longPressMinDuration);
  ~CButton();

  eButtonEvent::eButtonEvent Loop(bool newValue, bool inverted = false);

private:
  bool _longPressHappened;
  int _longPressMinDuration;
  int _lastState;
  int _counter;
};

