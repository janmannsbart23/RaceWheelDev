/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_f1.c - page 4 "F1 2026" (replaces B formula wheel, drafts F1-1 / F1-4)
 *
 *   top:    15 shift light squares (green/red/blue, blue blinking at the shift point)
 *   left:   ERS charge as a column with %, deployed / harvested this lap, deploy mode
 *   centre: large gear, speed
 *   right:  2026 rules -> active aero (corner/straight) + overtake button
 *           cars up to 2025 / other games -> DRS + brake balance
 *   bottom: sector bar S1..S3 + delta (without sector data: last / best lap + delta)
 *
 * Data: 0x20A (F1 25 via SimHub, CAN_0x20A.js), sectors 0x20C, otherwise like all pages.
 * Switches 2026 <-> DRS automatically from 0x20A byte 0 bit 6 (m_2026Regulations).
 */
#include "ui_internal.h"

#define F_GREEN   0x00D26A
#define F_RED     0xFF1E1E
#define F_BLUE    0x1F6BFF
#define F_AMBER   0xFFB000
#define F_CYAN    0x00C8FF
#define F_PURPLE  0xB400FF
#define F_DARK    0x111111
#define F_OFF     0x2A2A2A
#define F_GREY    0x9A9A9A
#define F_LIGHTS  15

#define MAIN_Y    44
#define MAIN_H    356
#define BOT_Y     410
#define BOT_H     58
#define SEC_W     188
#define SEC_GAP   10
#define DELTA_X   (12 + 3 * SEC_W + 3 * SEC_GAP)
#define DELTA_W   (788 - DELTA_X)
#define BAR_H     232
/* three symmetric columns so gear box, popup and pit card share the same centre (x 400) */
#define COL_W     193
#define GEAR_X    (12 + COL_W + 10)
#define GEAR_W    (UI_W - 2 * GEAR_X)
#define RIGHT_X   (GEAR_X + GEAR_W + 10)

static lv_obj_t *s_page, *s_light[F_LIGHTS];
static lv_color_t s_light_on[F_LIGHTS], s_light_off[F_LIGHTS];
static lv_obj_t *s_gear, *s_speed;
/* ERS */
static lv_obj_t *s_ers_val, *s_ers_fill, *s_ers_dep, *s_ers_harv, *s_mode_box, *s_mode_lbl;
/* top right: aero or DRS */
static lv_obj_t *s_aero, *s_aero_cap, *s_aero_main, *s_aero_sub;
/* bottom right: overtake or brake balance */
static lv_obj_t *s_ot, *s_ot_ring, *s_ot_txt, *s_ot_cap, *s_ot_state;
static lv_obj_t *s_bb, *s_bb_val;
/* bottom */
static ui_sectorbar_t s_secbar;
static lv_obj_t *s_last_box, *s_last, *s_best_box, *s_best, *s_dval;

static const ui_sectorbar_style_t SEC_STYLE = {
	.font_name = &font_b_txt20, .font_val = &font_b_num40, .radius = 0, .val_dy = 2,
	.best = 0x8A2BE2, .faster = F_GREEN, .slower = 0xFFD400,
	.empty_bg = 0x1A1A1A, .old_bg = 0x1F1F1F, .dim_text = 0x5A5A5A,
};

static lv_obj_t *block(lv_obj_t *p, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) {
	return ui_box(p, x, y, w, h, lv_color_hex(c), 0);
}

static lv_obj_t *text(lv_obj_t *p, const lv_font_t *f, uint32_t c, const char *t, lv_align_t al, int32_t x, int32_t y) {
	lv_obj_t *l = ui_label(p, f, lv_color_hex(c), t);
	lv_obj_align(l, al, x, y);
	return l;
}

