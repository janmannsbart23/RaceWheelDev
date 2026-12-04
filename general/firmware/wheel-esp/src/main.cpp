/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Arduino.h>
#include <Wire.h>
#include "CanBus.hpp"
#include "Gamepad.hpp"
#include <Defines.hpp>
#include <WirelessCom.hpp>
#include "CImpulsEncoder.hpp"
#include "Config.hpp"
#include "Diagnostics.hpp"
#include "UpdateMonitor.hpp"
#include <RwRadioThrottle.h>
#include <RaceWheelCan.h>
#include <Lib/System/CEspBoot.hpp>
#include <Preferences.h>
#if WHEEL_VARIANT == WHEEL_ADVANCEDGT3
#include "BigDisplay.hpp"
#endif
#if WHEEL_LEDS_ON_ESP
#include <Lib/Peripheral/Light/CWS2812Strip.hpp>
#include <Lib/Bussystems/Wireless/EspNowCanBus.hpp>
#include "WheelLeds.hpp"
#include "WheelLedIntro.hpp"
#include "WheelUpdateLeds.hpp"
#include "WheelLedColors.hpp"
#include "WheelLedConfig.hpp"
#endif
#include "WheelSettings.hpp"

CanBus canBus(CAN_RX_PIN, CAN_TX_PIN, GPIO_OUTPUT_PIN_SEL);

#if WHEEL_VARIANT == WHEEL_ADVANCEDGT3
BigDisplay display;
#endif

Gamepad gamepad;
WirelessCom wirelessCom;
Diagnostics diag;

#if WHEEL_LEDS_ON_ESP
CWS2812Strip ledStrip(WHEEL_LED_PIN, WHEEL_LED_MAP.ledCount);
WheelLeds wheelLeds(&ledStrip, WHEEL_LED_MAP);
WheelLedColors ledColors(WHEEL_LED_MAP); // adjustable colours (UDS 0x2030.., WheelLedConfig.hpp)
#endif

CImpulsEncoder *_encoder0;

// ------------------------------------------------------------------ firmware update display
// UpdateMonitor follows the UDS traffic of an update (both directions pass this ESP) and drives the
// LEDs, the AdvancedGT3 TFT and the status frames 0x230/0x231 for the AdvancedDisplayWheel screen.
UpdateMonitor updMon;
portMUX_TYPE updMux = portMUX_INITIALIZER_UNLOCKED;

static void UpdOnFrame(const twai_message_t &m)
{
  if (!m.extd)
  {
    return;
  }
  portENTER_CRITICAL(&updMux);
  updMon.OnFrame(m.identifier, true, m.data, m.data_length_code > 8 ? 8 : m.data_length_code, millis());
  portEXIT_CRITICAL(&updMux);
}

static SUpdateState UpdState()
{
  portENTER_CRITICAL(&updMux);
  SUpdateState s = updMon.State();
  portEXIT_CRITICAL(&updMux);
  return s;
}

// timeouts and status frames on the wheel CAN
static void UpdCyclic()
{
  twai_message_t out[3] = {};
  int n = 0;
  portENTER_CRITICAL(&updMux);
  uint32_t now = millis();
  updMon.Tick(now);
  uint32_t id;
  while (n < 3 && updMon.NextFrame(now, id, out[n].data))
  {
    out[n].identifier = id;
    out[n].data_length_code = 8;
    n++;
  }
  portEXIT_CRITICAL(&updMux);
  for (int i = 0; i < n; i++)
  {
    canBus.sendMessage(out[i]);
  }
}

#if WHEEL_LEDS_ON_ESP
// LED layout for the progress display of the UDS bootloader (only written when it changed)
static void StoreBootLedMap()
{
  SBootLedMap m, old;
  WheelUpdateLeds::MakeBootMap(WHEEL_LED_MAP, m);
  Preferences prefs;
  if (prefs.begin(BOOT_LEDMAP_NVS_NAMESPACE, false))
  {
    if (prefs.getBytes(BOOT_LEDMAP_NVS_KEY, &old, sizeof(old)) != sizeof(old) || memcmp(&old, &m, sizeof(m)) != 0)
    {
      prefs.putBytes(BOOT_LEDMAP_NVS_KEY, &m, sizeof(m));
    }
    prefs.end();
  }
}
#endif

