/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef CBUTTON_H
#define CBUTTON_H

#include <Arduino.h>

class CButton
{
private:
    bool _isButtonActive;
    unsigned long _lastTimeButtonPressed;
    unsigned long _buttonPressDuration;

public:
    CButton(unsigned long buttonPressDuration);
    bool Loop(unsigned long currentSystemTime, bool isButtonPressed);
    void Reset()
    {
        _isButtonActive = false;
        _lastTimeButtonPressed = 0;
    }
};

#endif