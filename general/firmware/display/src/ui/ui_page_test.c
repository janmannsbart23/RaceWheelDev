/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_test.c - tab TEST of the settings position: every input of the wheel lights up while it is used.
 *   buttons, joysticks, shift paddles, AUX   0x19D (STM32 AdvancedDisplayWheel 1.2.2 / clutch 1.4.2 and later)
 *   encoders and their push buttons          0x200 (steps since the tab was opened)
 *   clutch levers                            0x199
 * The layout is schematic: groups by function, not the exact position on the wheel.
 * The last events are listed at the bottom.
 */
#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

#define BTN_W   64
#define BTN_H   36
#define SH_W    92
#define JC_W    50
#define JC_H    32
#define ENC_R   30
#define ENC_Y   262
#define HIGHLIGHT_MS 350u

static lv_obj_t *s_cont;
static lv_obj_t *s_btn[DASH_BTN_COUNT];      /* NULL = not shown (encoder A/B lines) */
static lv_obj_t *s_rot[2];                   /* joystick encoder turned */
static lv_obj_t *s_enc[7], *s_enc_val[7];    /* [5] = multiswitch */
static lv_obj_t *s_ev[2], *s_cl_bar[2], *s_cl_val[2], *s_cl_tile, *s_cl_none;
static int16_t s_ref[7];
static uint32_t s_enc_ms[7], s_rot_ms[2];
static uint64_t s_prev_btn;
static uint8_t s_prev_push, s_prev_mode;
static int16_t s_prev_sum[7];
static bool s_prev_valid;
static char s_events[2][40];

static const char *const BTN_NAME[DASH_BTN_COUNT] = {
	"B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9", "B10",
	"JOY L UP", "JOY L LEFT", "JOY L DOWN", "JOY L RIGHT", "JOY L PUSH", "JOY L ROT", "JOY L ROT",
	"JOY R UP", "JOY R LEFT", "JOY R DOWN", "JOY R RIGHT", "JOY R PUSH", "JOY R ROT", "JOY R ROT",
	"SHIFT L1", "SHIFT L2", "SHIFT R1", "SHIFT R2", "AUX L", "AUX R",
	"LEFT PUSH", "MULTI PUSH", "RIGHT PUSH",
};
static const char *const ENC_NAME[7] = { "TOP L", "TOP R", "SIDE L", "SIDE R", "LEFT", "MULTI", "RIGHT" };

static lv_obj_t *key(int32_t x, int32_t y, int32_t w, int32_t h, const char *t) {
	lv_obj_t *o = ui_box(s_cont, x, y, w, h, C_TILE_HI, 10);
	lv_obj_t *l = ui_label(o, &font_txt_m, C_TEXT_DIM, t);
	lv_obj_center(l);
	return o;
}

static void joystick(int base, int32_t cx, int32_t cy, const char *name, int rot) {
	/* A up, B left, C down, D right, push in the middle */
	s_btn[base + 0] = key(cx - JC_W / 2, cy - 56, JC_W, JC_H, "UP");
	s_btn[base + 1] = key(cx - JC_W / 2 - 56, cy - JC_H / 2, JC_W, JC_H, "LEFT");
	s_btn[base + 2] = key(cx - JC_W / 2, cy + 24, JC_W, JC_H, "DOWN");
	s_btn[base + 3] = key(cx - JC_W / 2 + 56, cy - JC_H / 2, JC_W, JC_H, "RIGHT");
	s_btn[base + 4] = key(cx - JC_W / 2, cy - JC_H / 2, JC_W, JC_H, "");
	lv_obj_set_style_radius(s_btn[base + 4], JC_H / 2, 0);
	s_rot[rot] = key(cx + 31, cy + 24, JC_W, JC_H, "ROT");
	lv_obj_t *l = ui_label(s_cont, &font_txt_s, C_TEXT_DIM, name);
	lv_obj_set_style_text_letter_space(l, 1, 0);
	lv_obj_set_width(l, 160);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(l, cx - 80, cy + 62);
}

static void encoder(int i, int32_t cx, int32_t cy, int32_t r) {
	s_enc[i] = ui_box(s_cont, cx - r, cy - r, 2 * r, 2 * r, C_TILE, r);
	lv_obj_set_style_border_width(s_enc[i], 4, 0);
	lv_obj_set_style_border_color(s_enc[i], C_LINE, 0);
	s_enc_val[i] = ui_label(s_enc[i], i == 5 ? &font_num_m : &font_txt_l, C_TEXT, "0");
	lv_obj_center(s_enc_val[i]);
	lv_obj_t *l = ui_label(s_cont, &font_txt_s, C_TEXT_DIM, ENC_NAME[i]);
	lv_obj_set_style_text_letter_space(l, 1, 0);
	lv_obj_set_width(l, 120);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(l, cx - 60, cy + r + 4);
}

