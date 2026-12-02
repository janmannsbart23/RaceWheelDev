/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CRainbowAnimation.hpp"

CRainbowAnimation::CRainbowAnimation(ILEDStrip *ledStrip, bool autoRefresh,
		uint8_t animationSpeed) {
	_ledStrip = ledStrip;

	_amountOfSteps = _ledStrip->GetLedCount();
	_animationSpeed = _animationSpeed;
	_autoRefresh = autoRefresh;
	_doesAnimationNeedShow = false;
}

CRainbowAnimation::~CRainbowAnimation() {
}

bool CRainbowAnimation::Loop() {

	uint16_t counter = (osKernelGetTickCount() * ((_animationSpeed >> 2) + 2))
			& 0xFFFF;
	counter = counter >> 8;

	for (int i = 0; i < _ledStrip->GetLedCount(); i++) {
		uint8_t index = (i * (16 << (128 / 29)) / _ledStrip->GetLedCount())
				+ counter;
		_ledStrip->SetLed(i, ColorWheel(index));
	}

	if (_autoRefresh) {
		_ledStrip->Show();
	} else {
		_doesAnimationNeedShow = true;
	}

//	if (_currentStep == _amountOfSteps) {
//		_isAnimationDone = true;
//	}
	return _isAnimationDone;
}

uint32_t CRainbowAnimation::ColorWheel(uint8_t pos) {
	pos = 255 - pos;
	if (pos < 85) {
		return ((uint32_t) (255 - pos * 3) << 16) | ((uint32_t) (0) << 8)
				| (pos * 3);
	} else if (pos < 170) {
		pos -= 85;
		return ((uint32_t) (0) << 16) | ((uint32_t) (pos * 3) << 8)
				| (255 - pos * 3);
	} else {
		pos -= 170;
		return ((uint32_t) (pos * 3) << 16) | ((uint32_t) (255 - pos * 3) << 8)
				| (0);
	}
}

bool CRainbowAnimation::DoesAnimationNeedShow() {
	return _doesAnimationNeedShow;
}

void CRainbowAnimation::ResetDoesAnimationNeedShow(){
	_doesAnimationNeedShow = false;
}

bool CRainbowAnimation::IsAnimationDone() {
	return _isAnimationDone;
}

void CRainbowAnimation::Reset() {
	_isAnimationDone = false;
	_currentStep = 0;
}
