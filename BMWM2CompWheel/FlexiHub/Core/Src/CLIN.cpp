/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CLIN.hpp"

#include "stm32g4xx_hal.h"

#ifdef HAL_UART_MODULE_ENABLED

#define BIT(data,shift) ((addr&(1<<shift))>>shift)

CLIN *CLIN::_instance = nullptr;  // Initialise the static instance

//unsigned char CLIN::addrParity(unsigned char addr);
//unsigned char CLIN::dataChecksum(const unsigned char* message, unsigned char nBytes, unsigned short sum);

CLIN::CLIN(UART_HandleTypeDef *uartHandle,
		std::function<void(SLINMessage *msg)> callback) {
	_instance = this;
	_uartHandle = uartHandle;
	_callback = callback;
}

CLIN::~CLIN() {
}

eLINError::eLINError CLIN::InitLINMessage(SLINMessage *paramLINMsg, int id,
		unsigned char dlc, bool EnhancedChksum) {
//	SLINMessage retLINMsg;
	paramLINMsg->id = id;
	paramLINMsg->dlc = dlc;
	paramLINMsg->isEnhancedChksum = EnhancedChksum;

	return eLINError::NO_ERROR;
}

eLINError::eLINError CLIN::sendLinMessage(SLINMessage *msg) {
	int i = 0;
	unsigned char aTxBuffer[11] = { };
	uint8_t abortCounter = 0;

	aTxBuffer[0] = 0x55; //SyncField
	aTxBuffer[1] = ((msg->id & 0x3F) | addrParity(msg->id)); //Identifier

	for (i = 0; i < (msg->dlc); i++) {
		aTxBuffer[i + 2] = msg->data[i];
	}

	if (msg->isEnhancedChksum == false) {
		aTxBuffer[(msg->dlc) + 2] = dataChecksum(aTxBuffer + 2, 8, 0); //CRC
	} else {
		aTxBuffer[(msg->dlc) + 2] = dataChecksum(aTxBuffer + 1, 9, 0); //CRC
	}
	//LIN
	HAL_LIN_SendBreak(_uartHandle);
	while (HAL_UART_Transmit(_uartHandle, (uint8_t*) aTxBuffer, (msg->dlc) + 3,
			50) != HAL_OK) {
		abortCounter++;

		if (abortCounter > 10) {
			return eLINError::TIMEOUT;
		}
	}

	return eLINError::NO_ERROR;
}

uint8_t data = 0;

//void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
//
//	//_call(&recData);
//	data++;
//}

// Called automatically by the HAL
void CLIN::HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	//if (instance) {
	//    instance->handleUartRxComplete(huart);
	//}
	SLINMessage _recMsg;
	_recMsg.id = _instance->_interruptDataBuffer[3]&0x3F;
	_recMsg.data[0] = _instance->_interruptDataBuffer[4];
	_recMsg.data[1] = _instance->_interruptDataBuffer[5];
	_recMsg.data[2] = _instance->_interruptDataBuffer[6];
	_recMsg.data[3] = _instance->_interruptDataBuffer[7];
	_recMsg.data[4] = _instance->_interruptDataBuffer[8];
	_recMsg.data[5] = _instance->_interruptDataBuffer[9];
	_recMsg.data[6] = _instance->_interruptDataBuffer[10];
	_recMsg.data[7] = _instance->_interruptDataBuffer[11];
	if (_instance) {
		_instance->_callback(&_recMsg);
	}
	data++;
}

uint8_t aCollectedData[12] = { 0 };
uint8_t aRxBuffer[12] = { 0 };

eLINError::eLINError CLIN::sendLINRequest(SLINMessage *msg) {

	unsigned char aTxBuffer[2] = { };


	aTxBuffer[0] = 0x55; //SyncField
	aTxBuffer[1] = ((msg->id & 0x3F) | addrParity(msg->id)); //Identifier

	//LIN

	HAL_UART_Receive_IT(_uartHandle, _interruptDataBuffer, msg->dlc + 4);
	HAL_LIN_SendBreak(_uartHandle);
	HAL_UART_Transmit(_uartHandle, (uint8_t*) aTxBuffer, 2, 5);


	return eLINError::NO_ERROR;
}

unsigned char CLIN::addrParity(unsigned char addr) {
	unsigned char p0 = BIT(addr,0) ^ BIT(addr, 1) ^ BIT(addr, 2) ^ BIT(addr, 4);
	unsigned char p1 = ~(BIT(addr, 1) ^ BIT(addr, 3) ^ BIT(addr, 4)
			^ BIT(addr, 5));
	return (p0 | (p1 << 1)) << 6;
}

unsigned char CLIN::dataChecksum(const unsigned char *message,
		unsigned char nBytes, unsigned short sum) {
	while (nBytes-- > 0)
		sum += *(message++);
	// Add the carry
	while (sum >> 8)  // In case adding the carry causes another carry
		sum = (sum & 255) + (sum >> 8);
	return (~sum);
}

// External C wrapper for the STM32 HAL library
extern "C" void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	CLIN::HAL_UART_RxCpltCallback(huart);
}

#endif
