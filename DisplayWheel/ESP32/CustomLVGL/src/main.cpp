/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Arduino.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include "ui/ui.h"
#include "driver/twai.h"
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <BleGamepad.h>
#include "CImpulsEncoder.hpp"
#include "C4BitEncoder.hpp"
#include <ESP_IOExpander_Library.h>

#define DEFAULT_PIT_SPEED_LIMIT 50

uint16_t currentPitSpeedLimit = 50;

typedef struct
{
  int rpm;
  int speed;
  bool limiter;
  char gear[2];
  int f_black;
  int f_blue;
  int f_checkered;
  int f_green;
  int f_white;
  int f_yellow;
  int absActive;
  int absLevel;
  int tcActive;
  int tcLevel;
  int bbalLevel;
  float tireFLpres;
  float tireFRpres;
  float tireRLpres;
  float tireRRpres;
  float brakeFLtmp;
  float brakeFRtmp;
  float brakeRLtmp;
  float brakeRRtmp;
  float fuelRemainingLaps;
  float fuelLiters;
  int position;
  int lap;
  float timeDelta;
  int engineMap;
  int brakePres;
  int throtPres;
  float timeLastLap;
  float timeFastestLap;
  float rpmAbs;
  float airTemp;
  float roadTemp;
  bool isInPitLane;    // new field
  float pitSpeedLimit; // new field
} telemetryData_t;

telemetryData_t incomeTelemetryData;
telemetryData_t currentTelemetryData;
telemetryData_t oldTelemetryData;

unsigned long timestampChangePanelActivated = 0;
#define CHANGE_PANEL_SHOW_TIME 2000

namespace eSystemSMS
{
  enum eSystemSMS
  {
    BOOTING,
    WAITING_BT,
    OPERATIONAL,
  };
}
/*
namespace eMultiSwitch
{
  enum eMultiSwitch
  {
    TC = 0,
    ABS = 1,
    BBAL = 2,
    MAP = 3,
    // VIEW = 4,
    ERS = 5,
    DASH = 4,
    SYSTEM_STATE = 7,
    DEBUG = 8,
    WIFI_STATE = 9,
    VOLUME = 11,
    ROT_LEFT_COLOR = 13,
    FIRMWARE_UPDATE = 14,
    ESP_NOW = 15,
    NOT_SET = 0xFD,
    UNKNOWN = 0xFE,
    TELEMETRY = 0xFF
  };
}
*/
namespace eMultiSwitch
{
  enum eMultiSwitch
  {
    OPTION0 = 0,
    OPTION1 = 1,
    OPTION2 = 2,
    OPTION3 = 3,
    OPTION4 = 4,
    OPTION5 = 5,
    OPTION6 = 6,
    OPTION7 = 7,
    OPTION8 = 8,
    OPTION9 = 9,
    OPTION10 = 10,
    OPTION11 = 11,
    OPTION12 = 12,
    OPTION13 = 13,
    OPTION14 = 14,
    OPTION15 = 15,
  };
}

const int DASHBOARDS = 2;

const char *modeTexts[16][DASHBOARDS] = {
    {"TC", "ENGINE"},
    {"ABS", "ERS"},
    {"BBAL", "BBAL"},
    {"MAP", "DIFF"},
    {"RLGC", ""},
    {"ERS", ""},
    {"", ""},
    {"SYSTEM_STATE", "SYSTEM_STATE"},
    {"DEBUG", "DEBUG"},
    {"WIFI_STATE", "WIFI_STATE"},
    {"VOLUME", "VOLUME"},
    {"", ""},
    {"", ""},
    {"DASH", "DASH"},
    {"FIRMWARE_UPDATE", "FIRMWARE_UPDATE"},
    {"ESP_NOW", "ESP_NOW"}};

namespace eSwitchRotaryColor
{
  enum eSwitchRotaryColor
  {
    eSRC_OFF = 0,
    eSRC_RED = 1,
    eSRC_GREEN = 2,
    eSRC_ORANGE = 3,
    eSRC_YELLOW = 4,
    eSRC_PINK = 5,
    eSRC_MAGENTA = 6,
    eSRC_BLUE = 7,
    eSRC_WHITE = 8,
  };
}

// Configure message to transmit
twai_message_t txMsg;

// ################ CAN
#define CAN_RX_PIN 19
#define CAN_TX_PIN 20
#define GPIO_OUTPUT_PIN_SEL ((1ULL << 20) | (1ULL << 19))

// Intervall:
#define POLLING_RATE_MS 1000

static bool driver_installed = false;
int rotarys[7] = {0};
int oldRotarys[7] = {0};
bool IS_WS_CONNECTED = false;
bool IS_FW_UPDATE_MODE_ACTIVE = false;
bool IS_BT_CONNECTED = false;
unsigned long _lastTimeUdpDataWasReceived = 0;
#define DATA_TIMEOUT 4000
#define HOSTNAME "DisplayRaceWheel"
eSystemSMS::eSystemSMS _currentDisplaySMS;
eMultiSwitch::eMultiSwitch _lastSwitchPostion;
eMultiSwitch::eMultiSwitch _currentSwitchPos;

uint8_t _selectedDashboard = 0; // 0 = Telemetry, 1 = Formula Dashboard
eMultiSwitch::eMultiSwitch _lastDisplayedSwitchPosition = eMultiSwitch::OPTION0;
bool _isModeSwitched;
unsigned long _timeFWUpdateModeWasSwitched;

BleGamepad *_bleGamepad;

#define NUM_BUTTONS 49
#define BT_DEVICE_NAME "DisplayRaceWheel"

CImpulsEncoder *_encoder0;
C4BitEncoder *_encoder1;
CImpulsEncoder *_encoder2;
C4BitEncoder *_encoder3;
CImpulsEncoder *_encoder4;
CImpulsEncoder *_encoder5;
CImpulsEncoder *_encoder6;

// Extend IO Pin define
#define TP_RST 1
#define LCD_BL 2
#define LCD_RST 3
#define SD_CS 4
#define USB_SEL 5

// I2C Pin define
#define I2C_MASTER_NUM 0
#define I2C_MASTER_SDA_IO 8
#define I2C_MASTER_SCL_IO 9

// ######################################################################## Display start

#define DISPLAY_HEIGHT 480
#define DISPLAY_WIDTH 800
#define BUFFER_SIZE (DISPLAY_HEIGHT * DISPLAY_WIDTH * sizeof(lv_color_t))

#define RGB_PANEL 1
// #define DIRECT_MODE 1

