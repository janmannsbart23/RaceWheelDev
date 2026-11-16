/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CBootloader.cpp
 *
 *  Created on: 13.12.2021
 *      Author: Jan Lenz
 */

#include <Lib/System/CSystemInformation.hpp>

CSystemInformation::CSystemInformation(eDeviceType::eDeviceType deviceType,
		uint8_t deviceNumber, uint8_t versionMajor, uint8_t versionMinor,
		uint8_t versionBugfix) {
	_deviceType = deviceType;
	_deviceNumber = deviceNumber;
	_versionMajor = versionMajor;
	_versionMinor = versionMinor;
	_versionBugfix = versionBugfix;
	_bz = 0;

	_heartbeatMessage.brs = false;
	_heartbeatMessage.dlc = 7;
	_heartbeatMessage.extendedID = true;
	_heartbeatMessage.isFD = false;
	_heartbeatMessage.id = HB_BASE_ID + (_deviceType<<8) + _deviceNumber;

	_heartbeatMessage.data[0] = 0x00; //crc
	_heartbeatMessage.data[1] = _bz; //bz
	_heartbeatMessage.data[2] = deviceType;
	_heartbeatMessage.data[3] = deviceNumber;
	_heartbeatMessage.data[4] = versionMajor;
	_heartbeatMessage.data[5] = versionMinor;
	_heartbeatMessage.data[6] = versionBugfix;

}

SCANMessage* CSystemInformation::GetHeartbeatMessage() {

	_bz++;
	if(_bz > 0x0E){
		_bz = 0;
	}

	_heartbeatMessage.data[1] = _bz;

	return &_heartbeatMessage;
}

CSystemInformation::~CSystemInformation() {
}
