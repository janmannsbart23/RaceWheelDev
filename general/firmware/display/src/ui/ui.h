/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui.h - dashboard GUI of the AdvancedDisplayWheel (LVGL 9, 800x480 landscape)
 *
 * Pure LVGL logic without hardware: built on the ESP32-P4 and in the PC simulator (sim/).
 * Sequence: ui_init() once, then ui_update() cyclically (every ~25 ms) - both under the LVGL lock.
 *   Start: logo animation -> system check (sweep) -> waiting for data -> dashboard (8 pages);
 *   multiswitch position 6 shows the clutch setup, position 7 the settings (tabs SETTINGS, INFO, TEST)
 *   instead of the dashboard.
 *   Notifications (lap times, fuel, flags ...) appear as a banner at the top (notify.c, ui_notify.c).
 */
#ifndef ADW_UI_H
#define ADW_UI_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* flags (bit mask in dash_data_t.flags) */
/* Views (dash_data_t.page = 0x205 byte 6, multiswitch PAGE) */
#define DASH_PAGE_ORIG_MAIN    0u   /* Original MainScreen (SquareLine) */
#define DASH_PAGE_ORIG_SECOND  1u   /* Original SecondScreen (SquareLine) */
#define DASH_PAGE_RACE         2u   /* Modern GT3 */
#define DASH_PAGE_A            3u   /* Rundinstrument */
#define DASH_PAGE_F1           4u   /* F1 2026 (replaces B formula wheel) */
#define DASH_PAGE_F            5u   /* night race / neon */
#define DASH_PAGE_H            6u   /* endurance / strategy */
#define DASH_PAGE_L            7u   /* delta traffic light */
#define DASH_PAGE_TRACE        8u   /* pedal trace (since 1.8.0) */
#define DASH_PAGE_COUNT        9u   /* pages selectable with the PAGE encoder / SimHub */
/* not dashboard pages: shown while the multiswitch is in the matching position */
#define DASH_PAGE_CLUTCH       9u   /* ui_page_clutch.c */
#define DASH_PAGE_SETTINGS     10u  /* ui_page_settings.c (tabs SETTINGS, INFO, TEST) */
#define DASH_VIEW_COUNT        11u  /* pages + clutch setup + settings */
/* multiswitch positions (0x200 byte 5) of the display wheels since wheel ESP 1.6.0 / STM32 AdvancedDisplayWheel
 * 1.2.0 / AdvancedDisplayWheelClutch 1.4.0: 0 TC|ABS 1 MAP|BBAL 2 RLGC|DASH 3 WIPER|LIGHT 4 FUN1|FUN2 5 PAGE
 * 6 CLUTCH SETUP 7 SETTINGS (FUN3|FUN4 dropped, the clutch setup was on 7 in 1.6.x) */
#define DASH_MODE_PAGE         5u
#define DASH_MODE_CLUTCH       6u
#define DASH_MODE_SETTINGS     7u

/* clutch calibration commands (0x19B, same values as RW_CLUTCH_CMD_* in RaceWheelCan.h) */
#define DASH_CLUTCH_CMD_SESSION      0x01u
#define DASH_CLUTCH_CMD_SET_ENDPOINT 0x02u
#define DASH_CLUTCH_CMD_SET_DEADZONE 0x03u
#define DASH_CLUTCH_CMD_RESET_AUTO   0x04u
#define DASH_CLUTCH_CMD_SET_BITE     0x10u
/* 0x19A byte 6 (RW_CLUTCH_FLAG_*) */
#define DASH_CLUTCH_CAL_LEFT     0x01u
#define DASH_CLUTCH_CAL_RIGHT    0x02u
#define DASH_CLUTCH_SAVE_PENDING 0x04u
#define DASH_CLUTCH_SAVED        0x08u

#define DASH_FLAG_BLACK      0x01u
#define DASH_FLAG_BLUE       0x02u
#define DASH_FLAG_CHECKERED  0x04u
#define DASH_FLAG_GREEN      0x08u
#define DASH_FLAG_WHITE      0x10u
#define DASH_FLAG_YELLOW     0x20u

