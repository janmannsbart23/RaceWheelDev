/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CAnalogInput.hpp"
#include <Lib/Utils/CUtils.hpp>

CAnalogInput::CAnalogInput(bool isSmoothingActive, uint32_t smoothingValue,
		uint16_t thresholdMin, uint16_t thresholdMax,
		uint32_t plausibilityMinValue, uint32_t plausibilityMaxValue) {

	_isSmoothingActive = isSmoothingActive;
	_smootingValue = smoothingValue;
	_thresholdMin = thresholdMin;
	_thresholdMax = thresholdMax;
	_plausibilityMinValue = plausibilityMinValue;
	_plausibilityMaxValue = plausibilityMaxValue;

	if (_isSmoothingActive) {
		_rollingMean = new CRollingMean(_smootingValue);
		_circlesToBeDoneUntilSmoothingIsReady = smoothingValue + 20;
	}

}

bool CAnalogInput::ValuePlausibilityCheck(uint32_t value) {

	if (value < _plausibilityMinValue || value > _plausibilityMaxValue) {
		return false;
	} else {
		return true;
	}

}

void CAnalogInput::CheckCalibration(uint32_t value) {

	if (value < _detectedMinValue) {
		_detectedMinValue = value;
	}

	if (value > _detectedMaxValue) {
		_detectedMaxValue = value;
	}

}

void CAnalogInput::ProcessValue(uint32_t value) {

	if (_detectedMinValue + _thresholdMin
			== _detectedMaxValue - _thresholdMax) {
		_percentValue = 0;
		return;
	}

	//### process value
	_percentValue = CUtils::Map((int) value,
			(int) (_detectedMinValue + _thresholdMin),
			(int) (_detectedMaxValue - _thresholdMax), (int) 0, (int) 100);

}

void CAnalogInput::ProcessNewValue(uint32_t value) {
	//do first value checks
	_lastRawValue = value;

	if (ValuePlausibilityCheck(value)) {

		if (_isSmoothingActive) {

			_rollingMean->InsertNewValue(value);
			value = _rollingMean->GetValue();
			_lastProcessedValue = value;

			if (_circlesToBeDoneUntilSmoothingIsReady > 0) {
				_circlesToBeDoneUntilSmoothingIsReady--;
				return;
			}
		}

		CheckCalibration(value);

		ProcessValue(value);

	} else {
		return;
	}
}

uint8_t CAnalogInput::GetPercent() {
	if (_percentValue < 0) {
		return 0;
	} else if (_percentValue > 100) {
		return 100;
	}
	return (uint8_t) _percentValue;
}