// after an update of this ESP: show the result once (new application pending verify or new version)
static void UpdReportSelf()
{
  const uint32_t cur = UpdVersion(FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_BUGFIX);
  updMon.SetOwnVersion(RW_DEVICE_TYPE_ESP, cur);
  uint32_t stored = 0;
  Preferences prefs;
  if (prefs.begin("wheel", false))
  {
    stored = prefs.getULong("fwver", 0);
    if (stored != cur)
    {
      prefs.putULong("fwver", cur);
    }
    prefs.end();
  }
  if (CEspBoot::AppPendingVerify() || (stored != 0 && stored != cur))
  {
    portENTER_CRITICAL(&updMux);
    updMon.ReportSelf(true, stored, cur, millis());
    portEXIT_CRITICAL(&updMux);
  }
}

twai_message_t espNowDataMsg;
twai_message_t telemetryData1Msg;
twai_message_t telemetryData2Msg;
twai_message_t telemetryData3Msg;
twai_message_t telemetryData4Msg;
twai_message_t telemetryData5Msg;
twai_message_t telemetryData6Msg;
twai_message_t telemetryData7Msg;
twai_message_t telemetryData8Msg;

twai_message_t buttonStateMsg;
twai_message_t clutchAndMiscStateMsg;

telemetryData_t telemetryData;

bool _isBleConnected = false;

bool _isEspNowConnected = false;

eMultiSwitch::eMultiSwitch _currentMSMode = eMultiSwitch::DRIVE_SEETINGS;
eMultiSwitch::eMultiSwitch _lastMSMode = eMultiSwitch::DRIVE_SEETINGS;


void TASK_Logic(void *parameter)
{
  // Radio only (the wheel CAN is not affected): 0x400 immediately on change, otherwise every
  // RADIO_BUTTONS_REFRESH_MS (keeps the joystick in the dongle alive, timeout 200 ms);
  // 0x401 on change (clutch, bite point) at most every RADIO_CLUTCH_MIN_GAP_MS, otherwise every
  // RADIO_CLUTCH_REFRESH_MS (variant/version for the web flasher).
  static RwRadioThrottle<2> radioTx;

  while (1)
  {
    uint32_t now = millis();
    uint64_t mask = gamepad.GetButtonMask();
    for (int i = 0; i < 8; i++)
    {
      buttonStateMsg.data[i] = (mask >> (8 * i)) & 0xFF;
    }
    if (radioTx.Due(0, buttonStateMsg.data, 8, now, RADIO_BUTTONS_REFRESH_MS) && wirelessCom.SendCanMessage(buttonStateMsg))
    {
      radioTx.Sent(0, buttonStateMsg.data, 8, now);
    }

    clutchAndMiscStateMsg.data[0] = gamepad.GetLeftClutch();
    clutchAndMiscStateMsg.data[1] = gamepad.GetRightClutch();
    clutchAndMiscStateMsg.data[2] = gamepad.GetCombinedClutch();
    clutchAndMiscStateMsg.data[3] = gamepad.GetBitepoint();
    clutchAndMiscStateMsg.data[4] = WHEEL_VARIANT;
    clutchAndMiscStateMsg.data[5] = FW_VERSION_MAJOR;
    clutchAndMiscStateMsg.data[6] = FW_VERSION_MINOR;
    clutchAndMiscStateMsg.data[7] = FW_VERSION_BUGFIX;
    if (radioTx.Due(1, clutchAndMiscStateMsg.data, 8, now, RADIO_CLUTCH_REFRESH_MS, RADIO_CLUTCH_MIN_GAP_MS) &&
        wirelessCom.SendCanMessage(clutchAndMiscStateMsg))
    {
      radioTx.Sent(1, clutchAndMiscStateMsg.data, 8, now);
    }

    _lastMSMode = _currentMSMode;
    vTaskDelay(pdMS_TO_TICKS(RADIO_POLL_MS));
  }
}

