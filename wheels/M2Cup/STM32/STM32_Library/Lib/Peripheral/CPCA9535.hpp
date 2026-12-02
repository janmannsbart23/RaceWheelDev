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

#define DEFAULT_PCA9535_I2C_ADR 0x20

#define I2C_REGISTER_PCA9535_INPUT_PORT_0 0x00
#define I2C_REGISTER_PCA9535_INPUT_PORT_1 0x01
#define I2C_REGISTER_PCA9535_OUTPUT_PORT_0 0x02
#define I2C_REGISTER_PCA9535_OUTPUT_PORT_1 0x03
#define I2C_REGISTER_PCA9535_POLARITY_PORT_0 0x04
#define I2C_REGISTER_PCA9535_POLARITY_PORT_1 0x05
#define I2C_REGISTER_PCA9535_CONFIG_PORT_0 0x06
#define I2C_REGISTER_PCA9535_CONFIG_PORT_1 0x07

namespace ePCA9535PinMode {
enum ePCA9535PinMode {
	OUTPUT = 0x00, INPUT = 0x01
};
}

namespace ePCA9535PinState {
enum ePCA9535PinState {
	LOW = 0x00, HIGH = 0x01
};
}

namespace ePCA9535InvertedMode {
enum ePCA9535InvertedMode {
	NON_INVERTED = 0x00, INVERTED = 0x01
};
}

namespace ePCA9535Port {
enum ePCA9535Port {
	PORT0, PORT1
};
}

namespace ePCA9535GPIO {
enum ePCA9535GPIO {
	GPIO_0 = 0x00,
	GPIO_1 = 0x01,
	GPIO_2 = 0x02,
	GPIO_3 = 0x03,
	GPIO_4 = 0x04,
	GPIO_5 = 0x05,
	GPIO_6 = 0x06,
	GPIO_7 = 0x07,
	GPIO_8 = 0x00FF,
	GPIO_9 = 0x01FF,
	GPIO_10 = 0x02FF,
	GPIO_11 = 0x03FF,
	GPIO_12 = 0x04FF,
	GPIO_13 = 0x05FF,
	GPIO_14 = 0x06FF,
	GPIO_15 = 0x07FF,
};
}

class CPCA9535: public II2CDevice {

public:
	CPCA9535(I2C_HandleTypeDef *hi2c);
	virtual ~CPCA9535();

	bool SetMode(ePCA9535Port::ePCA9535Port port,
			ePCA9535GPIO::ePCA9535GPIO pin, ePCA9535PinMode::ePCA9535PinMode mode);
	bool SetState(ePCA9535Port::ePCA9535Port port,
			ePCA9535GPIO::ePCA9535GPIO pin, ePCA9535PinState::ePCA9535PinState state);
	ePCA9535PinMode::ePCA9535PinMode GetMode(ePCA9535Port::ePCA9535Port port,
			ePCA9535GPIO::ePCA9535GPIO pin);
	ePCA9535PinState::ePCA9535PinState GetState(ePCA9535Port::ePCA9535Port port,
			ePCA9535GPIO::ePCA9535GPIO pin);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	I2C_HandleTypeDef *_hi2c;

	uint8_t _txData[3] = { 0 };
	uint8_t _rxData[2] = { 0 };

	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _lastTimeMessured;
	int _detectedDeviceAdr;
	int _lastBrightnessReading;
};

#endif
