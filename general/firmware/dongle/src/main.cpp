/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// dongle (formerly Display_ESPNowSender) - USB dongle (LilyGO T-Dongle-S3) for the RaceWheel steering wheels, 5.5.0
// (Arduino-Core 3.x)
//
//   PC --USB (SLCAN)-- dongle --ESP-NOW (one SLCAN line per packet)-- wheel ESP --CAN-- STM32
//
// USB -> radio:  valid SLCAN frame lines from the PC go unchanged via ESP-NOW to the wheel.
//               Telemetry 0x201..0x208 only if changed, otherwise every 250 ms (the wheel ESP
//               keeps the latest state and sends it to the STM32 cyclically anyway).
// Radio -> USB:  valid SLCAN lines from the wheel go to the PC and are evaluated in OnAirFrame()
//               (buttons -> USB joystick). If no buttons arrive for 200 ms, all
//               buttons are released.
// Also: every 500 ms status 0x222 to the wheel (alive signal) and PC, LED (blue = no wheel,
// green = wheel sending), old telemetry struct as broadcast for display ESPs and flags.
//
// SimHub LEDs: SimHub writes the colours as HID report 0x68 ("SimHub Standard HID").
//   Default (since 5.3.0): frame as ESP-NOW binary packet to the wheel ESP, which drives the WS28 chain
//   itself (SimHubLedForward.*). With -DSIMHUB_LEDS_VIA_UDS=1 as in 5.1/5.2: via UDS into the
//   LED DIDs of the wheel STM32 (buttons/encoders only, SimHubLeds.*).
// Nothing changes in the wheel code for this.
//
// Radio: EspNowCanBus (ESP32_Library), broadcast by default. With -DDONGLE_LEARN_WHEEL=1 the
// first wheel is learned (NVS, button = forget) and only that one is talked to (unicast).
//
// CAN IDs: general/common/include/RaceWheelCan.h, SLCAN to the PC: Common/RwSlcan.h

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Preferences.h>
#include <OneButton.h>
#include <RaceWheelCan.h>
#include <RwSlcan.h>
#include <RwRadioThrottle.h>
#include <Lib/Bussystems/Wireless/EspNowCanBus.hpp>
#include <Lib/Bussystems/Wireless/EspNowCanBusAdapter.hpp>
#include "GamepadHid.hpp"
#include "LegacyTelemetry.hpp"
#include "SimHubLedHid.hpp"
#include "SimHubLeds.hpp"
#include "SimHubLedForward.hpp"
#include "UsbIdentity.hpp"
#include "USB.h"
#include "USBCDC.h"

#ifndef SIMHUB_LEDS_VIA_UDS
#define SIMHUB_LEDS_VIA_UDS 0 // 0 = LEDs on the wheel ESP (default), 1 = via UDS to the STM32
#endif
#include <ArduinoJson.h>

#define FW_VERSION "5.5.0"

// button messages of the wheel ESP (AdvancedDisplayWheel, TASK_Logic, every 30 ms)
#define WHEEL_CAN_BUTTONS 0x400 // uint64 Tastenmaske, Little-Endian
#define WHEEL_CAN_CLUTCH 0x401  // [0] clutch left [1] right [2] combined 0..100 [3] bite point
                                // [4] variant [5..7] FW version

#define BTN_PIN 0
#define LED_DI_PIN 40
#define LED_CI_PIN 39
#define TFT_LEDA_PIN 38

#define ESPNOW_TX_POWER WIFI_POWER_MINUS_1dBm // wheel is nearby
#define NVS_NAMESPACE "dongle"
#define NVS_KEY_WHEEL "wheelMac"
#define NVS_KEY_VARIANT "variant" // variant of the learned wheel (USB identity)
#define RESTART_DELAY_MS 300      // finish USB/NVS first, then restart

#ifndef DONGLE_LEARN_WHEEL
#define DONGLE_LEARN_WHEEL 0 // 0 = broadcast (default), 1 = learn the first wheel (unicast)
#endif
#define LINK_TIMEOUT_MS 3000 // the wheel counts as connected for this long after the last frame
#ifndef DONGLE_RELEARN_MS
#define DONGLE_RELEARN_MS 3000 // learned wheel silent this long and another one sends: switch (0 = only via button)
#endif

