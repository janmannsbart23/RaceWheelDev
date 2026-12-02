/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "BigDisplay.hpp"
#include "Defines.hpp"

BigDisplay::BigDisplay()
{
}

void BigDisplay::Initialize()
{
    tft.init();
    tft.setRotation(1);
}

void BigDisplay::ShowStartupLogo()
{
    tft.fillScreen(TFT_BLACK);
    tft.drawXBitmap((DISPLAY_WIDTH - Logo_320170_width) / 2, (DISPLAY_HEIGHT - Logo_320170_height) / 2, Logo_320170_bits, Logo_320170_width, Logo_320170_height, TFT_WHITE);
    _wasSpecificScreenActive = true;
}

bool BigDisplay::IsModeActiveForGivenTime(unsigned long timeInMillis)
{
    if (_isModeSwitched)
    {
        _timeModeWasSwitched = millis();
        return false;
    }

    if ((millis() - _timeModeWasSwitched) > timeInMillis)
    {
        return true;
    }
    return false;
}

bool BigDisplay::IsFWUpdateModeActiveForGivenTime(unsigned long timeInMillis)
{
    if (_isModeSwitched)
    {
        _timeFWUpdateModeWasSwitched = millis();
        return false;
    }

    if ((millis() - _timeFWUpdateModeWasSwitched) > timeInMillis)
    {
        return true;
    }
    return false;
}

