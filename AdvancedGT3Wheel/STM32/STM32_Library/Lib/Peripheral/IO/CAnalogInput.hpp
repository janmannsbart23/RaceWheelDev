/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "stm32g4xx_hal.h"
#include <Lib/Utils/Math/CRollingMean.hpp>

class CAnalogInput {
public:
	CAnalogInput(bool isSmoothingActive, uint32_t smoothingValue,
			uint16_t _thresholdMin, uint16_t _thresholdMax,
			uint32_t plausibilityMinValue, uint32_t plausibilityMaxValue);
	~CAnalogInput();

	void ProcessNewValue(uint32_t value);

	uint8_t GetPercent();

private:

	CRollingMean *_rollingMean;

	void CheckCalibration(uint32_t value);
	bool ValuePlausibilityCheck(uint32_t value);
	void ProcessValue(uint32_t value);

	bool _isSmoothingActive;
	uint32_t _smootingValue;
	uint16_t _thresholdMin;
	uint16_t _thresholdMax;

	uint32_t _detectedMinValue = 4096;
	uint32_t _detectedMaxValue = 0;

	uint32_t _plausibilityMinValue;
	uint32_t _plausibilityMaxValue;

	uint32_t _lastRawValue;
	uint32_t _lastProcessedValue;


	uint32_t _circlesToBeDoneUntilSmoothingIsReady;

	int _percentValue;
};

