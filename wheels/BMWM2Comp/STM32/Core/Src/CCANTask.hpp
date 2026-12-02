/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef SRC_CCANTask_HPP_
#define SRC_CCANTask_HPP_

#include "cmsis_os.h"
#include <Lib/System/CTask.hpp>
#include "stm32g4xx_hal.h"
#include <Lib/Bussystems/CCANSTM32G4.hpp>
#include <Lib/Bussystems/CTJA1145.hpp>
#include <Lib/Utils/CDataPool.hpp>
#include <Lib/Peripheral/CButton.hpp>

#define BOOTLOADER_CAN_ID 0x06

namespace eCAN {
enum eCAN {
	CAN_1, CAN_2
};
}

class CCANTask {
public:
	CCANTask(FDCAN_HandleTypeDef *hfdcan1, FDCAN_HandleTypeDef *hfdcan2,
			SPI_HandleTypeDef *hspi3, GPIO_TypeDef *tja1145CSPort1,
			uint16_t tja1145CSPin1, GPIO_TypeDef *tja1145CSPort2,
			uint16_t tja1145CSPin2);
	virtual ~CCANTask();

	void Task();

	void SendMessage(eCAN::eCAN canModule,SCANMessage* msg);

private:

	SCANMessage dataProviderMessage;
	CCANSTM32G4 *_can1Controller;
	CCANSTM32G4 *_can2Controller;

	CTJA1145 *_can1Transceiver;
	CTJA1145 *_can2Transceiver;

};

#endif /* SRC_CCANTask_HPP_ */
