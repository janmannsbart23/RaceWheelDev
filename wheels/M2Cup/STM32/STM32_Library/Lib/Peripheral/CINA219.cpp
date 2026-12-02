/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CINA219.hpp"

CINA219::CINA219(I2C_HandleTypeDef *hi2c, int customDeviceID) {
	_hi2c = hi2c;

	_currentDivider_mA = 0;
	_powerMultiplier_mW = 0.0f;

	_isDeviceInitialied = false;
	_isDeviceDetected = false;

	_customDeviceID = customDeviceID;

}

CINA219::~CINA219() {
}

ePeripheralError::ePeripheralError CINA219::InitDevice() {
	if (CheckDeviceAvailable(_hi2c, _customDeviceID)) {
		_detectedDeviceAdr = _customDeviceID;
		_isDeviceDetected = true;
	} else {
		_detectedDeviceAdr = -1;
		return ePeripheralError::ERROR_DEVICE_ADR_NOT_FOUND;
	}

	if (_detectedDeviceAdr != -1) {

		// By default we use a pretty huge range for the input voltage,
		// which probably isn't the most appropriate choice for system
		// that don't use a lot of power.  But all of the calculations
		// are shown below if you want to change the settings.  You will
		// also need to change any relevant register settings, such as
		// setting the VBUS_MAX to 16V instead of 32V, etc.

		/**
		 V_BUS_MAX = 32V
		 V_SHUNT_MAX = 0.32
		 R_SHUNT = 0.05

		 MaxPossible_I = VSHUNT_MAX / RSHUNT
		 MaxPossible_I = 6.4A

		 MaxExpected_I = 4A

		 MinimumLSB = MaxExpected_I/32767
		 MinimumLSB = 0.000112              (122uA per bit)

		 MaximumLSB = MaxExpected_I/4096
		 MaximumLSB = 0.0009033203125              (976uA per bit)

		 4. Choose an LSB between the min and max values
		    (Preferrably a roundish number close to MinLSB)
		 	 CurrentLSB = 0.00015 (150uA per bit)

		 5. Compute the calibration register
		 	 Cal = trunc (0.04096 / (0.00015 * RSHUNT))
		 	 Cal = 5.440 (0x1540)

		 6. Calculate the power LSB
		 	PowerLSB = 20 * CurrentLSB
			PowerLSB = 0.003 (3mW per bit)

		 7. Compute the maximum current and shunt voltage values before overflow

			Max_Current = Current_LSB * 32767
			Max_Current = 4.91505A before overflow


		8. Compute the Maximum Power
			MaximumPower = Max_Current_Before_Overflow * VBUS_MAX
			MaximumPower = 4.91505 * 32V
			MaximumPower = 157.2816W
		 */

		// VBUS_MAX = 16V             (Assumes 16)
		// VSHUNT_MAX = 0.32          (Assumes Gain 8, 320mV, can also be 0.16, 0.08, 0.04)
		// RSHUNT = 0.05               (Resistor value in ohms)
		// 1. Determine max possible current
		// MaxPossible_I = VSHUNT_MAX / RSHUNT
		// MaxPossible_I = 6.4A
		// 2. Determine max expected current
		// MaxExpected_I = 6.0A
		// 3. Calculate possible range of LSBs (Min = 15-bit, Max = 12-bit)
		// MinimumLSB = MaxExpected_I/32767
		// MinimumLSB = 0.000183              (183uA per bit)
		// MaximumLSB = MaxExpected_I/4096
		// MaximumLSB = 0.001465              (1465uA per bit)
		// 4. Choose an LSB between the min and max values
		//    (Preferrably a roundish number close to MinLSB)
		// CurrentLSB = 0.0002 (200uA per bit)
		// 5. Compute the calibration register
		// Cal = trunc (0.04096 / (Current_LSB * RSHUNT))
		// Cal = 4096 (0x1000)

		//	_calValue = 4096;
		_calValue = 5440;


		// 6. Calculate the power LSB
		// PowerLSB = 20 * CurrentLSB
		// PowerLSB = 0.004 (4mW per bit)

		// 7. Compute the maximum current and shunt voltage values before overflow
		//
		// Max_Current = Current_LSB * 32767
		// Max_Current = 6.5534A before overflow
		//
		// If Max_Current > Max_Possible_I then
		//    Max_Current_Before_Overflow = MaxPossible_I
		// Else
		//    Max_Current_Before_Overflow = Max_Current
		// End If
		//
		// Max_ShuntVoltage = Max_Current_Before_Overflow * RSHUNT
		// Max_ShuntVoltage = 0.32V
		//
		// If Max_ShuntVoltage >= VSHUNT_MAX
		//    Max_ShuntVoltage_Before_Overflow = VSHUNT_MAX
		// Else
		//    Max_ShuntVoltage_Before_Overflow = Max_ShuntVoltage
		// End If

		// 8. Compute the Maximum Power
		// MaximumPower = Max_Current_Before_Overflow * VBUS_MAX
		// MaximumPower = 6.4 * 16V
		// MaximumPower = 102.4W

		// Set multipliers to convert raw current/power values
//		_currentDivider_mA = 5;  // Current LSB = 200uA per bit (1000/200 = 5)
//		_powerMultiplier_mW = 4;     // Power LSB = 4mW per bit
		_currentDivider_mA = 6.6666666;  // Current LSB = 150uA per bit (1000/150 = 6.66)
		_powerMultiplier_mW = 3;     // Power LSB = 4mW per bit

		// Set Calibration register to 'Cal' calculated above

		_txData[0] = I2C_REGISTER_INA219_CALIBRATION;
		_txData[1] = (uint8_t) ((_calValue >> 8) & 0xFF);
		_txData[2] = (uint8_t) (_calValue & 0xFF);

		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 3, 1000);

		// Set Config register to take into account the settings above
		uint16_t config = eConfigBusVoltageRange::CONFIG_BVOLTAGERANGE_32V
				| eConfigGain::CONFIG_GAIN_8_320MV
				| eConfigBusADCResolution::CONFIG_BADCRES_12BIT
				| eConfigShuntADCResolution::CONFIG_SADCRES_12BIT_16S_8510US
				| eConfigMode::CONFIG_MODE_SANDBVOLT_CONTINUOUS;

		_txData[0] = I2C_REGISTER_INA219_CONFIG;
		_txData[1] = (uint8_t) ((config >> 8) & 0xFF);
		_txData[2] = (uint8_t) (config & 0xFF);

		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 3, 1000);

		_isDeviceInitialied = true;
		return ePeripheralError::NO_ERROR;
	} else {
		_isDeviceInitialied = false;
		return ePeripheralError::ERROR_WHILE_INITIALIZING;
	}
}

