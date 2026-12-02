/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CColorWipeAnimation.hpp"

CColorWipeAnimation::CColorWipeAnimation(ILEDStrip *ledStrip, bool autoRefresh,
		CColor *colorToWipe, eWipeDirection::eWipeDirection wipeDirection) {
	_ledStrip = ledStrip;
	_colorToWipe = colorToWipe;
	_wipeDirection = wipeDirection;

	_amountOfSteps = _ledStrip->GetLedCount();
	_autoRefresh = autoRefresh;
	_doesAnimationNeedShow = false;
}

CColorWipeAnimation::~CColorWipeAnimation() {
}

bool CColorWipeAnimation::Loop() {
	if (_isAnimationDone) {
		return _isAnimationDone;
	}

	if (_wipeDirection == eWipeDirection::FROM_START_OF_STRIP) {
		_ledStrip->SetLed(_currentStep, _colorToWipe);
	} else {
		_ledStrip->SetLed(_ledStrip->GetLedCount() - 1 - _currentStep,
				_colorToWipe);
	}

	_currentStep++;

	if (_autoRefresh) {
		_ledStrip->Show();
	} else {
		_doesAnimationNeedShow = true;
	}

	if (_currentStep == _amountOfSteps) {
		_isAnimationDone = true;
	}
	return _isAnimationDone;
}

bool CColorWipeAnimation::DoesAnimationNeedShow() {
	return _doesAnimationNeedShow;
}

void CColorWipeAnimation::ResetDoesAnimationNeedShow() {
	_doesAnimationNeedShow = false;
}

bool CColorWipeAnimation::IsAnimationDone() {
	return _isAnimationDone;
}

void CColorWipeAnimation::Reset() {
	_isAnimationDone = false;
	_currentStep = 0;
}
