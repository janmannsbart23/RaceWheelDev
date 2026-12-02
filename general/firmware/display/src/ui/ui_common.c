/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_common.c - RPM bar + gear tile of the RACE page and the flag frame (all new pages)
 */
#include "ui_internal.h"

#define RPM_SEGS        20
#define RPM_SEG_W       34
#define RPM_SEG_GAP     5
#define RPM_Y           8
#define RPM_H           40
#define SHIFT_PCT       97      /* from here the whole bar blinks (shift point) */

#define GEAR_H          276     /* ends at y 336 like the best lap tile, room for the speed */

static lv_obj_t *s_seg[RPM_SEGS];
static lv_color_t s_seg_on[RPM_SEGS];
static lv_color_t s_seg_off[RPM_SEGS];
static uint8_t s_seg_state[RPM_SEGS];   /* 0 off, 1 on, 2 shift flash */

static lv_obj_t *s_gear_tile;
static lv_obj_t *s_gear;
static lv_obj_t *s_rpm;
static lv_obj_t *s_flag_text;
static lv_obj_t *s_bar_brake;
static lv_obj_t *s_bar_throttle;
static lv_obj_t *s_frame;

static lv_color_t seg_color(int i) {
	if (i < 10) {
		return C_GREEN;
	}
	if (i < 15) {
		return C_YELLOW;
	}
	return C_RED;
}

static lv_obj_t *vbar(lv_obj_t *parent, int32_t x, lv_color_t c) {
	lv_obj_t *b = lv_bar_create(parent);
	lv_obj_remove_style_all(b);
	lv_obj_set_pos(b, x, 46);
	lv_obj_set_size(b, 8, 190);
	lv_bar_set_range(b, 0, 100);
	lv_obj_set_style_bg_color(b, C_OFF, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_radius(b, 4, LV_PART_MAIN);
	lv_obj_set_style_bg_color(b, c, LV_PART_INDICATOR);
	lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
	lv_obj_set_style_radius(b, 4, LV_PART_INDICATOR);
	lv_obj_set_style_anim_duration(b, 60, 0);
	return b;
}

void ui_common_create(lv_obj_t *scr) {
	/* Drehzahlbalken */
	for (int i = 0; i < RPM_SEGS; i++) {
		s_seg_on[i] = seg_color(i);
		s_seg_off[i] = lv_color_mix(s_seg_on[i], C_OFF, 38);
		s_seg[i] = ui_box(scr, UI_M + i * (RPM_SEG_W + RPM_SEG_GAP), RPM_Y, RPM_SEG_W, RPM_H, s_seg_off[i], 5);
		s_seg_state[i] = 0;
	}

	/* Gang */
	s_gear_tile = ui_tile(scr, UI_MID_X, UI_TOP, UI_MID_W, GEAR_H);
	lv_obj_set_style_border_width(s_gear_tile, 2, 0);
	lv_obj_set_style_radius(s_gear_tile, 14, 0);

	s_gear = ui_label(s_gear_tile, &font_gear, C_TEXT, "N");
	lv_obj_align(s_gear, LV_ALIGN_CENTER, 0, 4);

	s_rpm = ui_label(s_gear_tile, &font_txt_m, C_TEXT_DIM, "0 RPM");
	lv_obj_align(s_rpm, LV_ALIGN_TOP_MID, 0, 10);

	s_flag_text = ui_label(s_gear_tile, &font_txt_m, C_YELLOW, "");
	lv_obj_align(s_flag_text, LV_ALIGN_BOTTOM_MID, 0, -10);

	s_bar_brake = vbar(s_gear_tile, 12, C_RED);
	s_bar_throttle = vbar(s_gear_tile, UI_MID_W - 12 - 8 - 4, C_GREEN);

}

void ui_frame_create(lv_obj_t *scr) {
	/* flag frame above all pages (below the overlays) */
	s_frame = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);
	lv_obj_set_style_bg_opa(s_frame, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_frame, 7, 0);
	lv_obj_set_style_border_color(s_frame, C_YELLOW, 0);
	lv_obj_add_flag(s_frame, LV_OBJ_FLAG_HIDDEN);
}