/* 0x20A byte 0 (same bits as RW_F1_* in RaceWheelCan.h) */
#define DASH_F1_DRS_ALLOWED    0x01u
#define DASH_F1_DRS_OPEN       0x02u
#define DASH_F1_AERO_AVAILABLE 0x04u
#define DASH_F1_AERO_STRAIGHT  0x08u
#define DASH_F1_OT_AVAILABLE   0x10u
#define DASH_F1_OT_ACTIVE      0x20u
#define DASH_F1_REG_2026       0x40u
#define DASH_F1_AERO_PARTIAL   0x80u

/* firmware update (0x230 byte 1, same values as RW_UPD_* in RaceWheelCan.h) */
#define DASH_GAP_NONE          0xFFFFu   /* gap / session time unknown (0x20E) */
#define DASH_LAPS_NONE         0xFFu

#define DASH_UPD_IDLE          0u
#define DASH_UPD_ANNOUNCE      1u
#define DASH_UPD_BOOTLOADER    2u
#define DASH_UPD_ERASE         3u
#define DASH_UPD_TRANSFER      4u
#define DASH_UPD_VERIFY        5u
#define DASH_UPD_RESTART       6u
#define DASH_UPD_DONE          7u
#define DASH_UPD_FAILED        8u
/* target (0x230 byte 0 = RW_DEVICE_TYPE_*) */
#define DASH_DEV_STM           5u
#define DASH_DEV_ESP           6u
#define DASH_DEV_DISPLAY       8u

