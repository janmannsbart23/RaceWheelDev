/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
  CImpulsEncoder.h - Library for spliting strings into tokens using delimiters.
  Created by Ujjwal Syal, February 22, 2016.
  Released into the public domain.
*/

#include "Arduino.h"
#include "CImpulsEncoder.hpp"

CImpulsEncoder::CImpulsEncoder(unsigned int minPressTime)
{
	_minPressTime = minPressTime;
	_timeImpulsChanged = 0;
	_currentImpuls = eEncoderImpuls::NONE;
}

eEncoderImpuls::eEncoderImpuls CImpulsEncoder::Loop(int oldPos, int newPos)
{
	if (oldPos != newPos)
	{
		_timeImpulsChanged = millis();
		if ((oldPos - newPos == 1) || (oldPos - newPos == -15))
		{
			_currentImpuls = eEncoderImpuls::LEFT;
		}
		else if ((oldPos - newPos == -1) || (oldPos - newPos == 15))
		{
			_currentImpuls = eEncoderImpuls::RIGHT;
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

	return _currentImpuls;
}