/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#define EXAMPLE_LVGL_PORT_TASK_MAX_DELAY_MS 500  //range 2 to 2000
#define EXAMPLE_LVGL_PORT_TASK_MIN_DELAY_MS 5     //range 1 to 100
#define EXAMPLE_LVGL_PORT_TASK_PRIORITY     4
#define EXAMPLE_LVGL_PORT_TASK_STACK_SIZE_KB  6   //KB
#define EXAMPLE_LVGL_PORT_TASK_CORE         -1  //range -1 to 1
#define EXAMPLE_LVGL_PORT_TICK              1   //range 1 to 100

// Confirmed on real hardware (first bring-up): the DPI panel's "frame done" callback
// (on_refresh_done/on_color_trans_done) never fires on this board, so the normal double-buffer/
// tear-avoid path (which waits on it after every flush) hangs forever in lv_refr_now(). Not
// understood yet why - possibly specific to this JD9165 panel/timing or this P4 revision.
// Disabled for now: single buffer, blocking draw, no wait on any hardware callback. Works, proven
// on hardware; may show tearing on large/fast redraws, acceptable for a mostly-static dashboard.
#define EXAMPLE_LVGL_PORT_AVOID_TEAR_ENABLE   0
// needed by lvgl_port_v9.c's single-buffer path when AVOID_TEAR_ENABLE is 0 (normally supplied by
// ESP-IDF Kconfig/sdkconfig - defined directly here since this is a plain PlatformIO/Arduino project)
#define CONFIG_EXAMPLE_LVGL_PORT_BUF_PSRAM 1
#define CONFIG_EXAMPLE_LVGL_PORT_BUF_HEIGHT 100

#ifdef  EXAMPLE_LVGL_PORT_AVOID_TEAR_ENABLE
#define EXAMPLE_LVGL_PORT_AVOID_TEAR_MODE   1   // double buffer, LVGL full-refresh

// the JD9165 panel is native 1024x600 landscape - no rotation, no PPA needed (unlike ADW_Display,
// whose 4.3" panel is portrait and rotated 90 degrees in software)
#define EXAMPLE_LVGL_PORT_ROTATION_DEGREE_ 0
#define EXAMPLE_LVGL_PORT_PPA_ROTATION_ENABLE 0
#endif


#define LCD_H_RES 1024
#define LCD_V_RES 600

// from the vendor schematic (5-Schematic/5_ESP32-P4.png) and esp-display-panel.yaml
#define LCD_RST 27
#define LCD_LED 23   // backlight, PWM via LEDC

#define TP_I2C_SDA 7
#define TP_I2C_SCL 8
#define TP_RST 22
#define TP_INT 21

// This GT911 reports touch coordinates in its own native range, not 0..LCD_H_RES/V_RES - measured
// empirically (first hardware test): raw x/y scaled up by 1024/800 and 600/480 lined up with where
// buttons were actually tapped. 800x480 looks like a factory default this vendor reuses across
// several panel sizes rather than one calibrated for this exact 1024x600 screen.
#define TOUCH_NATIVE_W 800
#define TOUCH_NATIVE_H 480