/* Prepared values for display (units as displayed, no floats needed) */
typedef struct {
	/* connection */
	bool can_ok;          /* CAN frames from the wheel ESP are arriving */
	bool link_ok;         /* radio wheel <-> dongle up (0x201 byte 0 bit 1) */
	bool telemetry_ok;    /* SimHub telemetry fresh (0x201 byte 0 bit 0) */

	/* Wheel */
	uint8_t mode;         /* multiswitch position 0..7 (0x200 byte 5) */
	uint8_t page;         /* active page (0x205 byte 6), DASH_PAGE_* */
	uint8_t bitepoint;    /* 0x209 Byte 3 */
	uint8_t clutch;       /* combined 0..100 (0x209 byte 2) */

	/* telemetry */
	uint8_t rpm_pct;      /* 0..100 (0x201 Byte 7) */
	uint16_t rpm;
	uint16_t speed;       /* km/h */
	char gear;            /* 'R', 'N', '1'.. */
	uint8_t tc, abs, bbal, map;
	bool tc_active, abs_active;
	bool limiter, in_pit;
	uint8_t flags;        /* DASH_FLAG_* */
	uint8_t position, lap;
	uint16_t tyre_press_c[4];   /* tyre pressure x100 (bar or as SimHub delivers), FL FR RL RR */
	uint16_t brake_temp[4];     /* brake temperature, FL FR RL RR */
	uint8_t tyre_temp[4][3];    /* tyre temperature °C (0x20B/0x20D) per tyre inner / middle / outer, 0 = unknown */
	uint8_t throttle, brake;    /* 0..100 % */
	uint16_t pedal_seq;         /* +1 per received 0x205 (pedal trace takes one sample per frame) */
	uint16_t fuel_laps_d;       /* laps x10 */
	uint16_t fuel_l_d;          /* Liter x10 */
	int16_t air_temp_d;         /* Grad x10 */
	int16_t road_temp_d;        /* Grad x10 */
	int32_t delta_ms;
	uint32_t last_lap_ms;
	uint32_t best_lap_ms;

	/* Sectors (0x20C) */
	bool sector_ok;             /* 0x20C fresh */
	uint8_t sector;             /* current sector 1..sector_count, 0 = unknown */
	uint8_t sector_count;       /* sectors of the track */
	bool lap_invalid;           /* current lap invalid */

	/* race info (0x20E, RACE info strip) */
	bool race_info_ok;          /* 0x20E fresh */
	uint16_t gap_ahead_cs;      /* gap to the car ahead in 1/100 s, DASH_GAP_NONE = none / unknown */
	uint16_t gap_behind_cs;     /* gap to the car behind */
	uint16_t session_left_s;    /* session time left in s, DASH_GAP_NONE = unknown / no time limit */
	uint8_t session_laps_left;  /* laps left, 0xFF = unknown */

	/* F1 25: Hybrid, DRS, Active Aero, Overtake (0x20A) */
	bool f1_ok;                 /* 0x20A fresh */
	uint8_t f1_flags;           /* DASH_F1_* (= 0x20A Byte 0, RW_F1_* in RaceWheelCan.h) */
	uint8_t ers_pct;            /* ERS charge 0..100 */
	uint8_t deploy_mode;        /* 0 off, 1 medium, 2 hotlap, 3 boost */
	uint8_t ers_deployed_pct;   /* deployed this lap, % of maximum */
	uint8_t ers_harvest_pct;    /* harvested this lap, % of limit */
	uint16_t aero_dist_m;       /* metres until active aero or DRS is available, 0 = not */
	uint16_t ot_dist_m;         /* metres until overtake is available, 0 = not */

	/* firmware update of a wheel node (0x230/0x231 from the wheel ESP) */
	uint8_t upd_target;         /* DASH_DEV_* */
	uint8_t upd_phase;          /* DASH_UPD_*, IDLE = no update */
	uint8_t upd_percent;
	uint8_t upd_error;          /* last negative response code, 0xFF = timeout */
	uint16_t upd_kbps10;        /* KB/s x10 */
	uint16_t upd_seconds_left;  /* 0xFFFF = unknown */
	uint32_t upd_old_version;   /* major << 16 | minor << 8 | bugfix, 0 = unknown */
	uint32_t upd_new_version;

	/* analog clutch levers (AdvancedDisplayWheelClutch) */
	bool clutch_present;        /* 0x199 arriving (STM32 with analog levers) */
	uint8_t clutch_left_pct;    /* 0x199 byte 1: left lever pulled 0..100 */
	uint8_t clutch_right_pct;   /* 0x199 byte 0 */
	bool clutch_live_ok;        /* 0x19A fresh (only while the clutch page asks for it) */
	uint16_t clutch_raw[2];     /* smoothed ADC, [0] left [1] right */
	uint8_t clutch_cal_pct[2];  /* % from the calibration, 0xFF = lever not calibrated */
	uint8_t clutch_flags;       /* DASH_CLUTCH_* */
	uint8_t clutch_deadzone;    /* % */
	uint16_t clutch_released[2];/* stored end points (0x19C), 0 = not set */
	uint16_t clutch_pulled[2];
	/* inputs for the setup pages from 0x200: left large encoder (turn + push, since 1.7.1) */
	uint16_t enc_count;         /* sum of the left encoder steps (wraps), 0x200 byte 4 */
	bool enc_push;              /* left encoder push button pressed, 0x200 byte 7 bit 2 */

	/* button test (settings position, tab TEST) */
	int16_t enc_sum[7];         /* sum of the steps per 0x200 byte (wraps), [5] unused (multiswitch is absolute) */
	uint8_t enc_push_bits;      /* 0x200 byte 7: bit 2 left, bit 1 middle, bit 0 right */
	bool buttons_ok;            /* 0x19D fresh (STM32 AdvancedDisplayWheel 1.2.2 / clutch 1.4.2 and later) */
	uint64_t buttons;           /* 0x19D: bit n = DASH_BTN_* n pressed */

	/* system info (settings position, tab INFO) */
	bool esp_info_ok;           /* 0x232 fresh (wheel ESP 1.6.2 and later) */
	uint32_t esp_version;       /* major << 16 | minor << 8 | bugfix */
	uint8_t esp_can_state;      /* 0 active, 1 warning, 2 passive, 4 bus-off */
	uint8_t esp_tx_fail_pm;     /* radio sends without acknowledgement, per mille */
	uint8_t esp_rx_rate;        /* radio frames received per second */
	uint16_t esp_uptime_min;
	bool stm_ok;                /* heartbeat 0x1144F501 fresh */
	bool stm_boot;              /* STM32 in its UDS bootloader */
	uint8_t stm_nr;             /* its UDS device number (heartbeat 0x1144F5NN) */
	uint16_t hb_seen;           /* bit n = a heartbeat of device type n was seen since start */
	uint32_t stm_version;
	uint16_t can_rate;          /* CAN frames per second seen by the display */
	uint32_t sys_uptime_s;      /* display: filled by the firmware / simulator */
	uint32_t sys_heap_kb;
	uint32_t sys_psram_kb;
} dash_data_t;

