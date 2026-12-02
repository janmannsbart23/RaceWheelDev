/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "ILEDStrip.hpp"
#include "stm32g4xx_hal.h"

#include "ILEDStripAnimation.hpp"

class CRainbowAnimation  : public ILEDStripAnimation {
public:
	CRainbowAnimation(ILEDStrip *ledStrip,bool autoRefresh,uint8_t animationSpeed);

	virtual ~CRainbowAnimation();

	bool Loop();
    bool IsAnimationDone();
    void Reset();
    bool DoesAnimationNeedShow();
    void ResetDoesAnimationNeedShow();

private:

    uint32_t ColorWheel(uint8_t pos);

    ILEDStrip *_ledStrip;
	bool _isAnimationDone;
	uint16_t _currentStep;
	uint16_t _amountOfSteps;
	uint8_t _animationSpeed;
	bool _autoRefresh;
	bool _doesAnimationNeedShow;

};
