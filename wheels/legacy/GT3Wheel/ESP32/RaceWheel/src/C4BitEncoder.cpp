/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
  C4BitEncoder.h - Library for spliting strings into tokens using delimiters.
  Created by Ujjwal Syal, February 22, 2016.
  Released into the public domain.
*/

#include "Arduino.h"
#include "C4BitEncoder.hpp"

C4BitEncoder::C4BitEncoder(unsigned int minPressTime)
{
	_minPressTime = minPressTime;
	_timeImpulsChanged = 0;
	_currentPosition = -1;

}

int C4BitEncoder::Loop(int oldPos, int newPos)
{
	if (oldPos != newPos)
	{
		_timeImpulsChanged = millis();
		_currentPosition = newPos;
	}
	else
	{
		if (millis() - _timeImpulsChanged >= _minPressTime)
		{
			// impuls expired
			_currentPosition = -1;
		}
	}

	return _currentPosition;
}