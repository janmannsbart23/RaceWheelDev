/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "stm32g4xx_hal.h"

#ifdef HAL_SPI_MODULE_ENABLED

#include "CWS2812BLEDStrip.hpp"
#include "cmsis_os.h"
#include <Lib/Utils/CUtils.hpp>

static const float percentLookup[256] = { 0, 0.01, 0.01, 0.01, 0.01, 0.01, 0.02,
		0.02, 0.03, 0.03, 0.03, 0.04, 0.04, 0.05, 0.05, 0.05, 0.06, 0.06, 0.07,
		0.07, 0.07, 0.08, 0.08, 0.09, 0.09, 0.09, 0.10, 0.10, 0.10, 0.11, 0.11,
		0.12, 0.12, 0.12, 0.13, 0.13, 0.14, 0.14, 0.14, 0.15, 0.15, 0.16, 0.16,
		0.16, 0.17, 0.17, 0.18, 0.18, 0.18, 0.19, 0.19, 0.20, 0.20, 0.20, 0.21,
		0.21, 0.21, 0.22, 0.22, 0.23, 0.23, 0.23, 0.24, 0.24, 0.25, 0.25, 0.25,
		0.26, 0.26, 0.27, 0.27, 0.27, 0.28, 0.28, 0.29, 0.29, 0.29, 0.30, 0.30,
		0.30, 0.31, 0.31, 0.32, 0.32, 0.32, 0.33, 0.33, 0.34, 0.34, 0.34, 0.35,
		0.35, 0.36, 0.36, 0.36, 0.37, 0.37, 0.38, 0.38, 0.38, 0.39, 0.39, 0.40,
		0.40, 0.40, 0.41, 0.41, 0.41, 0.42, 0.42, 0.43, 0.43, 0.43, 0.44, 0.44,
		0.45, 0.45, 0.45, 0.46, 0.46, 0.47, 0.47, 0.47, 0.48, 0.48, 0.49, 0.49,
		0.49, 0.50, 0.50, 0.50, 0.51, 0.51, 0.52, 0.52, 0.52, 0.53, 0.53, 0.54,
		0.54, 0.54, 0.55, 0.55, 0.56, 0.56, 0.56, 0.57, 0.57, 0.58, 0.58, 0.58,
		0.59, 0.59, 0.60, 0.60, 0.60, 0.61, 0.61, 0.61, 0.62, 0.62, 0.63, 0.63,
		0.63, 0.64, 0.64, 0.65, 0.65, 0.65, 0.66, 0.66, 0.67, 0.67, 0.67, 0.68,
		0.68, 0.69, 0.69, 0.69, 0.70, 0.70, 0.70, 0.71, 0.71, 0.72, 0.72, 0.72,
		0.73, 0.73, 0.74, 0.74, 0.74, 0.75, 0.75, 0.76, 0.76, 0.76, 0.77, 0.77,
		0.78, 0.78, 0.78, 0.79, 0.79, 0.80, 0.80, 0.80, 0.81, 0.81, 0.81, 0.82,
		0.82, 0.83, 0.83, 0.83, 0.84, 0.84, 0.85, 0.85, 0.85, 0.86, 0.86, 0.87,
		0.87, 0.87, 0.88, 0.88, 0.89, 0.89, 0.89, 0.90, 0.90, 0.90, 0.91, 0.91,
		0.92, 0.92, 0.92, 0.93, 0.93, 0.94, 0.94, 0.94, 0.95, 0.95, 0.96, 0.96,
		0.96, 0.97, 0.97, 0.98, 0.98, 0.98, 0.99, 0.99, 1 };