lv_obj_t *ui_page_test_create(lv_obj_t *parent) {
	s_cont = ui_box(parent, 0, 62, UI_W, 362, C_BG, 0);
	lv_obj_set_style_bg_opa(s_cont, LV_OPA_TRANSP, 0);
	memset(s_btn, 0, sizeof(s_btn));

	/* shift paddles and AUX at the outside */
	s_btn[DASH_BTN_SHIFT_L_1] = key(16, 14, SH_W, BTN_H, "SHIFT L1");
	s_btn[DASH_BTN_SHIFT_L_2] = key(16, 58, SH_W, BTN_H, "SHIFT L2");
	s_btn[DASH_BTN_AUX_L] = key(16, 102, SH_W, BTN_H, "AUX L");
	s_btn[DASH_BTN_SHIFT_R_1] = key(UI_W - 16 - SH_W, 14, SH_W, BTN_H, "SHIFT R1");
	s_btn[DASH_BTN_SHIFT_R_2] = key(UI_W - 16 - SH_W, 58, SH_W, BTN_H, "SHIFT R2");
	s_btn[DASH_BTN_AUX_R] = key(UI_W - 16 - SH_W, 102, SH_W, BTN_H, "AUX R");
	/* buttons B1..B5 left, B6..B10 right */
	for (int i = 0; i < 5; i++) {
		s_btn[DASH_BTN_1 + i] = key(118, 14 + i * 44, BTN_W, BTN_H, BTN_NAME[i]);
		s_btn[DASH_BTN_1 + 5 + i] = key(UI_W - 118 - BTN_W, 14 + i * 44, BTN_W, BTN_H, BTN_NAME[5 + i]);
	}
	joystick(DASH_BTN_JOY_L, 268, 86, "JOYSTICK L", 0);
	joystick(DASH_BTN_JOY_R, 532, 86, "JOYSTICK R", 1);
	/* multiswitch in the middle, the other encoders in a row below */
	encoder(5, 400, 96, 40);
	static const int order[6] = { 0, 2, 4, 6, 3, 1 };   /* TOP L, SIDE L, LEFT, RIGHT, SIDE R, TOP R */
	static const int32_t xs[6] = { 70, 180, 300, 500, 620, 730 };
	for (int k = 0; k < 6; k++) {
		encoder(order[k], xs[k], ENC_Y, ENC_R);
	}

	/* last events, clutch */
	lv_obj_t *ev = ui_tile(s_cont, 16, 312, 300, 48);
	s_ev[0] = ui_label(ev, &font_txt_m, C_TEXT, "");
	lv_obj_set_pos(s_ev[0], 12, 2);
	s_ev[1] = ui_label(ev, &font_txt_s, C_TEXT_DIM, "");
	lv_obj_set_pos(s_ev[1], 12, 26);
	s_cl_tile = ui_tile(s_cont, UI_W - 16 - 300, 312, 300, 48);
	lv_obj_t *cl = ui_label(s_cl_tile, &font_txt_s, C_TEXT_DIM, "CLUTCH L / R");
	lv_obj_set_pos(cl, 12, 4);
	for (int i = 0; i < 2; i++) {
		s_cl_bar[i] = ui_hbar(s_cl_tile, 12 + i * 140, 28, 90, 10, C_OFF, C_CYAN);
		s_cl_val[i] = ui_label(s_cl_tile, &font_txt_s, C_TEXT, "0 %");
		lv_obj_set_pos(s_cl_val[i], 108 + i * 140, 22);
	}
	s_cl_none = ui_label(s_cl_tile, &font_txt_m, C_TEXT_MUTED, "DIGITAL PADDLES");
	lv_obj_set_pos(s_cl_none, 140, 10);
	return s_cont;
}

static void add_event(const char *t) {
	memcpy(s_events[1], s_events[0], sizeof(s_events[1]));
	snprintf(s_events[0], sizeof(s_events[0]), "%s", t);
}

void ui_page_test_reset(const dash_data_t *d) {
	memcpy(s_ref, d->enc_sum, sizeof(s_ref));
	memset(s_enc_ms, 0, sizeof(s_enc_ms));
	s_prev_valid = false;
	s_events[0][0] = s_events[1][0] = 0;
}

