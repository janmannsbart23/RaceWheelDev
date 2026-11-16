/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CButton.hpp"

CButton::CButton(unsigned long buttonPressDuration)
{
    _isButtonActive = false;
    _lastTimeButtonPressed = 0;
    _buttonPressDuration = buttonPressDuration;
}

bool CButton::Loop(unsigned long currentSystemTime, bool isButtonPressed)
{
    if (isButtonPressed)
    {
        _isButtonActive = true;
        _lastTimeButtonPressed = currentSystemTime;
        return true;
    }

    if (_isButtonActive)
    {
        if ((currentSystemTime - _lastTimeButtonPressed) >= _buttonPressDuration)
        {
            _isButtonActive = false;
            return false;
        }
        else
        {
            return true;
        }
    }

    return false;
}