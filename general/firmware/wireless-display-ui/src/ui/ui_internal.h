/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_internal.h - colours, fonts and small widget helpers shared within src/ui.
 * Trimmed down from ADW_Display's ui_internal.h: only what ui_boot.c/ui_widgets.c need (this
 * project does not have ADW's pages/telemetry yet - add back what later pages need).
 */
#ifndef WDW_UI_INTERNAL_H
#define WDW_UI_INTERNAL_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- Raster (this board: 1024x600) */
#define UI_W 1024
#define UI_H 600

/* ---------------------------------------------------------------- Colours (ADW_Display palette) */
#define C_BG            lv_color_hex(0x07090C)
#define C_TILE          lv_color_hex(0x13171D)
#define C_TILE_HI       lv_color_hex(0x1C222A)
#define C_LINE          lv_color_hex(0x2A313B)
#define C_TEXT          lv_color_hex(0xF2F4F7)
#define C_TEXT_DIM      lv_color_hex(0x8A94A3)
#define C_TEXT_MUTED    lv_color_hex(0x4D5664)
#define C_OFF           lv_color_hex(0x1A1F26)

#define C_GREEN         lv_color_hex(0x22D36B)
#define C_YELLOW        lv_color_hex(0xFFC400)
#define C_RED           lv_color_hex(0xFF3B30)
#define C_BLUE          lv_color_hex(0x2F7BFF)
#define C_PURPLE        lv_color_hex(0xB45CFF)
#define C_ORANGE        lv_color_hex(0xFF8A00)
#define C_CYAN          lv_color_hex(0x22C7E0)

/* Accent colours while a system is actively intervening (as in ADW_Display: TC blue, ABS green) */
#define C_ACC_TC        C_BLUE
#define C_ACC_ABS       C_GREEN

/* ---------------------------------------------------------------- Fonts (Barlow Condensed) used by ui_boot.c */
LV_FONT_DECLARE(font_txt_l);    /* 32 px */
LV_FONT_DECLARE(font_txt_s);    /* 16 px */

LV_IMAGE_DECLARE(logo_jl);
LV_IMAGE_DECLARE(glow_boot);

/* ---------------------------------------------------------------- Helpers (ui_widgets.c) */
lv_obj_t *ui_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, int32_t radius);
lv_obj_t *ui_tile(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);
void ui_set_text(lv_obj_t *label, const char *text);
void ui_set_textf(lv_obj_t *label, const char *fmt, ...);
void ui_set_hidden(lv_obj_t *obj, bool hidden);
void ui_set_bg(lv_obj_t *obj, lv_color_t c);
void ui_set_text_color(lv_obj_t *obj, lv_color_t c);
void ui_fmt_laptime(char *buf, size_t len, uint32_t ms);
void ui_fade(lv_obj_t *obj, bool in, uint32_t time_ms, uint32_t delay_ms);
void ui_intro(lv_obj_t *obj, uint32_t delay_ms);
const char *ui_mode_name(uint8_t mode, int part);
char ui_gear_char(char g);
void ui_fmt_delta(char *buf, size_t len, int32_t ms, int decimals);
lv_obj_t *ui_vbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg);
lv_obj_t *ui_hbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg);

/* splash screen (ui_boot.c) */
lv_obj_t *ui_boot_create(void);
void ui_boot_start(void);
bool ui_boot_done(uint32_t elapsed_ms);

#ifdef __cplusplus
}
#endif

#endif