void BigDisplay::Loop(eMultiSwitch::eMultiSwitch currentMode, eMultiSwitch::eMultiSwitch lastMode, telemetryData_t *telemetryData, bool isBleConnected, bool isEspNowConnected, int msgCnt)
{

    _msgCnt = msgCnt;

    if (!isBleConnected)
    {
        if (_oldMode != currentMode)
        {
            // //Serial.printf("Mode changed to %d\n", currentMode);
            DrawConfigFields(currentMode);
        }
        _oldMode = currentMode;
        if (_oldBTConnectionState != isBleConnected)
        {
            _oldBTConnectionState = isBleConnected;
            DrawConnectBTScreen(currentMode);
            _wasSpecificScreenActive = true;
            return; // no BT: nothing else to do
        }
        else
        {
            return; // no BT: nothing else to do
        }
    }

    if (!isEspNowConnected)
    {
        if (_oldMode != currentMode)
        {
            // //Serial.printf("Mode changed to %d\n", currentMode);
            DrawConfigFields(currentMode);
        }
        _oldMode = currentMode;
        if (_oldIsEspNowConnected != isEspNowConnected)
        {
            _oldIsEspNowConnected = isEspNowConnected;
            DrawInactiveScreen(currentMode);
            _wasSpecificScreenActive = true;
            return;
        }
        else
        {
            return; // no connection: nothing else to do
        }
    }

    _oldIsEspNowConnected = isEspNowConnected;
    _oldBTConnectionState = isBleConnected;

    // print telemetry data for debugging
    // Serial.printf("TC: %d, ABS: %d, MAP: %d, BBAL: %d\n", telemetryData->tcLevel, telemetryData->absLevel, telemetryData->engineMap, telemetryData->bbalLevel);

    if (oldtelemetryData.tcLevel != telemetryData->tcLevel)
    {
        _timeCarSettingsWereShown = millis();
        _wasSpecificScreenActive = true;
        ShowChangedCarSettings(telemetryData->tcLevel, TFT_BLUE);
        if (telemetryData != nullptr)
        {
            oldtelemetryData = *telemetryData; // complete copy
        }
        return;
    }
    else if (oldtelemetryData.absLevel != telemetryData->absLevel)
    {
        _timeCarSettingsWereShown = millis();
        _wasSpecificScreenActive = true;
        ShowChangedCarSettings(telemetryData->absLevel, TFT_GREEN);
        if (telemetryData != nullptr)
        {
            oldtelemetryData = *telemetryData; // complete copy
        }
        return;
    }
    else if (oldtelemetryData.engineMap != telemetryData->engineMap)
    {
        _timeCarSettingsWereShown = millis();
        _wasSpecificScreenActive = true;
        ShowChangedCarSettings(telemetryData->engineMap, TFT_ORANGE);
        if (telemetryData != nullptr)
        {
            oldtelemetryData = *telemetryData; // complete copy
        }
        return;
    }
    else if (oldtelemetryData.bbalLevel != telemetryData->bbalLevel)
    {
        _timeCarSettingsWereShown = millis();
        _wasSpecificScreenActive = true;
        ShowChangedCarSettings(telemetryData->bbalLevel, TFT_YELLOW);
        if (telemetryData != nullptr)
        {
            oldtelemetryData = *telemetryData; // complete copy
        }
        return;
    }

    // print current time and saved time with delta)
    // Serial.printf("Time since car settings were shown: %lu ms\n", millis() - _timeCarSettingsWereShown);
    // print delta between current time and saved time
    // Serial.printf("Current time: %lu ms, Saved time: %lu ms, Delta: %lu ms\n", millis(), _timeCarSettingsWereShown, millis() - _timeCarSettingsWereShown);
    if (millis() - _timeCarSettingsWereShown <= 3000)
    {
        // Serial.println("Car settings still shown");
        if (_oldMode != currentMode)
        {
            DrawConfigFields(currentMode);
        }
        _oldMode = currentMode;

        if (telemetryData != nullptr)
        {
            oldtelemetryData = *telemetryData; // complete copy
        }
        return;
    }

    int flag = 0;
    if (telemetryData->f_yellow)
    {
        flag = FLAG_YELLOW;
    }
    else if (telemetryData->f_blue)
    {
        flag = FLAG_BLUE;
    }
    else if ((telemetryData->f_checkered))
    {
        flag = FLAG_CHECKERED;
    }
    else if (telemetryData->f_green)
    {
        flag = FLAG_GREEN;
    }
    else if (telemetryData->f_white)
    {
        flag = FLAG_WHITE;
    }
    else if (telemetryData->f_black)
    {
        flag = FLAG_NONE;
    }

    if (_wasSpecificScreenActive)
    {
        // //Serial.println("Returning from specific screen");
        DrawFlag(flag);
        DrawGearDisplay(telemetryData->gear[0]);
        DrawTimeDelta(telemetryData->timeDelta);
        DrawConfigFields(currentMode);
        DrawTCABS(telemetryData->tcLevel, telemetryData->absLevel);
        _wasSpecificScreenActive = false;
    }
    if ((_oldFlag != flag))
    {
        // Serial.printf("Flag changed to %d\n", flag);
        DrawFlag(flag);
        DrawGearDisplay(telemetryData->gear[0]);
        DrawTimeDelta(telemetryData->timeDelta);
        DrawConfigFields(currentMode);
        DrawTCABS(telemetryData->tcLevel, telemetryData->absLevel);
    }
    else
    {
        if (oldtelemetryData.gear[0] != telemetryData->gear[0])
        {
            // //Serial.printf("Gear changed to %d\n", telemetryData->gear[0]);
            DrawGearDisplay(telemetryData->gear[0]);
        }

        if (abs(oldtelemetryData.timeDelta - telemetryData->timeDelta) > 0.001)
        {
            // //Serial.printf("TimeDelta changed to %.3f\n", telemetryData->timeDelta);
            DrawTimeDelta(telemetryData->timeDelta);
        }

        if (oldtelemetryData.tcLevel != telemetryData->tcLevel || oldtelemetryData.absLevel != telemetryData->absLevel)
        {
            // //Serial.printf("TC/ABS changed to %d/%d\n", telemetryData->tcLevel, telemetryData->absLevel);
            DrawTCABS(telemetryData->tcLevel, telemetryData->absLevel);
        }

        if (_oldMode != currentMode)
        {
            // //Serial.printf("Mode changed to %d\n", currentMode);
            DrawConfigFields(currentMode);
        }
    }

    if (telemetryData != nullptr)
    {
        oldtelemetryData = *telemetryData; // complete copy
    }
    _oldFlag = flag;
    _oldMode = currentMode;
}

