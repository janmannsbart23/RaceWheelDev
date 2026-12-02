/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_I2C_MODULE_ENABLED

#pragma once

#include "stm32g4xx_hal.h"
#include <cstring>

#include "II2CDevice.hpp"

#define DEFAULT_HT16K33_I2C_ADR 0x70

#define HT16K33_OSZILLATOR_ON_CMD 0x21
#define HT16K33_BRIGHTNESS_CMD 0xE0 ///< I2C register for BRIGHTNESS setting

#define HT16K33_BLINK_CMD 0x80 ///< I2C register for BLINK setting

#define HT16K33_BP_POSITION 0x80

#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2

// 7 Segment
// This is the most common segment definition
// match LED segment of display to hardware
//                       .GFEDCBA
const uint8_t SEG_A = 0b00000001;
const uint8_t SEG_B = 0b00000010;
const uint8_t SEG_C = 0b00000100;
const uint8_t SEG_D = 0b00001000;
const uint8_t SEG_E = 0b00010000;
const uint8_t SEG_F = 0b00100000;
const uint8_t SEG_DP = 0b10000000;
const uint8_t SEG_G = 0b01000000;

// 14 segment
//                        .PONMLKHGFEDCBA

const uint16_t SEG14_A = (1 << 0);   //A
const uint16_t SEG14_B = (1 << 1);   //B
const uint16_t SEG14_C = (1 << 2);   //C
const uint16_t SEG14_D = (1 << 3);   //D
const uint16_t SEG14_E = (1 << 4);   //E
const uint16_t SEG14_F = (1 << 5);   //F
const uint16_t SEG14_G1 = (1 << 6);   //G1
const uint16_t SEG14_G2 = (1 << 7);   //G2
const uint16_t SEG14_H = (1 << 8);   //H
const uint16_t SEG14_J = (1 << 9);   //j
const uint16_t SEG14_K = (1 << 10);  //K
const uint16_t SEG14_L = (1 << 11);  //L
const uint16_t SEG14_M = (1 << 12);  //M
const uint16_t SEG14_N = (1 << 13);  //N
const uint16_t SEG14_DP = (1 << 14); //DP

/* *******************************************************************
 Characterset for 7 segment
 * ******************************************************************/

