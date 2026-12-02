/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_clutch.c - "CLUTCH SETUP" (AdvancedDisplayWheelClutch), multiswitch position 7 instead of a dashboard page
 *
 *   left:   both levers live (% and raw value), below the stored end points
 *   right:  bite point with the combined clutch axis, dead zone, control hints
 *   card:   wizard (release both -> pull left -> pull right), "saved", or "no analog clutch"
 * Logic and controls: clutch_setup.c. The selected field has a cyan frame.
 */
#include <stdio.h>
#include "ui_internal.h"
#include "clutch_setup.h"

#define CL_COL_W   184
#define CL_COL_X0  24
#define CL_COL_X1  232
#define CL_RX      440
#define CL_RW      336
#define CL_SEL     C_CYAN
#define CL_CARD_BG lv_color_hex(0x0E1116)

static clutch_setup_t s_cs;
static bool s_cs_init;

static lv_obj_t *s_page, *s_chip, *s_chip_txt, *s_footer;
static lv_obj_t *s_pct[2], *s_bar[2], *s_raw[2];
static lv_obj_t *s_ep_box[4], *s_ep_val[4];
static lv_obj_t *s_bite_tile, *s_bite_val, *s_bite_bar, *s_comb_bar, *s_comb_mark;
static lv_obj_t *s_dz_tile, *s_dz_val;
static lv_obj_t *s_scrim, *s_card, *s_card_step, *s_card_title, *s_card_sub, *s_card_live, *s_card_bar, *s_card_foot;

static void select_frame(lv_obj_t *o, bool sel) {
	lv_obj_set_style_border_color(o, sel ? CL_SEL : C_LINE, 0);
	lv_obj_set_style_border_width(o, sel ? 3 : 1, 0);
	lv_obj_set_style_border_opa(o, sel ? LV_OPA_COVER : LV_OPA_60, 0);
}