lv_obj_t *ui_page_f1_create(lv_obj_t *scr) {
	s_page = ui_box(scr, 0, 0, UI_W, UI_H, lv_color_black(), 0);

	for (int i = 0; i < F_LIGHTS; i++) {
		s_light_on[i] = lv_color_hex(i < 5 ? F_GREEN : (i < 10 ? F_RED : F_BLUE));
		s_light_off[i] = lv_color_mix(s_light_on[i], lv_color_black(), 40);
		s_light[i] = ui_box(s_page, 12 + i * 52, 12, 46, 22, s_light_off[i], 0);
	}

	/* ERS links */
	lv_obj_t *e = block(s_page, 12, MAIN_Y, COL_W, MAIN_H, F_DARK);
	text(e, &font_b_txt20, F_GREY, "ERS", LV_ALIGN_TOP_LEFT, 12, 10);
	s_ers_val = text(e, &font_num_m, 0xFFD400, "-", LV_ALIGN_TOP_RIGHT, -12, 2);
	lv_obj_t *bar = block(e, 12, 64, 54, BAR_H, 0x262626);
	s_ers_fill = block(bar, 0, BAR_H, 54, 0, 0xFFD400);
	text(e, &font_b_txt20, F_GREY, "DEPLOY", LV_ALIGN_TOP_LEFT, 84, 64);
	s_ers_dep = text(e, &font_txt_l, 0xFFFFFF, "-", LV_ALIGN_TOP_LEFT, 84, 90);
	text(e, &font_b_txt20, F_GREY, "HARVEST", LV_ALIGN_TOP_LEFT, 84, 170);
	s_ers_harv = text(e, &font_txt_l, 0xFFFFFF, "-", LV_ALIGN_TOP_LEFT, 84, 196);
	s_mode_box = block(e, 12, MAIN_H - 44, COL_W - 24, 32, 0xFFD400);
	s_mode_lbl = text(s_mode_box, &font_b_txt20, 0x000000, "-", LV_ALIGN_CENTER, 0, 0);

	/* Gang */
	lv_obj_t *gb = block(s_page, GEAR_X, MAIN_Y, GEAR_W, MAIN_H, 0x0A0A0A);
	lv_obj_set_style_border_width(gb, 3, 0);
	lv_obj_set_style_border_color(gb, lv_color_white(), 0);
	s_gear = text(gb, &font_b_gear, 0xFFFFFF, "N", LV_ALIGN_CENTER, 0, -22);
	s_speed = text(gb, &font_b_txt30, F_GREY, "0 KM/H", LV_ALIGN_BOTTOM_MID, 0, -8);

	/* top right: active aero / DRS */
	s_aero = block(s_page, RIGHT_X, MAIN_Y, COL_W, 173, F_OFF);
	s_aero_cap = text(s_aero, &font_b_txt20, 0x000000, "DRS", LV_ALIGN_TOP_LEFT, 12, 10);
	s_aero_main = text(s_aero, &font_num_m, 0x000000, "-", LV_ALIGN_LEFT_MID, 12, 2);
	s_aero_sub = text(s_aero, &font_b_txt20, 0x000000, "", LV_ALIGN_BOTTOM_LEFT, 12, -10);

	/* bottom right: overtake (2026) */
	s_ot = block(s_page, RIGHT_X, MAIN_Y + 183, COL_W, 173, F_DARK);
	s_ot_ring = ui_box(s_ot, COL_W - 12 - 84, 36, 84, 84, lv_color_black(), LV_RADIUS_CIRCLE);
	lv_obj_set_style_bg_opa(s_ot_ring, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_ot_ring, 6, 0);
	lv_obj_set_style_border_color(s_ot_ring, lv_color_hex(0x3A3A3A), 0);
	s_ot_txt = text(s_ot_ring, &font_txt_m, 0x5A5A5A, "OT", LV_ALIGN_CENTER, 0, 0);
	s_ot_cap = text(s_ot, &font_b_txt20, F_GREY, "OVERTAKE", LV_ALIGN_TOP_LEFT, 12, 10);
	s_ot_state = text(s_ot, &font_txt_l, 0x5A5A5A, "-", LV_ALIGN_BOTTOM_LEFT, 12, -6);
	(void) s_ot_cap;

	/* bottom right: brake balance (DRS view) */
	s_bb = block(s_page, RIGHT_X, MAIN_Y + 183, COL_W, 173, F_PURPLE);
	text(s_bb, &font_b_txt20, 0x000000, "BBAL", LV_ALIGN_LEFT_MID, 12, 0);
	s_bb_val = text(s_bb, &font_b_num54, 0x000000, "-", LV_ALIGN_RIGHT_MID, -12, 2);

	/* bottom: without sector data last / best lap across the width of the sector bar */
	int32_t half = (3 * SEC_W + 2 * SEC_GAP - SEC_GAP) / 2;
	s_last_box = block(s_page, 12, BOT_Y, half, BOT_H, 0x1A1A1A);
	text(s_last_box, &font_b_txt20, F_GREY, "LAST", LV_ALIGN_LEFT_MID, 14, 0);
	s_last = text(s_last_box, &font_b_num40, 0xFFFFFF, "-", LV_ALIGN_RIGHT_MID, -14, 2);
	s_best_box = block(s_page, 12 + half + SEC_GAP, BOT_Y, half, BOT_H, 0x1A1A1A);
	text(s_best_box, &font_b_txt20, F_PURPLE, "BEST", LV_ALIGN_LEFT_MID, 14, 0);
	s_best = text(s_best_box, &font_b_num40, 0xD580FF, "-", LV_ALIGN_RIGHT_MID, -14, 2);
	ui_sectorbar_create(&s_secbar, s_page, 12, BOT_Y, SEC_W, BOT_H, SEC_GAP, &SEC_STYLE);

	lv_obj_t *db = block(s_page, DELTA_X, BOT_Y, DELTA_W, BOT_H, 0x1A1A1A);
	text(db, &font_b_txt20, F_GREY, "DELTA", LV_ALIGN_LEFT_MID, 12, 0);
	s_dval = text(db, &font_txt_l, 0xFFFFFF, "0.000", LV_ALIGN_RIGHT_MID, -12, 0);
	return s_page;
}

