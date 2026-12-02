/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_SPI_MODULE_ENABLED

#include "CVirtualLedStrip.hpp"
#include "cmsis_os.h"
#include <Lib/Utils/CUtils.hpp>

CVirtualLedStrip::CVirtualLedStrip(CWS2812BLEDStrip *ledStrip,
		eAdressingMode::eAdressingMode adressingMode, uint32_t ledStartIndex,
		int countOrEndIndex) {

	_ledStrip = ledStrip;
	_ledStartIndex = ledStartIndex;

	if (adressingMode == eAdressingMode::BY_INDEX) {
		_ledEndIndex = countOrEndIndex;
		_ledCount = (_ledEndIndex - _ledStartIndex) + 1;
	} else { //by count
		_ledCount = countOrEndIndex;
		_ledEndIndex = (_ledStartIndex + _ledCount) - 1;
	}
}

CVirtualLedStrip::~CVirtualLedStrip() {
}

void CVirtualLedStrip::SetLed(int ledNumber, int r, int g, int b) {
	if (CheckLEDIndexIsInRange(ledNumber)) {
		_ledStrip->SetLed(ledNumber + _ledStartIndex, r, g, b);
	}
}
void CVirtualLedStrip::SetLed(int ledNumber, int r, int g, int b, int w) {
	if (CheckLEDIndexIsInRange(ledNumber)) {
		_ledStrip->SetLed(ledNumber + _ledStartIndex, r, g, b, w);
	}
}
void CVirtualLedStrip::SetAllLeds(int r, int g, int b) {
	for (int i = 0; i < _ledCount; i++) {
		_ledStrip->SetLed(i + _ledStartIndex, r, g, b);
	}
}

void CVirtualLedStrip::SetAllLeds(int r, int g, int b, int w) {
	for (int i = 0; i < _ledCount; i++) {
		_ledStrip->SetLed(i + _ledStartIndex, r, g, b, w);
	}
}

void CVirtualLedStrip::SetLed(int ledNumber, CColor *color) {
	if (CheckLEDIndexIsInRange(ledNumber)) {
		_ledStrip->SetLed(ledNumber + _ledStartIndex, color);
	}
}

void CVirtualLedStrip::SetAllLeds(uint32_t rawColorCode) {
	for (int i = 0; i < _ledCount; i++) {
		_ledStrip->SetLed(i + _ledStartIndex, ((rawColorCode >> 16) & 0xFF),
				((rawColorCode >> 8) & 0xFF), ((rawColorCode) & 0xFF),
				((rawColorCode >> 24) & 0xFF));
	}
}

void CVirtualLedStrip::SetLed(int ledNumber, uint32_t rawColorCode) {
	if (CheckLEDIndexIsInRange(ledNumber)) {
		_ledStrip->SetLed(ledNumber + _ledStartIndex,
				((rawColorCode >> 16) & 0xFF), ((rawColorCode >> 8) & 0xFF),
				((rawColorCode) & 0xFF), ((rawColorCode >> 24) & 0xFF));
	}

}
void CVirtualLedStrip::SetAllLeds(CColor *color) {
	for (int i = 0; i < _ledCount; i++) {
		_ledStrip->SetLed(i + _ledStartIndex, color);
	}
}

void CVirtualLedStrip::SetBrightness(uint8_t brightness) {

}

uint8_t CVirtualLedStrip::GetBrightness() {
	return _ledStrip->GetBrightness();
}

void CVirtualLedStrip::Show() {
	return _ledStrip->Show();
}

int CVirtualLedStrip::GetLedCount() {
	return _ledCount;
}

bool CVirtualLedStrip::CheckLEDIndexIsInRange(int ledNumber) {
	if ((ledNumber < _ledCount) && (ledNumber >= 0)) {
		return true;
	} else {
		return false;
	}
}

#endif