static void lever_column(int i, int32_t x, const char *name) {
	lv_obj_t *c = ui_label(s_page, &font_txt_m, C_TEXT_DIM, name);
	lv_obj_set_width(c, CL_COL_W);
	lv_obj_set_style_text_align(c, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(c, x, 66);
	s_pct[i] = ui_label(s_page, &font_num_l, C_TEXT, "0%");
	lv_obj_set_width(s_pct[i], CL_COL_W);
	lv_obj_set_style_text_align(s_pct[i], LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(s_pct[i], x, 90);
	s_bar[i] = ui_vbar(s_page, x + (CL_COL_W - 56) / 2, 162, 56, 140, C_OFF, C_CYAN);
	s_raw[i] = ui_label(s_page, &font_txt_s, C_TEXT_DIM, "RAW -");
	lv_obj_set_width(s_raw[i], CL_COL_W);
	lv_obj_set_style_text_align(s_raw[i], LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_pos(s_raw[i], x, 306);

	static const char *const ep[2] = { "RELEASED", "PULLED" };
	for (int k = 0; k < 2; k++) {
		int n = i * 2 + k;
		s_ep_box[n] = ui_tile(s_page, x, 330 + k * 48, CL_COL_W, 42);
		lv_obj_t *l = ui_label(s_ep_box[n], &font_txt_s, C_TEXT_DIM, ep[k]);
		lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0);
		s_ep_val[n] = ui_label(s_ep_box[n], &font_txt_m, C_TEXT, "-");
		lv_obj_align(s_ep_val[n], LV_ALIGN_RIGHT_MID, -12, 0);
	}
}

lv_obj_t *ui_page_clutch_create(lv_obj_t *scr) {
	if (!s_cs_init) {
		cs_reset(&s_cs);
		s_cs_init = true;
	}
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);

	lv_obj_t *t = ui_label(s_page, &font_txt_l, C_TEXT, "CLUTCH SETUP");
	lv_obj_set_style_text_letter_space(t, 2, 0);
	lv_obj_set_pos(t, 24, 14);
	s_chip = ui_box(s_page, UI_W - 24 - 190, 16, 190, 34, C_OFF, 17);
	s_chip_txt = ui_label(s_chip, &font_txt_m, C_TEXT_DIM, "");
	lv_obj_center(s_chip_txt);
	ui_box(s_page, 24, 58, UI_W - 48, 2, C_LINE, 1);

	lever_column(0, CL_COL_X0, "LEFT LEVER");
	lever_column(1, CL_COL_X1, "RIGHT LEVER");

	/* bite point + combined axis */
	s_bite_tile = ui_tile(s_page, CL_RX, 72, CL_RW, 192);
	lv_obj_t *c = ui_label(s_bite_tile, &font_txt_m, C_TEXT_DIM, "BITE POINT");
	lv_obj_set_pos(c, 16, 22);
	s_bite_val = ui_label(s_bite_tile, &font_num_l, C_ACC_BITE, "50%");
	lv_obj_align(s_bite_val, LV_ALIGN_TOP_RIGHT, -16, 10);
	s_bite_bar = ui_hbar(s_bite_tile, 16, 92, CL_RW - 32, 18, C_OFF, C_ACC_BITE);
	c = ui_label(s_bite_tile, &font_txt_s, C_TEXT_DIM, "COMBINED CLUTCH");
	lv_obj_set_pos(c, 16, 122);
	s_comb_bar = ui_hbar(s_bite_tile, 16, 150, CL_RW - 32, 14, C_OFF, C_GREEN);
	s_comb_mark = ui_box(s_bite_tile, 16, 144, 3, 26, C_TEXT, 1);

	/* dead zone */
	s_dz_tile = ui_tile(s_page, CL_RX, 274, CL_RW, 62);
	c = ui_label(s_dz_tile, &font_txt_m, C_TEXT_DIM, "DEAD ZONE");
	lv_obj_align(c, LV_ALIGN_LEFT_MID, 16, 0);
	s_dz_val = ui_label(s_dz_tile, &font_txt_l, C_TEXT, "0 %");
	lv_obj_align(s_dz_val, LV_ALIGN_RIGHT_MID, -16, 0);

	/* hints */
	static const char *const hint[3][2] = {
		{ "PUSH", "next field (left encoder)" },
		{ "TURN", "adjust the selected value" },
		{ "HOLD PUSH", "calibrate both levers" },
	};
	for (int i = 0; i < 3; i++) {
		lv_obj_t *k = ui_label(s_page, &font_txt_s, C_CYAN, hint[i][0]);
		lv_obj_set_pos(k, CL_RX + 4, 346 + i * 22);
		lv_obj_t *v = ui_label(s_page, &font_txt_s, C_TEXT_DIM, hint[i][1]);
		lv_obj_set_pos(v, CL_RX + 104, 346 + i * 22);
	}
	s_footer = ui_ms_footer_create(s_page);   /* multiswitch position at the bottom */

	/* card: wizard / saved / no analog clutch (page dimmed behind it) */
	s_scrim = ui_box(s_page, 0, 62, UI_W, UI_H - 62 - 52, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(s_scrim, LV_OPA_60, 0);
	lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
	s_card = ui_box(s_page, 100, 70, UI_W - 200, 336, CL_CARD_BG, 16);
	lv_obj_set_style_border_color(s_card, C_CYAN, 0);
	lv_obj_set_style_border_width(s_card, 2, 0);
	lv_obj_set_style_shadow_width(s_card, 40, 0);
	lv_obj_set_style_shadow_color(s_card, lv_color_black(), 0);
	lv_obj_set_style_shadow_opa(s_card, LV_OPA_70, 0);
	s_card_step = ui_label(s_card, &font_txt_m, C_CYAN, "");
	lv_obj_set_pos(s_card_step, 32, 24);
	s_card_title = ui_label(s_card, &font_txt_l, C_TEXT, "");
	lv_obj_set_pos(s_card_title, 32, 60);
	s_card_sub = ui_label(s_card, &font_txt_m, C_TEXT_DIM, "");
	lv_obj_set_width(s_card_sub, UI_W - 200 - 64);
	lv_label_set_long_mode(s_card_sub, LV_LABEL_LONG_WRAP);
	lv_obj_set_pos(s_card_sub, 32, 106);
	s_card_live = ui_label(s_card, &font_num_m, C_TEXT, "");
	lv_obj_set_pos(s_card_live, 32, 178);
	s_card_bar = ui_hbar(s_card, 32, 246, UI_W - 200 - 64, 16, C_OFF, C_CYAN);
	s_card_foot = ui_label(s_card, &font_txt_s, C_TEXT_DIM, "");
	lv_obj_set_pos(s_card_foot, 32, 290);
	lv_obj_add_flag(s_card, LV_OBJ_FLAG_HIDDEN);
	return s_page;
}

void ui_page_clutch_track(const dash_data_t *d, uint32_t now, bool active) {
	if (!s_cs_init) {
		cs_reset(&s_cs);
		s_cs_init = true;
	}
	cs_update(&s_cs, d, now, active);
}

static void fmt_raw(char *buf, size_t len, int32_t v) {
	if (v <= 0) snprintf(buf, len, "-");
	else snprintf(buf, len, "%ld", (long) v);
}

static void set_chip(const char *text, lv_color_t bg, lv_color_t fg) {
	ui_set_bg(s_chip, bg);
	ui_set_text_color(s_chip_txt, fg);
	ui_set_text(s_chip_txt, text);
}

static void card(const char *step, const char *title, const char *sub, const char *foot, int pct, lv_color_t accent) {
	lv_obj_remove_flag(s_card, LV_OBJ_FLAG_HIDDEN);
	lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
	lv_obj_set_style_border_color(s_card, accent, 0);
	ui_set_text_color(s_card_step, accent);
	ui_set_text(s_card_step, step);
	ui_set_text(s_card_title, title);
	ui_set_text(s_card_sub, sub);
	ui_set_text(s_card_foot, foot);
	ui_set_hidden(s_card_bar, pct < 0);
	if (pct >= 0) {
		lv_obj_set_style_bg_color(s_card_bar, accent, LV_PART_INDICATOR);
		lv_bar_set_value(s_card_bar, pct, LV_ANIM_OFF);
	}
}

void ui_page_clutch_update(const dash_data_t *d, uint32_t now) {
	const clutch_setup_t *s = &s_cs;
	char buf[32];

	ui_ms_footer_update(s_footer, d->mode);

	/* status chip */
	bool calL = (d->clutch_flags & DASH_CLUTCH_CAL_LEFT) != 0, calR = (d->clutch_flags & DASH_CLUTCH_CAL_RIGHT) != 0;
	if (!d->clutch_present) set_chip("NO CLUTCH", C_OFF, C_TEXT_MUTED);
	else if (!d->clutch_live_ok) set_chip("CONNECTING", C_OFF, C_TEXT_DIM);
	else if (d->clutch_flags & DASH_CLUTCH_SAVE_PENDING) set_chip("SAVING", C_YELLOW, C_BG);
	else if (calL && calR) set_chip((d->clutch_flags & DASH_CLUTCH_SAVED) ? "SAVED" : "CALIBRATED", C_GREEN, C_BG);
	else set_chip("AUTO LEARNING", C_ORANGE, C_BG);

	/* levers */
	for (int i = 0; i < 2; i++) {
		bool cal = i == 0 ? calL : calR;
		uint8_t pct = d->clutch_cal_pct[i] != 0xFF && d->clutch_live_ok ? d->clutch_cal_pct[i]
		              : (i == 0 ? d->clutch_left_pct : d->clutch_right_pct);
		if (pct > 100) pct = 100;
		ui_set_textf(s_pct[i], "%u%%", (unsigned) pct);
		lv_bar_set_value(s_bar[i], pct, LV_ANIM_OFF);
		lv_obj_set_style_bg_color(s_bar[i], cal ? C_CYAN : C_TEXT_MUTED, LV_PART_INDICATOR);
		if (d->clutch_live_ok) ui_set_textf(s_raw[i], "RAW %u", (unsigned) d->clutch_raw[i]);
		else ui_set_text(s_raw[i], "RAW -");
	}
	static const cs_field_t epField[4] = { CS_FIELD_L_REL, CS_FIELD_L_PUL, CS_FIELD_R_REL, CS_FIELD_R_PUL };
	bool fine = s->step == CS_STEP_NONE && d->clutch_present;
	for (int n = 0; n < 4; n++) {
		fmt_raw(buf, sizeof(buf), cs_field_value(s, d, epField[n]));
		ui_set_text(s_ep_val[n], buf);
		select_frame(s_ep_box[n], fine && s->field == epField[n]);
	}

	/* bite point, combined axis */
	int32_t bite = cs_field_value(s, d, CS_FIELD_BITE);
	if (bite > 100) bite = 100;
	ui_set_textf(s_bite_val, "%ld%%", (long) bite);
	lv_bar_set_value(s_bite_bar, bite, LV_ANIM_OFF);
	lv_bar_set_value(s_comb_bar, d->clutch > 100 ? 100 : d->clutch, LV_ANIM_OFF);
	lv_obj_set_x(s_comb_mark, 16 + (CL_RW - 32 - 3) * bite / 100);
	select_frame(s_bite_tile, fine && s->field == CS_FIELD_BITE);
	ui_set_textf(s_dz_val, "%ld %%", (long) cs_field_value(s, d, CS_FIELD_DEADZONE));
	select_frame(s_dz_tile, fine && s->field == CS_FIELD_DEADZONE);

	/* card */
	if (!d->clutch_present) {
		card("CLUTCH SETUP", "No analog clutch levers",
		     "This page is for the AdvancedDisplayWheel with analog clutch paddles "
		     "(STM32 firmware AdvancedDisplayWheelClutch).", "Turn the multiswitch to leave this page.", -1, C_TEXT_MUTED);
		ui_set_text(s_card_live, "");
		return;
	}
	const char *foot = "PUSH = capture now        HOLD PUSH = cancel";
	switch (s->step) {
	case CS_STEP_RELEASE:
		card("STEP 1 / 3", "Release both levers", d->clutch_live_ok ? "Hands off the paddles and wait a second."
		     : "Waiting for the wheel ...", foot, s->hold_pct, C_CYAN);
		snprintf(buf, sizeof(buf), "L %u    R %u", (unsigned) d->clutch_raw[0], (unsigned) d->clutch_raw[1]);
		ui_set_text(s_card_live, d->clutch_live_ok ? buf : "");
		break;
	case CS_STEP_PULL_LEFT:
	case CS_STEP_PULL_RIGHT: {
		int l = s->step == CS_STEP_PULL_LEFT ? 0 : 1;
		card(l == 0 ? "STEP 2 / 3" : "STEP 3 / 3", l == 0 ? "Pull the LEFT lever fully" : "Pull the RIGHT lever fully",
		     "Hold it at the end stop until the bar is full.", foot, s->hold_pct, C_CYAN);
		int32_t travel = (int32_t) d->clutch_raw[l] - (int32_t) s->cap_rel[l];
		if (travel < 0) travel = -travel;
		snprintf(buf, sizeof(buf), "%s %u   (%ld)", l == 0 ? "L" : "R", (unsigned) d->clutch_raw[l], (long) travel);
		ui_set_text(s_card_live, buf);
		break;
	}
	case CS_STEP_DONE:
		card("DONE", "Calibration saved", "Both levers are stored in the wheel. Fine-tune the end points, "
		     "dead zone and bite point below if needed.", "", 100, C_GREEN);
		snprintf(buf, sizeof(buf), "L %u-%u   R %u-%u", (unsigned) s->cap_rel[0], (unsigned) s->cap_pul[0],
		         (unsigned) s->cap_rel[1], (unsigned) s->cap_pul[1]);
		ui_set_text(s_card_live, buf);
		break;
	default:
		lv_obj_add_flag(s_card, LV_OBJ_FLAG_HIDDEN);
		lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
		break;
	}
	(void) now;
}