static void tile(lv_obj_t *t, uint32_t bg, uint32_t cap, uint32_t fg) {
	ui_set_bg(t, lv_color_hex(bg));
	ui_set_text_color(s_aero_cap, lv_color_hex(cap));
	ui_set_text_color(s_aero_main, lv_color_hex(fg));
	ui_set_text_color(s_aero_sub, lv_color_hex(cap));
}

static void update_aero(const dash_data_t *d, bool reg2026) {
	char buf[16];
	uint8_t f = d->f1_flags;
	if (!d->f1_ok) {
		ui_set_text(s_aero_cap, "DRS");
		ui_set_text(s_aero_main, "-");
		ui_set_text(s_aero_sub, "");
		tile(s_aero, F_OFF, F_GREY, F_GREY);
		return;
	}
	bool open = reg2026 ? (f & DASH_F1_AERO_STRAIGHT) : (f & DASH_F1_DRS_OPEN);
	bool ready = reg2026 ? (f & DASH_F1_AERO_AVAILABLE) : (f & DASH_F1_DRS_ALLOWED);
	ui_set_text(s_aero_cap, reg2026 ? "ACTIVE AERO" : "DRS");
	if (reg2026) {
		ui_set_text(s_aero_sub, (f & DASH_F1_AERO_PARTIAL) ? "ZONES: PARTIAL" : "ZONES: FULL");
	} else {
		ui_set_text(s_aero_sub, (f & DASH_F1_DRS_ALLOWED) ? "ALLOWED" : "NOT ALLOWED");
	}
	if (open) {
		ui_set_text(s_aero_main, reg2026 ? "STRAIGHT" : "OPEN");
		tile(s_aero, F_GREEN, 0x000000, 0x000000);
	} else if (ready) {
		ui_set_text(s_aero_main, "READY");
		tile(s_aero, F_AMBER, 0x000000, 0x000000);
	} else if (d->aero_dist_m > 0) {
		lv_snprintf(buf, sizeof(buf), "IN %u M", (unsigned) d->aero_dist_m);
		ui_set_text(s_aero_main, buf);
		tile(s_aero, F_DARK, F_GREY, F_AMBER);
	} else {
		ui_set_text(s_aero_main, reg2026 ? "CORNER" : "OFF");
		tile(s_aero, F_OFF, F_GREY, F_GREY);
	}
}