const static uint8_t charTable[] = { 0,                        //     32   space
		SEG_B | SEG_C | SEG_DP,                                        // !   33
		SEG_B | SEG_F,                                                 // "   34
		0,                                                             // #   35
		SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                         // $   36
		SEG_A | SEG_B | SEG_F | SEG_G,                                 // %   37
		0,                                                             // &   38
		SEG_B,                                                         // '   39
		SEG_A | SEG_D | SEG_E | SEG_F,                                 // (   40
		SEG_A | SEG_B | SEG_C | SEG_D,                                 // )   41
		0,                                  // *   42   no character on 7segment
		0,                                  // +   43   no character on 7segment
		0,                      // ,   44   will be handled in the write methode
		SEG_G,                                                         // -   45
		0,                      // .   46   will be handled in the write methode
		SEG_B | SEG_E | SEG_G,                                         // /   47
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,                 // 0   48
		SEG_B | SEG_C,                                                 // 1   49
		SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,                         // 2   50
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_G,                         // 3   51
		SEG_B | SEG_C | SEG_F | SEG_G,                                 // 4   52
		SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                         // 5   53
		SEG_A | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,                 // 6   54
		SEG_A | SEG_B | SEG_C,                                         // 7   55
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,         // 8   56
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,                 // 9   57
		0,                      // :   58   will be handled in the write methode
		0,                      // ;   59   will be handled in the write methode
		SEG_D | SEG_E | SEG_G,                                         // <   60
		SEG_G,                                                         // =   61
		SEG_C | SEG_D | SEG_G,                                         // >   62
		SEG_A | SEG_B | SEG_E | SEG_G,                                 // ?   63
		0,                                                             // @   64
		SEG_A | SEG_B | SEG_C | SEG_E | SEG_F | SEG_G,                 // A   65
		SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,                         // B
		SEG_A | SEG_D | SEG_E | SEG_F,                                 // C
		SEG_B | SEG_C | SEG_D | SEG_E | SEG_G,                         // D
		SEG_A | SEG_D | SEG_E | SEG_F | SEG_G,                         // E
		SEG_A | SEG_E | SEG_F | SEG_G,                                 // F
		SEG_A | SEG_C | SEG_D | SEG_E | SEG_F,                         // G
		SEG_B | SEG_C | SEG_E | SEG_F | SEG_G,                         // H
		SEG_B | SEG_C,                                                 // I
		SEG_B | SEG_C | SEG_D | SEG_E,                                 // J
		SEG_A | SEG_C | SEG_E | SEG_F | SEG_G,                         // K
		SEG_D | SEG_E | SEG_F,                                         // L
		SEG_A | SEG_C | SEG_E,                                         // M
		SEG_C | SEG_E | SEG_G,                                         // N
		SEG_C | SEG_D | SEG_E | SEG_G,                                 // O
		SEG_A | SEG_B | SEG_E | SEG_F | SEG_G,                         // P
		SEG_A | SEG_B | SEG_C | SEG_F | SEG_G,                         // Q
		SEG_E | SEG_G,                                                 // R
		SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                         // S
		SEG_D | SEG_E | SEG_F | SEG_G,                                 // T
		SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,                         // U
		SEG_C | SEG_D | SEG_E,                                         // V
		SEG_B | SEG_D | SEG_F,                                         // W
		SEG_B | SEG_C | SEG_E | SEG_F | SEG_G,                         // X
		SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,                         // Y
		SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,                         // Z   90
		SEG_A | SEG_D | SEG_E | SEG_F,                                 // [   91
		SEG_C | SEG_F | SEG_G, /* \   92 backslash*/
		SEG_A | SEG_B | SEG_C | SEG_D,                                 // ]   93
		SEG_A,                                                         // ^   94
		SEG_D,                                              // _   95 underscore
		SEG_B,                                                         // `   96
		SEG_C | SEG_D | SEG_E | SEG_G | SEG_DP,                        // a   97
		SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,                         // b   98
		SEG_D | SEG_E | SEG_G,                                         // c   99
		SEG_B | SEG_C | SEG_D | SEG_E | SEG_G,                        // d   100
		SEG_A | SEG_D | SEG_E | SEG_F | SEG_G,                        // e   101
		SEG_A | SEG_E | SEG_F | SEG_G,                                // f   102
		SEG_A | SEG_C | SEG_D | SEG_E | SEG_F, // g G 103 capital letter will be used
		SEG_B | SEG_C | SEG_E | SEG_F | SEG_G,                        // h   104
		SEG_C,                                                        // i   105
		SEG_C | SEG_D,                                                // j   106
		SEG_A | SEG_C | SEG_E | SEG_F | SEG_G,                        // k   107
		SEG_E | SEG_F,                                                // l   108
		SEG_A | SEG_C | SEG_E,                         // m n 109 n will be used
		SEG_C | SEG_E | SEG_G,                                        // n   110
		SEG_C | SEG_D | SEG_E | SEG_G,                                // o   111
		SEG_A | SEG_B | SEG_E | SEG_F | SEG_G,                        // p P 112
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_DP,               // q Q 113
		SEG_E | SEG_G,                                                // r   114
		SEG_A | SEG_C | SEG_D | SEG_F | SEG_G,                        // s S 115
		SEG_D | SEG_E | SEG_F | SEG_G,                                // t   116
		SEG_C | SEG_D | SEG_E,                                        // u   117
		SEG_C | SEG_D | SEG_E,                         // v u 118 u will be used
		SEG_C | SEG_D | SEG_E,                         // w u 119 u will be used
		SEG_B | SEG_C | SEG_E | SEG_F | SEG_G,                        // x   120
		SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,                        // y Y 121
		SEG_A | SEG_B | SEG_D | SEG_E | SEG_G,                        // z Z 122
		SEG_A | SEG_D | SEG_E | SEG_F,                                // {   123
		SEG_B | SEG_C,                                                // |   124
		SEG_A | SEG_B | SEG_C | SEG_D,                                // }   125
		SEG_G,                                                        // ~   126
		SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G | SEG_DP //   127 all segments
};

/* *******************************************************************
 Characterset for 14 segment
 * ******************************************************************/