#ifndef LEGACY_TELEMETRY_BROADCAST
#define LEGACY_TELEMETRY_BROADCAST 1
#endif
#define LEGACY_TELEMETRY_MIN_PERIOD_MS 50 // at most 20 broadcasts/s (before 5.5.0: 100/s)
// telemetry 0x201..0x208 over the radio only on change, otherwise refresh after this time
// (must stay well below TELEMETRY_TIMEOUT_MS of the wheel ESP, 1000 ms)
#define TELEMETRY_FIRST_ID 0x201
#define TELEMETRY_FRAMES 8
#define TELEMETRY_REFRESH_MS 250
#define STATUS_PERIOD_MS 500              // alive signal/status 0x222 to wheel and PC

// additional bits in 0x222 byte 0 (display only, the wheel does not evaluate them)
#define DONGLE_FLAG_SIMHUB 0x08u      // SimHub sends LED data (HID 0x68)
#define DONGLE_FLAG_SIMHUB_UDS 0x10u  // dongle is unlocked on the wheel STM32 (writes LEDs)

// UDS secret of the wheels (STM32_Library Lib/Wheel/WheelConfig.hpp,
// WHEEL_UDS_SECURITY_SECRET) - must match, otherwise the LEDs stay unchanged
static const uint8_t WHEEL_UDS_SECRET[16] = {0xBD, 0xD0, 0xD8, 0x9C, 0x87, 0xCC, 0x8A, 0x0B,
                                             0x61, 0x33, 0x8F, 0x95, 0x44, 0xDA, 0xE2, 0x51};

static OneButton s_button(BTN_PIN, true);
static EspNowCanBus s_espNowCan(64);
static EspNowCanBusAdapter s_airBus(s_espNowCan); // for our own UDS connection (SimHub LEDs)
static CSimHubLeds s_simhub(&s_airBus, WHEEL_UDS_SECRET);
static CSimHubLedForward s_ledFwd([](const uint8_t *data, size_t len) { return s_espNowCan.sendPacket(data, len); });
static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t s_wheelMac[6] = {0}; // sender of the last frame (status 0x222)
static bool s_hasWheelMac = false;

// ------------------------------------------------------------------ LED (one APA102)
// small bit-bang output instead of FastLED (FastLED 3.6 does not build with core 3.x)
static void LedShiftByte(uint8_t v)
{
  for (int i = 7; i >= 0; i--)
  {
    digitalWrite(LED_DI_PIN, (v >> i) & 1);
    digitalWrite(LED_CI_PIN, HIGH);
    digitalWrite(LED_CI_PIN, LOW);
  }
}

static void LedShow(uint8_t r, uint8_t g, uint8_t b)
{
  for (int i = 0; i < 4; i++)
  {
    LedShiftByte(0x00); // Start-Frame
  }
  LedShiftByte(0xE0 | 31); // full brightness
  LedShiftByte(b);
  LedShiftByte(g);
  LedShiftByte(r);
  for (int i = 0; i < 4; i++)
  {
    LedShiftByte(0xFF); // End-Frame
  }
}

// USB to the PC: CDC (SLCAN) created here so name and SimHub usage can be set before USB.begin()
// (ARDUINO_USB_CDC_ON_BOOT=0, see platformio.ini)
static USBCDC PcSerial(0);
static uint8_t s_usbVariant = 0;  // variant the dongle enumerated with on the PC
static uint32_t s_restartAt = 0;  // != 0: restart scheduled (new USB identity)

// Joystick
static uint64_t s_buttons = 0;
static uint8_t s_axis = 0;
static uint32_t s_lastHidMs = 0;
static bool s_hidActive = false;
static uint8_t s_variant = 0;

// telemetry to the wheel: only changes + refresh
static RwRadioThrottle<TELEMETRY_FRAMES> s_telemetryTx;

// old telemetry
static telemetryData_t s_legacy;
static bool s_legacyDirty = false;
static uint32_t s_lastLegacyMs = 0;

// ------------------------------------------------------------------ Wheel MAC in NVS
#if DONGLE_LEARN_WHEEL
static bool LoadWheelMac(uint8_t mac[6])
{
  Preferences prefs;
  bool ok = false;
  if (prefs.begin(NVS_NAMESPACE, true))
  {
    ok = prefs.getBytes(NVS_KEY_WHEEL, mac, 6) == 6;
    prefs.end();
  }
  return ok;
}

