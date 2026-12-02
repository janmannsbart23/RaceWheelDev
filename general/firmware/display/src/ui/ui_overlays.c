/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_overlays.c - overlays above both pages
 *
 *   Popup:       TC / ABS / BB / MAP / bite point changed -> large card for 1.5 s
 *   Pit lane:    in the pit lane a card replaces the centre (speed, limiter on/off)
 *   Waiting:     no telemetry -> dimmed, status CAN / radio / SimHub
 */
#include "ui_internal.h"

#define POPUP_SHOW_MS       1500
#define NO_DATA_DELAY_MS    1500

/* Popup */
static lv_obj_t *s_pop, *s_pop_head, *s_pop_name, *s_pop_val;
static uint32_t s_pop_until;
static bool s_prev_valid;
static bool s_prev_telemetry;
static uint8_t s_prev[5];

/* pit lane */
static lv_obj_t *s_pit, *s_pit_speed, *s_pit_state, *s_pit_state_txt;

/* waiting */
static lv_obj_t *s_wait, *s_wait_dot[3], *s_wait_txt[3];
static uint32_t s_no_data_since;
static bool s_wait_shown;
static bool s_had_data;

static void anim_scale_cb(void *obj, int32_t v) {
	lv_obj_set_style_transform_scale((lv_obj_t *) obj, v, 0);
}

#define PIT_H 408
#define POP_W 340
#define POP_H 260

/* Put popup and pit card on the centre of the respective page (gear box, ring, arc) */
void ui_overlays_set_focus(const ui_focus_t *f) {
	int32_t px = UI_MID_X, py = UI_TOP, pw = UI_MID_W, ph = PIT_H;
	int32_t cx = UI_W / 2, cy = UI_H / 2 + 10;
	if (f && f->pit_w > 0) {
		px = f->pit_x; py = f->pit_y; pw = f->pit_w; ph = f->pit_h;
	}
	if (f && f->pop_cy > 0) {
		cx = f->pop_cx; cy = f->pop_cy;
	}
	lv_obj_set_pos(s_pit, px, py);
	lv_obj_set_size(s_pit, pw, ph);
	lv_obj_set_pos(s_pit_state, 16, ph - 16 - 70);
	lv_obj_set_width(s_pit_state, pw - 32);
	lv_obj_set_pos(s_pop, cx - POP_W / 2, cy - POP_H / 2);
}

