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

namespace eWipeDirection {
enum eWipeDirection {
	FROM_START_OF_STRIP = 0x00, FROM_END_OF_STRIP = 0x01
};
}

class CColorWipeAnimation: public ILEDStripAnimation {
public:
	CColorWipeAnimation(ILEDStrip *ledStrip, bool autoRefresh, CColor *colorToWipe,
			eWipeDirection::eWipeDirection wipeDirection);
	virtual ~CColorWipeAnimation();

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
	eWipeDirection::eWipeDirection _wipeDirection;
	bool _autoRefresh;
	bool _doesAnimationNeedShow;

};
