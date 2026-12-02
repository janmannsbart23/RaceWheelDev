/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CCANTask.hpp"
#include <Lib/System/CBootloader.hpp>
#include <Lib/System/CSystemInformation.hpp>

CCANTask::CCANTask(FDCAN_HandleTypeDef *hfdcan1, FDCAN_HandleTypeDef *hfdcan2,
		SPI_HandleTypeDef *hspi3, GPIO_TypeDef *tja1145CSPort1,
		uint16_t tja1145CSPin1, GPIO_TypeDef *tja1145CSPort2,
		uint16_t tja1145CSPin2) {

	_can1Controller = new CCANSTM32G4(hfdcan1);
	_can2Controller = new CCANSTM32G4(hfdcan2);

	_can1Transceiver = new CTJA1145(hspi3, tja1145CSPort1, tja1145CSPin1);
	_can2Transceiver = new CTJA1145(hspi3, tja1145CSPort2, tja1145CSPin2);
}

void CCANTask::SendMessage(eCAN::eCAN canModule, SCANMessage *msg) {
	if (canModule == eCAN::CAN_1) {
		_can1Controller->SendMessage(msg);
	} else if (canModule == eCAN::CAN_2) {
		_can2Controller->SendMessage(msg);
	}
}

CCANTask::~CCANTask() {
}

float tmpLat = 0.0;
float tmpLng = 0.0;

void CCANTask::Task() {

	while (_can2Transceiver->ReadRegister(TJA1145_REG_ADR_DEVICE_ID)
			!= TJA1145_FD_DEVICE_ID) {
		osDelay(200);
	}

	_can2Transceiver->SetToNormal();

	while (_can2Transceiver->GetModeControl() != TJA1145_MC_NORMAL_MODE) {
		_can2Transceiver->SetToNormal();
		osDelay(200);
	}

	while (_can1Transceiver->ReadRegister(TJA1145_REG_ADR_DEVICE_ID)
			!= TJA1145_FD_DEVICE_ID) {
		osDelay(200);
	}

	_can1Transceiver->SetToNormal();

	while (_can1Transceiver->GetModeControl() != TJA1145_MC_NORMAL_MODE) {
		_can1Transceiver->SetToNormal();
		osDelay(200);
	}

	SCANMessage rxMessage;

	dataProviderMessage.brs = true;
	dataProviderMessage.dlc = 64;
	dataProviderMessage.extendedID = false;
	dataProviderMessage.id = 0x500;
	dataProviderMessage.isFD = true;

	uint32_t lastTimeHBMessageSent = 0;
	uint32_t lastTimeDataProviderMessageSent = 0;

	CSystemInformation *systemInformations = new CSystemInformation(
			eDeviceType::GATEWAY, 0, 1, 0, 0);
	/* Infinite loop */
	for (;;) {

		if (osKernelGetTickCount() - lastTimeHBMessageSent > 1000) {
			_can2Controller->SendMessage(
					systemInformations->GetHeartbeatMessage());
			lastTimeHBMessageSent = osKernelGetTickCount();
		}
		if (osKernelGetTickCount() - lastTimeDataProviderMessageSent > 10) {


			lastTimeDataProviderMessageSent = osKernelGetTickCount();
		}

		if (_can2Controller->TryGetMessage(&rxMessage) != eCanError::NO_ERROR) {
		} else {
			switch (rxMessage.id) {

			}
		}
	}
}