void ui_overlays_create(lv_obj_t *scr) {
	/* ---- pit lane (centre) */
	s_pit = ui_box(scr, UI_MID_X, UI_TOP, UI_MID_W, PIT_H, C_PIT, 14);
	lv_obj_set_style_bg_grad_color(s_pit, lv_color_hex(0x7A0656), 0);
	lv_obj_set_style_bg_grad_dir(s_pit, LV_GRAD_DIR_VER, 0);
	lv_obj_t *t = ui_label(s_pit, &font_txt_l, C_TEXT, "PIT LANE");
	lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 18);
	s_pit_speed = ui_label(s_pit, &font_num_xl, C_TEXT, "0");
	lv_obj_align(s_pit_speed, LV_ALIGN_CENTER, 0, -30);
	t = ui_label(s_pit, &font_txt_m, lv_color_hex(0xFFC6EA), "KM/H");
	lv_obj_align(t, LV_ALIGN_CENTER, 0, 38);
	s_pit_state = ui_box(s_pit, 16, PIT_H - 16 - 70, UI_MID_W - 32, 70, C_TEXT, 12);
	s_pit_state_txt = ui_label(s_pit_state, &font_txt_l, C_PIT, "LIMITER ON");
	lv_obj_center(s_pit_state_txt);
	lv_obj_add_flag(s_pit, LV_OBJ_FLAG_HIDDEN);

	/* ---- Popup */
	s_pop = ui_box(scr, (UI_W - POP_W) / 2, (UI_H - POP_H) / 2 + 10, POP_W, POP_H, lv_color_hex(0x0D1014), 18);
	lv_obj_set_style_border_width(s_pop, 3, 0);
	lv_obj_set_style_border_color(s_pop, C_BLUE, 0);
	lv_obj_set_style_shadow_width(s_pop, 40, 0);
	lv_obj_set_style_shadow_color(s_pop, lv_color_black(), 0);
	lv_obj_set_style_shadow_opa(s_pop, LV_OPA_80, 0);
	lv_obj_set_style_transform_pivot_x(s_pop, 170, 0);
	lv_obj_set_style_transform_pivot_y(s_pop, 130, 0);
	lv_obj_set_style_clip_corner(s_pop, true, 0);
	s_pop_head = ui_box(s_pop, 0, 0, 340, 54, C_BLUE, 0);
	s_pop_name = ui_label(s_pop_head, &font_txt_l, C_BG, "TC");
	lv_obj_center(s_pop_name);
	s_pop_val = ui_label(s_pop, &font_popup, C_TEXT, "0");
	lv_obj_align(s_pop_val, LV_ALIGN_CENTER, 0, 26);
	lv_obj_add_flag(s_pop, LV_OBJ_FLAG_HIDDEN);

	/* ---- waiting for data */
	s_wait = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(s_wait, LV_OPA_80, 0);
	lv_obj_t *card = ui_box(s_wait, (UI_W - 440) / 2, (UI_H - 270) / 2, 440, 270, lv_color_hex(0x10141A), 18);
	lv_obj_set_style_border_width(card, 1, 0);
	lv_obj_set_style_border_color(card, C_LINE, 0);
	lv_obj_t *sp = lv_spinner_create(card);
	lv_obj_set_size(sp, 34, 34);
	lv_obj_set_pos(sp, 24, 22);
	lv_spinner_set_anim_params(sp, 1000, 240);
	lv_obj_set_style_arc_width(sp, 5, LV_PART_MAIN);
	lv_obj_set_style_arc_color(sp, C_OFF, LV_PART_MAIN);
	lv_obj_set_style_arc_width(sp, 5, LV_PART_INDICATOR);
	lv_obj_set_style_arc_color(sp, C_BLUE, LV_PART_INDICATOR);
	t = ui_label(card, &font_txt_l, C_TEXT, "WAITING FOR DATA");
	lv_obj_set_pos(t, 74, 20);
	static const char *const rows[3] = { "WHEEL CAN", "DONGLE LINK", "SIMHUB TELEMETRY" };
	for (int i = 0; i < 3; i++) {
		int32_t y = 86 + i * 58;
		lv_obj_t *row = ui_box(card, 20, y, 400, 48, C_TILE, 10);
		s_wait_dot[i] = ui_box(row, 16, 16, 16, 16, C_RED, 8);
		lv_obj_t *l = ui_label(row, &font_txt_m, C_TEXT, rows[i]);
		lv_obj_align(l, LV_ALIGN_LEFT_MID, 48, 0);
		s_wait_txt[i] = ui_label(row, &font_txt_m, C_TEXT_DIM, "--");
		lv_obj_align(s_wait_txt[i], LV_ALIGN_RIGHT_MID, -16, 0);
	}
	lv_obj_add_flag(s_wait, LV_OBJ_FLAG_HIDDEN);
}

/* ---------------------------------------------------------------- Popup */
static void popup_show(const char *name, uint8_t value, lv_color_t accent, uint32_t now) {
	ui_set_text(s_pop_name, name);
	ui_set_textf(s_pop_val, "%u", (unsigned) value);
	ui_set_bg(s_pop_head, accent);
	lv_obj_set_style_border_color(s_pop, accent, 0);
	bool was_hidden = lv_obj_has_flag(s_pop, LV_OBJ_FLAG_HIDDEN);
	ui_fade(s_pop, true, 120, 0);
	if (was_hidden) {
		lv_anim_t a;
		lv_anim_init(&a);
		lv_anim_set_var(&a, s_pop);
		lv_anim_set_exec_cb(&a, anim_scale_cb);
		lv_anim_set_values(&a, 190, 256);
		lv_anim_set_duration(&a, 220);
		lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
		lv_anim_start(&a);
	}
	s_pop_until = now + POPUP_SHOW_MS;
}

void ui_overlays_reset_popup(const dash_data_t *d) {
	s_prev[0] = d->tc;
	s_prev[1] = d->abs;
	s_prev[2] = d->bbal;
	s_prev[3] = d->map;
	s_prev[4] = d->bitepoint;
	s_prev_valid = true;
}

