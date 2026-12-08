/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * RaceWheelCan.h - CAN schema of the RaceWheel steering wheels ("wireless CAN")
 *
 * Applies to all nodes: STM32 app, wheel ESP (Wheel_ESP), USB dongle
 * (general/firmware/dongle), display of the AdvancedDisplayWheel (general/firmware/display) and PC (SimHub Custom Serial
 * Device with the scripts in "general/pc/simhub-profile/SerialDevice_CAN", UDS tool).
 *
 *   PC ──USB/SLCAN── dongle ──ESP-NOW (one SLCAN line per packet, RwSlcan.h)── wheel ESP ──CAN 500k── STM32
 *
 * The wheel ESP is the gateway: frames from the dongle go onto the wheel CAN, frames from the
 * wheel CAN go to the dongle and from there via SLCAN to the PC. Exceptions are noted at the IDs.
 *
 * All IDs <= 0x7FF are standard frames (11 bit), the UDS/heartbeat IDs 0x1144xxxx are extended.
 * Multi-byte telemetry values are big endian (as before in Wheel_ESP), the button mask
 * in 0x220 is little endian.
 */
#ifndef RACEWHEEL_CAN_H
#define RACEWHEEL_CAN_H

#include <stdint.h>
#include <string.h>

/* version of this schema (byte 7 of RW_CAN_DONGLE_INFO) */
#define RW_CAN_SCHEMA_VERSION      1u

/* ---------------------------------------------------------------- STM32 -> wheel ESP */
#define RW_CAN_ANALOG_IN           0x199u  /* clutch right (byte 0), left (byte 1) */
#define RW_CAN_ENCODER_STATUS      0x200u  /* Encoder, Multiswitch (Byte 5), Encoder-Taster (Byte 7) */

/* ---------------------------------------------------------------- clutch calibration (wheel CAN only)
 * AdvancedDisplayWheelClutch: the display page "CLUTCH" calibrates both analog levers on the STM32 and
 * sets the bite point on the wheel ESP. Values are stored in flash (STM32 CNVStore, ESP NVS).
 *
 *   0x19B display -> STM32/ESP: [0] command RW_CLUTCH_CMD_* [1] lever (0 left, 1 right)
 *                                [2] which (0 released, 1 pulled) [3..4] value (BE)
 *     SESSION      keep-alive while the page is shown (every <= 500 ms): the STM32 then sends 0x19A/0x19C
 *     SET_ENDPOINT raw ADC value of one end point (lever, which, value)
 *     SET_DEADZONE value = dead zone at both ends in % (0..20)
 *     RESET_AUTO   delete the calibration, back to automatic learning
 *     SET_BITE     value = bite point 0..100 (wheel ESP)
 *   0x19A STM32 -> display (every 50 ms during a session):
 *     [0..1] raw left [2..3] raw right (BE, smoothed ADC) [4] % left [5] % right (0xFF = not calibrated)
 *     [6] flags RW_CLUTCH_FLAG_* [7] dead zone %
 *   0x19C STM32 -> display (every 50 ms during a session):
 *     [0..1] left released [2..3] left pulled [4..5] right released [6..7] right pulled (BE, 0 = not set)
 */
#define RW_CAN_CLUTCH_LIVE         0x19Au
#define RW_CAN_CLUTCH_CMD          0x19Bu
#define RW_CAN_CLUTCH_CAL          0x19Cu
#define RW_CLUTCH_CMD_SESSION      0x01u
#define RW_CLUTCH_CMD_SET_ENDPOINT 0x02u
#define RW_CLUTCH_CMD_SET_DEADZONE 0x03u
#define RW_CLUTCH_CMD_RESET_AUTO   0x04u
#define RW_CLUTCH_CMD_SET_BITE     0x10u
#define RW_CLUTCH_FLAG_CAL_LEFT    0x01u   /* left lever calibrated (otherwise automatic learning) */
#define RW_CLUTCH_FLAG_CAL_RIGHT   0x02u
#define RW_CLUTCH_FLAG_SAVE_PENDING 0x04u  /* changed, written to flash shortly */
#define RW_CLUTCH_FLAG_SAVED       0x08u   /* written to flash during this session */

/* ---------------------------------------------------------------- buttons (display wheels, wheel CAN only)
 * STM32 AdvancedDisplayWheel 1.2.2 / AdvancedDisplayWheelClutch 1.4.2 and later, for the button test of the
 * display (settings position, tab TEST). On change and every 100 ms.
 *   0x19D [0..4] button state, bit n = RW_BTN_* n (little endian, 1 = pressed)
 */