#define ESP_PANEL_LCD_RGB_CLK_HZ (15000000)
#define ESP_PANEL_LCD_RGB_HPW (10)
#define ESP_PANEL_LCD_RGB_HBP (10)
#define ESP_PANEL_LCD_RGB_HFP (10)
#define ESP_PANEL_LCD_RGB_VPW (10)
#define ESP_PANEL_LCD_RGB_VBP (10)
#define ESP_PANEL_LCD_RGB_VFP (10)
#define ESP_PANEL_LCD_RGB_PCLK_ACTIVE_NEG (0)
#define ESP_PANEL_LCD_RGB_DATA_WIDTH (16)
#define ESP_PANEL_LCD_RGB_IO_HSYNC (46)
#define ESP_PANEL_LCD_RGB_IO_VSYNC (3)
#define ESP_PANEL_LCD_RGB_IO_DE (5)
#define ESP_PANEL_LCD_RGB_IO_PCLK (7)
#define ESP_PANEL_LCD_RGB_IO_DATA0 (14)
#define ESP_PANEL_LCD_RGB_IO_DATA1 (38)
#define ESP_PANEL_LCD_RGB_IO_DATA2 (18)
#define ESP_PANEL_LCD_RGB_IO_DATA3 (17)
#define ESP_PANEL_LCD_RGB_IO_DATA4 (10)
#define ESP_PANEL_LCD_RGB_IO_DATA5 (39)
#define ESP_PANEL_LCD_RGB_IO_DATA6 (0)
#define ESP_PANEL_LCD_RGB_IO_DATA7 (45)
#define ESP_PANEL_LCD_RGB_IO_DATA8 (48)
#define ESP_PANEL_LCD_RGB_IO_DATA9 (47)
#define ESP_PANEL_LCD_RGB_IO_DATA10 (21)
#define ESP_PANEL_LCD_RGB_IO_DATA11 (1)
#define ESP_PANEL_LCD_RGB_IO_DATA12 (2)
#define ESP_PANEL_LCD_RGB_IO_DATA13 (42)
#define ESP_PANEL_LCD_RGB_IO_DATA14 (41)
#define ESP_PANEL_LCD_RGB_IO_DATA15 (40)
#define ESP_PANEL_LCD_RGB_IO_DISP (-1)

bool isFlushRequired = false;
uint32_t screenWidth;
uint32_t screenHeight;
uint32_t bufSize;
lv_display_t *disp;
lv_color_t *disp_draw_buf;
SemaphoreHandle_t lvgl_mux = NULL; // LVGL mutex

#define GFX_BL DF_GFX_BL // default backlight pin, you may replace DF_GFX_BL to actual backlight pin

Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    ESP_PANEL_LCD_RGB_IO_DE /* DE */, ESP_PANEL_LCD_RGB_IO_VSYNC /* VSYNC */, ESP_PANEL_LCD_RGB_IO_HSYNC /* HSYNC */, ESP_PANEL_LCD_RGB_IO_PCLK /* PCLK */,
    ESP_PANEL_LCD_RGB_IO_DATA11 /* R0 */, ESP_PANEL_LCD_RGB_IO_DATA12 /* R1 */, ESP_PANEL_LCD_RGB_IO_DATA13 /* R2 */, ESP_PANEL_LCD_RGB_IO_DATA14 /* R3 */, ESP_PANEL_LCD_RGB_IO_DATA5 /* R4 */,
    ESP_PANEL_LCD_RGB_IO_DATA5 /* G0 */, ESP_PANEL_LCD_RGB_IO_DATA6 /* G1 */, ESP_PANEL_LCD_RGB_IO_DATA7 /* G2 */, ESP_PANEL_LCD_RGB_IO_DATA8 /* G3 */, ESP_PANEL_LCD_RGB_IO_DATA9 /* G4 */, ESP_PANEL_LCD_RGB_IO_DATA10 /* G5 */,
    ESP_PANEL_LCD_RGB_IO_DATA0 /* B0 */, ESP_PANEL_LCD_RGB_IO_DATA1 /* B1 */, ESP_PANEL_LCD_RGB_IO_DATA2 /* B2 */, ESP_PANEL_LCD_RGB_IO_DATA3 /* B3 */, ESP_PANEL_LCD_RGB_IO_DATA4 /* B4 */,
    0 /* hsync_polarity */, ESP_PANEL_LCD_RGB_HFP /* hsync_front_porch */, ESP_PANEL_LCD_RGB_HPW /* hsync_pulse_width */, ESP_PANEL_LCD_RGB_HBP /* hsync_back_porch */,
    0 /* vsync_polarity */, ESP_PANEL_LCD_RGB_VFP /* vsync_front_porch */, ESP_PANEL_LCD_RGB_VPW /* vsync_pulse_width */, ESP_PANEL_LCD_RGB_VBP /* vsync_back_porch */,
    ESP_PANEL_LCD_RGB_PCLK_ACTIVE_NEG /* pclk_active_neg */, ESP_PANEL_LCD_RGB_CLK_HZ /* prefer_speed */);
Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
    800 /* width */, 480 /* height */, rgbpanel);

// ######################################################################## Display end

#if LV_USE_LOG != 0
void my_print(lv_log_level_t level, const char *buf)
{
  LV_UNUSED(level);
  Serial1.println(buf);
  Serial1.flush();
}
#endif

void lvgl_port_lock(int timeout_ms)
{
  const TickType_t timeout_ticks = (timeout_ms < 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
  xSemaphoreTakeRecursive(lvgl_mux, timeout_ticks);
}

void lvgl_port_unlock(void)
{
  xSemaphoreGiveRecursive(lvgl_mux);
}

uint32_t millis_cb(void)
{
  return millis();
}

/* LVGL calls it when a rendered image needs to copied to the display*/
void my_disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
  lvgl_port_lock(-1);

  uint32_t w = lv_area_get_width(area);
  uint32_t h = lv_area_get_height(area);

  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)px_map, w, h);
  lvgl_port_unlock();

  /*Call it to tell LVGL you are ready*/
  lv_disp_flush_ready(disp);
}

int minutesTFL;
float remainingSecondsTFL;
int secondsTFL;
float fractionTFL;
int millisecondsTFL;

int minutesTLL;
float remainingSecondsTLL;
int secondsTLL;
float fractionTLL;
int millisecondsTLL;
bool wasSpeedInLimitLastTime = false;
bool isSpeedInLimit = false;