static const float currentConsumptionMALookup[256 * 3] = { 0, 0.078431373,
		0.156862745, 0.235294118, 0.31372549, 0.392156863, 0.470588235,
		0.549019608, 0.62745098, 0.705882353, 0.784313725, 0.862745098,
		0.941176471, 1.019607843, 1.098039216, 1.176470588, 1.254901961,
		1.333333333, 1.411764706, 1.490196078, 1.568627451, 1.647058824,
		1.725490196, 1.803921569, 1.882352941, 1.960784314, 2.039215686,
		2.117647059, 2.196078431, 2.274509804, 2.352941176, 2.431372549,
		2.509803922, 2.588235294, 2.666666667, 2.745098039, 2.823529412,
		2.901960784, 2.980392157, 3.058823529, 3.137254902, 3.215686275,
		3.294117647, 3.37254902, 3.450980392, 3.529411765, 3.607843137,
		3.68627451, 3.764705882, 3.843137255, 3.921568627, 4, 4.078431373,
		4.156862745, 4.235294118, 4.31372549, 4.392156863, 4.470588235,
		4.549019608, 4.62745098, 4.705882353, 4.784313725, 4.862745098,
		4.941176471, 5.019607843, 5.098039216, 5.176470588, 5.254901961,
		5.333333333, 5.411764706, 5.490196078, 5.568627451, 5.647058824,
		5.725490196, 5.803921569, 5.882352941, 5.960784314, 6.039215686,
		6.117647059, 6.196078431, 6.274509804, 6.352941176, 6.431372549,
		6.509803922, 6.588235294, 6.666666667, 6.745098039, 6.823529412,
		6.901960784, 6.980392157, 7.058823529, 7.137254902, 7.215686275,
		7.294117647, 7.37254902, 7.450980392, 7.529411765, 7.607843137,
		7.68627451, 7.764705882, 7.843137255, 7.921568627, 8, 8.078431373,
		8.156862745, 8.235294118, 8.31372549, 8.392156863, 8.470588235,
		8.549019608, 8.62745098, 8.705882353, 8.784313725, 8.862745098,
		8.941176471, 9.019607843, 9.098039216, 9.176470588, 9.254901961,
		9.333333333, 9.411764706, 9.490196078, 9.568627451, 9.647058824,
		9.725490196, 9.803921569, 9.882352941, 9.960784314, 10.03921569,
		10.11764706, 10.19607843, 10.2745098, 10.35294118, 10.43137255,
		10.50980392, 10.58823529, 10.66666667, 10.74509804, 10.82352941,
		10.90196078, 10.98039216, 11.05882353, 11.1372549, 11.21568627,
		11.29411765, 11.37254902, 11.45098039, 11.52941176, 11.60784314,
		11.68627451, 11.76470588, 11.84313725, 11.92156863, 12, 12.07843137,
		12.15686275, 12.23529412, 12.31372549, 12.39215686, 12.47058824,
		12.54901961, 12.62745098, 12.70588235, 12.78431373, 12.8627451,
		12.94117647, 13.01960784, 13.09803922, 13.17647059, 13.25490196,
		13.33333333, 13.41176471, 13.49019608, 13.56862745, 13.64705882,
		13.7254902, 13.80392157, 13.88235294, 13.96078431, 14.03921569,
		14.11764706, 14.19607843, 14.2745098, 14.35294118, 14.43137255,
		14.50980392, 14.58823529, 14.66666667, 14.74509804, 14.82352941,
		14.90196078, 14.98039216, 15.05882353, 15.1372549, 15.21568627,
		15.29411765, 15.37254902, 15.45098039, 15.52941176, 15.60784314,
		15.68627451, 15.76470588, 15.84313725, 15.92156863, 16, 16.07843137,
		16.15686275, 16.23529412, 16.31372549, 16.39215686, 16.47058824,
		16.54901961, 16.62745098, 16.70588235, 16.78431373, 16.8627451,
		16.94117647, 17.01960784, 17.09803922, 17.17647059, 17.25490196,
		17.33333333, 17.41176471, 17.49019608, 17.56862745, 17.64705882,
		17.7254902, 17.80392157, 17.88235294, 17.96078431, 18.03921569,
		18.11764706, 18.19607843, 18.2745098, 18.35294118, 18.43137255,
		18.50980392, 18.58823529, 18.66666667, 18.74509804, 18.82352941,
		18.90196078, 18.98039216, 19.05882353, 19.1372549, 19.21568627,
		19.29411765, 19.37254902, 19.45098039, 19.52941176, 19.60784314,
		19.68627451, 19.76470588, 19.84313725, 19.92156863, 20 };

