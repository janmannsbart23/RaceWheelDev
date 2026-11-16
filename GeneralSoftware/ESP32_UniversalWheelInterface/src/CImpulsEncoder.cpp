/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "Arduino.h"
#include "CImpulsEncoder.hpp"

CImpulsEncoder::CImpulsEncoder(unsigned int minPressTime)
{
	_minPressTime = minPressTime;
	_timeImpulsChanged = 0;
	_currentImpuls = eEncoderImpuls::NONE;
}

eEncoderImpuls::eEncoderImpuls CImpulsEncoder::Loop(int newPos)
{
	if (_oldPos != newPos)
	{
		_timeImpulsChanged = millis();

		if (newPos >= 128)
		{
			_currentImpuls = eEncoderImpuls::LEFT;
		}
		else if (newPos <= 126)
		{
			_currentImpuls = eEncoderImpuls::RIGHT;
		}
		else
		{
			//_currentImpuls = eEncoderImpuls::NONE;
		}
	}
	else
	{
		if (millis() - _timeImpulsChanged >= _minPressTime)
		{
			// impuls expired
			_currentImpuls = eEncoderImpuls::NONE;
		}
	}

	_oldPos = newPos;
	return _currentImpuls;
}

eEncoderImpuls::eEncoderImpuls CImpulsEncoder::GetCurrentImpuls()
{
	return _currentImpuls;
}