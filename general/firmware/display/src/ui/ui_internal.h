/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_internal.h - shared colours, fonts and helpers of the dashboard GUI (only within src/ui)
 */
#ifndef ADW_UI_INTERNAL_H
#define ADW_UI_INTERNAL_H

#include "lvgl.h"
#include "ui.h"
#include "sector_delta.h"
#include "pedal_trace.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- Raster (800x480) */
#define UI_W            800
#define UI_H            480
#define UI_M            12      /* Rand */
#define UI_GAP          8
#define UI_TOP          60      /* below the top strip (RACE: info strip, y 12..52) */
#define UI_COL_W        250     /* left / right column */
#define UI_MID_X        (UI_M + UI_COL_W + 12)          /* 274 */
#define UI_MID_W        (UI_W - 2 * UI_MID_X)           /* 252 */
#define UI_RIGHT_X      (UI_W - UI_M - UI_COL_W)        /* 538 */

/* ---------------------------------------------------------------- Colours */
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
#define C_PIT           lv_color_hex(0xE0109A)
#define C_CYAN          lv_color_hex(0x22C7E0)

/* Accent colours of the settings (as in the old dashboard: TC blue, ABS green, BB yellow, MAP red) */
#define C_ACC_TC        C_BLUE
#define C_ACC_ABS       C_GREEN
#define C_ACC_BB        C_YELLOW
#define C_ACC_MAP       C_RED
#define C_ACC_BITE      C_CYAN

/* ---------------------------------------------------------------- Fonts (Barlow Condensed, tools/gen_fonts.sh) */
LV_FONT_DECLARE(font_gear);     /* 250 px, gear characters only */
LV_FONT_DECLARE(font_popup);    /* 150 px, digits */
LV_FONT_DECLARE(font_num_xl);   /* 96 px, digits */
LV_FONT_DECLARE(font_num_l);    /* 64 px, digits */
LV_FONT_DECLARE(font_num_m);    /* 44 px, ASCII */
LV_FONT_DECLARE(font_txt_l);    /* 32 px */
LV_FONT_DECLARE(font_txt_m);    /* 22 px */
LV_FONT_DECLARE(font_txt_s);    /* 16 px */

/* Style pages (tools/gen_fonts.sh): B Titillium Web, F Orbitron/Rajdhani, H IBM Plex Sans Condensed,
 * L Saira Condensed; A uses the Barlow fonts above */
LV_FONT_DECLARE(font_b_gear);   LV_FONT_DECLARE(font_b_num54); LV_FONT_DECLARE(font_b_num40);
LV_FONT_DECLARE(font_b_txt30);  LV_FONT_DECLARE(font_b_txt20);
LV_FONT_DECLARE(font_f_gear);   LV_FONT_DECLARE(font_f_num48); LV_FONT_DECLARE(font_f_num32);
LV_FONT_DECLARE(font_f_txt38);  LV_FONT_DECLARE(font_f_txt15);
LV_FONT_DECLARE(font_h_gear);   LV_FONT_DECLARE(font_h_34);    LV_FONT_DECLARE(font_h_24);
LV_FONT_DECLARE(font_h_14);
LV_FONT_DECLARE(font_l_big);    LV_FONT_DECLARE(font_l_num52); LV_FONT_DECLARE(font_l_num30);
LV_FONT_DECLARE(font_l_txt24);  LV_FONT_DECLARE(font_l_txt18);

LV_IMAGE_DECLARE(logo_jl);
LV_IMAGE_DECLARE(glow_boot);

