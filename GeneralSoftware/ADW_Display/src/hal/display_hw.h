/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * display_hw.h - set up display/touch of the ESP32-P4 (display_hw.c)
 */
#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Start display, touch and LVGL port. Then: lvgl_port_lock() / ui_init() / lvgl_port_unlock(),
 * the backlight is still off (display_set_brightness). */
esp_err_t display_hw_init(void);

/* Backlight off right away (GPIO low), first thing at startup: until the ST7701 is initialised it shows
 * white, and the backlight input is not driven before that. */
void display_backlight_off(void);

/* 0..100 % */
esp_err_t display_set_brightness(int brightness_percent);

#ifdef __cplusplus
}
#endif