static const uint8_t encoderLookup[256 * 3] = { 0x92, 0x49, 0x24, 0x92, 0x49,
		0x26, 0x92, 0x49, 0x34, 0x92, 0x49, 0x36, 0x92, 0x49, 0xA4, 0x92, 0x49,
		0xA6, 0x92, 0x49, 0xB4, 0x92, 0x49, 0xB6, 0x92, 0x4D, 0x24, 0x92, 0x4D,
		0x26, 0x92, 0x4D, 0x34, 0x92, 0x4D, 0x36, 0x92, 0x4D, 0xA4, 0x92, 0x4D,
		0xA6, 0x92, 0x4D, 0xB4, 0x92, 0x4D, 0xB6, 0x92, 0x69, 0x24, 0x92, 0x69,
		0x26, 0x92, 0x69, 0x34, 0x92, 0x69, 0x36, 0x92, 0x69, 0xA4, 0x92, 0x69,
		0xA6, 0x92, 0x69, 0xB4, 0x92, 0x69, 0xB6, 0x92, 0x6D, 0x24, 0x92, 0x6D,
		0x26, 0x92, 0x6D, 0x34, 0x92, 0x6D, 0x36, 0x92, 0x6D, 0xA4, 0x92, 0x6D,
		0xA6, 0x92, 0x6D, 0xB4, 0x92, 0x6D, 0xB6, 0x93, 0x49, 0x24, 0x93, 0x49,
		0x26, 0x93, 0x49, 0x34, 0x93, 0x49, 0x36, 0x93, 0x49, 0xA4, 0x93, 0x49,
		0xA6, 0x93, 0x49, 0xB4, 0x93, 0x49, 0xB6, 0x93, 0x4D, 0x24, 0x93, 0x4D,
		0x26, 0x93, 0x4D, 0x34, 0x93, 0x4D, 0x36, 0x93, 0x4D, 0xA4, 0x93, 0x4D,
		0xA6, 0x93, 0x4D, 0xB4, 0x93, 0x4D, 0xB6, 0x93, 0x69, 0x24, 0x93, 0x69,
		0x26, 0x93, 0x69, 0x34, 0x93, 0x69, 0x36, 0x93, 0x69, 0xA4, 0x93, 0x69,
		0xA6, 0x93, 0x69, 0xB4, 0x93, 0x69, 0xB6, 0x93, 0x6D, 0x24, 0x93, 0x6D,
		0x26, 0x93, 0x6D, 0x34, 0x93, 0x6D, 0x36, 0x93, 0x6D, 0xA4, 0x93, 0x6D,
		0xA6, 0x93, 0x6D, 0xB4, 0x93, 0x6D, 0xB6, 0x9A, 0x49, 0x24, 0x9A, 0x49,
		0x26, 0x9A, 0x49, 0x34, 0x9A, 0x49, 0x36, 0x9A, 0x49, 0xA4, 0x9A, 0x49,
		0xA6, 0x9A, 0x49, 0xB4, 0x9A, 0x49, 0xB6, 0x9A, 0x4D, 0x24, 0x9A, 0x4D,
		0x26, 0x9A, 0x4D, 0x34, 0x9A, 0x4D, 0x36, 0x9A, 0x4D, 0xA4, 0x9A, 0x4D,
		0xA6, 0x9A, 0x4D, 0xB4, 0x9A, 0x4D, 0xB6, 0x9A, 0x69, 0x24, 0x9A, 0x69,
		0x26, 0x9A, 0x69, 0x34, 0x9A, 0x69, 0x36, 0x9A, 0x69, 0xA4, 0x9A, 0x69,
		0xA6, 0x9A, 0x69, 0xB4, 0x9A, 0x69, 0xB6, 0x9A, 0x6D, 0x24, 0x9A, 0x6D,
		0x26, 0x9A, 0x6D, 0x34, 0x9A, 0x6D, 0x36, 0x9A, 0x6D, 0xA4, 0x9A, 0x6D,
		0xA6, 0x9A, 0x6D, 0xB4, 0x9A, 0x6D, 0xB6, 0x9B, 0x49, 0x24, 0x9B, 0x49,
		0x26, 0x9B, 0x49, 0x34, 0x9B, 0x49, 0x36, 0x9B, 0x49, 0xA4, 0x9B, 0x49,
		0xA6, 0x9B, 0x49, 0xB4, 0x9B, 0x49, 0xB6, 0x9B, 0x4D, 0x24, 0x9B, 0x4D,
		0x26, 0x9B, 0x4D, 0x34, 0x9B, 0x4D, 0x36, 0x9B, 0x4D, 0xA4, 0x9B, 0x4D,
		0xA6, 0x9B, 0x4D, 0xB4, 0x9B, 0x4D, 0xB6, 0x9B, 0x69, 0x24, 0x9B, 0x69,
		0x26, 0x9B, 0x69, 0x34, 0x9B, 0x69, 0x36, 0x9B, 0x69, 0xA4, 0x9B, 0x69,
		0xA6, 0x9B, 0x69, 0xB4, 0x9B, 0x69, 0xB6, 0x9B, 0x6D, 0x24, 0x9B, 0x6D,
		0x26, 0x9B, 0x6D, 0x34, 0x9B, 0x6D, 0x36, 0x9B, 0x6D, 0xA4, 0x9B, 0x6D,
		0xA6, 0x9B, 0x6D, 0xB4, 0x9B, 0x6D, 0xB6, 0xD2, 0x49, 0x24, 0xD2, 0x49,
		0x26, 0xD2, 0x49, 0x34, 0xD2, 0x49, 0x36, 0xD2, 0x49, 0xA4, 0xD2, 0x49,
		0xA6, 0xD2, 0x49, 0xB4, 0xD2, 0x49, 0xB6, 0xD2, 0x4D, 0x24, 0xD2, 0x4D,
		0x26, 0xD2, 0x4D, 0x34, 0xD2, 0x4D, 0x36, 0xD2, 0x4D, 0xA4, 0xD2, 0x4D,
		0xA6, 0xD2, 0x4D, 0xB4, 0xD2, 0x4D, 0xB6, 0xD2, 0x69, 0x24, 0xD2, 0x69,
		0x26, 0xD2, 0x69, 0x34, 0xD2, 0x69, 0x36, 0xD2, 0x69, 0xA4, 0xD2, 0x69,
		0xA6, 0xD2, 0x69, 0xB4, 0xD2, 0x69, 0xB6, 0xD2, 0x6D, 0x24, 0xD2, 0x6D,
		0x26, 0xD2, 0x6D, 0x34, 0xD2, 0x6D, 0x36, 0xD2, 0x6D, 0xA4, 0xD2, 0x6D,
		0xA6, 0xD2, 0x6D, 0xB4, 0xD2, 0x6D, 0xB6, 0xD3, 0x49, 0x24, 0xD3, 0x49,
		0x26, 0xD3, 0x49, 0x34, 0xD3, 0x49, 0x36, 0xD3, 0x49, 0xA4, 0xD3, 0x49,
		0xA6, 0xD3, 0x49, 0xB4, 0xD3, 0x49, 0xB6, 0xD3, 0x4D, 0x24, 0xD3, 0x4D,
		0x26, 0xD3, 0x4D, 0x34, 0xD3, 0x4D, 0x36, 0xD3, 0x4D, 0xA4, 0xD3, 0x4D,
		0xA6, 0xD3, 0x4D, 0xB4, 0xD3, 0x4D, 0xB6, 0xD3, 0x69, 0x24, 0xD3, 0x69,
		0x26, 0xD3, 0x69, 0x34, 0xD3, 0x69, 0x36, 0xD3, 0x69, 0xA4, 0xD3, 0x69,
		0xA6, 0xD3, 0x69, 0xB4, 0xD3, 0x69, 0xB6, 0xD3, 0x6D, 0x24, 0xD3, 0x6D,
		0x26, 0xD3, 0x6D, 0x34, 0xD3, 0x6D, 0x36, 0xD3, 0x6D, 0xA4, 0xD3, 0x6D,
		0xA6, 0xD3, 0x6D, 0xB4, 0xD3, 0x6D, 0xB6, 0xDA, 0x49, 0x24, 0xDA, 0x49,
		0x26, 0xDA, 0x49, 0x34, 0xDA, 0x49, 0x36, 0xDA, 0x49, 0xA4, 0xDA, 0x49,
		0xA6, 0xDA, 0x49, 0xB4, 0xDA, 0x49, 0xB6, 0xDA, 0x4D, 0x24, 0xDA, 0x4D,
		0x26, 0xDA, 0x4D, 0x34, 0xDA, 0x4D, 0x36, 0xDA, 0x4D, 0xA4, 0xDA, 0x4D,
		0xA6, 0xDA, 0x4D, 0xB4, 0xDA, 0x4D, 0xB6, 0xDA, 0x69, 0x24, 0xDA, 0x69,
		0x26, 0xDA, 0x69, 0x34, 0xDA, 0x69, 0x36, 0xDA, 0x69, 0xA4, 0xDA, 0x69,
		0xA6, 0xDA, 0x69, 0xB4, 0xDA, 0x69, 0xB6, 0xDA, 0x6D, 0x24, 0xDA, 0x6D,
		0x26, 0xDA, 0x6D, 0x34, 0xDA, 0x6D, 0x36, 0xDA, 0x6D, 0xA4, 0xDA, 0x6D,
		0xA6, 0xDA, 0x6D, 0xB4, 0xDA, 0x6D, 0xB6, 0xDB, 0x49, 0x24, 0xDB, 0x49,
		0x26, 0xDB, 0x49, 0x34, 0xDB, 0x49, 0x36, 0xDB, 0x49, 0xA4, 0xDB, 0x49,
		0xA6, 0xDB, 0x49, 0xB4, 0xDB, 0x49, 0xB6, 0xDB, 0x4D, 0x24, 0xDB, 0x4D,
		0x26, 0xDB, 0x4D, 0x34, 0xDB, 0x4D, 0x36, 0xDB, 0x4D, 0xA4, 0xDB, 0x4D,
		0xA6, 0xDB, 0x4D, 0xB4, 0xDB, 0x4D, 0xB6, 0xDB, 0x69, 0x24, 0xDB, 0x69,
		0x26, 0xDB, 0x69, 0x34, 0xDB, 0x69, 0x36, 0xDB, 0x69, 0xA4, 0xDB, 0x69,
		0xA6, 0xDB, 0x69, 0xB4, 0xDB, 0x69, 0xB6, 0xDB, 0x6D, 0x24, 0xDB, 0x6D,
		0x26, 0xDB, 0x6D, 0x34, 0xDB, 0x6D, 0x36, 0xDB, 0x6D, 0xA4, 0xDB, 0x6D,
		0xA6, 0xDB, 0x6D, 0xB4, 0xDB, 0x6D, 0xB6 };