/* ---------------------------------------------------------------- Helpers (ui_widgets.c) */
lv_obj_t *ui_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, int32_t radius);
lv_obj_t *ui_tile(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);
/* set text only if it changed (saves redrawing) */
void ui_set_text(lv_obj_t *label, const char *text);
void ui_set_textf(lv_obj_t *label, const char *fmt, ...);
void ui_set_hidden(lv_obj_t *obj, bool hidden);
void ui_set_bg(lv_obj_t *obj, lv_color_t c);
void ui_set_text_color(lv_obj_t *obj, lv_color_t c);
void ui_fmt_laptime(char *buf, size_t len, uint32_t ms);
void ui_fade(lv_obj_t *obj, bool in, uint32_t time_ms, uint32_t delay_ms);
/* tile slides in during the system check (opacity + offset) */
void ui_intro(lv_obj_t *obj, uint32_t delay_ms);
const char *ui_mode_name(uint8_t mode, int part);   /* part 0 = both, 1 = left, 2 = right */
const char *ui_mode_short(uint8_t mode);            /* "TC / ABS", "PAGE", "SETTINGS" ... */

/* ---------------------------------------------------------------- Building blocks */
/* gear tile of the RACE page (ui_common.c), flag frame for all new pages */
void ui_common_create(lv_obj_t *parent);
void ui_common_update(const dash_data_t *d, uint32_t now);
void ui_common_intro(uint32_t delay_ms);
void ui_frame_create(lv_obj_t *scr);
void ui_frame_update(const dash_data_t *d, uint32_t now, bool enabled);

/* Pages: create builds the page as a child of the dashboard screen, update sets the values */
typedef lv_obj_t *(*ui_page_create_fn)(lv_obj_t *scr);
typedef void (*ui_page_update_fn)(const dash_data_t *d, uint32_t now);

lv_obj_t *ui_orig_main_create(lv_obj_t *scr);       /* Original MainScreen (SquareLine, orig/) */
void ui_orig_main_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_orig_second_create(lv_obj_t *scr);     /* Original SecondScreen */
void ui_orig_second_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_race_create(lv_obj_t *scr);            /* RACE (ui_race.c) */
void ui_race_update(const dash_data_t *d, uint32_t now);
void ui_race_intro(uint32_t delay_ms);
lv_obj_t *ui_page_a_create(lv_obj_t *scr);          /* A Rundinstrument */
void ui_page_a_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_page_f1_create(lv_obj_t *scr);         /* F1 2026 (replaces B formula wheel) */
void ui_page_f1_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_page_f_create(lv_obj_t *scr);          /* F night race / neon */
void ui_page_f_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_page_h_create(lv_obj_t *scr);          /* H endurance / strategy */
void ui_page_h_update(const dash_data_t *d, uint32_t now);
void ui_page_h_track(const dash_data_t *d, uint32_t now);   /* lap list, consumption, stint: always */
const sector_delta_t *ui_sectors(void);                        /* sector deltas, always tracked (ui.c) */

/* sector bar S1..S3 (ui_sectorbar.c) */
typedef struct {
	const lv_font_t *font_name, *font_val;
	int32_t radius;
	int32_t val_dy;                  /* fine alignment of the number */
	uint32_t best, faster, slower;   /* Ergebnisfarben */
	uint32_t empty_bg, old_bg, dim_text;
} ui_sectorbar_style_t;
typedef struct {
	const ui_sectorbar_style_t *st;
	lv_obj_t *box[SECTOR_MAX], *name[SECTOR_MAX], *val[SECTOR_MAX];
} ui_sectorbar_t;
void ui_sectorbar_create(ui_sectorbar_t *b, lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                         int32_t gap, const ui_sectorbar_style_t *st);
bool ui_sectorbar_update(ui_sectorbar_t *b, bool hide);    /* true = bar visible */
lv_obj_t *ui_page_l_create(lv_obj_t *scr);          /* L delta traffic light */
void ui_page_l_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_page_clutch_create(lv_obj_t *scr);     /* clutch setup (ui_page_clutch.c) */
void ui_page_clutch_update(const dash_data_t *d, uint32_t now);
void ui_page_clutch_track(const dash_data_t *d, uint32_t now, bool active);   /* every cycle */
lv_obj_t *ui_page_trace_create(lv_obj_t *scr);      /* page 8 pedal trace (ui_page_trace.c) */
void ui_page_trace_update(const dash_data_t *d, uint32_t now);
const pt_t *ui_trace(void);                         /* pedal history, always tracked (ui.c) */
/* small 5 s pedal trace for tiles of the RACE page (ui_minitrace.c): chart w x h at x/y, below it
   "-5 S ... NOW" and the legend THR / BRK / PEAK (together h + 42 high) */
