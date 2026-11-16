/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CAnalogButtons.hpp"

CAnalogButtons::CAnalogButtons(int tolerance, int longPressMinDuration, int smoothingValue) :
		_tolerance(tolerance), _longPressMinDuration(longPressMinDuration), _smoothingValue(smoothingValue) {

	_rollingMean = new CRollingMean(_smoothingValue);
}

sButtonState CAnalogButtons::decodeAdc(int value) {
	// Threshold logic based on the computed 12-bit values
	if (value >= (4095 - _tolerance))
		return {false, false, false}; // none
	if (value >= (3580 - _tolerance) && value <= (3580 + _tolerance))
		return {true, false, false};
	if (value >= (3120 - _tolerance) && value <= (3120 + _tolerance))
		return {false, true, false};
	if (value >= (2810 - _tolerance) && value <= (2810 + _tolerance))
		return {true, true, false};
	if (value >= (2520 - _tolerance) && value <= (2520 + _tolerance))
		return {false, false, true};
	if (value >= (2315 - _tolerance) && value <= (2315 + _tolerance))
		return {true, false, true};
	if (value >= (2115 - _tolerance) && value <= (2115 + _tolerance))
		return {false, true, true};
	if (value >= (1965 - _tolerance) && value <= (1965 + _tolerance))
		return {true, true, true};

	return {false, false, false}; // Default/Out of range
}

sButtonInfo CAnalogButtons::ProcessNewValue(int currentAdcValue) {

	sButtonInfo returnValue;

	_rollingMean->InsertNewValue(currentAdcValue);
	int smoothedAdcValue = _rollingMean->GetValue();

	returnValue.buttonState = decodeAdc(smoothedAdcValue);

	processSingleButton(0, returnValue.buttonState.btn1);
	processSingleButton(1, returnValue.buttonState.btn2);
	processSingleButton(2, returnValue.buttonState.btn3);

	returnValue.buttonEvent.eventBtn1 = _events[0];
	returnValue.buttonEvent.eventBtn2 = _events[1];
	returnValue.buttonEvent.eventBtn3 = _events[2];

	return returnValue;
}

void CAnalogButtons::processSingleButton(int i, bool newState) {
	_events[i] = eButtonEvent::NONE;

	if (newState) {
		if (!_lastStates[i]) { // rising edge
			_counters[i] = 0;
			_longPressHappened[i] = false;
			_events[i] = eButtonEvent::PRESSED;
		} else { // held
			_counters[i]++;
			if ( _counters[i] >= _longPressMinDuration) {
				_longPressHappened[i] = true;
				_events[i] = eButtonEvent::LONG_PRESSED;
			}
		}
	} else {
		if (_lastStates[i]) { // falling edge
			if (!_longPressHappened[i]) {
				_events[i] = eButtonEvent::RELEASED;
			}
		}
	}
	_lastStates[i] = newState;
}
