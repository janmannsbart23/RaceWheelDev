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

class CFadeAnimation  : public ILEDStripAnimation {
public:
	CFadeAnimation(ILEDStrip *ledStrip,bool autoRefresh,CColor *colorToWipe);
	virtual ~CFadeAnimation();

	bool Loop();
    bool IsAnimationDone();
    void Reset();
    bool DoesAnimationNeedShow();
    void ResetDoesAnimationNeedShow();

private:
    ILEDStrip *_ledStrip;
	CColor *_colorToWipe;
	bool _isAnimationDone;
	uint16_t _currentStep;
	uint16_t _amountOfSteps;
	bool _autoRefresh;
	bool _doesAnimationNeedShow;

};