class CWS2812BLEDStrip_impl {

public:
	CWS2812BLEDStrip_impl(SPI_HandleTypeDef *hspi,
			eColorType::eColorType colorType, int ledCount,
			bool currentLimiterActive, uint16_t maxAllowedCurrent);

	void SetLed(int ledNumber, uint8_t r, uint8_t g, uint8_t b);
	void SetAllLeds(uint8_t r, uint8_t g, uint8_t b);
	void SetAllLeds(uint8_t r, uint8_t g, uint8_t b, uint8_t w);
	void SetLed(int ledNumber, uint8_t r, uint8_t g, uint8_t b, uint8_t w);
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
	int CalcBrightness(int currentValue, int targetBrightness);

	uint8_t *_ledBuffer;
	uint32_t *_colorStore;
	int _ledCount;
	int _byteCount;
	bool _currentLimiterActive;
	eColorType::eColorType _colorType;
	uint8_t _brightness;
	uint8_t _limiterBrightness;
	uint8_t _oldBrightness;
	bool _isCurrentLimited;
	uint16_t _maxAllowedCurrent;
	SPI_HandleTypeDef *_hspi;

};

CWS2812BLEDStrip_impl::CWS2812BLEDStrip_impl(SPI_HandleTypeDef *hspi,
		eColorType::eColorType colorType, int ledCount,
		bool currentLimiterActive, uint16_t maxAllowedCurrent) {
	_hspi = hspi;
	_ledCount = ledCount;
	_colorType = colorType;
	_colorStore = new uint32_t[ledCount];
	_ledBuffer = new uint8_t[3 * _colorType * _ledCount + 2];
	_currentLimiterActive = currentLimiterActive;
	_maxAllowedCurrent = maxAllowedCurrent;

	memset(_ledBuffer, 0, 3 * _colorType * _ledCount + 2 * sizeof(*_ledBuffer));

}