// variant of the learned wheel (0 = none)
static uint8_t LoadVariant()
{
  Preferences prefs;
  uint8_t v = 0;
  if (prefs.begin(NVS_NAMESPACE, true))
  {
    v = prefs.getUChar(NVS_KEY_VARIANT, 0);
    prefs.end();
  }
  return v;
}

static void StoreVariant(uint8_t v) // 0 = delete
{
  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false))
  {
    if (v != 0)
    {
      prefs.putUChar(NVS_KEY_VARIANT, v);
    }
    else
    {
      prefs.remove(NVS_KEY_VARIANT);
    }
    prefs.end();
  }
}

static void ScheduleRestart()
{
  if (s_restartAt == 0)
  {
    s_restartAt = millis() + RESTART_DELAY_MS;
    if (s_restartAt == 0)
    {
      s_restartAt = 1;
    }
  }
}

static void StoreWheelMac(const uint8_t *mac) // nullptr = delete
{
  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false))
  {
    if (mac != nullptr)
    {
      prefs.putBytes(NVS_KEY_WHEEL, mac, 6);
    }
    else
    {
      prefs.remove(NVS_KEY_WHEEL);
    }
    prefs.end();
  }
}
#endif

// Button: forget the wheel and assignment. With an assignment, restart (USB as a generic
// dongle again); the next wheel that sends is learned.
static void OnButton()
{
#if DONGLE_LEARN_WHEEL
  s_espNowCan.clearPeer();
  StoreWheelMac(nullptr);
  StoreVariant(0);
  if (s_usbVariant != 0)
  {
    ScheduleRestart();
  }
#endif
  s_hasWheelMac = false;
}

// ------------------------------------------------------------------ RwCanFrame <-> twai
static void ToTwai(const RwCanFrame &f, twai_message_t &m)
{
  memset(&m, 0, sizeof(m));
  m.identifier = f.id;
  m.extd = f.ext ? 1 : 0;
  m.data_length_code = f.dlc > 8 ? 8 : f.dlc;
  memcpy(m.data, f.data, m.data_length_code);
}

static bool FromTwai(const twai_message_t &m, RwCanFrame &f)
{
  if (m.rtr)
  {
    return false; // the wheel does not send remote frames
  }
  memset(&f, 0, sizeof(f));
  f.id = m.identifier;
  f.ext = m.extd;
  f.dlc = m.data_length_code > 8 ? 8 : m.data_length_code;
  memcpy(f.data, m.data, f.dlc);
  return true;
}

static bool AirSend(const RwCanFrame &f)
{
  twai_message_t m;
  ToTwai(f, m);
  return s_espNowCan.sendMessage(m);
}

// Telemetry 0x201..0x208: only on change or after TELEMETRY_REFRESH_MS, everything else unchanged
static bool AirSendTelemetry(const RwCanFrame &f)
{
  int slot = (!f.ext && f.id >= TELEMETRY_FIRST_ID && f.id < TELEMETRY_FIRST_ID + TELEMETRY_FRAMES) ? (int)(f.id - TELEMETRY_FIRST_ID) : -1;
  if (slot < 0)
  {
    return AirSend(f);
  }
  uint32_t now = millis();
  if (!s_telemetryTx.Due(slot, f.data, f.dlc, now, TELEMETRY_REFRESH_MS))
  {
    return true; // unchanged: the wheel still has it
  }
  bool ok = AirSend(f);
  if (ok)
  {
    s_telemetryTx.Sent(slot, f.data, f.dlc, now);
  }
  return ok;
}

// ------------------------------------------------------------------ USB to the PC
// Small TX buffer: USB takes only 64 bytes per pass, lines should not be split
static char s_usbTx[2048];
static size_t s_usbTxLen = 0;

static void UsbWrite(const char *data, size_t len)
{
  if (!PcSerial || s_usbTxLen + len > sizeof(s_usbTx))
  {
    return; // PC not connected or not reading: drop
  }
  memcpy(&s_usbTx[s_usbTxLen], data, len);
  s_usbTxLen += len;
}