const static uint16_t charTable14[] = { 0,                     //     32   space
		SEG14_B | SEG14_C | SEG14_DP,                                  // !   33
		SEG14_B | SEG14_J,                                             // "   34
		0,                                                             // #   35
		SEG14_A | SEG14_C | SEG14_D | SEG14_F | SEG14_G1,              // $   36
		SEG14_A | SEG14_B | SEG14_F | SEG14_G1 | SEG14_G2,             // %   37
		0,                                                             // &   38
		SEG14_J,                                                       // '   39
		SEG14_K | SEG14_L,                                             // (   40
		SEG14_H | SEG14_N,                                             // )   41
		SEG14_G1 | SEG14_G2 | SEG14_K | SEG14_L | SEG14_N | SEG14_H,   // *   42
		SEG14_G1 | SEG14_G2 | SEG14_M | SEG14_J, // +   43   no character on 7segment
		0,                      // ,   44   will be handled in the write methode
		SEG14_G2,                                                      // -   45
		0,                      // .   46   will be handled in the write methode
		SEG14_K | SEG14_N,                                             // /   47
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_E | SEG14_F,     // 0   48
		SEG14_B | SEG14_C | SEG14_K,                                   // 1   49
		SEG14_A | SEG14_B | SEG14_D | SEG14_E | SEG14_G1 | SEG14_G2,   // 2   50
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_G2,              // 3   51
		SEG14_B | SEG14_C | SEG14_F | SEG14_G1 | SEG14_G2,             // 4   52
		SEG14_A | SEG14_C | SEG14_D | SEG14_F | SEG14_G1 | SEG14_G2,   // 5   53
		SEG14_A | SEG14_C | SEG14_D | SEG14_E | SEG14_F | SEG14_G1 | SEG14_G2, // 6   54
		SEG14_A | SEG14_K | SEG14_N,                                   // 7   55
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_E | SEG14_F | SEG14_G1
				| SEG14_G2,                                            // 8   56
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_F | SEG14_G1 | SEG14_G2, // 9   57
		0,                      // :   58   will be handled in the write methode
		0,                      // ;   59   will be handled in the write methode
		SEG14_K | SEG14_L,                                             // <   60
		SEG14_G1 | SEG14_G2,                                           // =   61
		SEG14_H | SEG14_N,                                             // >   62
		SEG14_A | SEG14_B | SEG14_G2 | SEG14_M | SEG14_DP,             // ?   63
		SEG14_D | SEG14_E | SEG14_G1 | SEG14_M | SEG14_N,              // @   64
		SEG14_A | SEG14_B | SEG14_C | SEG14_E | SEG14_F | SEG14_G1 | SEG14_G2, // A   65
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_G2 | SEG14_J | SEG14_M, // B
		SEG14_A | SEG14_D | SEG14_E | SEG14_F,                              // C
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_J | SEG14_M,          // D
		SEG14_A | SEG14_D | SEG14_E | SEG14_F | SEG14_G1,                   // E
		SEG14_A | SEG14_E | SEG14_F | SEG14_G1,                             // F
		SEG14_A | SEG14_C | SEG14_D | SEG14_E | SEG14_F | SEG14_G2,         // G
		SEG14_B | SEG14_C | SEG14_E | SEG14_F | SEG14_G1 | SEG14_G2,        // H
		SEG14_A | SEG14_D | SEG14_J | SEG14_M,                              // I
		SEG14_B | SEG14_C | SEG14_D | SEG14_E,                              // J
		SEG14_E | SEG14_F | SEG14_G1 | SEG14_K | SEG14_L,                   // K
		SEG14_D | SEG14_E | SEG14_F,                                        // L
		SEG14_B | SEG14_C | SEG14_E | SEG14_F | SEG14_H | SEG14_K,          // M
		SEG14_B | SEG14_C | SEG14_E | SEG14_F | SEG14_H | SEG14_L,          // N
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_E | SEG14_F,          // O
		SEG14_A | SEG14_B | SEG14_E | SEG14_F | SEG14_G1 | SEG14_G2,        // P
		SEG14_A | SEG14_B | SEG14_C | SEG14_D | SEG14_E | SEG14_F | SEG14_L, // Q
		SEG14_A | SEG14_B | SEG14_E | SEG14_F | SEG14_G1 | SEG14_G2 | SEG14_L, // R
		SEG14_A | SEG14_C | SEG14_D | SEG14_G2 | SEG14_H,                   // S
		SEG14_A | SEG14_J | SEG14_M,                                        // T
		SEG14_B | SEG14_C | SEG14_D | SEG14_E | SEG14_F,                    // U
		SEG14_E | SEG14_F | SEG14_K | SEG14_N,                              // V
		SEG14_B | SEG14_C | SEG14_E | SEG14_F | SEG14_N | SEG14_L,          // W
		SEG14_H | SEG14_K | SEG14_N | SEG14_L,                              // X
		SEG14_B | SEG14_F | SEG14_G1 | SEG14_G2 | SEG14_M,                  // Y
		SEG14_A | SEG14_D | SEG14_K | SEG14_N,                         // Z   90
		SEG14_A | SEG14_D | SEG14_E | SEG14_F,                         // [   91
		SEG14_H | SEG14_L, /* \   92 backslash*/
		SEG14_A | SEG14_B | SEG14_C | SEG14_D,                         // ]   93
		SEG14_F | SEG14_H,                                             // ^   94
		SEG14_D,                                            // _   95 underscore
		SEG14_H,                                                       // `   96
		SEG14_D | SEG14_E | SEG14_G1 | SEG14_M,                        // a   97
		SEG14_D | SEG14_E | SEG14_F | SEG14_G1 | SEG14_L,                   // b
		SEG14_D | SEG14_E | SEG14_G1 | SEG14_G2,                            // c
		SEG14_B | SEG14_C | SEG14_D | SEG14_G2 | SEG14_N,                   // d
		SEG14_D | SEG14_E | SEG14_G1 | SEG14_N,                             // e
		SEG14_A | SEG14_E | SEG14_F | SEG14_G1,                             // f
		SEG14_B | SEG14_C | SEG14_D | SEG14_G2 | SEG14_K,                   // g
		SEG14_E | SEG14_F | SEG14_G1 | SEG14_M,                             // h
		SEG14_M,                                                            // i
		SEG14_B | SEG14_C | SEG14_D,                                        // j
		SEG14_J | SEG14_K | SEG14_M | SEG14_L,                              // k
		SEG14_J | SEG14_M,                                                  // l
		SEG14_C | SEG14_E | SEG14_G1 | SEG14_G2 | SEG14_M,                  // m
		SEG14_E | SEG14_G1 | SEG14_M,                                       // n
		SEG14_C | SEG14_D | SEG14_E | SEG14_G1 | SEG14_G2,                  // o
		SEG14_A | SEG14_E | SEG14_F | SEG14_G1 | SEG14_K,                   // p
		SEG14_A | SEG14_B | SEG14_C | SEG14_G2 | SEG14_H,                   // q
		SEG14_E | SEG14_G1,                                                 // r
		SEG14_D | SEG14_G2 | SEG14_L,                                       // s
		SEG14_D | SEG14_E | SEG14_F | SEG14_G1,                             // t
		SEG14_C | SEG14_D | SEG14_E,                                        // u
		SEG14_E | SEG14_N,                                                  // v
		SEG14_C | SEG14_E | SEG14_N | SEG14_L,                              // w
		SEG14_H | SEG14_K | SEG14_N | SEG14_L,                              // x
		SEG14_B | SEG14_C | SEG14_D | SEG14_G2 | SEG14_J,                 // y Y
		SEG14_D | SEG14_G1 | SEG14_N,                                 // z   122
		SEG14_A | SEG14_D | SEG14_G1 | SEG14_N | SEG14_H,             // {   123
		SEG14_B | SEG14_C,                                            // |   124
		SEG14_A | SEG14_D | SEG14_G2 | SEG14_L | SEG14_K,             // }   125
		SEG14_G1,                                                     // ~   126
		SEG14_L | SEG14_M | SEG14_N | SEG14_K | SEG14_J | SEG14_H | SEG14_G2
				| SEG14_G1 | SEG14_F | SEG14_E | SEG14_D | SEG14_C | SEG14_B
				| SEG14_A | SEG14_DP // 127 all Segments
};