void TASK_CANRx(void *parameter)
{
  // Serial.println("CAN Rx Task Started");

  twai_message_t receiveMsg;

  while (1)
  {
    while (canBus.receiveMessage(receiveMsg)) // fetch all pending messages
    {
      if (receiveMsg.identifier == 0x200)
      {
        _currentMSMode = (eMultiSwitch::eMultiSwitch)receiveMsg.data[5];
        gamepad.CheckEncoderData(eEncoders::TOP_LEFT, receiveMsg.data[0], BUTTON_11, BUTTON_12);
        gamepad.CheckEncoderData(eEncoders::TOP_RIGHT, receiveMsg.data[1], BUTTON_27, BUTTON_28);
        gamepad.CheckEncoderData(eEncoders::MID_LEFT, receiveMsg.data[2], BUTTON_5, BUTTON_6);
        gamepad.CheckEncoderData(eEncoders::MID_RIGHT, receiveMsg.data[3], BUTTON_7, BUTTON_8);
        gamepad.CheckModeDependendEncoderData(eEncoders::VARI_LEFT, receiveMsg.data[4], BUTTON_11, _currentMSMode);
        gamepad.CheckModeDependendEncoderData(eEncoders::VARI_RIGHT, receiveMsg.data[6], BUTTON_27, _currentMSMode);
        // setup pages: the left encoder push belongs to the display page, not to the game
        gamepad.CheckEncoderPushButtons(IsSetupRole(_currentMSMode) ? (receiveMsg.data[7] & ~0x04) : receiveMsg.data[7], BUTTON_43);
      }
      if (receiveMsg.identifier == 0x199)
      {
        gamepad.SetTriggers(receiveMsg.data[1], receiveMsg.data[0]);
      }
      // display page CLUTCH: set the bite point (RW_CAN_CLUTCH_CMD / RW_CLUTCH_CMD_SET_BITE)
      if (!receiveMsg.extd && receiveMsg.identifier == RW_CAN_CLUTCH_CMD && receiveMsg.data[0] == RW_CLUTCH_CMD_SET_BITE)
      {
        gamepad.SetBitepoint((receiveMsg.data[3] << 8) | receiveMsg.data[4]);
      }
      // diagnostics from the STM (UDS responses, heartbeat: 0x1144xxxx) via radio to the PC
      if (receiveMsg.extd && (receiveMsg.identifier & 0xFFFF0000) == 0x11440000)
      {
        UpdOnFrame(receiveMsg);
        wirelessCom.SendCanMessage(receiveMsg);
      }
    }
    vTaskDelay(1);
    taskYIELD();
  }
}