static void UsbFlush()
{
  if (s_usbTxLen == 0)
  {
    return;
  }
  int room = PcSerial.availableForWrite();
  if (room <= 0)
  {
    return;
  }
  size_t n = s_usbTxLen < (size_t)room ? s_usbTxLen : (size_t)room;
  PcSerial.write((const uint8_t *)s_usbTx, n);
  memmove(s_usbTx, &s_usbTx[n], s_usbTxLen - n);
  s_usbTxLen -= n;
}

// ------------------------------------------------------------------ Frames from the wheel
static void SendJoystick()
{
  RaceWheelGamepad.send(s_buttons, s_axis, 5);
}

static void OnAirFrame(const RwCanFrame &f)
{
  switch (f.id)
  {
  case WHEEL_CAN_BUTTONS:
  {
    uint64_t b = 0;
    for (int i = 0; i < 8 && i < f.dlc; i++)
    {
      b |= (uint64_t)f.data[i] << (8 * i);
    }
    s_buttons = b;
    s_lastHidMs = millis();
    s_hidActive = true;
    SendJoystick();
    break;
  }
  case WHEEL_CAN_CLUTCH:
  {
    uint8_t clutch = f.data[2] > 100 ? 100 : f.data[2]; // combined 0..100 -> axis 0..255
    s_axis = (uint8_t)(clutch * 255u / 100u);
    s_variant = f.data[4];
    s_simhub.SetVariant(s_variant);
#if DONGLE_LEARN_WHEEL
    // the learned wheel reports a different variant than the one the dongle enumerated with on the PC:
    // store it and restart -> SimHub channel of this wheel (joystick stays the same)
    if (UsbIdentityKnown(s_variant) && s_variant != s_usbVariant && s_espNowCan.hasPeer())
    {
      StoreVariant(s_variant);
      ScheduleRestart();
    }
#endif
    SendJoystick();
    break;
  }
  default:
    break;
  }
}

static void ServiceAir()
{
  twai_message_t m;
  RwCanFrame f;
  uint8_t mac[6];
  while (s_espNowCan.receiveMessage(m, mac)) // EspNowCanBus drops invalid/foreign packets
  {
    memcpy(s_wheelMac, mac, 6);
    s_hasWheelMac = true;
    if (!FromTwai(m, f))
    {
      continue;
    }
    SCANMessage sm;
    EspNowCanBusAdapter::FromTwai(m, sm);
    if (s_simhub.OnAirFrame(sm, millis()))
    {
      continue; // response to a dongle request (SimHub LEDs): not to the PC
    }
    char line[RW_SLCAN_MAX_LINE];
    UsbWrite(line, RwSlcanFormat(&f, line)); // to the PC
    OnAirFrame(f);
  }

#if DONGLE_LEARN_WHEEL
  if (s_espNowCan.takePeerChanged())
  {
    uint8_t peer[6];
    if (s_espNowCan.getPeer(peer))
    {
      StoreWheelMac(peer); // wheel learned (first one, or another one if the old one was silent)
      s_ledFwd.ResetFrame(); // send the complete SimHub frame to the new wheel
      s_telemetryTx.Reset(); // and the complete telemetry
      // other variant -> new assignment + restart follows from its 0x401 (OnAirFrame)
    }
  }
#endif

  // no buttons for 200 ms: release everything
  if (s_hidActive && (uint32_t)(millis() - s_lastHidMs) >= RW_HID_TIMEOUT_MS)
  {
    s_hidActive = false;
    s_buttons = 0;
    SendJoystick();
  }
}