static void popup_check(const dash_data_t *d, uint32_t now) {
	static const char *const names[5] = { "TRACTION CONTROL", "ABS", "BRAKE BIAS", "ENGINE MAP", "BITE POINT" };
	const lv_color_t acc[5] = { C_ACC_TC, C_ACC_ABS, C_ACC_BB, C_ACC_MAP, C_ACC_BITE };
	const uint8_t cur[5] = { d->tc, d->abs, d->bbal, d->map, d->bitepoint };
	/* without telemetry (and on the first packet) just remember, otherwise every popup opens on connect */
	if (!s_prev_valid || !d->telemetry_ok || !s_prev_telemetry) {
		s_prev_telemetry = d->telemetry_ok;
		ui_overlays_reset_popup(d);
		return;
	}
	for (int i = 0; i < 5; i++) {
		if (cur[i] != s_prev[i]) {
			s_prev[i] = cur[i];
			popup_show(names[i], cur[i], acc[i], now);
		}
	}
	if (!lv_obj_has_flag(s_pop, LV_OBJ_FLAG_HIDDEN) && (int32_t) (now - s_pop_until) > 0) {
		ui_fade(s_pop, false, 250, 0);
	}
}

/* ---------------------------------------------------------------- Pit lane */
static void pit_update(const dash_data_t *d, uint32_t now) {
	if (d->in_pit && lv_obj_has_flag(s_pit, LV_OBJ_FLAG_HIDDEN)) {
		ui_fade(s_pit, true, 200, 0);
	} else if (!d->in_pit) {
		ui_fade(s_pit, false, 300, 0);
	}
	if (!d->in_pit) {
		return;
	}
	ui_set_textf(s_pit_speed, "%u", (unsigned) d->speed);
	if (d->limiter) {
		ui_set_text(s_pit_state_txt, "LIMITER ON");
		ui_set_bg(s_pit_state, C_TEXT);
		ui_set_text_color(s_pit_state_txt, C_PIT);
	} else {
		bool b = (now / 250u) & 1u;
		ui_set_text(s_pit_state_txt, "LIMITER OFF");
		ui_set_bg(s_pit_state, b ? C_RED : C_TEXT);
		ui_set_text_color(s_pit_state_txt, b ? C_TEXT : C_RED);
	}
}

/* ---------------------------------------------------------------- Waiting for data */
static void wait_row(int i, bool ok, bool pending) {
	ui_set_bg(s_wait_dot[i], ok ? C_GREEN : (pending ? C_YELLOW : C_RED));
	ui_set_text(s_wait_txt[i], ok ? "OK" : (pending ? "WAITING" : "NO SIGNAL"));
	ui_set_text_color(s_wait_txt[i], ok ? C_GREEN : C_TEXT_DIM);
}

static void wait_update(const dash_data_t *d, uint32_t now) {
	if (d->telemetry_ok) {
		s_no_data_since = 0;
		s_had_data = true;
		if (s_wait_shown) {
			s_wait_shown = false;
			ui_fade(s_wait, false, 350, 0);
		}
		return;
	}
	if (s_no_data_since == 0) {
		/* show immediately right after start, later only after NO_DATA_DELAY_MS */
		s_no_data_since = s_had_data ? (now ? now : 1) : now - NO_DATA_DELAY_MS;
	}
	if (!s_wait_shown && now - s_no_data_since >= NO_DATA_DELAY_MS) {
		s_wait_shown = true;
		ui_fade(s_wait, true, 300, 0);
	}
	wait_row(0, d->can_ok, false);
	wait_row(1, d->link_ok, d->can_ok);
	wait_row(2, d->telemetry_ok, d->link_ok);
}

void ui_overlays_update(const dash_data_t *d, uint32_t now, bool live, bool page_overlays) {
	if (page_overlays) {
		pit_update(d, now);
	} else {
		ui_fade(s_pit, false, 150, 0);
	}
	if (live && page_overlays) {
		popup_check(d, now);
	} else {
		ui_overlays_reset_popup(d);
		if (!lv_obj_has_flag(s_pop, LV_OBJ_FLAG_HIDDEN)) {
			ui_fade(s_pop, false, 150, 0);
		}
	}
	if (live) {
		wait_update(d, now);
	}
}