/* 0x19D bit numbers (same as RW_BTN_* in RaceWheelCan.h) */
#define DASH_BTN_1             0u    /* BTN_1..BTN_10 = 0..9 */
#define DASH_BTN_JOY_L         10u   /* A up, B left, C down, D right, push, encoder A, encoder B */
#define DASH_BTN_JOY_R         17u   /* same order */
#define DASH_BTN_SHIFT_L_1     24u
#define DASH_BTN_SHIFT_L_2     25u
#define DASH_BTN_SHIFT_R_1     26u
#define DASH_BTN_SHIFT_R_2     27u
#define DASH_BTN_AUX_L         28u
#define DASH_BTN_AUX_R         29u
#define DASH_BTN_ENC_LEFT      30u   /* encoder push buttons */
#define DASH_BTN_ENC_MID       31u
#define DASH_BTN_ENC_RIGHT     32u
#define DASH_BTN_COUNT         33u

/* Clutch page -> wheel (0x19B). Implemented by the firmware (Telemetry.cpp) and the simulator. */
void ui_clutch_cmd(uint8_t cmd, uint8_t lever, uint8_t which, uint16_t value);

/* settings page (multiswitch position 7), stored by the firmware in NVS */
#define DASH_LAP_OFF        0u
#define DASH_LAP_BEST       1u   /* banner only for a new best lap */
#define DASH_LAP_EVERY      2u   /* every lap with the gap to the best lap */
typedef struct {
	uint8_t version;       /* DASH_SETTINGS_VERSION */
	uint8_t lap;           /* DASH_LAP_* */
	uint8_t fuel_laps;     /* low fuel warning at this many laps left, 0 = off */
	uint8_t lap_invalid;   /* bool */
	uint8_t position;      /* bool: position gained / lost */
	uint8_t tyre_hot;      /* tyres hotter than this °C, 0 = off */
	uint8_t brake_hot_10;  /* brakes hotter than this x10 °C, 0 = off */
	uint8_t flags;         /* bool */
	uint8_t link;          /* bool: radio / SimHub lost */
	uint8_t banner_s;      /* banner time in s */
	uint8_t brightness;    /* display backlight % */
	uint8_t race_gear_view; /* RACE gear tile, DASH_GEAR_VIEW_* (tap on the tile) */
	uint8_t race_tyre_view; /* RACE tyre tile, DASH_TYRE_VIEW_* (tap on the tile) */
	uint8_t shift_cue;      /* RACE gear tile at the shift point, DASH_SHIFT_* */
	uint8_t reserved[2];
} dash_settings_t;
/* views of the RACE tiles (since 1.11.0; 0 = as before, so stored settings of older versions fit) */
#define DASH_GEAR_VIEW_GEAR    0u
#define DASH_GEAR_VIEW_PEDALS  1u   /* throttle / brake of the last 5 s */
#define DASH_GEAR_VIEW_COUNT   2u
#define DASH_TYRE_VIEW_TYRES   0u
#define DASH_TYRE_VIEW_BRAKES  1u
#define DASH_TYRE_VIEW_PEDALS  2u
#define DASH_TYRE_VIEW_COUNT   3u
/* shift point on the RACE gear tile (rpm_pct >= 97), besides the real LEDs. Values in this order so that
   0 (stored settings of older versions) is the default FRAME */
#define DASH_SHIFT_FRAME       0u   /* blue frame */
#define DASH_SHIFT_BLINK       1u   /* blue frame, tile flashes (as up to 1.9) */
#define DASH_SHIFT_OFF         2u
#define DASH_SHIFT_COUNT       3u
#define DASH_SETTINGS_VERSION 1u

void ui_settings_defaults(dash_settings_t *s);
/* at start: stored values (before or after ui_init) */
void ui_settings_set(const dash_settings_t *s);
const dash_settings_t *ui_settings(void);
/* changed on the settings page since the last call? (the firmware stores them and sets the brightness) */
bool ui_settings_take(dash_settings_t *out);
/* set from outside (UDS, desktop app): like a change on the page, so the firmware stores it and sets the
   brightness via ui_settings_take. Call with the LVGL lock held. */
void ui_settings_update(const dash_settings_t *s);

void ui_init(void);
void ui_update(const dash_data_t *d);

/* Optional: skip the boot animation (e.g. after a software reset) */
void ui_skip_boot(void);

#ifdef __cplusplus
}
#endif

#endif
