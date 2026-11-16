/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CFadeAnimation.hpp"

CFadeAnimation::CFadeAnimation(ILEDStrip *ledStrip, bool autoRefresh,
		CColor *colorToWipe) {
	_ledStrip = ledStrip;
	_colorToWipe = colorToWipe;

	_amountOfSteps = _ledStrip->GetLedCount();
	_autoRefresh = autoRefresh;
	_doesAnimationNeedShow = false;
}

CFadeAnimation::~CFadeAnimation() {
}

bool CFadeAnimation::Loop() {
	if (_isAnimationDone) {
		return _isAnimationDone;
	}
	_ledStrip->SetLed(_currentStep, _colorToWipe);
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

bool CFadeAnimation::DoesAnimationNeedShow() {
	return _doesAnimationNeedShow;
}

void CFadeAnimation::ResetDoesAnimationNeedShow() {
	_doesAnimationNeedShow = false;
}

bool CFadeAnimation::IsAnimationDone() {
	return _isAnimationDone;
}

void CFadeAnimation::Reset() {
	_isAnimationDone = false;
	_currentStep = 0;
}
