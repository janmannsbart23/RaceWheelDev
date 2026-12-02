/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "Arduino.h"
#include "CMPSMode.hpp"

CMPSMode::CMPSMode(const char *modeName, bool hasButtonsMapped, int gamepadButtonMinues,
				   int gamepadButtonPlus,
				   bool drawInactiveScreen, eSwitchRotaryColor::eSwitchRotaryColor color, bool hasCustomFunction, bool hasSetBothColor, bool hasPrintModeName)
{
	_modeName = modeName;
	_hasButtonsMapped = hasButtonsMapped;
	_gamepadButtonMinues = gamepadButtonMinues;
	_gamepadButtonPlus = gamepadButtonPlus;
	_drawInactiveScreen = drawInactiveScreen;
	_color = color;
	_hasCustomFunction = hasCustomFunction;
	_hasSetBothColor = hasSetBothColor;
	_hasPrintModeName = hasPrintModeName;
}
