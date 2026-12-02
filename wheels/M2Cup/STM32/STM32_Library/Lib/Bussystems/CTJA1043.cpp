/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CTJA1043.hpp"

CTJA1043::CTJA1043(GPIO_TypeDef *nstbPort, uint16_t nstbPin,
		GPIO_TypeDef *enPort, uint16_t enPin) {
	_nstbPort = nstbPort;
	_nstbPin = nstbPin;

	_enPort = enPort;
	_enPin = enPin;

	SetToNormal();
}

int CTJA1043::SetToNormal() {
	HAL_GPIO_WritePin(_nstbPort, _nstbPin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(_enPort, _enPin, GPIO_PIN_SET);

	return 0;
}

int CTJA1043::SetToSleep() {

	HAL_GPIO_WritePin(_nstbPort, _nstbPin, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(_enPort, _enPin, GPIO_PIN_RESET);

	return 0;
}

int CTJA1043::GetNetworkDeviceType(){
	return eNetworkDeviceType::TJA_1043;
}