void updateText()
{

  currentTelemetryData = incomeTelemetryData;

  if (_currentSwitchPos == eMultiSwitch::OPTION14 && IS_FW_UPDATE_MODE_ACTIVE)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELoptionselected1, "%s", "FW Update Active");
    lvgl_port_unlock();
  }
  else if (_currentSwitchPos == eMultiSwitch::OPTION14)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELoptionselected1, "%s", "FW Update init...");
    lvgl_port_unlock();
  }
  else if (_lastDisplayedSwitchPosition != _currentSwitchPos)
  {

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELoptionselected1, "%s", modeTexts[static_cast<int>(_currentSwitchPos)][0]);
    lvgl_port_unlock();
  }

  _lastDisplayedSwitchPosition = _currentSwitchPos;

  if (currentTelemetryData.timeFastestLap != oldTelemetryData.timeFastestLap)
  {

    // compute minutes
    minutesTFL = static_cast<int>(currentTelemetryData.timeFastestLap) / 60;
    // compute seconds
    remainingSecondsTFL = currentTelemetryData.timeFastestLap - (minutesTFL * 60);
    secondsTFL = static_cast<int>(remainingSecondsTFL);
    // compute milliseconds
    fractionTFL = remainingSecondsTFL - secondsTFL;
    millisecondsTFL = static_cast<int>(round(fractionTFL * 1000));

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELTimeFastestLap1, "%d:%d:%d", minutesTFL, secondsTFL, millisecondsTFL);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.timeLastLap != oldTelemetryData.timeLastLap)
  {
    minutesTLL = static_cast<int>(currentTelemetryData.timeLastLap) / 60;
    // compute seconds
    remainingSecondsTLL = currentTelemetryData.timeLastLap - (minutesTLL * 60);
    secondsTLL = static_cast<int>(remainingSecondsTLL);
    // compute milliseconds
    fractionTLL = remainingSecondsTLL - secondsTLL;
    millisecondsTLL = static_cast<int>(round(fractionTLL * 1000));

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELTimeLastLap1, "%d:%d:%d", minutesTLL, secondsTLL, millisecondsTLL);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.rpmAbs != oldTelemetryData.rpmAbs)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_rpmLabel, "%.0f", currentTelemetryData.rpmAbs);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.gear[0] != oldTelemetryData.gear[0])
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_gearLabel, "%c", currentTelemetryData.gear[0]);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.speed != oldTelemetryData.speed)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_speedLabel, "%d", currentTelemetryData.speed);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.absLevel != oldTelemetryData.absLevel)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELABS, "%d", currentTelemetryData.absLevel);

    lv_obj_clear_flag(ui_PanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_textSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_PanelSettingsChange, lv_color_hex(0x00cd00), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(ui_textSettingsChange, "%d", currentTelemetryData.absLevel);
    timestampChangePanelActivated = millis();

    lvgl_port_unlock();
  }
  if (currentTelemetryData.tcLevel != oldTelemetryData.tcLevel)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELTC, "%d", currentTelemetryData.tcLevel);

    lv_obj_clear_flag(ui_PanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_textSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_PanelSettingsChange, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(ui_textSettingsChange, "%d", currentTelemetryData.tcLevel);
    timestampChangePanelActivated = millis();

    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakePres != oldTelemetryData.brakePres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELBrakePr1, "%d", currentTelemetryData.brakePres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.throtPres != oldTelemetryData.throtPres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELThroPr1, "%d", currentTelemetryData.throtPres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.bbalLevel != oldTelemetryData.bbalLevel)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELBBAL, "%d", currentTelemetryData.bbalLevel);

    lv_obj_clear_flag(ui_PanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_textSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_PanelSettingsChange, lv_color_hex(0xEBFF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(ui_textSettingsChange, "%d", currentTelemetryData.bbalLevel);
    timestampChangePanelActivated = millis();
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireFLpres != oldTelemetryData.tireFLpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_tireTempLFlabel, "%.2f", currentTelemetryData.tireFLpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireFRpres != oldTelemetryData.tireFRpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_tireTempLRFlabel, "%.2f", currentTelemetryData.tireFRpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireRLpres != oldTelemetryData.tireRLpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_tireTempLRlabel, "%.2f", currentTelemetryData.tireRLpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireRRpres != oldTelemetryData.tireRRpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_tireTempRRlabel, "%.2f", currentTelemetryData.tireRRpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeFLtmp != oldTelemetryData.brakeFLtmp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_brakeTempLFlabel, "%.0f", currentTelemetryData.brakeFLtmp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeFRtmp != oldTelemetryData.brakeFRtmp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_brakeTempRFlabel, "%.0f", currentTelemetryData.brakeFRtmp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeRLtmp != oldTelemetryData.brakeRLtmp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_brakeTempLRlabel, "%.0f", currentTelemetryData.brakeRLtmp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeRRtmp != oldTelemetryData.brakeRRtmp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_brakeTempRRlabel, "%.0f", currentTelemetryData.brakeRRtmp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.engineMap != oldTelemetryData.engineMap)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELMAP, "%d", currentTelemetryData.engineMap);

    lv_obj_clear_flag(ui_PanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_textSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(ui_PanelSettingsChange, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_fmt(ui_textSettingsChange, "%d", currentTelemetryData.engineMap);
    timestampChangePanelActivated = millis();
    lvgl_port_unlock();
  }
  if (currentTelemetryData.timeDelta != oldTelemetryData.timeDelta)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELTimeDelta1, "%.3f", currentTelemetryData.timeDelta);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.position != oldTelemetryData.position)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELPos1, "%d", currentTelemetryData.position);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.lap != oldTelemetryData.lap)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELLap1, "%d", currentTelemetryData.lap);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.fuelLiters != oldTelemetryData.fuelLiters)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELFuelLeft1, "%.1f / %.1f", currentTelemetryData.fuelLiters, currentTelemetryData.fuelRemainingLaps);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.airTemp != oldTelemetryData.airTemp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELAirTemp1, "%.2f", currentTelemetryData.airTemp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.roadTemp != oldTelemetryData.roadTemp)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_LABELRoadTemp1, "%.2f", currentTelemetryData.roadTemp);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.limiter != oldTelemetryData.limiter)
  {
    if (!currentTelemetryData.limiter)
    {
      lvgl_port_lock(-1);
      lv_obj_add_flag(ui_LABELPSL1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();

      if (currentTelemetryData.isInPitLane)
      {
        lvgl_port_lock(-1);
        lv_obj_add_flag(ui_PanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui_PanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
        lvgl_port_unlock();
      }
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_clear_flag(ui_LABELPSL1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();

      if (currentTelemetryData.isInPitLane)
      {

        lvgl_port_lock(-1);
        lv_obj_clear_flag(ui_PanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_PanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(ui_PanelPSLActiveInPit1, lv_color_hex(0xFF00E6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(ui_PanelPSLActiveInPit2, lv_color_hex(0xFF00E6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lvgl_port_unlock();
      }
    }
  }
  if ((currentTelemetryData.f_yellow != oldTelemetryData.f_yellow) ||
      (currentTelemetryData.f_blue != oldTelemetryData.f_blue) ||
      (currentTelemetryData.f_green != oldTelemetryData.f_green) ||
      (currentTelemetryData.f_white != oldTelemetryData.f_white) ||
      (currentTelemetryData.f_black != oldTelemetryData.f_black) ||
      (currentTelemetryData.f_checkered != oldTelemetryData.f_checkered))
  {
    if (currentTelemetryData.f_yellow)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0xEBFF00), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_blue)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_green)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0x007900), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_white)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_black)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_checkered)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(ui_PANELFlag1, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
  }
  if (currentTelemetryData.tcActive != oldTelemetryData.tcActive)
  {
    if (!currentTelemetryData.tcActive)
    {
      lvgl_port_lock(-1);
      lv_obj_add_flag(ui_LABELTCActive1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_clear_flag(ui_LABELTCActive1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
  }
  if (currentTelemetryData.absActive != oldTelemetryData.absActive)
  {
    if (!currentTelemetryData.absActive)
    {
      lvgl_port_lock(-1);
      lv_obj_add_flag(ui_LABELABSActive1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_clear_flag(ui_LABELABSActive1, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
  }

  if (currentTelemetryData.isInPitLane != oldTelemetryData.isInPitLane)
  {
    if (currentTelemetryData.isInPitLane)
    {

      lvgl_port_lock(-1);
      lv_obj_clear_flag(ui_PanelPitLimiterInPit, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(ui_textPitLimiterCurrentSpeed, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(ui_textPitLimiterSpeedLimitMax, LV_OBJ_FLAG_HIDDEN);
      // lv_obj_clear_flag(ui_PanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
      // lv_obj_clear_flag(ui_PanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);

      lv_label_set_text_fmt(ui_textPitLimiterSpeedLimitMax, "%d", currentPitSpeedLimit);

      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_add_flag(ui_PanelPitLimiterInPit, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(ui_textPitLimiterCurrentSpeed, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(ui_textPitLimiterSpeedLimitMax, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(ui_PanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(ui_PanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
  }

  if (currentTelemetryData.isInPitLane)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(ui_textPitLimiterCurrentSpeed, "%d", currentTelemetryData.speed);

    if (currentTelemetryData.speed <= currentPitSpeedLimit)
    {
      isSpeedInLimit = true;
    }
    else
    {
      isSpeedInLimit = false;
    }

    if (wasSpeedInLimitLastTime != isSpeedInLimit)
    {

      if (isSpeedInLimit)
      {

        lv_obj_set_style_bg_color(ui_PanelPitLimiterInPit, lv_color_hex(0x00cd00), LV_PART_MAIN | LV_STATE_DEFAULT);
      }
      else
      {

        lv_obj_set_style_bg_color(ui_PanelPitLimiterInPit, lv_color_hex(0xff2b2b), LV_PART_MAIN | LV_STATE_DEFAULT);
      }
    }

    lvgl_port_unlock();
  }

  if ((millis() - timestampChangePanelActivated) > CHANGE_PANEL_SHOW_TIME)
  {
    // hide change panel again
    lvgl_port_lock(-1);
    lv_obj_add_flag(ui_PanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_textSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lvgl_port_unlock();
  }

  wasSpeedInLimitLastTime = isSpeedInLimit;

  oldTelemetryData = currentTelemetryData;
}

void updateTextFormulaScreen()
{

  currentTelemetryData = incomeTelemetryData;

  if (_currentSwitchPos == eMultiSwitch::OPTION14 && IS_FW_UPDATE_MODE_ACTIVE)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaOptionSelectedValue, "%s", "FW Update Active");
    lvgl_port_unlock();
  }
  else if (_currentSwitchPos == eMultiSwitch::OPTION14)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaOptionSelectedValue, "%s", "FW Update init...");
    lvgl_port_unlock();
  }
  else if (_lastDisplayedSwitchPosition != _currentSwitchPos)
  {

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaOptionSelectedValue, "%s", modeTexts[static_cast<int>(_currentSwitchPos)][1]);
    lvgl_port_unlock();
  }

  _lastDisplayedSwitchPosition = _currentSwitchPos;

  if (currentTelemetryData.timeFastestLap != oldTelemetryData.timeFastestLap)
  {

    // compute minutes
    minutesTFL = static_cast<int>(currentTelemetryData.timeFastestLap) / 60;
    // compute seconds
    remainingSecondsTFL = currentTelemetryData.timeFastestLap - (minutesTFL * 60);
    secondsTFL = static_cast<int>(remainingSecondsTFL);
    // compute milliseconds
    fractionTFL = remainingSecondsTFL - secondsTFL;
    millisecondsTFL = static_cast<int>(round(fractionTFL * 1000));

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaFastestLaptimeValue, "%d:%d:%d", minutesTFL, secondsTFL, millisecondsTFL);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.timeLastLap != oldTelemetryData.timeLastLap)
  {
    minutesTLL = static_cast<int>(currentTelemetryData.timeLastLap) / 60;
    // compute seconds
    remainingSecondsTLL = currentTelemetryData.timeLastLap - (minutesTLL * 60);
    secondsTLL = static_cast<int>(remainingSecondsTLL);
    // compute milliseconds
    fractionTLL = remainingSecondsTLL - secondsTLL;
    millisecondsTLL = static_cast<int>(round(fractionTLL * 1000));

    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaLastLaptimeValue, "%d:%d:%d", minutesTLL, secondsTLL, millisecondsTLL);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.rpmAbs != oldTelemetryData.rpmAbs)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaRPMValue, "%.0f", currentTelemetryData.rpmAbs);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.gear[0] != oldTelemetryData.gear[0])
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaGearValue, "%c", currentTelemetryData.gear[0]);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.speed != oldTelemetryData.speed)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaSpeedValue, "%d", currentTelemetryData.speed);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.brakePres != oldTelemetryData.brakePres)
  {
    lvgl_port_lock(-1);
    lv_bar_set_value(uic_formulaBrakeIndicatorBar, currentTelemetryData.brakePres, LV_ANIM_ON);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.throtPres != oldTelemetryData.throtPres)
  {
    lvgl_port_lock(-1);
    lv_bar_set_value(uic_formulaThrottleIndicatorBar, currentTelemetryData.throtPres, LV_ANIM_ON);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.bbalLevel != oldTelemetryData.bbalLevel)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaBBALValue, "%d", currentTelemetryData.bbalLevel);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.engineMap != oldTelemetryData.engineMap)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaEngineValue, "%d", currentTelemetryData.engineMap);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.timeDelta != oldTelemetryData.timeDelta)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaDeltaIndiactor, "%.3f", currentTelemetryData.timeDelta);

    if (currentTelemetryData.timeDelta == 0)
    {
      lv_obj_set_style_bg_color(uic_panel17, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.timeDelta > 0)
    {
      lv_obj_set_style_bg_color(uic_panel17, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else
    {
      lv_obj_set_style_bg_color(uic_panel17, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lvgl_port_unlock();
  }
  if (currentTelemetryData.position != oldTelemetryData.position)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaPositionValue, "%d", currentTelemetryData.position);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.lap != oldTelemetryData.lap)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaLapValue, "%d", currentTelemetryData.lap);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.fuelLiters != oldTelemetryData.fuelLiters)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaFuelLiterValue, "%.1f", currentTelemetryData.fuelLiters);
    lv_label_set_text_fmt(uic_formulaFuelLapsValue, "%.1f", currentTelemetryData.fuelRemainingLaps);
    lvgl_port_unlock();
  }
  // ers deploy mode
  if (currentTelemetryData.absActive != oldTelemetryData.absActive)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaErsModeValue, "%d", currentTelemetryData.absActive);
    lvgl_port_unlock();
  }
  // ers percent avail
  if (currentTelemetryData.absLevel != oldTelemetryData.absLevel)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaERSValue, "%d", currentTelemetryData.absLevel);
    lv_bar_set_value(uic_formulaERSBar, currentTelemetryData.absLevel, LV_ANIM_ON);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.tireFLpres != oldTelemetryData.tireFLpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaFLWearValue, "%.0f %", currentTelemetryData.tireFLpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireFRpres != oldTelemetryData.tireFRpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaFRWearValue, "%.0f %", currentTelemetryData.tireFRpres);
    lvgl_port_unlock();
  }
  if (currentTelemetryData.tireRLpres != oldTelemetryData.tireRLpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaRLWearValue, "%.0f %", currentTelemetryData.tireRLpres);
    lvgl_port_unlock();
  }

  if (currentTelemetryData.tireRRpres != oldTelemetryData.tireRRpres)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulaRRWearValue, "%.0f %", currentTelemetryData.tireRRpres);
    lvgl_port_unlock();
  }

  // 0 yellow //1= green //2= purple
  if (currentTelemetryData.brakeFRtmp != oldTelemetryData.brakeFRtmp)
  {
    lvgl_port_lock(-1);

    if (currentTelemetryData.brakeFRtmp == 0)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor1Indicator, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.brakeFRtmp == 1)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor1Indicator, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else
    {
      lv_obj_set_style_bg_color(uic_formulaSektor1Indicator, lv_color_hex(0xa020f0), LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeRLtmp != oldTelemetryData.brakeRLtmp)
  {
    lvgl_port_lock(-1);

    if (currentTelemetryData.brakeRLtmp == 0)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor2Indicator, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.brakeRLtmp == 1)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor2Indicator, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else
    {
      lv_obj_set_style_bg_color(uic_formulaSektor2Indicator, lv_color_hex(0xa020f0), LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lvgl_port_unlock();
  }
  if (currentTelemetryData.brakeRRtmp != oldTelemetryData.brakeRRtmp)
  {
    lvgl_port_lock(-1);

    // 0 = grey, //1 = red, //2 = green, //3 = purple
    if (currentTelemetryData.brakeRRtmp == 0)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor3Indicator, lv_color_hex(0x292831), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.brakeRRtmp == 1)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor3Indicator, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.brakeRRtmp == 2)
    {
      lv_obj_set_style_bg_color(uic_formulaSektor3Indicator, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else
    {
      lv_obj_set_style_bg_color(uic_formulaSektor3Indicator, lv_color_hex(0xa020f0), LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lvgl_port_unlock();
  }

  if (currentTelemetryData.tcLevel != oldTelemetryData.tcLevel ||
      currentTelemetryData.tcActive != oldTelemetryData.tcActive)
  {
    lvgl_port_lock(-1);

    if (currentTelemetryData.tcActive)
    {
      lv_obj_set_style_bg_color(uic_formulaDRSPanel, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else if (currentTelemetryData.tcLevel)
    {
      lv_obj_set_style_bg_color(uic_formulaDRSPanel, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    else
    {
      lv_obj_set_style_bg_color(uic_formulaDRSPanel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lvgl_port_unlock();
  }

  if (currentTelemetryData.limiter != oldTelemetryData.limiter)
  {
    if (!currentTelemetryData.limiter)
    {

      if (currentTelemetryData.isInPitLane)
      {
        lvgl_port_lock(-1);
        lv_obj_add_flag(uic_formulaPanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(uic_formulaPanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
        lvgl_port_unlock();
      }
    }
    else
    {
      if (currentTelemetryData.isInPitLane)
      {

        lvgl_port_lock(-1);
        lv_obj_clear_flag(uic_formulaPanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(uic_formulaPanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(uic_formulaPanelPSLActiveInPit1, lv_color_hex(0xFF00E6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(uic_formulaPanelPSLActiveInPit2, lv_color_hex(0xFF00E6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lvgl_port_unlock();
      }
    }
  }

  if ((currentTelemetryData.f_yellow != oldTelemetryData.f_yellow) ||
      (currentTelemetryData.f_blue != oldTelemetryData.f_blue) ||
      (currentTelemetryData.f_green != oldTelemetryData.f_green) ||
      (currentTelemetryData.f_white != oldTelemetryData.f_white) ||
      (currentTelemetryData.f_black != oldTelemetryData.f_black) ||
      (currentTelemetryData.f_checkered != oldTelemetryData.f_checkered))
  {
    if (currentTelemetryData.f_yellow)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0xEBFF00), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_blue)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_green)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0x007900), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_white)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_black)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else if (currentTelemetryData.f_checkered)
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_set_style_bg_color(uic_formulaFlagPanel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
      lvgl_port_unlock();
    }
  }

  if (currentTelemetryData.isInPitLane != oldTelemetryData.isInPitLane)
  {
    if (currentTelemetryData.isInPitLane)
    {

      lvgl_port_lock(-1);
      lv_obj_clear_flag(uic_formulaPanelPitLimiterInPit, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(uic_formulatextPitLimiterCurrentSpeed, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(uic_formulatextPitLimiterSpeedLimitMax, LV_OBJ_FLAG_HIDDEN);
      // lv_obj_clear_flag(ui_PanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
      // lv_obj_clear_flag(ui_PanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
      lv_label_set_text_fmt(uic_formulatextPitLimiterSpeedLimitMax, "%d", currentPitSpeedLimit);
      lvgl_port_unlock();
    }
    else
    {
      lvgl_port_lock(-1);
      lv_obj_add_flag(uic_formulaPanelPitLimiterInPit, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(uic_formulatextPitLimiterCurrentSpeed, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(uic_formulatextPitLimiterSpeedLimitMax, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(uic_formulaPanelPSLActiveInPit1, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(uic_formulaPanelPSLActiveInPit2, LV_OBJ_FLAG_HIDDEN);
      lvgl_port_unlock();
    }
  }

  if (currentTelemetryData.isInPitLane)
  {
    lvgl_port_lock(-1);
    lv_label_set_text_fmt(uic_formulatextPitLimiterCurrentSpeed, "%d", currentTelemetryData.speed);

    if (currentTelemetryData.speed <= currentPitSpeedLimit)
    {
      isSpeedInLimit = true;
    }
    else
    {
      isSpeedInLimit = false;
    }

    if (wasSpeedInLimitLastTime != isSpeedInLimit)
    {

      if (isSpeedInLimit)
      {

        lv_obj_set_style_bg_color(uic_formulaPanelPitLimiterInPit, lv_color_hex(0x00cd00), LV_PART_MAIN | LV_STATE_DEFAULT);
      }
      else
      {

        lv_obj_set_style_bg_color(uic_formulaPanelPitLimiterInPit, lv_color_hex(0xff2b2b), LV_PART_MAIN | LV_STATE_DEFAULT);
      }
    }

    lvgl_port_unlock();
  }

  if ((millis() - timestampChangePanelActivated) > CHANGE_PANEL_SHOW_TIME)
  {
    // hide change panel again
    lvgl_port_lock(-1);
    lv_obj_add_flag(uic_formulaPanelSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(uic_formulatextSettingsChange, LV_OBJ_FLAG_HIDDEN);
    lvgl_port_unlock();
  }

  wasSpeedInLimitLastTime = isSpeedInLimit;

  oldTelemetryData = currentTelemetryData;
}

void lvgl_port_task(void *arg)
{

  // Init touch device
  // touch_init(gfx->width(), gfx->height(), gfx->getRotation());

  lv_init();

  /*Set a tick source so that LVGL wilFl know how much time elapsed. */
  lv_tick_set_cb(millis_cb);
  /* register print function for debugging */
#if LV_USE_LOG != 0
  lv_log_register_print_cb(my_print);
#endif

  screenWidth = gfx->width();
  screenHeight = gfx->height();

  bufSize = screenWidth * 8;
  // bufSize = screenWidth * 6;
  lv_color_t *buf1 = (lv_color_t *)heap_caps_malloc(bufSize, MALLOC_CAP_DMA);
  lv_color_t *buf2 = (lv_color_t *)heap_caps_malloc(bufSize, MALLOC_CAP_DMA);

  assert(buf1);
  assert(buf2);

  disp = lv_display_create(screenWidth, screenHeight);
  lv_display_set_flush_cb(disp, my_disp_flush);

  lv_display_set_buffers(disp, buf1, buf2, bufSize, LV_DISPLAY_RENDER_MODE_PARTIAL);
  // lv_display_set_buffers(disp, buf1, NULL, bufSize * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);

  /*Initialize the (dummy) input device driver*/
  //  lv_indev_t *indev = lv_indev_create();
  //  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER); /*Touchpad should have POINTER type*/
  //  lv_indev_set_read_cb(indev, my_touchpad_read);

  lv_disp_t *dispp = lv_disp_get_default();
  lv_theme_t *theme = lv_theme_default_init(dispp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED),
                                            true, LV_FONT_DEFAULT);
  lv_disp_set_theme(dispp, theme);

  ui____initial_actions0 = lv_obj_create(NULL);

#if ESP_PANEL_USE_LCD_TOUCH

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = lvgl_port_tp_read;
  lv_indev_drv_register(&indev_drv);

#endif

  ui_init();

  lv_scr_load(ui_BootScreens);

  lv_obj_add_flag(ui_LABELABSActive1, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(ui_LABELTCActive1, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(ui_LABELPSL1, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(ui_LABELLight1, LV_OBJ_FLAG_HIDDEN);

  unsigned long bootScreenStartTime = millis();
  bool isBootScreenActive = true;
  uint8_t _lastSelectedDashboard = 0;

  uint8_t loopCnt = 0;
  while (1)
  {
    if (isBootScreenActive)
    {
      if (millis() - bootScreenStartTime >= 3000)
      {
        isBootScreenActive = false;
        lv_disp_load_scr(ui_MainScreen);
      }
    }

    loopCnt++;
    if (loopCnt >= 10)
    {
      loopCnt = 0;

      if (_lastSelectedDashboard != _selectedDashboard)
      {
        _lastSelectedDashboard = _selectedDashboard;
        if (_selectedDashboard == 0)
        {
          lv_scr_load(ui_MainScreen);
        }
        else
        {
          lv_scr_load(ui_FormulaScreen);
        }
      }

      if (_selectedDashboard == 0)
      {
        updateText();
      }
      else
      {
        updateTextFormulaScreen();
      }
      // updateText();
    }

    // Lock the mutex due to the LVGL APIs are not thread-safe
    lvgl_port_lock(-1);
    lv_task_handler(); /* let the GUI do its work */
    // Release the mutex
    lvgl_port_unlock();

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

int ledsToShow = 0;

void canbus_port_task(void *arg)
{

  txMsg.identifier = 0x201;
  txMsg.data_length_code = 8;
  txMsg.data[0] = eSwitchRotaryColor::eSRC_WHITE;
  txMsg.data[1] = eSwitchRotaryColor::eSRC_WHITE;
  txMsg.data[2] = eSwitchRotaryColor::eSRC_WHITE;
  txMsg.data[3] = eSwitchRotaryColor::eSRC_OFF;
  txMsg.data[4] = eSwitchRotaryColor::eSRC_WHITE;
  txMsg.data[5] = eSwitchRotaryColor::eSRC_OFF;
  txMsg.data[6] = eSwitchRotaryColor::eSRC_WHITE;
  txMsg.data[7] = ledsToShow;

  // ####################### CAN
  //  zero-initialize the config structure.
  gpio_config_t io_conf = {};
  // disable interrupt
  io_conf.intr_type = GPIO_INTR_DISABLE;
  // set as output mode
  io_conf.mode = GPIO_MODE_OUTPUT;
  // bit mask of the pins that you want to set,e.g.GPIO20/19
  io_conf.pin_bit_mask = GPIO_OUTPUT_PIN_SEL;
  // disable pull-down mode
  io_conf.pull_down_en = GPIO_PULLDOWN_ENABLE;
  // disable pull-up mode
  //  io_conf.pull_up_en = 0;
  // configure GPIO with the given settings
  gpio_config(&io_conf);

  // Initialize configuration structures using macro initializers
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX_PIN, (gpio_num_t)CAN_RX_PIN, TWAI_MODE_NORMAL);
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS(); // Look in the api-reference for other speed sets.
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  // Install TWAI driver
  if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK)
  {
    Serial1.println("Driver installed");
  }
  else
  {
    Serial1.println("Failed to install driver");
    return;
  }

  // Start TWAI driver
  if (twai_start() == ESP_OK)
  {
    Serial1.println("Driver started");
  }
  else
  {
    Serial1.println("Failed to start driver");
    return;
  }

  // Reconfigure alerts to detect frame receive, Bus-Off error and RX queue full states
  uint32_t alerts_to_enable = TWAI_ALERT_RX_DATA | TWAI_ALERT_ERR_PASS | TWAI_ALERT_BUS_ERROR | TWAI_ALERT_RX_QUEUE_FULL;
  if (twai_reconfigure_alerts(alerts_to_enable, NULL) == ESP_OK)
  {
    Serial1.println("CAN Alerts reconfigured");
  }
  else
  {
    Serial1.println("Failed to reconfigure alerts");
    return;
  }

  // TWAI driver is now successfully installed and started
  driver_installed = true;

  while (1)
  {

    if (!driver_installed)
    {
      // Driver not installed

      // Serial1.println("no driver can");
      //  return;
    }
    else
    {
      // Serial1.println("waiting");
    }
    // Check if alert happened
    uint32_t alerts_triggered;
    twai_read_alerts(&alerts_triggered, pdMS_TO_TICKS(POLLING_RATE_MS));
    twai_status_info_t twaistatus;
    twai_get_status_info(&twaistatus);
    // Handle alerts
    if (alerts_triggered & TWAI_ALERT_ERR_PASS)
    {
      // Serial1.println("Alert: TWAI controller has become error passive.");
    }
    if (alerts_triggered & TWAI_ALERT_BUS_ERROR)
    {
      // Serial1.println("Alert: A (Bit, Stuff, CRC, Form, ACK) error has occurred on the bus.");
      // Serial1.printf("Bus error count: %d\n", twaistatus.bus_error_count);
    }
    if (alerts_triggered & TWAI_ALERT_RX_QUEUE_FULL)
    {
      // Serial1.println("Alert: The RX queue is full causing a received frame to be lost.");
      // Serial1.printf("RX buffered: %d\t", twaistatus.msgs_to_rx);
      // Serial1.printf("RX missed: %d\t", twaistatus.rx_missed_count);
      // Serial1.printf("RX overrun %d\n", twaistatus.rx_overrun_count);
    }

    // Check if message is received
    if (alerts_triggered & TWAI_ALERT_RX_DATA)
    {
      // One or more messages received. Handle all.
      twai_message_t message;
      while (twai_receive(&message, 0) == ESP_OK)
      {
        // Process received message
        if (message.extd)
        {
          // Serial1.println("Message is in Extended Format");
        }
        else
        {
          // Serial1.println("Message is in Standard Format");
        }
        // Serial1.printf("ID: %x\nByte:", message.identifier);
        if (!(message.rtr))
        {
          if (message.identifier == 0x101)
          {
            rotarys[0] = ((message.data[0] >> 6) & 0x01) | (((message.data[0] >> 7) & 0x01) << 1) | (((message.data[1] >> 0) & 0x01) << 2) | (((message.data[1] >> 1) & 0x01) << 3);
            rotarys[1] = ((message.data[1] >> 2) & 0x01) | (((message.data[1] >> 3) & 0x01) << 1) | (((message.data[1] >> 4) & 0x01) << 2) | (((message.data[1] >> 5) & 0x01) << 3);
            rotarys[2] = ((message.data[1] >> 6) & 0x01) | (((message.data[1] >> 7) & 0x01) << 1) | (((message.data[2] >> 0) & 0x01) << 2) | (((message.data[2] >> 1) & 0x01) << 3);
            rotarys[3] = ((message.data[2] >> 2) & 0x01) | (((message.data[2] >> 3) & 0x01) << 1) | (((message.data[2] >> 4) & 0x01) << 2) | (((message.data[2] >> 5) & 0x01) << 3);
            rotarys[4] = ((message.data[2] >> 6) & 0x01) | (((message.data[2] >> 7) & 0x01) << 1) | (((message.data[3] >> 0) & 0x01) << 2) | (((message.data[3] >> 1) & 0x01) << 3);
            rotarys[5] = ((message.data[3] >> 2) & 0x01) | (((message.data[3] >> 3) & 0x01) << 1) | (((message.data[3] >> 4) & 0x01) << 2) | (((message.data[3] >> 5) & 0x01) << 3);
            rotarys[6] = ((message.data[3] >> 6) & 0x01) | (((message.data[3] >> 7) & 0x01) << 1) | (((message.data[4] >> 0) & 0x01) << 2) | (((message.data[4] >> 1) & 0x01) << 3);
          }

          // Serial1.println("");
        }
      }
    }

    txMsg.data[7] = ledsToShow;
    // Queue message for transmission
    if (twai_transmit(&txMsg, pdMS_TO_TICKS(1000)) == ESP_OK)
    {
      // Serial1.printf("Message queued for transmission\n");
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
  memcpy(&incomeTelemetryData, incomingData, sizeof(incomeTelemetryData));

  if (incomeTelemetryData.pitSpeedLimit > 0)
  {
    currentPitSpeedLimit = incomeTelemetryData.pitSpeedLimit;
  }
  else
  {
    currentPitSpeedLimit = DEFAULT_PIT_SPEED_LIMIT;
  }

  IS_WS_CONNECTED = true;
  _lastTimeUdpDataWasReceived = millis();
}

void ReadMacAddress()
{
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK)
  {
    Serial1.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
                   baseMac[0], baseMac[1], baseMac[2],
                   baseMac[3], baseMac[4], baseMac[5]);
  }
  else
  {
    Serial.println("Failed to read MAC address");
  }
}

void espnow_port_task(void *arg)
{
  // Initialisiere Wi-Fi und ESP-NOW
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK)
  {
    Serial.println("ESP-NOW init failed");
    return;
  }

  // register the receive callback
  esp_now_register_recv_cb(esp_now_recv_cb_t(OnDataRecv));

  while (1)
  {

    if (IS_FW_UPDATE_MODE_ACTIVE)
    {
      // FW update mode
      esp_now_deinit();
      Serial.println("Starte Access Point...");
      WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD);

      // set the hostname for the access point
      WiFi.softAPsetHostname(HOSTNAME);

      Serial.print("Access Point IP-Adresse: ");
      Serial.println(WiFi.softAPIP());
      WiFi.printDiag(Serial);

      ArduinoOTA.setHostname("Racewheel");

      // No authentication by default
      ArduinoOTA.setPassword(OTA_PASSWORD);

      ArduinoOTA
          .onStart([]()
                   {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH) {
        type = "sketch";
      } else {  // U_SPIFFS
        type = "filesystem";
      }

      // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
      Serial.println("Start updating " + type); })
          .onEnd([]()
                 { Serial.println("\nEnd"); })
          .onProgress([](unsigned int progress, unsigned int total)
                      { Serial.printf("Progress: %u%%\r", (progress / (total / 100))); })
          .onError([](ota_error_t error)
                   {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) {
        Serial.println("Auth Failed");
      } else if (error == OTA_BEGIN_ERROR) {
        Serial.println("Begin Failed");
      } else if (error == OTA_CONNECT_ERROR) {
        Serial.println("Connect Failed");
      } else if (error == OTA_RECEIVE_ERROR) {
        Serial.println("Receive Failed");
      } else if (error == OTA_END_ERROR) {
        Serial.println("End Failed");
      } });

      ArduinoOTA.begin();

      while (IS_FW_UPDATE_MODE_ACTIVE)
      {
        ArduinoOTA.handle();
        vTaskDelay(200 / portTICK_PERIOD_MS);
        taskYIELD();
      }
    }
    else
    {
      // No fw update
      WiFi.softAPdisconnect(true);
      delay(1000);
      //  Initialisiere Wi-Fi und ESP-NOW
      WiFi.mode(WIFI_STA);
      if (esp_now_init() != ESP_OK)
      {
        Serial.println("ESP-NOW init failed");
        return;
      }

      // register the receive callback
      esp_now_register_recv_cb(esp_now_recv_cb_t(OnDataRecv));

      while (!IS_FW_UPDATE_MODE_ACTIVE)
      {
        // ReadMacAddress();
        if ((millis() - _lastTimeUdpDataWasReceived) > DATA_TIMEOUT)
        {
          IS_WS_CONNECTED = false;
        }
        vTaskDelay(200 / portTICK_PERIOD_MS);
        taskYIELD();
      }
    }
  }
}

void HandleStaticBLEGamepadButtons()
{
  // ### handle 2 top encoders
  eEncoderImpuls::eEncoderImpuls impuls = _encoder5->Loop(oldRotarys[5], rotarys[5]);
  switch (impuls)
  {
  case eEncoderImpuls::NONE:
    _bleGamepad->release(1);
    _bleGamepad->release(2);
    break;
  case eEncoderImpuls::LEFT:
    _bleGamepad->press(1);
    _bleGamepad->release(2);
    break;
  case eEncoderImpuls::RIGHT:
    _bleGamepad->release(1);
    _bleGamepad->press(2);
    break;
  }

  // ### handle 2 top encoders
  impuls = _encoder6->Loop(oldRotarys[6], rotarys[6]);
  switch (impuls)
  {
  case eEncoderImpuls::NONE:
    _bleGamepad->release(3);
    _bleGamepad->release(4);
    break;
  case eEncoderImpuls::LEFT:
    _bleGamepad->press(3);
    _bleGamepad->release(4);
    break;
  case eEncoderImpuls::RIGHT:
    _bleGamepad->release(3);
    _bleGamepad->press(4);
    break;
  }

  // ### handle 2 remaining rotarys bottom encoders
  for (int k = 0; k < 16; k++)
  {
    _bleGamepad->release(19 + k);
  }
  int posForController = _encoder1->Loop(oldRotarys[1], rotarys[1]);
  if (posForController != -1)
  {
    _bleGamepad->press(19 + posForController);
  }

  for (int k = 0; k < 16; k++)
  {
    _bleGamepad->release(35 + k);
  }
  posForController = _encoder3->Loop(oldRotarys[3], rotarys[3]);
  if (posForController != -1)
  {
    _bleGamepad->press(35 + posForController);
  }
}

void HandleRotaryColor(uint8_t colorID)
{
  txMsg.data[3] = colorID;
  txMsg.data[5] = colorID;
}

void HandleEncoderTick(int joystickBtn1, int joystickBtn2, int oldEncoderPos, int newEncoderPos)
{
  eEncoderImpuls::eEncoderImpuls impuls = _encoder4->Loop(oldEncoderPos, newEncoderPos);
  switch (impuls)
  {
  case eEncoderImpuls::NONE:
    _bleGamepad->release(joystickBtn1);
    _bleGamepad->release(joystickBtn2);
    break;
  case eEncoderImpuls::LEFT:
    _bleGamepad->press(joystickBtn1);
    _bleGamepad->release(joystickBtn2);

    break;
  case eEncoderImpuls::RIGHT:
    _bleGamepad->release(joystickBtn1);
    _bleGamepad->press(joystickBtn2);

    break;
  }
}

bool IsFWUpdateModeActiveForGivenTime(unsigned long timeInMillis)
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

void StoreData()
{

  // store encoder positions for next time comparisonsF
  for (int i = 0; i < 7; i++)
  {
    oldRotarys[i] = rotarys[i];
  }

  // store last main switch position (left encoder)
  _lastSwitchPostion = _currentSwitchPos;
}

void RunSM(bool checkButtons)
{
  eEncoderImpuls::eEncoderImpuls impuls;
  switch (_currentDisplaySMS)
  {
  case eSystemSMS::BOOTING:
  {
    // lvgl_port_lock(-1);
    // lv_label_set_text_fmt(ui_LABELoptionselected1, "Booting");
    // lvgl_port_unlock();
    _currentDisplaySMS = eSystemSMS::WAITING_BT;
  }
  break;
  case eSystemSMS::WAITING_BT:
  {
    // lvgl_port_lock(-1);
    // lv_label_set_text_fmt(ui_LABELoptionselected1, "Connect BT");
    // lvgl_port_unlock();
    if (IS_BT_CONNECTED)
    {
      _currentDisplaySMS = eSystemSMS::OPERATIONAL;
    }
  }
  break;
  case eSystemSMS::OPERATIONAL:
  {
    if (!IS_BT_CONNECTED)
    {
      _currentDisplaySMS = eSystemSMS::WAITING_BT;
      break;
    }
    if (checkButtons)
    {
      _currentSwitchPos = (eMultiSwitch::eMultiSwitch)rotarys[2];

      if (_currentSwitchPos != _lastSwitchPostion)
      {
        _isModeSwitched = true;
      }
      else
      {
        _isModeSwitched = false;
      }

      HandleStaticBLEGamepadButtons();
      if (_currentSwitchPos != eMultiSwitch::OPTION14)
      {
        IS_FW_UPDATE_MODE_ACTIVE = false;
      }
      switch (_currentSwitchPos)
      {
      case eMultiSwitch::OPTION0:

        HandleRotaryColor(eSwitchRotaryColor::eSRC_BLUE);

        HandleEncoderTick(5, 6, oldRotarys[4], rotarys[4]);
        break;
      case eMultiSwitch::OPTION1:

        HandleRotaryColor(eSwitchRotaryColor::eSRC_GREEN);

        HandleEncoderTick(7, 8, oldRotarys[4], rotarys[4]);

        break;
      case eMultiSwitch::OPTION2:

        HandleRotaryColor(eSwitchRotaryColor::eSRC_YELLOW);

        HandleEncoderTick(9, 10, oldRotarys[4], rotarys[4]);

        break;
      case eMultiSwitch::OPTION3:

        HandleRotaryColor(eSwitchRotaryColor::eSRC_ORANGE);

        HandleEncoderTick(11, 12, oldRotarys[4], rotarys[4]);

        break;
      case eMultiSwitch::OPTION13: // change dash

        HandleRotaryColor(eSwitchRotaryColor::eSRC_MAGENTA);

        impuls = _encoder4->Loop(oldRotarys[4], rotarys[4]);
        switch (impuls)
        {
        case eEncoderImpuls::NONE:
          break;
        case eEncoderImpuls::LEFT:
          if (_selectedDashboard == 1)
          {
            _selectedDashboard = 0;
          }
          break;
        case eEncoderImpuls::RIGHT:
          if (_selectedDashboard == 0)
          {
            _selectedDashboard = 1;
          }
          break;
        }

        break;
      case eMultiSwitch::OPTION4:

        HandleRotaryColor(eSwitchRotaryColor::eSRC_PINK);

        HandleEncoderTick(13, 14, oldRotarys[4], rotarys[4]);

        break;
      case eMultiSwitch::OPTION14:
        HandleRotaryColor(eSwitchRotaryColor::eSRC_OFF);
        if (IsFWUpdateModeActiveForGivenTime(5000))
        {
          IS_FW_UPDATE_MODE_ACTIVE = true;
        }

        break;
      case eMultiSwitch::OPTION15:
        HandleRotaryColor(eSwitchRotaryColor::eSRC_OFF);

        uint8_t baseMac[6];

        if (esp_wifi_get_mac(WIFI_IF_STA, baseMac) == ESP_OK)
        {
          lvgl_port_lock(-1);
          lv_label_set_text_fmt(ui_LABELoptionselected1, "%X:%X:%X:%X:%X:%X", baseMac[0], baseMac[1], baseMac[2], baseMac[3], baseMac[4], baseMac[5]);
          lvgl_port_unlock();
        }
        else
        {
          lvgl_port_lock(-1);
          lv_label_set_text_fmt(ui_LABELoptionselected1, "ESP NOW Error");
          lvgl_port_unlock();
        }

        break;
      default:
        HandleRotaryColor(eSwitchRotaryColor::eSRC_OFF);
        break;
      }
      _bleGamepad->sendReport();
      StoreData();
    }
    if (IS_WS_CONNECTED)
    {
      if (currentTelemetryData.rpm >= 70)
      {
        ledsToShow = map(currentTelemetryData.rpm, 70, 100, 0, 9);
      }
      else
      {
        ledsToShow = 0;
      }
    }
    else
    {
      ledsToShow = 0;
    }
    //
  }
  break;
  }
}

void logic_port_task(void *arg)
{
  _bleGamepad = new BleGamepad(BT_DEVICE_NAME, "MaJa", 100);

  BleGamepadConfiguration bleGamepadConfig;
  bleGamepadConfig.setAutoReport(false);
  bleGamepadConfig.setControllerType(CONTROLLER_TYPE_GAMEPAD);
  bleGamepadConfig.setButtonCount(NUM_BUTTONS);
  bleGamepadConfig.setHatSwitchCount(0);
  bleGamepadConfig.setIncludeXAxis(false);
  bleGamepadConfig.setIncludeYAxis(false);
  bleGamepadConfig.setIncludeZAxis(false);
  bleGamepadConfig.setIncludeRxAxis(false);
  bleGamepadConfig.setIncludeRyAxis(false);
  bleGamepadConfig.setIncludeRzAxis(false);
  bleGamepadConfig.setIncludeSlider1(false);
  bleGamepadConfig.setIncludeSlider2(false);
  _bleGamepad->begin(&bleGamepadConfig);

  _encoder0 = new CImpulsEncoder(150);
  _encoder1 = new C4BitEncoder(150);
  _encoder2 = new CImpulsEncoder(150);
  _encoder3 = new C4BitEncoder(150);
  _encoder4 = new CImpulsEncoder(150);
  _encoder5 = new CImpulsEncoder(150);
  _encoder6 = new CImpulsEncoder(150);

  int baseTimeSlice = 50; // ms loop
  int baseTimeSliceCounter = 0;

  int timer50ms = 50 / baseTimeSlice;
  int timer100ms = 100 / baseTimeSlice;

  while (1)
  {

    if (baseTimeSliceCounter % timer50ms == 0)
    {

      IS_BT_CONNECTED = _bleGamepad->isConnected();

      if (!IS_BT_CONNECTED)
      {

        _currentDisplaySMS = eSystemSMS::WAITING_BT;
      }

      RunSM(true);
    }

    baseTimeSliceCounter++;
    vTaskDelay(baseTimeSlice);
    // taskYIELD();
  }
}

void setup()
{
  Serial1.begin(115200, SERIAL_8N1, 44, 43);
  Serial.begin(115200);

  String LVGL_Arduino = String('V') + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();
  Serial1.println(LVGL_Arduino);

  // Init Display
  if (!gfx->begin())
  {
    Serial1.println("gfx->begin() failed!");
  }
  gfx->fillScreen(BLACK);

  Wire.begin(I2C_MASTER_SDA_IO, I2C_MASTER_SCL_IO);
  ESP_IOExpander *expander = new ESP_IOExpander_CH422G(I2C_MASTER_NUM, 0x24);
  expander->init();
  expander->begin();
  expander->multiPinMode(TP_RST | LCD_BL | LCD_RST | SD_CS | USB_SEL, OUTPUT);
  expander->multiDigitalWrite(TP_RST | LCD_BL | LCD_RST | SD_CS, HIGH);

  // Turn off backlight
  expander->digitalWrite(USB_SEL, HIGH);

  // ####################### CAN

  /* Create a task to run the LVGL task periodically */
  lvgl_mux = xSemaphoreCreateRecursiveMutex();
  // xTaskCreate(lvgl_port_task, "lvgl", 4 * 1024, NULL, 1, NULL);

  xTaskCreatePinnedToCore(lvgl_port_task, "lvgl", 4 * 1024, NULL, 1, NULL, 1);

  // xTaskCreate(canbus_port_task, "can", 6 * 1024, NULL, 1, NULL);
  xTaskCreatePinnedToCore(canbus_port_task, "can", 6 * 1024, NULL, 1, NULL, 0);

  // xTaskCreate(espnow_port_task, "espnow", 4 * 1024, NULL, 1, NULL);
  xTaskCreatePinnedToCore(espnow_port_task, "espnow", 4 * 1024, NULL, 1, NULL, 0);

  // xTaskCreate(logic_port_task, "logic", 14 * 1024, NULL, 1, NULL);
  xTaskCreatePinnedToCore(logic_port_task, "logic", 12 * 1024, NULL, 1, NULL, 0);
}

void loop()
{

  // manipulateData();
  delay(1000);
}