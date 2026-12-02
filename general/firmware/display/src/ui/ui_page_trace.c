/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_trace.c - page 8 "PEDAL TRACE": throttle and brake of the last 10 s, both pedals at once shaded,
 * peak of the last brake zone, gear/speed, current pedal values and the analysis of the last brake zone
 * (peak, time to peak, release, overlap = both pedals pressed). Data and analysis: pedal_trace.c (runs in ui.c on every cycle).
 */
#include <stdio.h>
#include "ui_internal.h"
#include "pedal_trace.h"

#define TR_X      16
#define TR_Y      80
#define TR_W      616
#define TR_H      262
#define CH_X      (TR_X + 8)
#define CH_Y      (TR_Y + 12)
#define CH_W      (TR_W - 16)
#define CH_H      (TR_H - 44)
#define FULL_REDRAW_GAP_MS 200u   /* page was hidden this long: draw the whole trace again */

static lv_obj_t *s_page, *s_chart, *s_ovl, *s_footer;
static lv_chart_series_t *s_ser_thr, *s_ser_brk, *s_ser_ovl;
static lv_obj_t *s_peak_dot, *s_peak_lbl;
static lv_obj_t *s_gear, *s_speed, *s_bar_thr, *s_bar_brk, *s_val_thr, *s_val_brk;
static lv_obj_t *s_z_val[4];
static uint32_t s_drawn, s_last_update_ms;
static bool s_drawn_valid;

