/***************************************************************************
 *                                                                         *
 *   Copyright (C) 2024 by Jan Mannsbart	                                   *
 *                                                                         *
 *                *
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
#include "CWS2812BLEDStrip.hpp"

namespace eAdressingMode{
enum eAdressingMode{
	BY_INDEX,BY_LED_COUNT
};
}

class CVirtualLedStrip : public ILEDStrip{
public:
	CVirtualLedStrip(CWS2812BLEDStrip *ledStrip,eAdressingMode::eAdressingMode adressingMode, uint32_t ledStartIndex,
			int countOrEndIndex);

	virtual ~CVirtualLedStrip();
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

private:

	bool CheckLEDIndexIsInRange(int ledNumber);

	CWS2812BLEDStrip *_ledStrip;
	uint32_t _ledStartIndex;
	uint32_t _ledEndIndex;
	int _ledCount;

};
#endif