// ------------------------------------------------------------------ Lines from the PC
// Telemetry as with the old dongle: SimHub sends a JSON line ("{...}"), which becomes the
// old struct telemetryData_t and is broadcast to wheels, displays and flags
static void OnJsonLine(const char *line, size_t len)
{
  JsonDocument doc;
  if (deserializeJson(doc, line, len))
  {
    return; // not valid JSON
  }
  telemetryData_t &t = s_legacy;
  t.rpm = doc["rpm"];
  t.speed = doc["speed"];
  t.limiter = doc["limiter"];
  strlcpy(t.gear, doc["gear"] | "N", sizeof(t.gear));
  t.f_black = doc["f_black"];
  t.f_blue = doc["f_blue"];
  t.f_checkered = doc["f_checkered"];
  t.f_green = doc["f_green"];
  t.f_white = doc["f_white"];
  t.f_yellow = doc["f_yellow"];
  t.absActive = doc["absActive"];
  t.absLevel = doc["absLevel"];
  t.tcActive = doc["tcActive"];
  t.tcLevel = doc["tcLevel"];
  t.bbalLevel = doc["bbalLevel"];
  t.tireFLpres = doc["tireFLpres"];
  t.tireFRpres = doc["tireFRpres"];
  t.tireRLpres = doc["tireRLpres"];
  t.tireRRpres = doc["tireRRpres"];
  t.brakeFLtmp = doc["brakeFLtmp"];
  t.brakeFRtmp = doc["brakeFRtmp"];
  t.brakeRLtmp = doc["brakeRLtmp"];
  t.brakeRRtmp = doc["brakeRRtmp"];
  t.fuelRemainingLaps = doc["fuelRemainingLaps"];
  t.fuelLiters = doc["fuelLiters"];
  t.position = doc["position"];
  t.lap = doc["lap"];
  t.timeDelta = doc["timeDelta"];
  t.engineMap = doc["engineMap"];
  t.brakePres = doc["brakePres"];
  t.throtPres = doc["throtPres"];
  t.timeLastLap = doc["timeLastLap"];
  t.timeFastestLap = doc["timeFastestLap"];
  t.rpmAbs = doc["rpmAbs"];
  t.airTemp = doc["airTemp"];
  t.roadTemp = doc["roadTemp"];
  t.isInPitLane = doc["isInPitLane"];
  t.pitSpeedLimit = doc["pitSpeedLimit"].isNull() ? -1.0f : doc["pitSpeedLimit"].as<float>();
  s_legacyDirty = true;
}

static void OnUsbLine(const char *line, size_t len)
{
  RwCanFrame f;
  if (len > 0 && line[0] == '{')
  {
    OnJsonLine(line, len); // telemetry from SimHub (old path)
  }
  else if (RwSlcanParse(line, len, &f))
  {
    s_simhub.OnPcFrame(f.id, millis()); // PC talks UDS itself -> pause SimHub LEDs
    AirSendTelemetry(f); // pass on to the wheel (telemetry only on change)
    UsbWrite(f.ext ? "Z\r" : "z\r", 2);
#if LEGACY_TELEMETRY_BROADCAST
    if (LegacyTelemetryUpdate(s_legacy, f.id, f.data, f.dlc))
    {
      s_legacyDirty = true;
    }
#endif
  }
  else if (len > 0 && (line[0] == 't' || line[0] == 'T'))
  {
    UsbWrite("\a", 1); // broken frame line
  }
  else
  {
    UsbWrite("\r", 1); // O, C, S6, ...: acknowledge (channel is always open, 500 kbit/s fixed)
  }
}

static void ServiceUsbRx()
{
  static char line[2048]; // JSON telemetry is approx. 1 KB long
  static size_t len = 0;
  while (PcSerial.available() > 0)
  {
    char c = (char)PcSerial.read();
    if (c == '\r' || c == '\n')
    {
      if (len > 0)
      {
        OnUsbLine(line, len);
      }
      len = 0;
    }
    else if (len < sizeof(line))
    {
      line[len++] = c;
    }
  }
}

// ------------------------------------------------------------------ Misc
// Every 500 ms 0x222 to wheel and PC: alive signal for the wheel (radio bit in 0x201, which
// the STM32 LEDs depend on) and status for the SimHub plugin
static void ServiceStatus(uint32_t now)
{
  static uint32_t last = 0;
  if ((uint32_t)(now - last) < STATUS_PERIOD_MS)
  {
    return;
  }
  last = now;
  RwCanFrame f;
  RwCanFrameInit(&f, RW_CAN_DONGLE_STATUS, nullptr, 8);
  // wheel MAC: learned peer, otherwise sender of the last frame
  uint8_t mac[6];
  bool hasMac = s_espNowCan.getPeer(mac);
  if (!hasMac && s_hasWheelMac)
  {
    memcpy(mac, s_wheelMac, 6);
    hasMac = true;
  }
  f.data[0] = (s_espNowCan.isConnected(LINK_TIMEOUT_MS) ? RW_DONGLE_FLAG_LINK : 0) | (hasMac ? RW_DONGLE_FLAG_PEER : 0) |
              (s_hidActive ? RW_DONGLE_FLAG_HID : 0) | ((s_simhub.SimHubActive() || s_ledFwd.Active()) ? DONGLE_FLAG_SIMHUB : 0) |
              (s_simhub.Unlocked() ? DONGLE_FLAG_SIMHUB_UDS : 0);
  if (hasMac)
  {
    memcpy(&f.data[1], mac, 6);
  }
  f.data[7] = s_variant;
  AirSend(f);
  char line[RW_SLCAN_MAX_LINE];
  UsbWrite(line, RwSlcanFormat(&f, line));
}