static void update_overtake(const dash_data_t *d, uint32_t now) {
	uint8_t f = d->f1_flags;
	uint32_t ring = 0x3A3A3A, fill = 0, txt = 0x5A5A5A, st = 0x5A5A5A;
	const char *state = "-";
	char buf[16];
	if (f & DASH_F1_OT_ACTIVE) {
		ring = F_CYAN; fill = F_CYAN; txt = 0x000000; st = F_CYAN;
		state = "ACTIVE";
	} else if (f & DASH_F1_OT_AVAILABLE) {
		bool pulse = (now / 400u) & 1u;
		ring = pulse ? F_CYAN : 0x0A5A73; txt = F_CYAN; st = F_CYAN;
		state = "READY";
	} else if (d->ot_dist_m > 0) {
		ring = 0x3A3A3A; txt = F_GREY; st = 0xFFFFFF;
		lv_snprintf(buf, sizeof(buf), "IN %u M", (unsigned) d->ot_dist_m);
		state = buf;
	}
	lv_obj_set_style_border_color(s_ot_ring, lv_color_hex(ring), 0);
	lv_obj_set_style_bg_color(s_ot_ring, lv_color_hex(fill), 0);
	lv_obj_set_style_bg_opa(s_ot_ring, fill ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
	ui_set_text_color(s_ot_txt, lv_color_hex(txt));
	ui_set_text_color(s_ot_state, lv_color_hex(st));
	ui_set_text(s_ot_state, state);
}

static void update_ers(const dash_data_t *d) {
	static const uint32_t mode_col[4] = { 0x7A7A7A, 0xFFD400, 0xFF8A00, 0xFF2D55 };
	static const char *const mode_name[4] = { "OFF", "MEDIUM", "HOTLAP", "BOOST" };
	if (!d->f1_ok) {
		ui_set_text(s_ers_val, "-");
		ui_set_text(s_ers_dep, "-");
		ui_set_text(s_ers_harv, "-");
		ui_set_text(s_mode_lbl, "-");
		ui_set_bg(s_mode_box, lv_color_hex(F_OFF));
		lv_obj_set_height(s_ers_fill, 0);
		return;
	}
	uint32_t c = mode_col[d->deploy_mode & 3u];
	ui_set_textf(s_ers_val, "%u%%", (unsigned) d->ers_pct);
	ui_set_text_color(s_ers_val, lv_color_hex(c));
	int32_t h = (int32_t) d->ers_pct * BAR_H / 100;
	lv_obj_set_height(s_ers_fill, h);
	lv_obj_set_y(s_ers_fill, BAR_H - h);
	ui_set_bg(s_ers_fill, lv_color_hex(c));
	ui_set_textf(s_ers_dep, "%u%%", (unsigned) d->ers_deployed_pct);
	ui_set_textf(s_ers_harv, "%u%%", (unsigned) d->ers_harvest_pct);
	ui_set_text(s_mode_lbl, mode_name[d->deploy_mode & 3u]);
	ui_set_bg(s_mode_box, lv_color_hex(c));
}

void ui_page_f1_update(const dash_data_t *d, uint32_t now) {
	char buf[24];
	bool shift = d->rpm_pct >= 97;
	bool blink = (now / 70u) & 1u;
	for (int i = 0; i < F_LIGHTS; i++) {
		bool on = d->rpm_pct >= (uint8_t) ((i + 1) * 100 / F_LIGHTS);
		lv_color_t c = shift ? (blink ? lv_color_hex(F_BLUE) : lv_color_black()) : (on ? s_light_on[i] : s_light_off[i]);
		ui_set_bg(s_light[i], c);
	}

	char g[2] = { ui_gear_char(d->gear), 0 };
	ui_set_text(s_gear, g);
	ui_set_textf(s_speed, "%u KM/H", (unsigned) d->speed);

	bool reg2026 = d->f1_ok && (d->f1_flags & DASH_F1_REG_2026);
	update_ers(d);
	update_aero(d, reg2026);
	ui_set_hidden(s_ot, !reg2026);
	ui_set_hidden(s_bb, reg2026);
	if (reg2026) {
		update_overtake(d, now);
	} else {
		ui_set_textf(s_bb_val, "%u", (unsigned) d->bbal);
	}

	bool sectors = ui_sectorbar_update(&s_secbar, false);
	ui_set_hidden(s_last_box, sectors);
	ui_set_hidden(s_best_box, sectors);
	if (!sectors) {
		ui_fmt_laptime(buf, sizeof(buf), d->last_lap_ms);
		ui_set_text(s_last, buf);
		ui_fmt_laptime(buf, sizeof(buf), d->best_lap_ms);
		ui_set_text(s_best, buf);
	}
	ui_fmt_delta(buf, sizeof(buf), d->delta_ms, 3);
	ui_set_text(s_dval, buf);
	ui_set_text_color(s_dval, lv_color_hex(d->delta_ms == 0 ? 0xFFFFFF : (d->delta_ms > 0 ? F_RED : F_GREEN)));
}
