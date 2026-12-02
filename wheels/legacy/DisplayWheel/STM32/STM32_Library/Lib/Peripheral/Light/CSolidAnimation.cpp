/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CSolidAnimation.hpp"

CSolidAnimation::CSolidAnimation(ILEDStrip *ledStrip, bool autoRefresh,
		CColor *solidColor) {
	_ledStrip = ledStrip;
	_solidColor = solidColor;
	_isAnimationDone = false;
	_amountOfSteps = 1;
	_autoRefresh = autoRefresh;
	_doesAnimationNeedShow = false;
}

CSolidAnimation::CSolidAnimation(ILEDStrip *ledStrip, bool autoRefresh,
		uint8_t r, uint8_t g, uint8_t b) {
	_ledStrip = ledStrip;
	_solidColor = new CColor(r, g, b);
	_isAnimationDone = false;
	_amountOfSteps = 1;
	_autoRefresh = autoRefresh;
	_doesAnimationNeedShow = false;
}

CSolidAnimation::~CSolidAnimation() {
}

bool CSolidAnimation::Loop() {
	if (_isAnimationDone) {
		return _isAnimationDone;
	}
	_ledStrip->SetAllLeds(_solidColor);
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

bool CSolidAnimation::DoesAnimationNeedShow() {
	return _doesAnimationNeedShow;
}

void CSolidAnimation::ResetDoesAnimationNeedShow() {
	_doesAnimationNeedShow = false;
}

bool CSolidAnimation::IsAnimationDone() {
	return _isAnimationDone;
}

void CSolidAnimation::Reset() {
	_isAnimationDone = false;
	_currentStep = 0;
}