static void ServiceLegacy(uint32_t now)
{
#if LEGACY_TELEMETRY_BROADCAST
  if (s_legacyDirty && (uint32_t)(now - s_lastLegacyMs) >= LEGACY_TELEMETRY_MIN_PERIOD_MS)
  {
    s_legacyDirty = false;
    s_lastLegacyMs = now;
    esp_now_send(BROADCAST_MAC, (const uint8_t *)&s_legacy, sizeof(s_legacy));
  }
#else
  (void)now;
#endif
}

// fetch SimHub LED reports from the HID channel and bring them to the wheel
static void ServiceSimHub(uint32_t now)
{
  uint8_t report[SIMHUB_HID_REPORT_LEN];
  uint16_t len = 0;
  while (SimHubLeds.take(report, len))
  {
#if SIMHUB_LEDS_VIA_UDS
    s_simhub.OnHidReport(report, len, now);
#else
    s_ledFwd.OnHidReport(report, len, now);
#endif
  }
  // freshly read: time must not run backwards relative to ServiceAir
  s_simhub.Cyclic(millis());
  s_ledFwd.Cyclic(millis());
}

static void ServiceLed()
{
  static int shown = -1;
  int state = s_espNowCan.isConnected(LINK_TIMEOUT_MS) ? 1 : 0;
  if (state != shown)
  {
    shown = state;
    if (state)
    {
      LedShow(0, 255, 0); // gruen
    }
    else
    {
      LedShow(0, 0, 255); // blue
    }
  }
}

// ------------------------------------------------------------------ Arduino
void setup()
{
  // USB: joystick/COM port always the same, SimHub LED channel per learned wheel (before USB.begin())
#if DONGLE_LEARN_WHEEL
  s_usbVariant = LoadVariant();
  if (!UsbIdentityKnown(s_usbVariant))
  {
    s_usbVariant = 0;
  }
#endif
  USB.VID(USB_IDENTITY_VID);
  USB.PID(USB_IDENTITY_PID);
  USB.productName(USB_IDENTITY_PRODUCT);
  USB.manufacturerName(USB_IDENTITY_MANUFACTURER);
  SimHubLeds.SetUsage(SimHubUsageFor(s_usbVariant));
  RaceWheelGamepad.begin(); // joystick and SimHub LED channel (one HID interface)
  PcSerial.setRxBufferSize(4096);
  PcSerial.begin(115200);
  USB.begin();

  pinMode(LED_DI_PIN, OUTPUT);
  pinMode(LED_CI_PIN, OUTPUT);
  digitalWrite(LED_CI_PIN, LOW);
  LedShow(128, 0, 128); // purple: starting
  pinMode(TFT_LEDA_PIN, OUTPUT);
  digitalWrite(TFT_LEDA_PIN, 1); // display backlight off

  LegacyTelemetryInit(s_legacy);

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(ESPNOW_TX_POWER);
#if DONGLE_LEARN_WHEEL
  s_espNowCan.setPeerMode(ePeerMode::LEARN_FIRST);
  s_espNowCan.setRelearnTimeout(DONGLE_RELEARN_MS); // wheel change without button
  uint8_t wheel[6];
  if (LoadWheelMac(wheel))
  {
    s_espNowCan.setPeer(wheel);
  }
#endif
  s_espNowCan.initialize();

  s_button.attachClick(OnButton);
  s_button.attachLongPressStart(OnButton);
}

void loop()
{
  uint32_t now = millis();
  if (s_restartAt != 0 && (int32_t)(now - s_restartAt) >= 0)
  {
    UsbFlush();
    ESP.restart(); // new USB identity (different wheel or assignment cleared)
  }
  s_button.tick();
  ServiceUsbRx();
  ServiceAir();
  ServiceLegacy(now);
  ServiceStatus(now);
  ServiceSimHub(now);
  ServiceLed();
  UsbFlush();
  delay(1);
}