#define RW_CAN_BUTTONS             0x19Du
#define RW_BTN_1                   0u      /* BTN_1..BTN_10 = bits 0..9 */
#define RW_BTN_JOY_L_A             10u     /* joystick left: A up, B left, C down, D right, push, encoder A/B */
#define RW_BTN_JOY_L_B             11u
#define RW_BTN_JOY_L_C             12u
#define RW_BTN_JOY_L_D             13u
#define RW_BTN_JOY_L_PUSH          14u
#define RW_BTN_JOY_L_ENC_A         15u
#define RW_BTN_JOY_L_ENC_B         16u
#define RW_BTN_JOY_R_A             17u
#define RW_BTN_JOY_R_B             18u
#define RW_BTN_JOY_R_C             19u
#define RW_BTN_JOY_R_D             20u
#define RW_BTN_JOY_R_PUSH          21u
#define RW_BTN_JOY_R_ENC_A         22u
#define RW_BTN_JOY_R_ENC_B         23u
#define RW_BTN_SHIFT_L_1           24u
#define RW_BTN_SHIFT_L_2           25u
#define RW_BTN_SHIFT_R_1           26u
#define RW_BTN_SHIFT_R_2           27u
#define RW_BTN_AUX_L               28u
#define RW_BTN_AUX_R               29u
#define RW_BTN_ENC_LEFT_PUSH       30u
#define RW_BTN_ENC_MID_PUSH        31u
#define RW_BTN_ENC_RIGHT_PUSH      32u
#define RW_BTN_COUNT               33u

/* ---------------------------------------------------------------- PC -> STM32 (telemetry)
 * SimHub sends 0x201..0x208 (scripts CAN_0x2xx.js). The wheel ESP does NOT forward them directly,
 * it keeps the latest state and sends the complete set to the STM32 every 50 ms
 * (as before, regardless of whether telemetry is currently arriving). It adds:
 *   0x201 byte 0: bit 0 = telemetry fresh (< 1 s old), bit 1 = radio link to the dongle
 *   0x205 byte 6: active page (multiswitch PAGE)
 *   0x209       : entirely from the ESP (clutch, bite point)
 * Over the radio (dongle 5.5.0 and later) 0x201..0x208 only on change, otherwise every 250 ms
 * (RwRadioThrottle.h); the wheel CAN keeps the 50 ms cycle.
 */
#define RW_CAN_STATUS              0x201u  /* [0] flags (ESP) [1] TC [2] ABS [3] TC|ABS active [4] limiter blinking|pit|limiter steady
                                              [5] map [6] flags [7] RPM % */
#define RW_CAN_TELEMETRY_1         0x202u  /* [0..1] km/h [2..3] rpm [4] BBal [5] position [6] lap [7] gear (character) */
#define RW_CAN_TELEMETRY_2         0x203u  /* tyre pressure FL FR RL RR × 100 (16 bit each) */
#define RW_CAN_TELEMETRY_3         0x204u  /* brake temperature FL FR RL RR (16 bit each) */
#define RW_CAN_TELEMETRY_4         0x205u  /* [4] throttle % [5] brake % [6] page (ESP) */
#define RW_CAN_TELEMETRY_5         0x206u  /* fuel laps ×10, litres ×10, air °C ×10, track °C ×10 */
#define RW_CAN_TELEMETRY_6         0x207u  /* [0..3] Delta in ms (int32) */
#define RW_CAN_TELEMETRY_7         0x208u  /* [0..3] last lap ms, [4..7] fastest lap ms */
#define RW_CAN_TELEMETRY_8         0x209u  /* from the ESP: [0] clutch left [1] right [2] combined [3] bite point */
#define RW_CAN_LED_CONFIG          0x210u  /* PC -> STM32 directly: [0] slot [1] R [2] G [3] B (one frame per slot) */
#define RW_CAN_DISPLAY_PAGE        0x211u  /* (currently unused) PC -> display: [0] page 0..8, 0xFF = select on the wheel;
                                              the wheel ESP forwards it unchanged to the wheel CAN */
#define RW_DISPLAY_PAGE_WHEEL      0xFFu
#define RW_CAN_F1_HYBRID           0x20Au  /* PC (SimHub, F1 25) -> display: [0] flags (RW_F1_*) [1] ERS charge % x2
                                              [2] deploy mode 0 off 1 medium 2 hotlap 3 boost [3] deployed this lap %
                                              [4] harvested this lap % of limit [5..6] metres until active aero or DRS
                                              available (u16, 0 = not) [7] metres until overtake available / 10;
                                              the wheel ESP forwards it unchanged to the wheel CAN */
