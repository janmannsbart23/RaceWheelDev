/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#include "CHT16K33.hpp"

CHT16K33::CHT16K33(I2C_HandleTypeDef *hi2c,
		eHT16K33SegmentMode::eHT16K33SegmentMode segments, int digitCount,
		eHT16K33Alignment::eHT16K33Alignment alignment) {

	_hi2c = hi2c;
	_alignment = alignment;
	_digitCount = digitCount;
	_segments = segments;
	_currentPosition = 0;

	if (CheckDeviceAvailable(hi2c, DEFAULT_HT16K33_I2C_ADR)) {
		_detectedDeviceAdr = DEFAULT_HT16K33_I2C_ADR;
		_isDeviceDetected = true;
	} else {
		_isDeviceDetected = false;
	}
}

CHT16K33::~CHT16K33() {
}

ePeripheralError::ePeripheralError CHT16K33::InitDevice() {

	if (_isDeviceDetected) {

		_txData[0] = HT16K33_OSZILLATOR_ON_CMD;
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1),
				_txData, 1, 1000);

		SetBrightness(15);
		SetBlinkFrequenzy(eHT16K33BlinkFrequenzy::HT16K33_BLINK_DISPLAYON);

		_isDeviceInitialied = true;
		return ePeripheralError::NO_ERROR;
	} else {
		return ePeripheralError::ERROR_NOT_INITIALIZED;
	}

}

bool CHT16K33::SetBrightness(char brightness) {
	if (brightness > 15) {
		brightness = 15;
	}
	_txData[0] = HT16K33_BRIGHTNESS_CMD | brightness;
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _txData, 1, 1000);

	return true;
}
bool CHT16K33::SetBlinkFrequenzy(
		eHT16K33BlinkFrequenzy::eHT16K33BlinkFrequenzy freq) {

	if (freq > 7) {
		freq = (eHT16K33BlinkFrequenzy::eHT16K33BlinkFrequenzy) 0; // turn off if not sure
	}
	_txData[0] = HT16K33_BLINK_CMD | ((char) freq);
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _txData, 1, 1000);

	return true;
}

bool CHT16K33::IsDeviceInitialized() {
	return _isDeviceInitialied;
}

int CHT16K33::GetCurrentI2CAdr() {
	return _detectedDeviceAdr;
}
bool CHT16K33::IsDeviceDetected() {
	return _isDeviceDetected;
}

size_t CHT16K33::Write(uint8_t value) {
	if (value == '.' || value == ',' || value == ':' || value == ';') // dots need a special handling
			{

		if (_segments == eHT16K33SegmentMode::SEGMENT_7) {
			_displaybuffer[_lastPosition] |= SEG_DP;
		} else if (_segments == eHT16K33SegmentMode::SEGMENT_14) {
			_displaybuffer[_lastPosition] |= SEG14_DP;
		}
	} else if (value > 31 && value < 128) // write Printable ASCII characters to display
			{
		if (_segments == eHT16K33SegmentMode::SEGMENT_7) {
			_lastBitmap = charTable[value - 32]; // the table starts with the first Printable character at 32
		} else if (_segments == eHT16K33SegmentMode::SEGMENT_14) {
			_lastBitmap = charTable14[value - 32];
		}

		_lastPosition = _currentPosition;

		_displaybuffer[_currentPosition] = _lastBitmap;

		_currentPosition++;
	} else if (value == 176) { //degree
		if (_segments == eHT16K33SegmentMode::SEGMENT_7) {
			_lastBitmap = SEG_A | SEG_B | SEG_G | SEG_F;
		} else if (_segments == eHT16K33SegmentMode::SEGMENT_14) {
			_lastBitmap = SEG14_A | SEG14_B | SEG14_G1 | SEG14_G2 | SEG14_F;
		}

		_lastPosition = _currentPosition;

		//WriteLowLevel(_currentPosition, _lastBitmap);
		_displaybuffer[_currentPosition] = _lastBitmap;

		_currentPosition++;

		if (_currentPosition >= _digitCount) {
			_currentPosition = 0;
		}
	} else if (value == 10) //new line
			{

		while (_currentPosition < _digitCount) {
			if (_segments == eHT16K33SegmentMode::SEGMENT_7) {
				_lastBitmap = charTable[0];
			} else if (_segments == eHT16K33SegmentMode::SEGMENT_14) {
				_lastBitmap = charTable14[0];
			}

			//WriteLowLevel(_currentPosition, _lastBitmap);
			_displaybuffer[_currentPosition] = _lastBitmap;

			_currentPosition++;
		}

		WriteLowLevelAll();

		_currentPosition = 0;
	}
	return 1; // assume sucess
}

void CHT16K33::SetCursor(uint8_t newPosition) { // Set the cursor for the next writing position
	_currentPosition = newPosition;
}

void CHT16K33::SetValueRaw(uint16_t newValue) {
	_displaybuffer[_currentPosition] = newValue;
	_lastPosition = _currentPosition;
	_currentPosition++;
}

void CHT16K33::Flush() {
	for (int i = 0; i < _digitCount; i++) {
		uint8_t reg = (i % _digitCount) * 2;

		_txData[0] = reg;                      // Register  (uint8_t)digit * 2
		_txData[1] = (_displaybuffer[i] & 0xFF); // nibble
		_txData[2] = (_displaybuffer[i] >> 8);   // nibble
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _txData, 3, 1000);
	}
}

void CHT16K33::WriteLowLevel(uint8_t position, uint16_t bitmask) {
	uint8_t reg = (position % _digitCount) * 2;

	_txData[0] = reg;                      // Register  (uint8_t)digit * 2
	_txData[1] = (bitmask & 0xFF); // nibble
	_txData[2] = (bitmask >> 8);   // nibble
	HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _txData, 3, 1000);
}

