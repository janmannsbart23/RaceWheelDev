/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include <Lib/Utils/Math/CRollingMean.hpp>

enum class eButtonEvent {
	NONE, PRESSED, RELEASED, LONG_PRESSED
};

struct sButtonState {
	bool btn1;
	bool btn2;
	bool btn3;
};

struct sButtonEventInfo {
    eButtonEvent eventBtn1;
    eButtonEvent eventBtn2;
    eButtonEvent eventBtn3;
};

struct sButtonInfo {
	sButtonState buttonState;
	sButtonEventInfo buttonEvent;
};

class CAnalogButtons {
public:
	CAnalogButtons(int tolerance, int longPressMinDuration, int smoothingValue);

	// The central update function
	sButtonInfo ProcessNewValue(int currentAdcValue);

private:
	CRollingMean *_rollingMean;

	int _tolerance;
	int _longPressMinDuration;
	int _smoothingValue;

	// Internal state tracking
	bool _lastStates[3] = { false, false, false };
	bool _longPressHappened[3] = { false, false, false };
	int _counters[3] = { 0, 0, 0 };
	eButtonEvent _events[3] = { eButtonEvent::NONE, eButtonEvent::NONE,
			eButtonEvent::NONE };

	// Hilfsfunktionen
	sButtonState decodeAdc(int value);
	void processSingleButton(int index, bool currentState);
};