#define RW_F1_DRS_ALLOWED          0x01u
#define RW_F1_DRS_OPEN             0x02u
#define RW_F1_AERO_AVAILABLE       0x04u
#define RW_F1_AERO_STRAIGHT        0x08u   /* active aero in straight mode */
#define RW_F1_OT_AVAILABLE         0x10u
#define RW_F1_OT_ACTIVE            0x20u
#define RW_F1_REG_2026             0x40u   /* car under the 2026 rules (active aero + overtake instead of DRS) */
#define RW_F1_AERO_PARTIAL         0x80u   /* track only partly enabled for active aero (e.g. rain) */
#define RW_CAN_TYRE_TEMP_FRONT     0x20Bu  /* PC (SimHub) -> display: tyre temperature °C (0 = unknown) [0..2] FL inner,
                                              middle, outer [3..5] FR inner, middle, outer */
#define RW_CAN_TYRE_TEMP_REAR      0x20Du  /* like 0x20B for RL [0..2] and RR [3..5] */
#define RW_CAN_SECTOR              0x20Cu  /* PC (SimHub) -> display: [0] current sector 1..n, 0 = unknown
                                              [1] number of sectors [2] flags (RW_SECTOR_FLAG_*); the wheel ESP
                                              forwards it unchanged to the wheel CAN (like 0x211) */
#define RW_SECTOR_FLAG_LAP_INVALID 0x01u
#define RW_CAN_RACE_INFO           0x20Eu  /* PC (SimHub) -> display (ADW_Display 1.10.0+, RACE info strip):
                                              [0..1] gap to the car ahead, [2..3] to the car behind, each in
                                              1/100 s (u16, RW_RACE_INFO_NONE = no car / unknown)
                                              [4..5] session time left in s (u16, RW_RACE_INFO_NONE = unknown or
                                              no time limit) [6] laps left (RW_RACE_LAPS_NONE = unknown) [7] 0;
                                              the wheel ESP forwards it unchanged to the wheel CAN (like 0x20C) */
#define RW_RACE_INFO_NONE          0xFFFFu
#define RW_RACE_LAPS_NONE          0xFFu

#define RW_CAN_STATUS_FLAG_TELEMETRY  0x01u
#define RW_CAN_STATUS_FLAG_LINK       0x02u
/* 0x201 Byte 4 */
#define RW_CAN_STATUS_LIMITER_BLINK   0x01u  /* pit limiter on, blinks in the SimHub script (for the LEDs) */
#define RW_CAN_STATUS_IN_PIT          0x02u  /* in the pit lane */
#define RW_CAN_STATUS_LIMITER_STEADY  0x04u  /* pit limiter on, steady (CAN_0x201.js for ADW_Display 1.4.1 and later) */

/* ---------------------------------------------------------------- wheel ESP -> PC (inputs)
 * Every 30 ms from the wheel ESP (radio and wheel CAN). The dongle turns it into the USB joystick
 * and releases all buttons if nothing arrives for RW_HID_TIMEOUT_MS.
 */
#define RW_CAN_HID_BUTTONS         0x220u  /* uint64 Tastenmaske, Bit (N-1) = Taste N, Little-Endian */
#define RW_CAN_HID_STATE           0x221u  /* [0] clutch combined 0..100 [1] multiswitch [2] page
                                              [3] bite point [4] clutch left [5] right [6] variant */
#define RW_HID_PERIOD_MS           30u
#define RW_HID_TIMEOUT_MS          200u

/* ---------------------------------------------------------------- Dongle <-> PC (0x223..0x225 only up to dongle 2.x) */
#define RW_CAN_DONGLE_STATUS       0x222u  /* Dongle -> PC and wheel (alive signal), every 500 ms: [0] flags
                                              [1..6] MAC of the wheel ESP [7] variant */
#define RW_CAN_DONGLE_INFO         0x223u  /* Dongle -> PC, every 500 ms: [0..5] own MAC [6] FW version major
                                              [7] Schema-Version */
#define RW_CAN_DONGLE_CMD          0x224u  /* PC -> dongle: [0] command (RW_DONGLE_CMD_*) */
#define RW_CAN_DONGLE_DIAG         0x225u  /* Dongle -> PC and via radio to the wheel (display only), 1 s:
                                              [0] flags (RW_DONGLE_DIAG_*) [1] longest loop pass ms
                                              [2..3] USB bytes dropped (u16 LE, Arduino buffer full)
                                              [4..5] SLCAN lines answered with an error (u16 LE)
                                              [6] "C" from the PC (channel closed) [7] frames to the PC dropped
                                              (counters since start, saturating) */

