/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_minitrace.c - small throttle/brake trace of the last 5 s for tiles of the RACE page (since 1.11.0):
 * gear tile (tap: gear <-> pedals) and tyre tile (tap: tyres -> brakes -> pedals).
 * Below the chart "-5 S ... NOW" and a legend with the current pedals and the brake peak.
 * Data: the pedal history of page 8 (pedal_trace.c, ui_trace()), of which only the newest UI_MT_SAMPLES are shown.
 * Also here: the page dots (which view of a tile is shown).
 */
#include "ui_internal.h"

#define MT_FULL_REDRAW_GAP_MS 200u   /* not drawn for this long (hidden): draw everything again */

static lv_obj_t *mt_label(lv_obj_t *parent, lv_color_t c, const char *t, int32_t x, int32_t y) {
	lv_obj_t *l = ui_label(parent, &font_txt_s, c, t);
	lv_obj_set_pos(l, x, y);
	return l;
}

void ui_minitrace_create(ui_minitrace_t *m, lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h) {
	m->w = w;
	m->h = h;
	m->valid = false;
	m->drawn = 0;
	m->last_ms = 0;
	m->box = ui_box(parent, x, y, w, h + 42, C_BG, 0);
	lv_obj_set_style_bg_opa(m->box, LV_OPA_TRANSP, 0);

	/* grid: one line per second, half travel */
	for (int k = 1; k < 5; k++) {
		ui_box(m->box, (w - 1) * k / 5, 0, 1, h, C_TILE_HI, 0);
	}
	ui_box(m->box, 0, h / 2, w, 1, C_TILE_HI, 0);
	ui_box(m->box, 0, h - 1, w, 1, C_LINE, 0);

	m->chart = lv_chart_create(m->box);
	lv_obj_remove_style_all(m->chart);
	lv_obj_set_pos(m->chart, 0, 0);
	lv_obj_set_size(m->chart, w, h);
	lv_chart_set_type(m->chart, LV_CHART_TYPE_LINE);
	lv_chart_set_point_count(m->chart, UI_MT_SAMPLES);
	lv_chart_set_range(m->chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
	lv_chart_set_update_mode(m->chart, LV_CHART_UPDATE_MODE_SHIFT);
	lv_chart_set_div_line_count(m->chart, 0, 0);
	lv_obj_remove_flag(m->chart, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_style_line_width(m->chart, 2, LV_PART_ITEMS);
	lv_obj_set_style_width(m->chart, 0, LV_PART_INDICATOR);
	lv_obj_set_style_height(m->chart, 0, LV_PART_INDICATOR);
	m->thr = lv_chart_add_series(m->chart, C_GREEN, LV_CHART_AXIS_PRIMARY_Y);
	m->brk = lv_chart_add_series(m->chart, C_RED, LV_CHART_AXIS_PRIMARY_Y);

	lv_obj_t *now = ui_box(m->box, w - 2, 0, 2, h, C_TEXT, 0);   /* "now" */
	lv_obj_set_style_bg_opa(now, LV_OPA_50, 0);
	m->dot = ui_box(m->box, 0, 0, 8, 8, C_TEXT, 4);
	ui_set_hidden(m->dot, true);

	mt_label(m->box, C_TEXT_MUTED, "-5 S", 0, h + 2);
	lv_obj_t *n = ui_label(m->box, &font_txt_s, C_TEXT_MUTED, "NOW");
	lv_obj_align(n, LV_ALIGN_TOP_RIGHT, 0, h + 2);

	m->val_thr = mt_label(m->box, C_GREEN, "THR 0", 2, h + 22);
	m->val_brk = mt_label(m->box, C_RED, "BRK 0", 70, h + 22);
	m->val_peak = mt_label(m->box, C_TEXT_DIM, "PEAK -", 130, h + 22);
}

static void push_sample(ui_minitrace_t *m, const pt_t *t, uint16_t i) {
	lv_chart_set_next_value(m->chart, m->thr, pt_throttle(t, i));
	lv_chart_set_next_value(m->chart, m->brk, pt_brake(t, i));
}

void ui_minitrace_update(ui_minitrace_t *m, const pt_t *t, const dash_data_t *d, uint32_t now) {
	uint16_t cnt = pt_count(t);
	uint16_t shown = cnt < UI_MT_SAMPLES ? cnt : UI_MT_SAMPLES;
	bool full = !m->valid || now - m->last_ms > MT_FULL_REDRAW_GAP_MS || t->total - m->drawn > shown;
	m->last_ms = now;
	if (full) {
		lv_chart_set_all_value(m->chart, m->thr, LV_CHART_POINT_NONE);
		lv_chart_set_all_value(m->chart, m->brk, LV_CHART_POINT_NONE);
		for (uint16_t i = (uint16_t) (cnt - shown); i < cnt; i++) {
			push_sample(m, t, i);
		}
	} else {
		for (uint32_t k = m->drawn; k < t->total; k++) {
			push_sample(m, t, (uint16_t) (cnt - (t->total - k)));
		}
	}
	if (full || m->drawn != t->total) {
		lv_chart_refresh(m->chart);
	}
	m->drawn = t->total;
	m->valid = true;

	/* brake peak: dot in the chart and value in the legend */
	uint8_t peak = 0;
	uint32_t age = 0;
	bool show = pt_peak(t, &peak, &age) && age < UI_MT_SAMPLES;
	ui_set_hidden(m->dot, !show);
	if (show) {
		int32_t x = (int32_t) ((m->w - 1) * (UI_MT_SAMPLES - 1u - age) / (UI_MT_SAMPLES - 1u));
		int32_t y = m->h - 1 - (m->h - 2) * peak / 100;
		lv_obj_set_pos(m->dot, x - 4, y - 4);
		ui_set_textf(m->val_peak, "PEAK %u%%", (unsigned) peak);
	} else {
		ui_set_text(m->val_peak, "PEAK -");
	}
	ui_set_textf(m->val_thr, "THR %u", (unsigned) (d->throttle > 100 ? 100 : d->throttle));
	ui_set_textf(m->val_brk, "BRK %u", (unsigned) (d->brake > 100 ? 100 : d->brake));
}

void ui_minitrace_hidden(ui_minitrace_t *m) {
	m->valid = false;   /* next time shown: draw everything */
}

/* ---------------------------------------------------------------- page dots */
#define DOT_D   8
#define DOT_GAP 6

lv_obj_t *ui_dots_create(lv_obj_t *parent, int n) {
	lv_obj_t *c = ui_box(parent, 0, 0, n * DOT_D + (n - 1) * DOT_GAP, DOT_D, C_BG, 0);
	lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
	for (int i = 0; i < n; i++) {
		ui_box(c, i * (DOT_D + DOT_GAP), 0, DOT_D, DOT_D, C_TEXT_MUTED, DOT_D / 2);
	}
	return c;
}

void ui_dots_set(lv_obj_t *dots, int active) {
	uint32_t n = lv_obj_get_child_count(dots);
	for (uint32_t i = 0; i < n; i++) {
		ui_set_bg(lv_obj_get_child(dots, (int32_t) i), (int) i == active ? C_TEXT : C_TEXT_MUTED);
	}
}