int CWS2812BLEDStrip_impl::GetLedCount() {
	return _ledCount;
}

float CWS2812BLEDStrip_impl::GetCurrentConsumptionCalculated() {
	float currentConsumption = 0.0;
	if (_colorType == eColorType::RGB) {
		for (int i = 0; i < _ledCount; i++) {
			currentConsumption += (currentConsumptionMALookup[((_colorStore[i]
					>> 16) & 0xFF)]
					+ currentConsumptionMALookup[((_colorStore[i] >> 8) & 0xFF)]
					+ currentConsumptionMALookup[((_colorStore[i]) & 0xFF)])
					* percentLookup[_brightness];
		}
		return currentConsumption;
	} else {
		return currentConsumption;
	}
}

int CWS2812BLEDStrip_impl::CalcBrightness(int currentValue,
		int targetBrightness) {
	float percentage = ((float) targetBrightness / (float) 255.0);

	return (int) (currentValue * (float) percentage);
}

void CWS2812BLEDStrip_impl::SetLed(int ledNumber, uint8_t r, uint8_t g,
		uint8_t b) {
	SetLed(ledNumber, r, g, b, 0);
}

void CWS2812BLEDStrip_impl::SetLed(int ledNumber, uint8_t r, uint8_t g,
		uint8_t b, uint8_t w) {
	if ((ledNumber < _ledCount) && (ledNumber >= 0)) {
		_colorStore[ledNumber] = ((w & 0xFF) << 24) | ((r & 0xFF) << 16)
				| ((g & 0xFF) << 8) | ((b & 0xFF));
	}
}