#define RW_DONGLE_FLAG_LINK        0x01u   /* wheel has sent within the last 3 s */
#define RW_DONGLE_FLAG_PEER        0x02u   /* wheel MAC known */
#define RW_DONGLE_FLAG_HID         0x04u   /* button frames arriving (< RW_HID_TIMEOUT_MS) */

#define RW_DONGLE_CMD_FORGET_PEER  0x01u   /* forget the wheel, pair again */

#define RW_DONGLE_DIAG_SLCAN_OPEN  0x01u   /* SLCAN channel open (frames go to the PC) */
#define RW_DONGLE_DIAG_USB_DTR     0x02u   /* PC has the COM port open (DTR) */
#define RW_DONGLE_DIAG_RXBUF_OK    0x04u   /* USB receive buffer of 8 KB set up */
#define RW_DONGLE_DIAG_USB_RESTARTED 0x08u /* last start: restart after a USB hang (watchdog) */
#define RW_DONGLE_DIAG_HID_PAUSED  0x10u   /* joystick reports paused (heavy traffic from the PC) */

/* ---------------------------------------------------------------- UDS (FlexHub-Schema)
 * request 0x1144TTNN, response +0x40, heartbeat 0x1144FTNN, silent broadcast 0x114400FF | TT<<8
 */
#define RW_DEVICE_TYPE_STM         0x05u
#define RW_DEVICE_TYPE_ESP         0x06u
#define RW_DEVICE_TYPE_DONGLE      0x07u
#define RW_DEVICE_TYPE_DISPLAY     0x08u  /* AdvancedDisplayWheel display (ESP32-P4, on the wheel CAN), UDS 0x11440801 */
#define RW_UDS_REQUEST_ID(type, nr)   (0x11440000u | ((uint32_t) (type) << 8) | (uint32_t) (nr))
#define RW_UDS_RESPONSE_ID(type, nr)  (RW_UDS_REQUEST_ID(type, nr) + 0x40u)
#define RW_HEARTBEAT_ID(type, nr)     (0x1144F000u | ((uint32_t) (type) << 8) | (uint32_t) (nr))
#define RW_DID_WHEEL_VARIANT       0x0100u /* u8: 1 BasicGT3, 2 AdvancedGT3, 3 AdvancedDisplay,
                                              4 WirelessDisplay (general/firmware/wireless-display-radio,
                                              a standalone touch display that presents itself as a wheel),
                                              5 AdvancedDisplayWheelClutch (STM32 only, its ESP reports 3) */
/* Radio/CAN statistics of the ESPs (u32, since start; wheel ESP and dongle) */
#define RW_DID_AIR_RX_PACKETS      0x0120u
#define RW_DID_AIR_RX_LOST         0x0121u /* gaps in the packet number */
#define RW_DID_AIR_TX_PACKETS      0x0122u
#define RW_DID_AIR_TX_FAILED       0x0123u /* even after retries without acknowledgement */
#define RW_DID_AIR_TX_RETRIES      0x0124u
#define RW_DID_AIR_RX_OVERFLOW     0x0125u /* receive buffer full */
#define RW_DID_AIR_RX_DUPLICATES   0x0126u
#define RW_DID_CAR_QUEUE_OVERFLOW  0x0127u /* wheel ESP: radio->CAN queue full */
#define RW_DID_CAN_TX_FAILED       0x0128u /* wheel ESP: CAN TX buffer full */
#define RW_DID_CAN_BUS_OFF         0x0129u /* wheel ESP: bus-off events */
#define RW_DID_CAN_REINIT          0x012Au /* wheel ESP: CAN driver restarted */
#define RW_DID_CAN_STATE           0x012Bu /* wheel ESP, u8: 0 active, 1 warning, 2 passive, 4 bus-off */

/* ---------------------------------------------------------------- Firmware update status (wheel ESP -> wheel CAN)
 * The wheel ESP follows the UDS traffic of an update (web flasher via the dongle) and reports it,
 * every 100 ms while an update runs and once more with RW_UPD_IDLE when it is over.
 *   0x230 [0] target device type (RW_DEVICE_TYPE_*) [1] phase (RW_UPD_*) [2] percent 0..100
 *         [3] last negative response code (0 = none, 0xFF = timeout) [4..5] KB/s x10 [6..7] seconds left (0xFFFF = unknown)
 *   0x231 [0] target device type [1..3] old version [4..6] new version (0.0.0 = unknown), every 500 ms
 */