// draw the flag background
void BigDisplay::DrawFlag(uint32_t flag)
{
    switch (flag)
    {
    case TFT_BLACK: // no flag - black background
        tft.fillScreen(TFT_BLACK);
        break;

    case FLAG_RED: // red flag
        tft.fillScreen(FLAG_RED);
        break;

    case FLAG_GREEN: // green flag
        tft.fillScreen(FLAG_GREEN);
        break;

    case FLAG_YELLOW: // yellow flag
        tft.fillScreen(FLAG_YELLOW);
        break;

    case FLAG_BLUE: // blue flag
        tft.fillScreen(FLAG_BLUE);
        break;

    case FLAG_WHITE: // white flag
        tft.fillScreen(FLAG_WHITE);
        break;

    case FLAG_CHECKERED: // chequered flag
        DrawCheckeredFlag();
        break;
    }
}

// gear display in the middle (horizontally centred)
void BigDisplay::DrawGearDisplay(uint8_t gear)
{
    // background rectangle for the gear (centred)
    tft.fillRoundRect(320 / 2 - 100 / 2, 5, 100, 70, 10, TFT_LIGHTGRAY);
    tft.drawRoundRect(320 / 2 - 100 / 2, 5, 100, 70, 10, TFT_WHITE);

    // Gang-Text
    tft.setTextColor(TFT_BLACK, TFT_LIGHTGRAY);

    String gearText;
    if (gear == 78)
    {
        gearText = "N";
    }
    else if (gear == 82)
    {
        gearText = "R";
    }
    else if (gear == 0)
    {
        gearText = "-";
    }
    else if (gear == 49)
    {
        gearText = "1";
    }
    else if (gear == 50)
    {
        gearText = "2";
    }
    else if (gear == 51)
    {
        gearText = "3";
    }
    else if (gear == 52)
    {
        gearText = "4";
    }
    else if (gear == 53)
    {
        gearText = "5";
    }
    else if (gear == 54)
    {
        gearText = "6";
    }
    else if (gear == 55)
    {
        gearText = "7";
    }
    else if (gear == 56)
    {
        gearText = "8";
    }
    else
    {
        gearText = "-";
    }

    // very large font for the gear
    tft.setTextSize(8);
    int16_t x = 163 - (tft.textWidth(gearText) / 2);
    int16_t y = 10;
    tft.setCursor(x, y);
    tft.print(gearText);
}

// gear display in the middle (horizontally centred)
void BigDisplay::DrawTCABS(uint8_t tcLevel, uint8_t absLevel)
{
    // background rectangle for the gear (centred)
    tft.fillRoundRect(15, 15, 80, 80, 10, TFT_BLUE);
    tft.drawRoundRect(15, 15, 80, 80, 10, TFT_WHITE);

    tft.setTextColor(TFT_BLACK, TFT_BLUE);
    tft.setTextSize(6);
    int16_t x = 40;
    int16_t y = 35;
    tft.setCursor(x, y);
    tft.print(tcLevel);

    tft.fillRoundRect(225, 15, 80, 80, 10, TFT_GREEN);
    tft.drawRoundRect(225, 15, 80, 80, 10, TFT_WHITE);

    tft.setTextColor(TFT_BLACK, TFT_GREEN);
    tft.setTextSize(6);
    x = 250;
    y = 35;
    tft.setCursor(x, y);
    tft.print(absLevel);
}

// time delta display (left)
void BigDisplay::DrawTimeDelta(float timeDelta)
{
    // pick the background colour from the delta
    uint16_t bgColor;
    uint16_t textColor;

    if (timeDelta < -0.001)
    {
        bgColor = TFT_GREEN; // faster = green
        textColor = TFT_BLACK;
    }
    else if (timeDelta > 0.001)
    {
        bgColor = TFT_RED; // slower = red
        textColor = TFT_WHITE;
    }
    else
    {
        bgColor = TFT_DARKGRAY; // equal = grey
        textColor = TFT_WHITE;
    }

    // draw the delta field (left side of the display)

    tft.fillRoundRect(320 / 2 - 100 / 2, 80, 100, 35, 10, bgColor);
    tft.drawRoundRect(320 / 2 - 100 / 2, 80, 100, 35, 10, TFT_WHITE);

    tft.setTextColor(textColor, bgColor);

    // format the delta text
    String deltaText;
    if (abs(timeDelta) < 0.001)
    {
        deltaText = "0.000";
    }
    else if (timeDelta > 0)
    {
        deltaText = "+" + String(timeDelta, 3);
    }
    else
    {
        deltaText = String(timeDelta, 3);
    }

    tft.setTextSize(2);
    int16_t x = 160 - (tft.textWidth(deltaText) / 2);
    int16_t y = 90;
    tft.setCursor(x, y);
    tft.print(deltaText);
}