// CAN messages from dongle/PC: UDS for this ESP to the diagnostics, everything else
// (e.g. LED configuration, UDS for the STM32) straight onto the CAN
void TASK_Diag(void *parameter)
{
  twai_message_t rxMsg;

  while (1)
  {
    while (wirelessCom.ReceiveCanMessage(rxMsg))
    {
      UpdOnFrame(rxMsg);
      UpdCyclic(); // status before a 10 02 to this ESP restarts it
      if (diag.Process(rxMsg))
      {
        continue;
      }
      if (rxMsg.identifier != 0x222) // dongle alive signal, only for the radio
      {
        canBus.sendMessage(rxMsg);
      }
    }
    diag.Cyclic();
    UpdCyclic();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// 0x232 every second: version, CAN state, radio statistics, uptime (INFO tab of the display, RaceWheelCan.h)
static void SendWheelStatus()
{
  static uint32_t lastMs = 0, lastTx = 0, lastTxErr = 0, lastRx = 0;
  static bool first = true;
  const uint32_t now = millis();
  if (!first && now - lastMs < WHEEL_STATUS_PERIOD_MS)
  {
    return;
  }
  EspNowCanBus &air = wirelessCom.GetEspNowCan();
  const uint32_t tx = air.getTxCount(), txErr = air.getTxErrorCount(), rx = air.getRxCount();
  const uint32_t dTx = tx - lastTx, dErr = txErr - lastTxErr, dRx = rx - lastRx;
  const uint32_t failPm = (first || dTx == 0) ? 0 : (dErr * 1000u) / dTx;
  const uint32_t dtMs = first ? 0 : now - lastMs;
  const uint32_t rxPerS = dtMs ? (dRx * 1000u) / dtMs : 0;
  twai_status_info_t st;
  uint8_t canState = 0;
  if (twai_get_status_info(&st) == ESP_OK)
  {
    canState = st.state == TWAI_STATE_BUS_OFF ? 4 : (st.tx_error_counter >= 128 || st.rx_error_counter >= 128) ? 2
             : (st.tx_error_counter >= 96 || st.rx_error_counter >= 96) ? 1 : 0;
  }
  const uint32_t upMin = now / 60000u;
  twai_message_t m = {};
  m.identifier = RW_CAN_WHEEL_STATUS;
  m.data_length_code = 8;
  m.data[0] = FW_VERSION_MAJOR;
  m.data[1] = FW_VERSION_MINOR;
  m.data[2] = FW_VERSION_BUGFIX;
  m.data[3] = canState;
  m.data[4] = failPm > 255 ? 255 : (uint8_t)failPm;
  m.data[5] = rxPerS > 255 ? 255 : (uint8_t)rxPerS;
  m.data[6] = (uint8_t)(upMin > 0xFFFF ? 0xFF : upMin >> 8);
  m.data[7] = (uint8_t)(upMin > 0xFFFF ? 0xFF : upMin);
  canBus.sendMessage(m);
  lastMs = now;
  lastTx = tx;
  lastTxErr = txErr;
  lastRx = rx;
  first = false;
}

void TASK_CANTx(void *parameter)
{
  while (1)
  {
    // telemetry 0x201..0x208 already comes from SimHub in CAN format, just pass it on cyclically
    wirelessCom.GetTelemetryFrame(0x201, espNowDataMsg.data);
    // bit 0: SimHub telemetry fresh, bit 1: radio link to the dongle up (also without SimHub, dongle alive signal 0x222)
    espNowDataMsg.data[0] = wirelessCom.IsEspNowConnected(TELEMETRY_TIMEOUT_MS) ? 0x01 : 0x00;
    espNowDataMsg.data[0] |= wirelessCom.IsDongleConnected(LINK_TIMEOUT_MS) ? 0x02 : 0x00;

    telemetryData.tcLevel = espNowDataMsg.data[1];
    telemetryData.absLevel = espNowDataMsg.data[2];
    telemetryData.tcActive = espNowDataMsg.data[3] & 0x01;
    telemetryData.absActive = (espNowDataMsg.data[3] >> 1) & 0x01;
    telemetryData.limiter = espNowDataMsg.data[4] & 0x01;
    telemetryData.isInPitLane = (espNowDataMsg.data[4] >> 1) & 0x01;
    telemetryData.engineMap = espNowDataMsg.data[5];
    telemetryData.f_black = espNowDataMsg.data[6] & 0x01;
    telemetryData.f_blue = (espNowDataMsg.data[6] >> 1) & 0x01;
    telemetryData.f_checkered = (espNowDataMsg.data[6] >> 2) & 0x01;
    telemetryData.f_green = (espNowDataMsg.data[6] >> 3) & 0x01;
    telemetryData.f_white = (espNowDataMsg.data[6] >> 4) & 0x01;
    telemetryData.f_yellow = (espNowDataMsg.data[6] >> 5) & 0x01;
    telemetryData.rpm = espNowDataMsg.data[7];

    canBus.sendMessage(espNowDataMsg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x202, telemetryData1Msg.data);

    telemetryData.speed = (telemetryData1Msg.data[0] << 8) | telemetryData1Msg.data[1];
    telemetryData.rpmAbs = (telemetryData1Msg.data[2] << 8) | telemetryData1Msg.data[3];
    telemetryData.bbalLevel = telemetryData1Msg.data[4];
    telemetryData.position = telemetryData1Msg.data[5];
    telemetryData.lap = telemetryData1Msg.data[6];
    telemetryData.gear[0] = telemetryData1Msg.data[7];

    canBus.sendMessage(telemetryData1Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x203, telemetryData2Msg.data);
    canBus.sendMessage(telemetryData2Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x204, telemetryData3Msg.data);
    canBus.sendMessage(telemetryData3Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x205, telemetryData4Msg.data);
    telemetryData4Msg.data[6] = gamepad.GetActivePage();
    canBus.sendMessage(telemetryData4Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x206, telemetryData5Msg.data);
    canBus.sendMessage(telemetryData5Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x207, telemetryData6Msg.data);
    canBus.sendMessage(telemetryData6Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    wirelessCom.GetTelemetryFrame(0x208, telemetryData7Msg.data);

    uint32_t tmpLastTime = ((telemetryData7Msg.data[0] << 24) | (telemetryData7Msg.data[1] << 16) | (telemetryData7Msg.data[2] << 8) | telemetryData7Msg.data[3]);
    telemetryData.timeLastLap = (float)tmpLastTime / 1000;

    uint32_t tmpFastestTime = ((telemetryData7Msg.data[4] << 24) | (telemetryData7Msg.data[5] << 16) | (telemetryData7Msg.data[6] << 8) | telemetryData7Msg.data[7]);
    telemetryData.timeFastestLap = (float)tmpFastestTime / 1000;

    canBus.sendMessage(telemetryData7Msg);
    vTaskDelay(pdMS_TO_TICKS(1));

    // send clutch data
    telemetryData8Msg.data[0] = gamepad.GetLeftClutch();
    telemetryData8Msg.data[1] = gamepad.GetRightClutch();
    telemetryData8Msg.data[2] = gamepad.GetCombinedClutch();
    telemetryData8Msg.data[3] = gamepad.GetBitepoint();

    canBus.sendMessage(telemetryData8Msg);

    SendWheelStatus();

    vTaskDelay(50);
  }
}

#if WHEEL_LEDS_ON_ESP
// LED chain: colour order per LED from the table, self-test, then SimHub or own display
void TASK_Leds(void *parameter)
{
  for (uint8_t r = 0; r < WHEEL_LED_MAP.rgbRunCount; r++)
  {
    ledStrip.SetColorOrder(WHEEL_LED_MAP.rgbRuns[r].start, WHEEL_LED_MAP.rgbRuns[r].count, eColorOrder::RGB);
  }
  // current limit: default from Config.hpp, changeable via UDS (WheelSettings, DID 0x2002)
  WheelSettings::TakeLedLimitChanged();
  ledStrip.SetCurrentLimit(WheelSettings::LedMaxCurrentMa(), WheelSettings::LedPeakCurrentMa(), WHEEL_LED_MA_PER_CHANNEL);
  if (!ledStrip.Begin())
  {
    Serial.println("LED chain: RMT start failed");
    vTaskDelete(NULL);
  }
  Serial.printf("LED chain %s: %d LEDs on GPIO%d, RMT %s\n", WHEEL_LED_MAP.wheel, WHEEL_LED_MAP.ledCount, WHEEL_LED_PIN,
                ledStrip.UsesDma() ? "with DMA" : "without DMA");

  static uint8_t packet[EspNowCanBus::MAX_PACKET];

  // startup animation (WheelLedIntro.hpp, style from WheelSettings / DID 0x2001); LED packets from
  // SimHub are already accepted meanwhile
  const uint8_t introStyle = WheelSettings::LedIntro();
  if (introStyle != 0)
  {
    uint32_t t0 = millis();
    TickType_t wake = xTaskGetTickCount();
    while (WheelLedIntro::Draw(&ledStrip, WHEEL_LED_MAP, millis() - t0, introStyle))
    {
      ledStrip.Show();
      size_t len = 0;
      while (wirelessCom.ReceivePacket(packet, len))
      {
        wheelLeds.OnPacket(packet, len, millis());
      }
      vTaskDelayUntil(&wake, pdMS_TO_TICKS(WHEEL_LEDS_INTRO_FRAME_MS));
    }
    ledStrip.Show();
  }

  bool updShown = false;
  uint32_t updLastMs = 0;
  while (1)
  {
    size_t len = 0;
    while (wirelessCom.ReceivePacket(packet, len))
    {
      wheelLeds.OnPacket(packet, len, millis());
    }
    if (WheelSettings::TakeLedLimitChanged())
    {
      ledStrip.SetCurrentLimit(WheelSettings::LedMaxCurrentMa(), WheelSettings::LedPeakCurrentMa(), WHEEL_LED_MA_PER_CHANNEL);
      wheelLeds.Invalidate(); // redraw with the new limit
    }
    const SUpdateState upd = UpdState();
    if (upd.Active())
    {
      // update running: own display, SimHub and the normal display are paused
      if (!updShown || millis() - updLastMs >= WHEEL_UPD_FRAME_MS)
      {
        WheelUpdateLeds::Draw(&ledStrip, WHEEL_LED_MAP, upd, millis());
        ledStrip.Show();
        updLastMs = millis();
        updShown = true;
      }
      vTaskDelay(pdMS_TO_TICKS(3));
      continue;
    }
    if (updShown)
    {
      updShown = false;
      wheelLeds.Invalidate();
    }
    wheelLeds.SetMode((uint8_t)_currentMSMode);
    wheelLeds.SetPage((uint8_t)gamepad.GetActivePage(), WHEEL_PAGE_COUNT);
    wheelLeds.SetTelemetry(wirelessCom.IsEspNowConnected(1000), telemetryData.tcLevel, telemetryData.absLevel,
                           telemetryData.engineMap);
    if (wheelLeds.Update(millis()))
    {
      ledStrip.Show();
    }
    vTaskDelay(pdMS_TO_TICKS(3));
  }
}
#endif

#if WHEEL_VARIANT == WHEEL_ADVANCEDGT3
void TASK_Display(void *parameter)
{

  twai_message_t displayDataMsg;

  display.Initialize();
  display.ShowStartupLogo();

   vTaskDelay(pdMS_TO_TICKS(2000));

  while (1)
  {
    const SUpdateState upd = UpdState();
    if (upd.Active())
    {
      display.DrawUpdate(upd, millis());
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    display.EndUpdate();
    wirelessCom.GetTelemetryFrame(0x201, displayDataMsg.data);
    display.Loop(_currentMSMode, _lastMSMode, &telemetryData, wirelessCom.IsEspNowConnected(1000), wirelessCom.IsEspNowConnected(1000), wirelessCom.GetEspNowMsgCnt());
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
#endif

// Page of the PAGE encoder in NVS: restore at startup so wheel and display show the same page after
// a restart (the display stores its own selection, see ADW_Display)
#define PAGE_SAVE_DELAY_MS 3000 // store only once the selection has been stable for 3 s (spare the flash)
#define BITE_SAVE_DELAY_MS 1500 // bite point: stored 1.5 s after the last change

static void RestorePage()
{
  Preferences prefs;
  if (prefs.begin("wheel", true))
  {
    if (prefs.isKey("page"))
    {
      gamepad.SetActivePage(prefs.getUChar("page", 0));
    }
    if (prefs.isKey("bite"))
    {
      gamepad.SetBitepoint(prefs.getUChar("bite", 50)); // bite point (encoder or display page CLUTCH)
    }
    prefs.end();
  }
}

// bite point in NVS, like the page: once it has been stable for a moment
static void SaveBitepointIfChanged()
{
  static int saved = -1;
  static int pending = -1;
  static uint32_t since = 0;
  int bite = gamepad.GetBitepoint();
  if (saved < 0)
  {
    saved = bite;
    return;
  }
  if (bite != pending)
  {
    pending = bite;
    since = millis();
  }
  if (pending != saved && millis() - since >= BITE_SAVE_DELAY_MS)
  {
    Preferences prefs;
    if (prefs.begin("wheel", false))
    {
      prefs.putUChar("bite", (uint8_t)pending);
      prefs.end();
      saved = pending;
    }
  }
}

static void SavePageIfChanged()
{
  static int saved = -1;
  static int pending = -1;
  static uint32_t since = 0;
  int page = gamepad.GetActivePage();
  if (saved < 0)
  {
    saved = page; // state after start
    return;
  }
  if (page != pending)
  {
    pending = page;
    since = millis();
  }
  if (pending != saved && millis() - since >= PAGE_SAVE_DELAY_MS)
  {
    Preferences prefs;
    if (prefs.begin("wheel", false))
    {
      prefs.putUChar("page", (uint8_t)pending);
      prefs.end();
      saved = pending;
    }
  }
}

void setup()
{

  Serial.begin(115200);
}

void loop()
{
  _encoder0 = new CImpulsEncoder(150);
  // Wire.setPins(PIN_SDA, PIN_SCL);

  wirelessCom.Initialize(eWirelessComMode::ESP_NOW);
  diag.Begin(wirelessCom);
  UpdReportSelf();
#if WHEEL_LEDS_ON_ESP
  StoreBootLedMap();
#endif

  buttonStateMsg.identifier = 0x400;
  buttonStateMsg.data_length_code = 8;

  clutchAndMiscStateMsg.identifier = 0x401;
  clutchAndMiscStateMsg.data_length_code = 8;

  espNowDataMsg.identifier = 0x201;
  espNowDataMsg.data_length_code = 8;

  telemetryData1Msg.identifier = 0x202;
  telemetryData1Msg.data_length_code = 8;

  telemetryData2Msg.identifier = 0x203;
  telemetryData2Msg.data_length_code = 8;

  telemetryData3Msg.identifier = 0x204;
  telemetryData3Msg.data_length_code = 8;

  telemetryData4Msg.identifier = 0x205;
  telemetryData4Msg.data_length_code = 8;

  telemetryData5Msg.identifier = 0x206;
  telemetryData5Msg.data_length_code = 8;

  telemetryData6Msg.identifier = 0x207;
  telemetryData6Msg.data_length_code = 8;

  telemetryData7Msg.identifier = 0x208;
  telemetryData7Msg.data_length_code = 8;

  telemetryData8Msg.identifier = 0x209;
  telemetryData8Msg.data_length_code = 8;

  RestorePage();
  WheelSettings::Load(); // LED settings from NVS (UDS DIDs 0x2001/0x2002), before the LED task
#if WHEEL_LEDS_ON_ESP
  WheelLedConfig::Init(ledColors); // LED colours from NVS + UDS DIDs 0x2030/0x2031/0x2040..
  wheelLeds.SetColors(&ledColors);
#endif

  // ####################### CAN
  canBus.initialize();

  vTaskDelay(0);

  xTaskCreatePinnedToCore(TASK_Logic, "Logic Task", 10000, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(TASK_CANRx, "CAN Rx Task", 10000, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(TASK_CANTx, "CAN Tx Task", 10000, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(TASK_Diag, "Diag Task", 8192, NULL, 2, NULL, 1);
#if WHEEL_LEDS_ON_ESP
  xTaskCreatePinnedToCore(TASK_Leds, "LED Task", 6144, NULL, 1, NULL, 1);
#endif

#if WHEEL_VARIANT == WHEEL_ADVANCEDGT3
  xTaskCreatePinnedToCore(TASK_Display, "Display Task", 8192, NULL, 2, NULL, 1);
#endif

  while (1)
  {
    SavePageIfChanged();
    SaveBitepointIfChanged();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
