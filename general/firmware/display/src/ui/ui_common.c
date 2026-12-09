/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_common.c - gear tile of the RACE page and the flag frame (all new pages)
 *
 * The RACE page has no shift light of its own (since 1.10.0): no RPM bar and no flashing gear tile, the
 * AdvancedDisplayWheel shows it with the real LEDs directly above the display. RPM stays as a number.
 *
 * Shift point (rpm_pct >= SHIFT_PCT): setting SHIFT CUE (shift_cue) - blue frame (default), frame + flashing
 * tile (as up to 1.9) or off. In both views of the tile.
 *
 * Tap on the gear tile: gear <-> throttle/brake of the last 5 s (since 1.11.0). The view is a setting
 * (race_gear_view) and so stays after a restart; the dots at the bottom right show which view is on.
 */
#include "ui_internal.h"

#define GEAR_H          276     /* ends at y 336 like the best lap tile, room for the speed */
#define DOTS_X          (UI_MID_W - 12 - 22 - 4)
#define DOTS_Y          (GEAR_H - 24)
#define SHIFT_PCT       97      /* shift point */

static lv_obj_t *s_gear_tile;
static lv_obj_t *s_view_gear, *s_view_ped, *s_dots;
static lv_obj_t *s_ped_gear, *s_ped_rpm;
static ui_minitrace_t s_trace;
static uint8_t s_shown_view = 0xFF;
static lv_obj_t *s_gear;
static lv_obj_t *s_rpm;
static lv_obj_t *s_flag_text;
static lv_obj_t *s_bar_brake;
static lv_obj_t *s_bar_throttle;
static lv_obj_t *s_frame;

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

static void gear_clicked(lv_event_t *e) {
	(void) e;
	dash_settings_t s = *ui_settings();
	s.race_gear_view = (uint8_t) ((s.race_gear_view + 1u) % DASH_GEAR_VIEW_COUNT);
	ui_settings_update(&s);   /* stored by the firmware like a change on the settings page */
}

/* transparent container over the whole tile, one per view */
static lv_obj_t *view_box(lv_obj_t *tile) {
	lv_obj_t *v = ui_box(tile, 0, 0, UI_MID_W - 4, GEAR_H - 4, C_BG, 0);
	lv_obj_set_style_bg_opa(v, LV_OPA_TRANSP, 0);
	return v;
}

void ui_common_create(lv_obj_t *scr) {
	/* Gang */
	s_gear_tile = ui_tile(scr, UI_MID_X, UI_TOP, UI_MID_W, GEAR_H);
	lv_obj_set_style_border_width(s_gear_tile, 2, 0);
	lv_obj_set_style_radius(s_gear_tile, 14, 0);
	lv_obj_add_flag(s_gear_tile, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_add_event_cb(s_gear_tile, gear_clicked, LV_EVENT_CLICKED, NULL);

	/* view 0: big gear */
	s_view_gear = view_box(s_gear_tile);
	s_gear = ui_label(s_view_gear, &font_gear, C_TEXT, "N");
	lv_obj_align(s_gear, LV_ALIGN_CENTER, 0, 4);

	s_rpm = ui_label(s_view_gear, &font_txt_m, C_TEXT_DIM, "0 RPM");
	lv_obj_align(s_rpm, LV_ALIGN_TOP_MID, 0, 10);

	s_flag_text = ui_label(s_view_gear, &font_txt_m, C_YELLOW, "");
	lv_obj_align(s_flag_text, LV_ALIGN_BOTTOM_MID, 0, -10);

	s_bar_brake = vbar(s_view_gear, 12, C_RED);
	s_bar_throttle = vbar(s_view_gear, UI_MID_W - 12 - 8 - 4, C_GREEN);

	/* view 1: pedals of the last 5 s, gear small at the top right */
	s_view_ped = view_box(s_gear_tile);
	lv_obj_t *cap = ui_label(s_view_ped, &font_txt_s, C_TEXT_DIM, "PEDALS  5 S");
	lv_obj_set_pos(cap, 12, 10);
	s_ped_rpm = ui_label(s_view_ped, &font_txt_s, C_TEXT_DIM, "0 RPM");
	lv_obj_set_pos(s_ped_rpm, 12, 30);
	s_ped_gear = ui_label(s_view_ped, &font_num_m, C_TEXT, "N");   /* font_num_l has digits only */
	lv_obj_align(s_ped_gear, LV_ALIGN_TOP_RIGHT, -12, 2);
	ui_minitrace_create(&s_trace, s_view_ped, 10, 68, UI_MID_W - 24, 146);

	s_dots = ui_dots_create(s_gear_tile, DASH_GEAR_VIEW_COUNT);
	lv_obj_set_pos(s_dots, DOTS_X, DOTS_Y);
}

void ui_frame_create(lv_obj_t *scr) {
	/* flag frame above all pages (below the overlays) */
	s_frame = ui_box(scr, 0, 0, UI_W, UI_H, C_BG, 0);
	lv_obj_set_style_bg_opa(s_frame, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(s_frame, 7, 0);
	lv_obj_set_style_border_color(s_frame, C_YELLOW, 0);
	lv_obj_add_flag(s_frame, LV_OBJ_FLAG_HIDDEN);
}

static void set_gear(char g) {
	char t[2] = { g ? g : '-', 0 };
	if (t[0] == '0') {
		t[0] = 'N';
	}
	ui_set_text(s_gear, t);
	ui_set_text(s_ped_gear, t);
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
	uint8_t view = ui_settings()->race_gear_view;
	if (view != s_shown_view) {
		s_shown_view = view;
		ui_set_hidden(s_view_gear, view != DASH_GEAR_VIEW_GEAR);
		ui_set_hidden(s_view_ped, view != DASH_GEAR_VIEW_PEDALS);
		ui_dots_set(s_dots, view);
		ui_minitrace_hidden(&s_trace);
	}
	set_gear(d->gear);

	/* shift point */
	uint8_t cue = ui_settings()->shift_cue;
	bool shift = cue != DASH_SHIFT_OFF && d->rpm_pct >= SHIFT_PCT;
	bool flash = shift && cue == DASH_SHIFT_BLINK && ((now / 70u) & 1u);
	ui_set_bg(s_gear_tile, flash ? lv_color_hex(0x0B2A66) : C_TILE);
	lv_obj_set_style_border_color(s_gear_tile, shift ? C_BLUE : C_LINE, 0);

	if (view == DASH_GEAR_VIEW_PEDALS) {
		ui_set_textf(s_ped_rpm, "%u RPM", (unsigned) d->rpm);
		ui_minitrace_update(&s_trace, ui_trace(), d, now);
		return;
	}
	ui_set_textf(s_rpm, "%u RPM", (unsigned) d->rpm);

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