// configuration fields on the right (stacked)
void BigDisplay::DrawConfigFields(eMultiSwitch::eMultiSwitch currentMode)
{
    // top field right
    tft.fillRoundRect(5, 120, 150, 45, 5, TFT_DARKGRAY);
    tft.drawRoundRect(5, 120, 150, 45, 5, TFT_WHITE);

    tft.fillRoundRect(165, 120, 150, 45, 5, TFT_DARKGRAY);
    tft.drawRoundRect(165, 120, 150, 45, 5, TFT_WHITE);

    tft.setTextColor(TFT_WHITE, TFT_DARKGRAY);
    tft.setTextSize(4);

    switch (currentMode)
    {
    case eMultiSwitch::DRIVE_SEETINGS: // TC ABS
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("TC");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("ABS");
        break;
    case eMultiSwitch::ENGINE_SETTINGS: // MAP BBAL
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("MAP");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("BBAL");
        break;
    case eMultiSwitch::VIEW_SETTINGS: // Dashboard Racelogic
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("RCLGC");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("DASH");
        break;
    case eMultiSwitch::EXT_SETTINGS: // WIPER Lights
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("WIPER");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("LIGHTS");
        break;
    case eMultiSwitch::TBD1: // FUN1 FUN2
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("FUN1");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("FUN2");
        break;
    case eMultiSwitch::TBD2: // FUN3 FUN4
        tft.setCursor(5 + 5, 120 + 9);
        tft.print("FUN3");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("FUN4");
        break;

    case eMultiSwitch::PAGE:

        tft.setCursor(5 + 5, 120 + 9);
        tft.print("-");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print("-");

        _timeFWUpdateModeWasSelected = millis();

        break;
    case eMultiSwitch::ESP_NOW:

        tft.setCursor(5 + 5, 120 + 9);
        tft.print("ESP-N");

        tft.setCursor(165 + 5, 120 + 9);
        tft.print(String(_msgCnt));

        break;
    }
}

void BigDisplay::DrawCheckeredFlag()

{
    int squareSize = 20;
    for (int y = 0; y < DISPLAY_HEIGHT; y += squareSize)
    {
        for (int x = 0; x < DISPLAY_WIDTH; x += squareSize)
        {
            bool isWhite = ((x / squareSize) + (y / squareSize)) % 2 == 0;
            uint16_t color = isWhite ? TFT_WHITE : TFT_BLACK;
            tft.fillRect(x, y, squareSize, squareSize, color);
        }
    }
}

void BigDisplay::DrawConnectBTScreen(eMultiSwitch::eMultiSwitch currentMode)
{

    tft.fillScreen(TFT_BLACK);

    DrawConfigFields(currentMode);

    tft.fillRoundRect(0, 0, 320, 120, 0, TFT_BLACK);
    tft.drawRoundRect(0, 0, 320, 120, 0, TFT_BLACK);

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
    String msg = "Connect via Simhub";
    int16_t x = (DISPLAY_WIDTH - tft.textWidth(msg)) / 2;
    int16_t y = (100 / 2) - 10;
    tft.setCursor(x, y);
    tft.print(msg);

    msg = "to configure the wheel";
    x = (DISPLAY_WIDTH - tft.textWidth(msg)) / 2;
    y = (100 / 2) + 10;
    tft.setCursor(x, y);
    tft.print(msg);

    _wasSpecificScreenActive = true;
}

// ------------------------------------------------------------------ firmware update
namespace
{
    const char *UpdTargetName(uint8_t type)
    {
        switch (type)
        {
        case RW_DEVICE_TYPE_ESP:
            return "ESP32";
        case RW_DEVICE_TYPE_STM:
            return "STM32";
        case RW_DEVICE_TYPE_DISPLAY:
            return "DISPLAY";
        default:
            return "DEVICE";
        }
    }

