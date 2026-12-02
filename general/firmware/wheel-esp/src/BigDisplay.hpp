/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef Display_H
#define Display_H

#include <LovyanGFX.hpp>
#include "Logo_320170.xbm"

#include <Config.hpp>
#include <Defines.hpp>
#include <WirelessCom.hpp>
#include "UpdateMonitor.hpp"

class LGFX : public lgfx::LGFX_Device
{
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI _bus;

public:
    LGFX(void)
    {
        // bus configuration
        auto cfg = _bus.config();
        cfg.spi_host = SPI2_HOST; // VSPI = SPI2_HOST
        cfg.spi_mode = 0;
        cfg.freq_write = 80000000; // SPI_FREQUENCY
        cfg.freq_read = 16000000;
        cfg.spi_3wire = true; // no MISO
        cfg.use_lock = true;
        cfg.dma_channel = SPI_DMA_CH_AUTO;
        cfg.pin_sclk = 9; // TFT_SCLK
        cfg.pin_mosi = 8; // TFT_MOSI
        cfg.pin_miso = -1;
        cfg.pin_dc = 5; // TFT_DC
        _bus.config(cfg);
        _panel.setBus(&_bus);

        // panel configuration
        auto pcfg = _panel.config();
        pcfg.pin_cs = 6;  // CS is tied to GND
        pcfg.pin_rst = 4; // TFT_RST, if tied HIGH: -1
        pcfg.pin_busy = -1;

        pcfg.panel_width = 170;  // TFT_WIDTH
        pcfg.panel_height = 320; // TFT_HEIGHT
        pcfg.memory_width = 170;
        pcfg.memory_height = 320;

        pcfg.offset_x = -35; // 35;;//0x52; // TFT_X_OFFSET (if needed)
        pcfg.offset_y = 0;   // TFT_Y_OFFSET (if needed)
        pcfg.offset_rotation = 0;

        pcfg.dummy_read_pixel = 8;
        pcfg.dummy_read_bits = 1;
        pcfg.readable = false;
        pcfg.invert = true;     // TFT_INVERSION_OFF
        pcfg.rgb_order = false; // TFT_RGB_ORDER == RGB
        pcfg.dlen_16bit = false;
        pcfg.bus_shared = false;

        _panel.config(pcfg);
        setPanel(&_panel);
    }
};

// flag colours
#define FLAG_NONE 0x0000
#define FLAG_RED 0xF800
#define FLAG_GREEN 0x07E0
#define FLAG_YELLOW 0xFFE0
#define FLAG_BLUE 0x001F
#define FLAG_WHITE 0xFFFF
#define FLAG_CHECKERED 0x8410 // grey for the chequered pattern

// define display areas (rotated 90° - landscape)
#define DISPLAY_WIDTH 320
#define DISPLAY_HEIGHT 170

class BigDisplay
{
private:
    unsigned long _timeModeWasShown;

    unsigned long _timeFWUpdateModeWasSwitched;
    bool _isModeStillShown;

    int _lastGearState;
    unsigned long _lastTimeGearChanged;
    unsigned long _timeFWUpdateModeWasSelected;

    unsigned long _timeModeWasSwitched;
    bool _isModeSwitched;

    uint32_t _oldFlag = FLAG_NONE;
    telemetryData_t oldtelemetryData;

    eMultiSwitch::eMultiSwitch _oldMode;

    bool _oldBTConnectionState = true;
    

    bool _oldIsEspNowConnected = true;

    int _msgCnt;

    bool _wasSpecificScreenActive = false;

    unsigned long _timeCarSettingsWereShown;

    LGFX tft;
    LGFX_Sprite *_updSprite = nullptr;
    bool _updShown = false;
    uint32_t _updLastMs = 0;

    void DrawFlag(uint32_t flag);
    void DrawGearDisplay(uint8_t gear);
    void DrawTimeDelta(float timeDelta);
    void DrawConfigFields(eMultiSwitch::eMultiSwitch currentMode);
    void DrawTCABS(uint8_t tcLevel, uint8_t absLevel);
    void DrawCheckeredFlag();

public:
    BigDisplay();
    void Initialize();
    void ShowStartupLogo();
    void Loop(eMultiSwitch::eMultiSwitch currentMode, eMultiSwitch::eMultiSwitch lastMode, telemetryData_t *telemetryData, bool isBleConnected, bool isEspNowConnected, int msgCnt);
    void DrawConnectBTScreen(eMultiSwitch::eMultiSwitch currentMode);
    void DrawInactiveScreen(eMultiSwitch::eMultiSwitch currentMode);
    void UpdateDisplay();
    bool IsFWUpdateModeActiveForGivenTime(unsigned long timeInMillis);
    bool IsModeActiveForGivenTime(unsigned long timeInMillis);
    void ShowChangedCarSettings(uint8_t value, int color);
    /** firmware update screen (UpdateMonitor state), redraws itself at most every 100 ms */
    void DrawUpdate(const SUpdateState &s, uint32_t nowMs);
    /** after the update screen: redraw the normal screen completely */
    void EndUpdate();
};

#endif