void CHT16K33::WriteLowLevelAll() {

	if (_alignment == eHT16K33Alignment::RIGHT) {
		for (int i = 0; i < _digitCount; i++) {
			if (_displaybuffer[_digitCount - 1] == charTable[0]) {
				//rotate
				for (int ii = _digitCount; ii > 0; ii--) {
					int tmp = _displaybuffer[ii - 1];
					_displaybuffer[ii - 1] = _displaybuffer[ii];
					_displaybuffer[ii] = tmp;
				}
			}
		}
	}

	for (int i = 0; i < _digitCount; i++) {
		uint8_t reg = (i % _digitCount) * 2;

		_txData[0] = reg;                      // Register  (uint8_t)digit * 2
		_txData[1] = (_displaybuffer[i] & 0xFF); // nibble
		_txData[2] = (_displaybuffer[i] >> 8);   // nibble
		HAL_I2C_Master_Transmit(_hi2c, (uint16_t) (_detectedDeviceAdr << 1), _txData, 3, 1000);
	}
}

size_t CHT16K33::Write(const uint8_t *buffer, size_t size) {
	size_t n = 0;
	while (size--) {
		n += Write(*buffer++);
	}
	return n;
}

size_t CHT16K33::Print(const char str[]) {
	return Write(str);
}

size_t CHT16K33::Print(char c) {
	return Write(c);
}

size_t CHT16K33::Print(unsigned char b, int base) {
	return Print((unsigned long) b, base);
}

size_t CHT16K33::Print(int n, int base) {
	return Print((long) n, base);
}

size_t CHT16K33::Print(unsigned int n, int base) {
	return Print((unsigned long) n, base);
}

size_t CHT16K33::Print(long n, int base) {
	int t = 0;
	if (base == 10 && n < 0) {
		t = Print('-');
		n = -n;
	}
	return PrintNumber(static_cast<unsigned long>(n), base) + t;
}

size_t CHT16K33::Print(unsigned long n, int base) {
	if (base == 0) {
		return Write(n);
	} else {
		return PrintNumber(n, base);
	}
}

size_t CHT16K33::Print(long long n, int base) {
	int t = 0;
	if (base == 10 && n < 0) {
		t = Print('-');
		n = -n;
	}
	return PrintNumber(static_cast<unsigned long long>(n), base) + t;
}

size_t CHT16K33::Print(unsigned long long n, int base) {
	if (base == 0) {
		return Write(n);
	} else {
		return PrintNumber(n, base);
	}
}

size_t CHT16K33::Print(double n, int digits) {
	return PrintFloat(n, digits);
}

size_t CHT16K33::Println(void) {
	return Print("\r\n");
}

size_t CHT16K33::Println(const char c[]) {
	size_t n = Print(c);
	n += Println();
	return n;
}

size_t CHT16K33::Println(char c) {
	size_t n = Print(c);
	n += Println();
	return n;
}

size_t CHT16K33::Println(unsigned char b, int base) {
	size_t n = Print(b, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(int num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(unsigned int num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(long num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(unsigned long num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(long long num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(unsigned long long num, int base) {
	size_t n = Print(num, base);
	n += Println();
	return n;
}

size_t CHT16K33::Println(double num, int digits) {
	size_t n = Print(num, digits);
	n += Println();
	return n;
}

// Private Methods /////////////////////////////////////////////////////////////

size_t CHT16K33::PrintNumber(unsigned long n, uint8_t base) {
	char buf[8 * sizeof(n) + 1]; // Assumes 8-bit chars plus zero byte.
	char *str = &buf[sizeof(buf) - 1];

	*str = '\0';

	// prevent crash if called with base == 1
	if (base < 2) {
		base = 10;
	}

	do {
		char c = n % base;
		n /= base;

		*--str = c < 10 ? c + '0' : c + 'A' - 10;
	} while (n);

	return Write(str);
}

size_t CHT16K33::PrintNumber(unsigned long long n, uint8_t base) {
	char buf[8 * sizeof(n) + 1]; // Assumes 8-bit chars plus zero byte.
	char *str = &buf[sizeof(buf) - 1];

	*str = '\0';

	// prevent crash if called with base == 1
	if (base < 2) {
		base = 10;
	}

	do {
		auto m = n;
		n /= base;
		char c = m - base * n;

		*--str = c < 10 ? c + '0' : c + 'A' - 10;
	} while (n);

	return Write(str);
}

size_t CHT16K33::PrintFloat(double number, uint8_t digits) {
	size_t n = 0;
//TODO
//    if(isnan(number)) {
//        return Print("nan");
//    }
//    if(isinf(number)) {
//        return Print("inf");
//    }
	if (number > 4294967040.0) {
		return Print("ovf");    // constant determined empirically
	}
	if (number < -4294967040.0) {
		return Print("ovf");    // constant determined empirically
	}

	// Handle negative numbers
	if (number < 0.0) {
		n += Print('-');
		number = -number;
	}

	// Round correctly so that Print(1.999, 2) Prints as "2.00"
	double rounding = 0.5;
	for (uint8_t i = 0; i < digits; ++i) {
		rounding /= 10.0;
	}

	number += rounding;

	// Extract the integer part of the number and Print it
	unsigned long int_part = (unsigned long) number;
	double remainder = number - (double) int_part;
	n += Print(int_part);

	// Print the decimal point, but only if there are digits beyond
	if (digits > 0) {
		n += Print(".");
	}

	// Extract digits from the remainder one at a time
	while (digits-- > 0) {
		remainder *= 10.0;
		int toPrint = int(remainder);
		n += Print(toPrint);
		remainder -= toPrint;
	}

	return n;
}

#endif