static void track(const dash_data_t *d, uint32_t now) {
	if (!s_prev_valid) {
		s_prev_valid = true;
		s_prev_btn = d->buttons;
		s_prev_push = d->enc_push_bits;
		s_prev_mode = d->mode;
		memcpy(s_prev_sum, d->enc_sum, sizeof(s_prev_sum));
		return;
	}
	char b[40];
	uint64_t ch = d->buttons_ok ? (d->buttons ^ s_prev_btn) : 0;
	for (int i = 0; i < (int) DASH_BTN_COUNT; i++) {
		if (!(ch & ((uint64_t) 1 << i))) {
			continue;
		}
		bool down = (d->buttons >> i) & 1u;
		if (i == DASH_BTN_JOY_L + 5 || i == DASH_BTN_JOY_L + 6 || i == DASH_BTN_JOY_R + 5 || i == DASH_BTN_JOY_R + 6) {
			s_rot_ms[i >= (int) DASH_BTN_JOY_R ? 1 : 0] = now;   /* encoder lines toggle: no event per edge */
			continue;
		}
		if (down) {
			snprintf(b, sizeof(b), "%s", BTN_NAME[i]);
			add_event(b);
		}
	}
	static const char *const push_name[3] = { "RIGHT PUSH", "MULTI PUSH", "LEFT PUSH" };
	uint8_t pch = (uint8_t) (d->enc_push_bits ^ s_prev_push);
	for (int i = 0; i < 3; i++) {
		if ((pch >> i) & 1u && (d->enc_push_bits >> i) & 1u) {
			add_event(push_name[i]);
		}
	}
	for (int i = 0; i < 7; i++) {
		if (i == 5) {
			continue;
		}
		int16_t step = (int16_t) (d->enc_sum[i] - s_prev_sum[i]);
		if (step != 0) {
			s_enc_ms[i] = now;
			snprintf(b, sizeof(b), "%s %+d", ENC_NAME[i], (int) step);
			add_event(b);
		}
	}
	if (d->mode != s_prev_mode) {
		s_enc_ms[5] = now;
		snprintf(b, sizeof(b), "MULTI -> %u", (unsigned) d->mode);
		add_event(b);
	}
	s_prev_btn = d->buttons;
	s_prev_push = d->enc_push_bits;
	s_prev_mode = d->mode;
	memcpy(s_prev_sum, d->enc_sum, sizeof(s_prev_sum));
}

static void set_key(lv_obj_t *o, bool on, bool known) {
	if (!o) {
		return;
	}
	ui_set_bg(o, on ? C_CYAN : C_TILE_HI);
	lv_obj_set_style_bg_opa(o, known ? LV_OPA_COVER : LV_OPA_40, 0);
	lv_obj_t *l = lv_obj_get_child(o, 0);
	if (l) {
		ui_set_text_color(l, on ? C_BG : (known ? C_TEXT_DIM : C_TEXT_MUTED));
	}
}

void ui_page_test_update(const dash_data_t *d, uint32_t now) {
	track(d, now);
	for (int i = 0; i < (int) DASH_BTN_COUNT; i++) {
		set_key(s_btn[i], d->buttons_ok && ((d->buttons >> i) & 1u), d->buttons_ok);
	}
	for (int r = 0; r < 2; r++) {
		set_key(s_rot[r], d->buttons_ok && now - s_rot_ms[r] < HIGHLIGHT_MS && s_rot_ms[r] != 0, d->buttons_ok);
	}
	/* encoders: steps since the tab was opened, ring lights after a step, filled while pushed */
	static const int push_bit[7] = { -1, -1, -1, -1, 2, 1, 0 };
	char b[12];
	for (int i = 0; i < 7; i++) {
		bool pushed = push_bit[i] >= 0 && ((d->enc_push_bits >> push_bit[i]) & 1u);
		bool moved = s_enc_ms[i] != 0 && now - s_enc_ms[i] < HIGHLIGHT_MS;
		if (i == 5) {
			snprintf(b, sizeof(b), "%u", (unsigned) d->mode);
		} else {
			snprintf(b, sizeof(b), "%+d", (int) (int16_t) (d->enc_sum[i] - s_ref[i]));
			if (d->enc_sum[i] == s_ref[i]) snprintf(b, sizeof(b), "0");
		}
		ui_set_text(s_enc_val[i], b);
		lv_obj_center(s_enc_val[i]);
		ui_set_bg(s_enc[i], pushed ? C_CYAN : C_TILE);
		ui_set_text_color(s_enc_val[i], pushed ? C_BG : C_TEXT);
		lv_obj_set_style_border_color(s_enc[i], moved ? C_CYAN : (i == 5 ? C_TEXT_DIM : C_LINE), 0);
	}
	if (!d->buttons_ok && s_events[0][0] == 0) {
		ui_set_text(s_ev[0], "NO BUTTON DATA");
		ui_set_text(s_ev[1], "UPDATE THE STM32 (1.2.2 / 1.4.2)");
	} else {
		ui_set_text(s_ev[0], s_events[0][0] ? s_events[0] : "PRESS ANY BUTTON");
		ui_set_text(s_ev[1], s_events[1]);
	}
	/* clutch */
	ui_set_hidden(s_cl_none, d->clutch_present);
	for (int i = 0; i < 2; i++) {
		uint8_t v = i == 0 ? d->clutch_left_pct : d->clutch_right_pct;
		ui_set_hidden(s_cl_bar[i], !d->clutch_present);
		ui_set_hidden(s_cl_val[i], !d->clutch_present);
		lv_bar_set_value(s_cl_bar[i], v > 100 ? 100 : v, LV_ANIM_OFF);
		ui_set_textf(s_cl_val[i], "%u %%", (unsigned) v);
	}
}
