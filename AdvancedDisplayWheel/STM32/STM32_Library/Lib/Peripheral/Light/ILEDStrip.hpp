/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "stm32g4xx_hal.h"
#include "CColor.hpp"

class ILEDStrip
{
public:

    virtual void SetLed(int ledNumber, int r, int g, int b)= 0;
    virtual void SetLed(int ledNumber, int r, int g, int b, int w)= 0;
    virtual void SetLed(int ledNumber, uint32_t rawColorCode)= 0;
    virtual void SetAllLeds(uint32_t rawColorCode)= 0;
    virtual void SetAllLeds(int r, int g, int b)= 0;
    virtual void SetAllLeds(int r, int g, int b, int w)= 0;
    virtual void SetLed(int ledNumber, CColor *color)= 0;
    virtual void SetAllLeds(CColor *color)= 0;
    virtual void SetBrightness(uint8_t brightness)= 0;
    virtual uint8_t GetBrightness()= 0;
    virtual void Show()= 0;
    virtual int GetLedCount()= 0;
};