#define UI_MT_SAMPLES 100u   /* 5 s at the 50 ms cycle of 0x205 */
typedef struct {
	lv_obj_t *box, *chart, *dot, *val_thr, *val_brk, *val_peak;
	lv_chart_series_t *thr, *brk;
	int32_t w, h;
	uint32_t drawn, last_ms;
	bool valid;
} ui_minitrace_t;
void ui_minitrace_create(ui_minitrace_t *m, lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);
void ui_minitrace_update(ui_minitrace_t *m, const pt_t *t, const dash_data_t *d, uint32_t now);   /* while shown */
void ui_minitrace_hidden(ui_minitrace_t *m);
/* page dots: which view of a tile is shown (container n x 8 px, place it with lv_obj_set_pos) */
lv_obj_t *ui_dots_create(lv_obj_t *parent, int n);
void ui_dots_set(lv_obj_t *dots, int active);
lv_obj_t *ui_page_settings_create(lv_obj_t *scr);   /* settings with the tabs INFO and TEST (ui_page_settings.c) */
void ui_page_settings_update(const dash_data_t *d, uint32_t now);
void ui_page_settings_track(const dash_data_t *d, uint32_t now, bool active);   /* every cycle */
lv_obj_t *ui_page_info_create(lv_obj_t *parent);    /* tab INFO (ui_page_info.c), container below the header */
void ui_page_info_update(const dash_data_t *d, uint32_t now);
lv_obj_t *ui_page_test_create(lv_obj_t *parent);    /* tab TEST (ui_page_test.c) */
void ui_page_test_update(const dash_data_t *d, uint32_t now);
void ui_page_test_reset(const dash_data_t *d);       /* tab opened: encoder counters start at 0 */
/* pill at the bottom of the setup pages (RACE-page style): current multiswitch position */
lv_obj_t *ui_ms_footer_create(lv_obj_t *parent);
void ui_ms_footer_update(lv_obj_t *footer, uint8_t mode);
/* notification banner at the top (ui_notify.c, logic notify.c) */
void ui_notify_create(lv_obj_t *scr);
void ui_notify_update(const dash_data_t *d, uint32_t now, bool allowed);
void ui_notify_preview(int kind);   /* nt_kind_t, shown also on the settings page */

/* shared helpers of the style pages */
char ui_gear_char(char g);
void ui_fmt_delta(char *buf, size_t len, int32_t ms, int decimals);   /* "+0.234" / "-0.23" / "0.000" */
lv_obj_t *ui_vbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg);
lv_obj_t *ui_hbar(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t bg, lv_color_t fg);

/* Overlays: settings popup, pit lane, waiting for data (ui_overlays.c).
 * page_overlays = false on the original pages (they have their own popups/pit display) */
void ui_overlays_create(lv_obj_t *scr);
/* centre for popup and pit card per page; 0 = default (pit card centre column, popup screen centre) */
typedef struct {
	int16_t pit_x, pit_y, pit_w, pit_h;
	int16_t pop_cx, pop_cy;
} ui_focus_t;
void ui_overlays_set_focus(const ui_focus_t *f);
void ui_overlays_update(const dash_data_t *d, uint32_t now, bool live, bool page_overlays);
void ui_overlays_reset_popup(const dash_data_t *d);

/* firmware update screen (ui_fwupdate.c), own screen while dash_data_t.upd_phase != IDLE */
lv_obj_t *ui_fwupdate_create(void);
void ui_fwupdate_update(const dash_data_t *d, uint32_t now);

/* splash screen (ui_boot.c) */
lv_obj_t *ui_boot_create(void);
void ui_boot_start(void);
bool ui_boot_done(uint32_t elapsed_ms);

#ifdef __cplusplus
}
#endif

#endif