namespace eHT16K33SegmentMode {
enum eHT16K33SegmentMode {
	SEGMENT_7, SEGMENT_14
};
}

namespace eHT16K33Alignment {
enum eHT16K33Alignment {
	LEFT, RIGHT
};
}
namespace eHT16K33BlinkFrequenzy {
enum eHT16K33BlinkFrequenzy {
	HT16K33_BLINK_DISPLAYON = 0x01, ///< I2C value for steady on
	HT16K33_BLINK_OFF = 0,          ///< I2C value for steady off
	HT16K33_BLINK_2HZ = 0x03,       ///< I2C value for 2 Hz blink
	HT16K33_BLINK_1HZ = 0x05,       ///< I2C value for 1 Hz blink
	HT16K33_BLINK_HALFHZ = 0x07     ///< I2C value for 0.5 Hz blink
};
}

class CHT16K33: public II2CDevice {

public:
	CHT16K33(I2C_HandleTypeDef *hi2c,
			eHT16K33SegmentMode::eHT16K33SegmentMode segments, int digitCount,
			eHT16K33Alignment::eHT16K33Alignment alignment =
					eHT16K33Alignment::LEFT);
	virtual ~CHT16K33();

	bool SetBrightness(char brightness);
	/**
	 HT16K33_BLINK_DISPLAYON = steady on
	 HT16K33_BLINK_OFF = steady off
	 HT16K33_BLINK_2HZ = 2 Hz blink
	 HT16K33_BLINK_1HZ = 1 Hz blink
	 T16K33_BLINK_HALFHZ = 0.5 Hz blink
	 **/
	bool SetBlinkFrequenzy(eHT16K33BlinkFrequenzy::eHT16K33BlinkFrequenzy freq);
	void SetCursor(uint8_t newPosition);
	void SetValueRaw(uint16_t newValue);
	void Flush();