    uint32_t UpdTargetRgb(uint8_t type)
    {
        switch (type)
        {
        case RW_DEVICE_TYPE_ESP:
            return 0x3B82F6;
        case RW_DEVICE_TYPE_STM:
            return 0xF5A524;
        case RW_DEVICE_TYPE_DISPLAY:
            return 0xD946EF;
        default:
            return 0xF4F6F8;
        }
    }

    // LovyanGFX takes uint32_t as RGB888 (int would be RGB565)
    inline uint32_t Rgb(uint32_t c) { return c; }

    void UpdVersionStr(char *buf, size_t len, uint32_t v)
    {
        if (v == 0)
            snprintf(buf, len, "?");
        else
            snprintf(buf, len, "%u.%u.%u", (unsigned)(v >> 16) & 0xFF, (unsigned)(v >> 8) & 0xFF, (unsigned)v & 0xFF);
    }
}

void BigDisplay::DrawUpdate(const SUpdateState &s, uint32_t nowMs)
{
    if (_updShown && nowMs - _updLastMs < 100)
    {
        return;
    }
    if (!_updShown)
    {
        if (_updSprite == nullptr)
        {
            _updSprite = new LGFX_Sprite(&tft);
            _updSprite->setPsram(true);
            _updSprite->setColorDepth(16);
            if (_updSprite->createSprite(DISPLAY_WIDTH, DISPLAY_HEIGHT) == nullptr)
            {
                delete _updSprite;
                _updSprite = nullptr;
            }
        }
        _updShown = true;
    }
    _updLastMs = nowMs;

    // without a sprite (no PSRAM) directly on the screen
    LovyanGFX &g = _updSprite ? (LovyanGFX &)*_updSprite : (LovyanGFX &)tft;
    const bool failed = s.phase == RW_UPD_FAILED;
    const bool done = s.phase == RW_UPD_DONE;
    const uint32_t accent = failed ? 0xEF4444 : done ? 0x22C55E : 0x19C3E6;
    const uint32_t grey = 0x9AA4AE;
    char buf[48];

    g.fillScreen(g.color888(11, 13, 16));
    g.fillRect(0, 0, DISPLAY_WIDTH, 5, accent);

    g.setTextDatum(textdatum_t::top_left);
    g.setFont(&fonts::FreeSans9pt7b);
    g.setTextColor(grey);
    g.drawString("FIRMWARE UPDATE", 10, 14);
    g.setTextDatum(textdatum_t::top_right);
    g.setFont(&fonts::FreeSansBold9pt7b);
    g.setTextColor(UpdTargetRgb(s.target));
    g.drawString(UpdTargetName(s.target), DISPLAY_WIDTH - 10, 14);

    // large value on the left
    g.setTextDatum(textdatum_t::middle_left);
    g.setFont(&fonts::FreeSansBold24pt7b);
    g.setTextColor(Rgb(failed ? 0xEF4444 : done ? 0x22C55E : 0xFFFFFF));
    if (done)
        g.drawString("DONE", 10, 70);
    else if (s.phase < RW_UPD_TRANSFER && !failed)
        g.drawString(". . .", 10, 70);
    else
    {
        snprintf(buf, sizeof(buf), "%u%%", s.percent);
        g.drawString(buf, 10, 70);
    }

    // phase, versions, time on the right
    static const char *const PHASE[] = {"", "ANNOUNCING", "BOOTLOADER", "ERASING", "WRITING", "VERIFYING", "RESTARTING", "RUNNING", "STOPPED"};
    g.setTextDatum(textdatum_t::top_left);
    g.setFont(&fonts::FreeSansBold9pt7b);
    g.setTextColor(Rgb(failed ? 0xEF4444 : 0xE8ECEF));
    g.drawString(s.phase < 9 ? PHASE[s.phase] : "", 170, 44);
    g.setFont(&fonts::FreeSans9pt7b);
    g.setTextColor(grey);
    char from[16], to[16];
    UpdVersionStr(from, sizeof(from), s.oldVersion);
    UpdVersionStr(to, sizeof(to), s.newVersion);
    if (s.newVersion)
        snprintf(buf, sizeof(buf), "%s  >  %s", from, to);
    else
        snprintf(buf, sizeof(buf), "from %s", from);
    g.drawString(buf, 170, 74);
    if (s.phase == RW_UPD_TRANSFER && s.kbps10)
    {
        if (s.secondsLeft != 0xFFFF)
            snprintf(buf, sizeof(buf), "%u.%u KB/s  %u s", s.kbps10 / 10, s.kbps10 % 10, s.secondsLeft);
        else
            snprintf(buf, sizeof(buf), "%u.%u KB/s", s.kbps10 / 10, s.kbps10 % 10);
        g.drawString(buf, 170, 96);
    }

    // progress bar
    g.fillRect(10, 124, DISPLAY_WIDTH - 20, 10, g.color888(38, 43, 49));
    if (s.phase == RW_UPD_ERASE)
    {
        // erasing: moving segment
        int w = 60, x = 10 + (int)((nowMs / 8) % (DISPLAY_WIDTH - 20 + w)) - w;
        int x0 = x < 10 ? 10 : x, x1 = x + w > DISPLAY_WIDTH - 10 ? DISPLAY_WIDTH - 10 : x + w;
        if (x1 > x0)
            g.fillRect(x0, 124, x1 - x0, 10, accent);
    }
    else
        g.fillRect(10, 124, (DISPLAY_WIDTH - 20) * s.percent / 100, 10, accent);

    // hint
    g.setTextDatum(textdatum_t::middle_center);
    g.setFont(&fonts::FreeSans9pt7b);
    g.setTextColor(Rgb(failed ? 0xEF4444 : done ? 0x22C55E : 0xF5A524));
    const char *msg = failed ? "Start the update again."
                      : done ? "New firmware is running."
                      : (s.target == RW_DEVICE_TYPE_ESP && s.phase >= RW_UPD_BOOTLOADER) ? "Restarting, progress on the LEDs."
                                                                                           : "Keep the wheel switched on.";
    g.drawString(msg, DISPLAY_WIDTH / 2, 154);

    if (_updSprite)
        _updSprite->pushSprite(0, 0);
}