static void set_segments(uint8_t pct, bool shift_on, bool shift_phase) {
	for (int i = 0; i < RPM_SEGS; i++) {
		uint8_t st;
		if (shift_on) {
			st = shift_phase ? 2 : 0;
		} else {
			st = (pct >= (uint8_t) ((i + 1) * 100 / RPM_SEGS)) ? 1 : 0;
		}
		if (st != s_seg_state[i]) {
			s_seg_state[i] = st;
			lv_obj_set_style_bg_color(s_seg[i], st == 2 ? C_BLUE : (st == 1 ? s_seg_on[i] : s_seg_off[i]), 0);
		}
	}
}

static void set_gear(char g) {
	char t[2] = { g ? g : '-', 0 };
	if (t[0] == '0') {
		t[0] = 'N';
	}
	ui_set_text(s_gear, t);
}

void ui_common_intro(uint32_t delay_ms) {
	ui_intro(s_gear_tile, delay_ms);
}

static lv_color_t flag_color(uint8_t flags, const char **name) {
	if (flags & DASH_FLAG_YELLOW) { *name = "YELLOW FLAG"; return C_YELLOW; }
	if (flags & DASH_FLAG_BLUE) { *name = "BLUE FLAG"; return C_BLUE; }
	if (flags & DASH_FLAG_BLACK) { *name = "BLACK FLAG"; return lv_color_hex(0x606060); }
	if (flags & DASH_FLAG_CHECKERED) { *name = "CHEQUERED"; return C_TEXT; }
	if (flags & DASH_FLAG_WHITE) { *name = "WHITE FLAG"; return C_TEXT; }
	if (flags & DASH_FLAG_GREEN) { *name = "GREEN FLAG"; return C_GREEN; }
	*name = "";
	return C_BG;
}

void ui_common_update(const dash_data_t *d, uint32_t now) {
	bool shift = d->rpm_pct >= SHIFT_PCT;
	bool fast_blink = (now / 70u) & 1u;

	set_segments(d->rpm_pct, shift, fast_blink);
	set_gear(d->gear);
	ui_set_textf(s_rpm, "%u RPM", (unsigned) d->rpm);

	/* shift flash on the gear tile too */
	ui_set_bg(s_gear_tile, (shift && fast_blink) ? lv_color_hex(0x0B2A66) : C_TILE);
	lv_obj_set_style_border_color(s_gear_tile, shift ? C_BLUE : C_LINE, 0);

	lv_bar_set_value(s_bar_brake, d->brake, LV_ANIM_ON);
	lv_bar_set_value(s_bar_throttle, d->throttle, LV_ANIM_ON);

	const char *name;
	lv_color_t tc = flag_color(d->flags, &name);
	ui_set_text(s_flag_text, name);
	ui_set_text_color(s_flag_text, tc);
}

/* Flags as screen border: yellow steady, blue blinks, chequered flag alternates black/white */
void ui_frame_update(const dash_data_t *d, uint32_t now, bool enabled) {
	bool slow_blink = (now / 300u) & 1u;
	const char *name;
	lv_color_t fc = flag_color(d->flags, &name);
	bool show = enabled && name[0] != 0;
	if (show && !(d->flags & DASH_FLAG_YELLOW) && (d->flags & DASH_FLAG_BLUE)) {
		show = slow_blink; /* blue blinks, yellow stays steady */
	}
	if ((d->flags & DASH_FLAG_CHECKERED) && !(d->flags & (DASH_FLAG_YELLOW | DASH_FLAG_BLUE | DASH_FLAG_BLACK))) {
		fc = slow_blink ? C_TEXT : lv_color_hex(0x303030);
	}
	ui_set_hidden(s_frame, !show);
	if (show) {
		lv_obj_set_style_border_color(s_frame, fc, 0);
	}
}