void CWS2812BLEDStrip_impl::SetAllLeds(uint8_t r, uint8_t g, uint8_t b) {
	for (int i = 0; i < _ledCount; i++) {
		SetLed(i, r, g, b);
	}
}

void CWS2812BLEDStrip_impl::SetAllLeds(uint8_t r, uint8_t g, uint8_t b,
		uint8_t w) {
	for (int i = 0; i < _ledCount; i++) {
		SetLed(i, r, g, b, w);
	}
}

void CWS2812BLEDStrip_impl::SetLed(int ledNumber, CColor *color) {
	SetLed(ledNumber, color->_r, color->_g, color->_b, 0);
}
void CWS2812BLEDStrip_impl::SetAllLeds(CColor *color) {
	SetAllLeds(color->_r, color->_g, color->_b, 0);
}

void CWS2812BLEDStrip_impl::SetBrightness(uint8_t brightness) {
	_brightness = brightness;
}

uint8_t CWS2812BLEDStrip_impl::GetBrightness() {
	return _brightness;
}

bool CWS2812BLEDStrip_impl::GetIsStripCurrentLimited() {
	return _isCurrentLimited;
}
uint8_t CWS2812BLEDStrip_impl::GetStripLimitedBrightness() {
	return _limiterBrightness;
}
bool CWS2812BLEDStrip_impl::IsCurrentLimiterActive() {
	return _currentLimiterActive;
}

void CWS2812BLEDStrip_impl::Show() {
	if (_currentLimiterActive) {
		float current = GetCurrentConsumptionCalculated();
		if (current >= _maxAllowedCurrent) {
			_oldBrightness = _brightness;
			_brightness = (int) ((_brightness / current) * _maxAllowedCurrent);
			_limiterBrightness = _brightness;
			_isCurrentLimited = true;
		} else {
			_isCurrentLimited = false;
			_limiterBrightness = 255;
		}
	}
	if (_colorType == eColorType::RGB) {
		for (int i = 0; i < _ledCount; i++) {

			uint8_t r = CalcBrightness(((_colorStore[i] >> 16) & 0xFF),
					_brightness);
			uint8_t g = CalcBrightness(((_colorStore[i] >> 8) & 0xFF),
					_brightness);
			uint8_t b = CalcBrightness(((_colorStore[i]) & 0xFF), _brightness);

			uint8_t *bptr = _ledBuffer + 3 * _colorType * i + 1;
			uint8_t *tPtr = (uint8_t*) encoderLookup + g * 2 + g;

			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;

			tPtr = (uint8_t*) encoderLookup + r * 2 + r;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;

			tPtr = (uint8_t*) encoderLookup + b * 2 + b;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
		}
	} else if (_colorType == eColorType::RGBW) {
		for (int i = 0; i < _ledCount; i++) {

			uint8_t w = CalcBrightness(((_colorStore[i] >> 24) & 0xFF),
					_brightness);
			uint8_t r = CalcBrightness(((_colorStore[i] >> 16) & 0xFF),
					_brightness);
			uint8_t g = CalcBrightness(((_colorStore[i] >> 8) & 0xFF),
					_brightness);
			uint8_t b = CalcBrightness(((_colorStore[i]) & 0xFF), _brightness);

			uint8_t *bptr = _ledBuffer + 3 * _colorType * i + 1;
			uint8_t *tPtr = (uint8_t*) encoderLookup + g * 2 + g;

			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;

			tPtr = (uint8_t*) encoderLookup + r * 2 + r;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;

			tPtr = (uint8_t*) encoderLookup + b * 2 + b;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;

			tPtr = (uint8_t*) encoderLookup + w * 2 + w;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
			*bptr++ = *tPtr++;
		}
	}

	if (HAL_SPI_GetState(_hspi) == HAL_SPI_STATE_READY) {
		HAL_SPI_Transmit_DMA(_hspi, _ledBuffer, 3 * _colorType * _ledCount + 2);
	}

//	if (HAL_SPI_GetState(_hspi) == HAL_SPI_STATE_READY) {
//		HAL_SPI_Transmit_IT(_hspi, _ledBuffer, 3 * _colorType * _ledCount + 2);
//	}
//	taskENTER_CRITICAL();
//	HAL_SPI_Transmit(_hspi, _ledBuffer, 3 * _colorType * _ledCount + 2, 1000);
//	taskEXIT_CRITICAL();
//_brightness = _oldBrightness;
}