#define RW_CAN_UPDATE_STATUS       0x230u
#define RW_CAN_UPDATE_VERSION      0x231u
#define RW_UPD_IDLE                0u
#define RW_UPD_ANNOUNCE            1u   /* flash broadcast seen */
#define RW_UPD_BOOTLOADER          2u   /* 10 02: device restarts into its UDS bootloader */
#define RW_UPD_ERASE               3u   /* 34: device erases */
#define RW_UPD_TRANSFER            4u   /* 36 blocks */
#define RW_UPD_VERIFY              5u   /* 37: image check */
#define RW_UPD_RESTART             6u   /* 11 01: waiting for the new application */
#define RW_UPD_DONE                7u
#define RW_UPD_FAILED              8u
#define RW_UPD_ERR_TIMEOUT         0xFFu

/* ---------------------------------------------------------------- wheel ESP status (wheel CAN, since wheel ESP 1.6.2)
 * For the INFO tab of the display. Every second.
 *   0x232 [0..2] wheel ESP version [3] CAN state (0 active, 1 warning, 2 passive, 4 bus-off)
 *         [4] radio: sends without acknowledgement in the last second, per mille of all sends (255 = 25.5 % or more)
 *         [5] radio: frames received in the last second (255 = 255 or more)
 *         [6..7] uptime in minutes (BE)
 */
#define RW_CAN_WHEEL_STATUS        0x232u

/* true = UDS/heartbeat/broadcast of a node of this type (0x1144xxTT..) */
static inline int RwIsDeviceFrame(uint32_t id, uint8_t type) {
	if ((id & 0xFFFF0000u) != 0x11440000u) {
		return 0;
	}
	return ((id >> 8) & 0xFFu) == type || (((id >> 8) & 0xFFu) == (0xF0u | type));
}

/* ---------------------------------------------------------------- Inputs (0x220/0x221) */
typedef struct {
	uint64_t buttons;
	uint8_t clutch;       /* combined 0..100 */
	uint8_t mode;         /* Multiswitch */
	uint8_t activePage;
	uint8_t bitepoint;
	uint8_t clutchLeft;
	uint8_t clutchRight;
	uint8_t variant;
} RwHidState;

static inline void RwHidEncodeButtons(const RwHidState *s, uint8_t out[8]) {
	for (int i = 0; i < 8; i++) {
		out[i] = (uint8_t) (s->buttons >> (8 * i));
	}
}

static inline void RwHidEncodeState(const RwHidState *s, uint8_t out[8]) {
	out[0] = s->clutch;
	out[1] = s->mode;
	out[2] = s->activePage;
	out[3] = s->bitepoint;
	out[4] = s->clutchLeft;
	out[5] = s->clutchRight;
	out[6] = s->variant;
	out[7] = 0;
}

static inline void RwHidDecodeButtons(const uint8_t in[8], uint8_t dlc, RwHidState *s) {
	uint64_t v = 0;
	for (int i = 0; i < 8 && i < dlc; i++) {
		v |= (uint64_t) in[i] << (8 * i);
	}
	s->buttons = v;
}

static inline void RwHidDecodeState(const uint8_t in[8], uint8_t dlc, RwHidState *s) {
	uint8_t b[8] = { 0 };
	memcpy(b, in, dlc > 8 ? 8 : dlc);
	s->clutch = b[0];
	s->mode = b[1];
	s->activePage = b[2];
	s->bitepoint = b[3];
	s->clutchLeft = b[4];
	s->clutchRight = b[5];
	s->variant = b[6];
}

/* ---------------------------------------------------------------- Big-endian helpers */
static inline uint16_t RwGetU16(const uint8_t *p) { return (uint16_t) ((p[0] << 8) | p[1]); }
static inline int16_t RwGetS16(const uint8_t *p) { return (int16_t) RwGetU16(p); }
static inline uint32_t RwGetU32(const uint8_t *p) {
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}
static inline void RwPutU16(uint8_t *p, uint32_t v) { p[0] = (uint8_t) (v >> 8); p[1] = (uint8_t) v; }
static inline void RwPutU32(uint8_t *p, uint32_t v) {
	p[0] = (uint8_t) (v >> 24); p[1] = (uint8_t) (v >> 16); p[2] = (uint8_t) (v >> 8); p[3] = (uint8_t) v;
}

#endif /* RACEWHEEL_CAN_H */