void BigDisplay::EndUpdate()
{
    if (!_updShown)
    {
        return;
    }
    _updShown = false;
    if (_updSprite)
    {
        _updSprite->deleteSprite();
        delete _updSprite;
        _updSprite = nullptr;
    }
    tft.setFont(&fonts::Font0);
    tft.setTextDatum(textdatum_t::top_left);
    tft.fillScreen(TFT_BLACK);
    // Loop() draws everything again
    _wasSpecificScreenActive = true;
    _oldMode = (eMultiSwitch::eMultiSwitch)0xFF;
    _oldBTConnectionState = !_oldBTConnectionState;
    _oldIsEspNowConnected = !_oldIsEspNowConnected;
    _oldFlag = 0xFFFFFFFF;
}

void BigDisplay::DrawInactiveScreen(eMultiSwitch::eMultiSwitch currentMode)
{

    tft.fillScreen(TFT_BLACK);

    DrawConfigFields(currentMode);

    tft.fillRoundRect(0, 0, 320, 120, 0, TFT_BLACK);
    tft.drawRoundRect(0, 0, 320, 120, 0, TFT_BLACK);

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
    String msg = "Please connect";
    int16_t x = (DISPLAY_WIDTH - tft.textWidth(msg)) / 2;
    int16_t y = (100 / 2) - 10;
    tft.setCursor(x, y);
    tft.print(msg);

    msg = "telemetry data";
    x = (DISPLAY_WIDTH - tft.textWidth(msg)) / 2;
    y = (100 / 2) + 10;
    tft.setCursor(x, y);
    tft.print(msg);

    _wasSpecificScreenActive = true;
}

void BigDisplay::ShowChangedCarSettings(uint8_t value, int color)
{
    tft.fillRoundRect(0, 0, 320, 115, 0, color);
    tft.drawRoundRect(0, 0, 320, 115, 0, color);

    tft.setTextColor(TFT_BLACK, color);
    tft.setTextSize(10);
    String msg = String(value);
    int x = (DISPLAY_WIDTH - tft.textWidth(msg)) / 2;
    int y = (60 / 2);
    tft.setCursor(x, y);

    tft.print(msg);
}