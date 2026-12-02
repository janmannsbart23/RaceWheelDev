/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CBootloader.h
 *
 *  Created on: 13.12.2021
 *      Author: Jan Lenz
 */

#ifndef LIB_SYSTEM_CSYSTEMINFORMATION_HPP_
#define LIB_SYSTEM_CSYSTEMINFORMATION_HPP_

#include "stm32g4xx_hal.h"
#include <Lib/Bussystems/CAN/SCANMessage.hpp>

#define HB_BASE_ID 0x1144F000

namespace eDeviceType {
enum eDeviceType {
	GATEWAY = 0, MPECU = 0x1, MILA = 0x2,
};
}

class CSystemInformation {
public:

	CSystemInformation(eDeviceType::eDeviceType deviceType, uint8_t deviceNumber,
			uint8_t versionMajor, uint8_t versionMinor,
			uint8_t versionBugfix);

	SCANMessage* GetHeartbeatMessage();

	virtual ~CSystemInformation();

private:

	SCANMessage _heartbeatMessage;
	eDeviceType::eDeviceType _deviceType;
	uint8_t _deviceNumber;
	uint8_t _versionMajor;
	uint8_t _versionMinor;
	uint8_t _versionBugfix;
	uint8_t _bz;
};

#endif /* LIB_SYSTEM_CBOOTLOADER_HPP_ */