static lv_obj_t *chart_common(lv_obj_t *parent, lv_chart_type_t type) {
	lv_obj_t *c = lv_chart_create(parent);
	lv_obj_remove_style_all(c);
	lv_obj_set_pos(c, CH_X, CH_Y);
	lv_obj_set_size(c, CH_W, CH_H);
	lv_chart_set_type(c, type);
	lv_chart_set_point_count(c, PT_SAMPLES);
	lv_chart_set_range(c, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
	lv_chart_set_update_mode(c, LV_CHART_UPDATE_MODE_SHIFT);
	lv_chart_set_div_line_count(c, 0, 0);
	lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	return c;
}

static lv_obj_t *small_label(lv_obj_t *parent, lv_color_t c, const char *t, int32_t x, int32_t y) {
	lv_obj_t *l = ui_label(parent, &font_txt_s, c, t);
	lv_obj_set_style_text_letter_space(l, 1, 0);
	lv_obj_set_pos(l, x, y);
	return l;
}

lv_obj_t *ui_page_trace_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);
	lv_obj_t *t = ui_label(s_page, &font_txt_l, C_TEXT, "PEDAL TRACE");
	lv_obj_set_style_text_letter_space(t, 2, 0);
	lv_obj_set_pos(t, 24, 14);
	small_label(s_page, C_GREEN, "THROTTLE", 26, 54);
	small_label(s_page, C_RED, "BRAKE", 112, 54);
	small_label(s_page, C_YELLOW, "BOTH PEDALS", 172, 54);

	/* trace: frame, grid, overlap shading (bars), the two lines */
	lv_obj_t *fr = ui_box(s_page, TR_X, TR_Y, TR_W, TR_H, lv_color_hex(0x0B0E12), 10);
	lv_obj_set_style_border_color(fr, C_LINE, 0);
	lv_obj_set_style_border_width(fr, 1, 0);
	lv_obj_set_style_border_opa(fr, LV_OPA_60, 0);
	for (int k = 0; k <= 4; k++) {
		ui_box(s_page, CH_X, CH_Y + CH_H * k / 4, CH_W, 1, C_TILE_HI, 0);
	}
	for (int k = 0; k <= 10; k++) {
		ui_box(s_page, CH_X + (CH_W - 1) * k / 10, CH_Y, 1, CH_H, lv_color_hex(0x141920), 0);
	}
	s_ovl = chart_common(s_page, LV_CHART_TYPE_BAR);
	lv_obj_set_style_pad_column(s_ovl, 0, 0);
	lv_obj_set_style_pad_column(s_ovl, 0, LV_PART_ITEMS);
	lv_obj_set_style_radius(s_ovl, 0, LV_PART_ITEMS);
	lv_obj_set_style_bg_opa(s_ovl, LV_OPA_20, LV_PART_ITEMS);
	s_ser_ovl = lv_chart_add_series(s_ovl, C_YELLOW, LV_CHART_AXIS_PRIMARY_Y);

	s_chart = chart_common(s_page, LV_CHART_TYPE_LINE);
	lv_obj_set_style_line_width(s_chart, 3, LV_PART_ITEMS);
	lv_obj_set_style_width(s_chart, 0, LV_PART_INDICATOR);
	lv_obj_set_style_height(s_chart, 0, LV_PART_INDICATOR);
	s_ser_thr = lv_chart_add_series(s_chart, C_GREEN, LV_CHART_AXIS_PRIMARY_Y);
	s_ser_brk = lv_chart_add_series(s_chart, C_RED, LV_CHART_AXIS_PRIMARY_Y);
	ui_box(s_page, CH_X + CH_W - 2, CH_Y - 6, 2, CH_H + 12, C_TEXT, 0);   /* "now" */

	s_peak_dot = ui_box(s_page, 0, 0, 12, 12, C_RED, 6);
	s_peak_lbl = ui_label(s_page, &font_txt_m, C_RED, "");
	ui_set_hidden(s_peak_dot, true);
	ui_set_hidden(s_peak_lbl, true);

	small_label(s_page, C_TEXT_MUTED, "-10 S", CH_X, CH_Y + CH_H + 6);
	small_label(s_page, C_TEXT_MUTED, "-5 S", CH_X + CH_W / 2 - 14, CH_Y + CH_H + 6);
	lv_obj_t *now = small_label(s_page, C_TEXT_MUTED, "NOW", 0, CH_Y + CH_H + 6);
	lv_obj_set_x(now, CH_X + CH_W - 34);

	/* gear / speed */
	lv_obj_t *g = ui_tile(s_page, 640, TR_Y, 148, 120);
	small_label(g, C_TEXT_DIM, "GEAR  /  KM/H", 14, 8);
	s_gear = ui_label(g, &font_num_m, C_TEXT, "N");   /* font_num_l has digits only */
	lv_obj_set_pos(s_gear, 14, 48);
	s_speed = ui_label(g, &font_num_m, C_TEXT, "0");
	lv_obj_align(s_speed, LV_ALIGN_TOP_RIGHT, -14, 48);

	/* current pedals */
	lv_obj_t *n = ui_tile(s_page, 640, 210, 148, 132);
	small_label(n, C_TEXT_DIM, "NOW", 14, 8);
	s_bar_thr = ui_vbar(n, 14, 34, 28, 86, C_OFF, C_GREEN);
	s_bar_brk = ui_vbar(n, 52, 34, 28, 86, C_OFF, C_RED);
	s_val_thr = ui_label(n, &font_txt_l, C_GREEN, "0");
	lv_obj_set_pos(s_val_thr, 92, 38);
	s_val_brk = ui_label(n, &font_txt_l, C_RED, "0");
	lv_obj_set_pos(s_val_brk, 92, 80);

	/* last brake zone */
	lv_obj_t *z = ui_tile(s_page, TR_X, 352, UI_W - 2 * TR_X, 68);
	small_label(z, C_TEXT_DIM, "LAST BRAKE ZONE", 16, 6);
	static const char *const names[4] = { "PEAK", "TO PEAK", "RELEASE", "OVERLAP" };
	static const int32_t xs[4] = { 16, 200, 410, 610 };
	for (int i = 0; i < 4; i++) {
		lv_obj_t *nm = ui_label(z, &font_txt_m, C_TEXT, names[i]);
		lv_obj_set_pos(nm, xs[i], 32);
		s_z_val[i] = ui_label(z, &font_txt_l, i == 0 ? C_RED : (i == 3 ? C_YELLOW : C_CYAN), "-");
		lv_obj_align_to(s_z_val[i], nm, LV_ALIGN_OUT_RIGHT_BOTTOM, 10, 4);
	}
	s_footer = ui_ms_footer_create(s_page);
	return s_page;
}

static void push_sample(const pt_t *t, uint16_t i) {
	uint8_t thr = pt_throttle(t, i), brk = pt_brake(t, i);
	lv_chart_set_next_value(s_chart, s_ser_thr, thr);
	lv_chart_set_next_value(s_chart, s_ser_brk, brk);
	lv_chart_set_next_value(s_ovl, s_ser_ovl, (thr >= PT_OVERLAP_ON && brk >= PT_OVERLAP_ON) ? 100 : 0);
}