bool CINA219::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CINA219::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}
bool CINA219::IsDeviceDetected() {
	return _isDeviceDetected;
}

float CINA219::GetBusVoltage() {

	_txData[0] = I2C_REGISTER_INA219_BUS_VOLTAGE;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	// Shift to the right 3 to drop CNVR and OVF and multiply by LSB

	return ((((_rxData[0] << 8) | _rxData[1]) >> 3) * 4) * 0.001;
}
float CINA219::GetShuntVoltage() {
	_txData[0] = I2C_REGISTER_INA219_SHUNT_VOLTAGE;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	// Shift to the right 3 to drop CNVR and OVF and multiply by LSB

	return ((((_rxData[0] << 8) | _rxData[1]) >> 3) * 4) * 0.001;
}
float CINA219::GetCurrent() {

	_txData[0] = I2C_REGISTER_INA219_CURRENT;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	//check sign
	if((_rxData[0] >> 7) == 0x01){
			uint16_t test1 = (((_rxData[0]) << 8) | _rxData[1]);
			uint16_t test2 = ~test1 +1;
			float abc = test2 / _currentDivider_mA * 0.001;


			return abc; //((_rxData[0] << 8) | _rxData[1]) / _currentDivider_mA * 0.001;
	}else{
		return (((_rxData[0]) << 8) | _rxData[1]) / _currentDivider_mA * 0.001;
	}

//	uint16_t test1 = (((_rxData[0]) << 8) | _rxData[1]);
//	uint16_t test2 = ~test1;
//	float abc = test2 / _currentDivider_mA * 0.001;
//
//	return abc; //((_rxData[0] << 8) | _rxData[1]) / _currentDivider_mA * 0.001;
//	return (((_rxData[0]) << 8) | _rxData[1]) / _currentDivider_mA * 0.001;
}
float CINA219::GetPower() {
	_txData[0] = I2C_REGISTER_INA219_POWER;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
			_txData, 1, 1000);
	HAL_I2C_Master_Receive(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _rxData,
			2, 1000);

	// Shift to the right 3 to drop CNVR and OVF and multiply by LSB

	return ((((_rxData[0] << 8) | _rxData[1]) >> 3) * 4) * 0.001;
}

#endif