CWS2812BLEDStrip::CWS2812BLEDStrip(SPI_HandleTypeDef *hspi,
		eColorType::eColorType colorType, int ledCount,
		bool currentLimiterActive, uint16_t maxAllowedCurrent) {
	_impl = new CWS2812BLEDStrip_impl(hspi, colorType, ledCount,
			currentLimiterActive, maxAllowedCurrent);
}

CWS2812BLEDStrip::~CWS2812BLEDStrip() {
}

void CWS2812BLEDStrip::SetLed(int ledNumber, int r, int g, int b) {
	_impl->SetLed(ledNumber, r, g, b, 0);
}
void CWS2812BLEDStrip::SetLed(int ledNumber, int r, int g, int b, int w) {
	if (ledNumber >= 0 && ledNumber < _impl->GetLedCount() - 1) {
		_impl->SetLed(ledNumber, r, g, b, w);
	}
}
void CWS2812BLEDStrip::SetAllLeds(int r, int g, int b) {
	_impl->SetAllLeds(r, g, b, 0);
}

void CWS2812BLEDStrip::SetAllLeds(int r, int g, int b, int w) {
	_impl->SetAllLeds(r, g, b, w);
}

void CWS2812BLEDStrip::SetLed(int ledNumber, CColor *color) {
	_impl->SetLed(ledNumber, color);
}

void CWS2812BLEDStrip::SetAllLeds(uint32_t rawColorCode) {
	_impl->SetAllLeds(((rawColorCode >> 16) & 0xFF),
			((rawColorCode >> 8) & 0xFF), ((rawColorCode) & 0xFF),
			((rawColorCode >> 24) & 0xFF));
}

void CWS2812BLEDStrip::SetLed(int ledNumber, uint32_t rawColorCode) {
	_impl->SetLed(ledNumber, ((rawColorCode >> 16) & 0xFF),
			((rawColorCode >> 8) & 0xFF), ((rawColorCode) & 0xFF),
			((rawColorCode >> 24) & 0xFF));
}
void CWS2812BLEDStrip::SetAllLeds(CColor *color) {
	_impl->SetAllLeds(color);
}

void CWS2812BLEDStrip::SetBrightness(uint8_t brightness) {
	_impl->SetBrightness(brightness);
}

uint8_t CWS2812BLEDStrip::GetBrightness() {
	return _impl->GetBrightness();
}

void CWS2812BLEDStrip::Show() {
	_impl->Show();
}

int CWS2812BLEDStrip::GetLedCount() {
	return _impl->GetLedCount();
}

void CWS2812BLEDStrip::SetMaxAllowedCurrent(uint16_t newMaxAllowedCurrent) {
	_impl->SetMaxAllowedCurrent(newMaxAllowedCurrent);
}
uint16_t CWS2812BLEDStrip::GetMaxAllowedCurrent() {
	return _impl->GetMaxAllowedCurrent();
}

bool CWS2812BLEDStrip::GetIsStripCurrentLimited() {
	return _impl->GetIsStripCurrentLimited();
}
uint8_t CWS2812BLEDStrip::GetStripLimitedBrightness() {
	return _impl->GetStripLimitedBrightness();
}
bool CWS2812BLEDStrip::IsCurrentLimiterActive() {
	return _impl->IsCurrentLimiterActive();
}

float CWS2812BLEDStrip::GetCurrentConsumptionCalculated() {
	return _impl->GetCurrentConsumptionCalculated();
}
#endif
