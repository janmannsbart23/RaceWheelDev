/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#if defined(HAL_FDCAN_MODULE_ENABLED)

#include "CCANSTM32G4.hpp"

class CCANSTM32G4_impl {
public:
	CCANSTM32G4_impl(FDCAN_HandleTypeDef *hfdcan,
			INetworkDevice *networkDevice);

	eCanError::eCanError GetControllerState();
	eCanError::eCanError SendMessage(SCANMessage *msg);
	eCanError::eCanError GetMessage(SCANMessage *msg);
	eCanError::eCanError TryGetMessage(SCANMessage *msg);

private:
	eCanError::eCanError _controllerState;
	FDCAN_HandleTypeDef *_hfdcan;
	INetworkDevice *_networkDevice;
};

CCANSTM32G4_impl::CCANSTM32G4_impl(FDCAN_HandleTypeDef *hfdcan,
		INetworkDevice *networkDevice) {
	_hfdcan = hfdcan;

	if (HAL_FDCAN_Start(hfdcan) != HAL_OK) {
		_controllerState = eCanError::CANNOT_START;
	}

	_controllerState = eCanError::NO_ERROR;
}

eCanError::eCanError CCANSTM32G4_impl::GetControllerState() {
	return _controllerState;
}

eCanError::eCanError CCANSTM32G4_impl::SendMessage(SCANMessage *msg) {
	FDCAN_TxHeaderTypeDef TxHeader;
	TxHeader.Identifier = msg->id;
	if (msg->extendedID) {
		TxHeader.IdType = FDCAN_EXTENDED_ID;
	} else {
		TxHeader.IdType = FDCAN_STANDARD_ID;
	}

	TxHeader.TxFrameType = FDCAN_DATA_FRAME;

	if (msg->dlc == 0) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_0;
	} else if (msg->dlc == 1) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_1;
	} else if (msg->dlc == 2) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_2;
	} else if (msg->dlc == 3) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_3;
	} else if (msg->dlc == 4) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_4;
	} else if (msg->dlc == 5) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_5;
	} else if (msg->dlc == 6) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_6;
	} else if (msg->dlc == 7) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_7;
	} else if (msg->dlc == 8) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_8;
	} else if (msg->dlc == 12) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_12;
	} else if (msg->dlc == 16) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_16;
	} else if (msg->dlc == 20) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_20;
	} else if (msg->dlc == 24) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_24;
	} else if (msg->dlc == 32) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_32;
	} else if (msg->dlc == 48) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_48;
	} else if (msg->dlc == 64) {
		TxHeader.DataLength = FDCAN_DLC_BYTES_64;
	} else {
		TxHeader.DataLength = FDCAN_DLC_BYTES_0;
	}

	TxHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;

	if (msg->brs) {
		TxHeader.BitRateSwitch = FDCAN_BRS_ON;

		if (HAL_FDCAN_ConfigTxDelayCompensation(_hfdcan,
				_hfdcan->Init.DataTimeSeg1 * _hfdcan->Init.DataPrescaler, 0)
				!= HAL_OK) {
//            Error_Handler();
		}
		if (HAL_FDCAN_EnableTxDelayCompensation(_hfdcan) != HAL_OK) {
//            Error_Handler();
		}
	} else {
		TxHeader.BitRateSwitch = FDCAN_BRS_OFF;
	}

	if (msg->isFD) {
		TxHeader.FDFormat = FDCAN_FD_CAN;
	} else {
		TxHeader.FDFormat = FDCAN_CLASSIC_CAN;
	}

	TxHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
	TxHeader.MessageMarker = 0;

	if (HAL_FDCAN_AddMessageToTxFifoQ(_hfdcan, &TxHeader, msg->data)
			!= HAL_OK) {
		return eCanError::SEND_ERROR;
	}

	return eCanError::NO_ERROR;
}
eCanError::eCanError CCANSTM32G4_impl::GetMessage(SCANMessage *msg) {
	while (TryGetMessage(msg) != eCanError::NO_ERROR) {
	}
	return eCanError::NO_ERROR;
}
eCanError::eCanError CCANSTM32G4_impl::TryGetMessage(SCANMessage *msg) {
	if (HAL_FDCAN_GetRxFifoFillLevel(_hfdcan, FDCAN_RX_FIFO0) >= 1) {

		FDCAN_RxHeaderTypeDef RxHeader;

		if (HAL_FDCAN_GetRxMessage(_hfdcan, FDCAN_RX_FIFO0, &RxHeader,
				msg->data) != HAL_OK) {
			return eCanError::RECEIVE_ERROR;
		}
		if (RxHeader.RxFrameType == FDCAN_DATA_FRAME) {
			msg->id = RxHeader.Identifier;
			if (RxHeader.IdType == FDCAN_EXTENDED_ID) {
				msg->extendedID = true;
			} else {
				msg->extendedID = false;
			}

			if (RxHeader.DataLength == FDCAN_DLC_BYTES_0) {
				msg->dlc = 0;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_1) {
				msg->dlc = 1;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_2) {
				msg->dlc = 2;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_3) {
				msg->dlc = 3;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_4) {
				msg->dlc = 4;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_5) {
				msg->dlc = 5;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_6) {
				msg->dlc = 6;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_7) {
				msg->dlc = 7;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_8) {
				msg->dlc = 8;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_12) {
				msg->dlc = 12;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_16) {
				msg->dlc = 16;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_20) {
				msg->dlc = 20;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_24) {
				msg->dlc = 24;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_32) {
				msg->dlc = 32;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_48) {
				msg->dlc = 48;
			} else if (RxHeader.DataLength == FDCAN_DLC_BYTES_64) {
				msg->dlc = 64;
			}

			if (RxHeader.BitRateSwitch == FDCAN_BRS_ON) {
				msg->brs = true;
			} else {
				msg->brs = false;
			}

			if (RxHeader.FDFormat == FDCAN_FD_CAN) {
				msg->isFD = true;
			} else {
				msg->isFD = false;
			}
		} else {
			return eCanError::NO_DATA_FRAME;
		}

		return eCanError::NO_ERROR;
	} else {
		return eCanError::NO_MESSAGE_RECEIVED;
	}
}

CCANSTM32G4::CCANSTM32G4(FDCAN_HandleTypeDef *hfdcan,
		INetworkDevice *networkDevice) {
	_impl = new CCANSTM32G4_impl(hfdcan, networkDevice);
}

CCANSTM32G4::~CCANSTM32G4() {
}

eCanError::eCanError CCANSTM32G4::GetControllerState() {
	return _impl->GetControllerState();
}
eCanError::eCanError CCANSTM32G4::SendMessage(SCANMessage *msg) {
	return _impl->SendMessage(msg);
}
eCanError::eCanError CCANSTM32G4::GetMessage(SCANMessage *msg) {
	return _impl->GetMessage(msg);
}
eCanError::eCanError CCANSTM32G4::TryGetMessage(SCANMessage *msg) {
	return _impl->TryGetMessage(msg);
}

#endif