	size_t Write(uint8_t);
	size_t Write(const char *str) {
		if (str == NULL) {
			return 0;
		}
		return Write((const uint8_t*) str, strlen(str));
	}
	virtual size_t Write(const uint8_t *buffer, size_t size);
	size_t Write(const char *buffer, size_t size) {
		return Write((const uint8_t*) buffer, size);
	}

	size_t PrintNumber(unsigned long, uint8_t);
	size_t PrintNumber(unsigned long long, uint8_t);
	size_t PrintFloat(double, uint8_t);

	size_t Print(const char[]);
	size_t Print(char);
	size_t Print(unsigned char, int = DEC);
	size_t Print(int, int = DEC);
	size_t Print(unsigned int, int = DEC);
	size_t Print(long, int = DEC);
	size_t Print(unsigned long, int = DEC);
	size_t Print(long long, int = DEC);
	size_t Print(unsigned long long, int = DEC);
	size_t Print(double, int = 2);

	size_t Println(const char[]);
	size_t Println(char);
	size_t Println(unsigned char, int = DEC);
	size_t Println(int, int = DEC);
	size_t Println(unsigned int, int = DEC);
	size_t Println(long, int = DEC);
	size_t Println(unsigned long, int = DEC);
	size_t Println(long long, int = DEC);
	size_t Println(unsigned long long, int = DEC);
	size_t Println(double, int = 2);

	size_t Println(void);

	/** Interface **/
	ePeripheralError::ePeripheralError InitDevice();
	bool IsDeviceInitialized();
	int GetCurrentI2CAdr();
	bool IsDeviceDetected();

private:
	void WriteLowLevel(uint8_t position, uint16_t bitmask);
	void WriteLowLevelAll();

	I2C_HandleTypeDef *_hi2c;
	eHT16K33SegmentMode::eHT16K33SegmentMode _segments;
	eHT16K33Alignment::eHT16K33Alignment _alignment;
	uint16_t _displaybuffer[8] = { 0 };

	uint8_t _txData[3];
	bool _isDeviceInitialied;
	bool _isDeviceDetected;
	int _digitCount;
	int _lastTimeMessured;
	int _detectedDeviceAdr;
	int _lastBrightnessReading;
	uint16_t _lastBitmap; // last written bitmap (if we have to rePrint for the decimal point)
	uint16_t _hasColonDigit; // is set to 1 if display has a separate colon digit at digit 2 (the third column)

	uint16_t _currentPosition; // current position of cursor
	uint16_t _lastPosition;    // last position of cursor
};

#endif
