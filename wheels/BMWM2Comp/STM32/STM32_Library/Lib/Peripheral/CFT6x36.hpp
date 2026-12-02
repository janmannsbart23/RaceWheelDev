/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED
/**
 * TODO check
 */

#pragma once

#include "stm32g4xx_hal.h"
#include "II2CDevice.hpp"

#define DEFAULT_FT6x36_I2C_ADR 0x38

#define FT6X36_REG_DEVICE_MODE			0x00
#define FT6X36_REG_GESTURE_ID			0x01
#define FT6X36_REG_NUM_TOUCHES			0x02
#define FT6X36_REG_P1_XH				0x03
#define FT6X36_REG_P1_XL				0x04
#define FT6X36_REG_P1_YH				0x05
#define FT6X36_REG_P1_YL				0x06
#define FT6X36_REG_P1_WEIGHT			0x07
#define FT6X36_REG_P1_MISC				0x08
#define FT6X36_REG_P2_XH				0x09
#define FT6X36_REG_P2_XL				0x0A
#define FT6X36_REG_P2_YH				0x0B
#define FT6X36_REG_P2_YL				0x0C
#define FT6X36_REG_P2_WEIGHT			0x0D
#define FT6X36_REG_P2_MISC				0x0E
#define FT6X36_REG_THRESHHOLD			0x80
#define FT6X36_REG_FILTER_COEF			0x85
#define FT6X36_REG_CTRL					0x86
#define FT6X36_REG_TIME_ENTER_MONITOR	0x87
#define FT6X36_REG_TOUCHRATE_ACTIVE		0x88
#define FT6X36_REG_TOUCHRATE_MONITOR	0x89 // value in ms
#define FT6X36_REG_RADIAN_VALUE			0x91
#define FT6X36_REG_OFFSET_LEFT_RIGHT	0x92
#define FT6X36_REG_OFFSET_UP_DOWN		0x93
#define FT6X36_REG_DISTANCE_LEFT_RIGHT	0x94
#define FT6X36_REG_DISTANCE_UP_DOWN		0x95
#define FT6X36_REG_DISTANCE_ZOOM		0x96
#define FT6X36_REG_LIB_VERSION_H		0xA1
#define FT6X36_REG_LIB_VERSION_L		0xA2
#define FT6X36_REG_CHIPID				0xA3
#define FT6X36_REG_INTERRUPT_MODE		0xA4
#define FT6X36_REG_POWER_MODE			0xA5
#define FT6X36_REG_FIRMWARE_VERSION		0xA6
#define FT6X36_REG_PANEL_ID				0xA8
#define FT6X36_REG_STATE				0xBC

#define FT6X36_PMODE_ACTIVE				0x00
#define FT6X36_PMODE_MONITOR			0x01
#define FT6X36_PMODE_STANDBY			0x02
#define FT6X36_PMODE_HIBERNATE			0x03

/* Possible values returned by FT6X36_GEST_ID_REG */
#define FT6X36_GEST_ID_NO_GESTURE       0x00
#define FT6X36_GEST_ID_MOVE_UP          0x10
#define FT6X36_GEST_ID_MOVE_RIGHT       0x14
#define FT6X36_GEST_ID_MOVE_DOWN        0x18
#define FT6X36_GEST_ID_MOVE_LEFT        0x1C
#define FT6X36_GEST_ID_ZOOM_IN          0x48
#define FT6X36_GEST_ID_ZOOM_OUT         0x49

#define FT6X36_VENDID					0x11
#define FT6206_CHIPID					0x06
#define FT6236_CHIPID					0x36
#define FT6336_CHIPID					0x64

#define FT6X36_DEFAULT_THRESHOLD		22

namespace eConfigBusVoltageRange {
enum eConfigBusVoltageRange {
	CONFIG_BVOLTAGERANGE_16V = (0x0000),  // 0-16V Range
	CONFIG_BVOLTAGERANGE_32V = (0x2000),  // 0-32V Range
};
}

namespace eTouchGesture {
enum eTouchGesture {
	NO_GESTURE = 0x00,
	MOVE_UP = 0x10,
	MOVE_RIGHT = 0x14,
	MOVE_DOWN = 0x18,
	MODE_LEFT = 0x1C,
	ZOOM_IN = 0x48,
	ZOOM_OUT = 0x49
};
}

namespace eTouchPoint {
struct sTouchPoint {
	uint8_t touchPoint;
	uint8_t eventFlag;
	uint16_t touchX;
	uint16_t touchY;
	uint8_t touchID;
	uint8_t weight;
	uint8_t area;
};
} // namespace ePeripheralEvent

namespace eTouchEvent {
struct sTouchEvent {
	eTouchPoint::sTouchPoint touchPoint1;
	eTouchPoint::sTouchPoint touchPoint2;
	eTouchGesture::eTouchGesture gesture;
	uint8_t touchPoints;
};
} // namespace ePeripheralEvent

class CFT6x36: public II2CDevice {

public:
	CFT6x36(I2C_HandleTypeDef *hi2c);
	virtual ~CFT6x36();

	eTouchGesture::eTouchGesture GetTouchGesture();
	uint8_t GetTouchPoints();
	bool ReadTouchData(eTouchEvent::sTouchEvent *touchEvent);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	I2C_HandleTypeDef *_hi2c;

	uint8_t _txData[3] = { 0 };
	uint8_t _rxData[16] = { 0 };

	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _detectedDeviceAdr;
};

#endif