static void draw_trace(const pt_t *t, uint32_t now) {
	uint16_t cnt = pt_count(t);
	bool full = !s_drawn_valid || now - s_last_update_ms > FULL_REDRAW_GAP_MS || t->total - s_drawn > cnt;
	s_last_update_ms = now;
	if (full) {
		lv_chart_set_all_value(s_chart, s_ser_thr, LV_CHART_POINT_NONE);
		lv_chart_set_all_value(s_chart, s_ser_brk, LV_CHART_POINT_NONE);
		lv_chart_set_all_value(s_ovl, s_ser_ovl, 0);
		for (uint16_t i = 0; i < cnt; i++) {
			push_sample(t, i);
		}
	} else {
		for (uint32_t k = s_drawn; k < t->total; k++) {
			push_sample(t, (uint16_t) (cnt - (t->total - k)));
		}
	}
	if (full || s_drawn != t->total) {
		lv_chart_refresh(s_chart);
		lv_chart_refresh(s_ovl);
	}
	s_drawn = t->total;
	s_drawn_valid = true;
}

static void draw_peak(const pt_t *t) {
	uint8_t peak = 0;
	uint32_t sample = 0;
	if (t->in_zone) {
		peak = t->zone_peak;
		sample = t->zone_peak_sample;
	} else if (t->have_zone) {
		peak = t->zone.peak;
		sample = t->zone.peak_sample;
	}
	uint32_t age = t->total - 1u - sample;
	bool show = peak > 0 && t->total > 0 && age < pt_count(t);
	ui_set_hidden(s_peak_dot, !show);
	ui_set_hidden(s_peak_lbl, !show);
	if (!show) {
		return;
	}
	int32_t x = CH_X + (int32_t) ((CH_W - 1) * (PT_SAMPLES - 1u - age) / (PT_SAMPLES - 1u));
	int32_t y = CH_Y + CH_H - CH_H * peak / 100;
	lv_obj_set_pos(s_peak_dot, x - 6, y - 6);
	ui_set_textf(s_peak_lbl, "%u%%", (unsigned) peak);
	/* label right of the dot, left of it near the right edge */
	int32_t lx = x + 10 + 60 > CH_X + CH_W ? x - 70 : x + 10;
	lv_obj_set_pos(s_peak_lbl, lx, y - 14 < CH_Y ? CH_Y : y - 14);
}

static void fmt_s(char *b, size_t n, uint16_t ms) {
	snprintf(b, n, "%u.%02u S", (unsigned) (ms / 1000u), (unsigned) ((ms % 1000u) / 10u));
}

void ui_page_trace_update(const dash_data_t *d, uint32_t now) {
	const pt_t *t = ui_trace();
	draw_trace(t, now);
	draw_peak(t);

	char buf[16];
	snprintf(buf, sizeof(buf), "%c", ui_gear_char(d->gear));
	ui_set_text(s_gear, buf);
	ui_set_textf(s_speed, "%u", (unsigned) d->speed);
	lv_obj_align(s_speed, LV_ALIGN_TOP_RIGHT, -14, 48);
	lv_bar_set_value(s_bar_thr, d->throttle, LV_ANIM_OFF);
	lv_bar_set_value(s_bar_brk, d->brake, LV_ANIM_OFF);
	ui_set_textf(s_val_thr, "%u", (unsigned) d->throttle);
	ui_set_textf(s_val_brk, "%u", (unsigned) d->brake);

	if (t->have_zone) {
		ui_set_textf(s_z_val[0], "%u%%", (unsigned) t->zone.peak);
		fmt_s(buf, sizeof(buf), t->zone.to_peak_ms);
		ui_set_text(s_z_val[1], buf);
		fmt_s(buf, sizeof(buf), t->zone.release_ms);
		ui_set_text(s_z_val[2], buf);
		fmt_s(buf, sizeof(buf), t->zone.overlap_ms);
		ui_set_text(s_z_val[3], buf);
	} else {
		for (int i = 0; i < 4; i++) {
			ui_set_text(s_z_val[i], "-");
		}
	}
	ui_ms_footer_update(s_footer, d->mode);
}
