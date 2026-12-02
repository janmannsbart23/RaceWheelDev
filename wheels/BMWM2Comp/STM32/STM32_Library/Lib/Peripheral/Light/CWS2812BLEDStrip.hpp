/***************************************************************************
 *                                                                         *
 *   Copyright (C) 2021 by 	                                   *
 *                                                                         *
 *   Author: Jan Mannsbart                  *
 *                                                                         *
 ***************************************************************************/

#pragma once

#ifdef STM32F3XX
#include "stm32f3xx_hal.h"
#endif
#ifdef STM32G4XX
#include "stm32g4xx_hal.h"
#endif
#ifdef STM32H7XX
#include "stm32h7xx_hal.h"
#endif
#ifdef HAL_SPI_MODULE_ENABLED

#include <cstdint>
#include <cstring>
#include "CColor.hpp"
#include "ILEDStrip.hpp"

namespace eColorType {
enum eColorType {
	RGB = 3, RGBW = 4,
};
}

class CWS2812BLEDStrip_impl;

class CWS2812BLEDStrip : public ILEDStrip{
public:
	CWS2812BLEDStrip(SPI_HandleTypeDef *hspi, eColorType::eColorType colorType,
			int ledCount,bool currentLimiterActive = true,uint16_t maxAllowedCurrent = 0xFFFF);
	virtual ~CWS2812BLEDStrip();
	void SetLed(int ledNumber, int r, int g, int b);
	void SetLed(int ledNumber, int r, int g, int b, int w);
	void SetLed(int ledNumber, uint32_t rawColorCode);
	void SetAllLeds(uint32_t rawColorCode);
	void SetAllLeds(int r, int g, int b);
	void SetAllLeds(int r, int g, int b, int w);
	void SetLed(int ledNumber, CColor *color);
	void SetAllLeds(CColor *color);
	void SetBrightness(uint8_t brightness);
	uint8_t GetBrightness();
	void Show();
	int GetLedCount();
	void SetMaxAllowedCurrent(uint16_t newMaxAllowedCurrent);
	uint16_t GetMaxAllowedCurrent();
	float GetCurrentConsumptionCalculated();
	bool GetIsStripCurrentLimited();
	uint8_t GetStripLimitedBrightness();
	bool IsCurrentLimiterActive();

private:
	CWS2812BLEDStrip_impl *_impl;
};
#endif
