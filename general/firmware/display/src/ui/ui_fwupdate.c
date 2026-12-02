/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_fwupdate.c - full-screen page while a wheel node is updated (0x230/0x231 from the wheel ESP)
 *
 *   left   the three nodes (wheel ESP32, wheel STM32, display) with versions and state
 *   right  progress ring in the target's colour, KB/s and time left
 *   bottom phase steps Announce .. Restart
 * The wheel ESP reports nothing while it is in its own bootloader: the ring then only spins and the
 * progress is on the wheel LEDs. The display itself in its bootloader shows nothing (wheel LEDs only).
 */
#include <stdio.h>
#include "ui_internal.h"

#define U_ESP       lv_color_hex(0x3B82F6)
#define U_STM       lv_color_hex(0xF5A524)
#define U_DISP      lv_color_hex(0xD946EF)
#define U_HINT      lv_color_hex(0xF5A524)
#define U_TRACK     lv_color_hex(0x262B31)
#define U_ROW       lv_color_hex(0x171B20)
#define U_IDLE      lv_color_hex(0x3A4048)

#define RING_CX     590
#define RING_CY     220
#define RING_R      120
#define RING_W      22
/* font_num_xl: label top -> optical centre of digits / of "..." (they sit on the baseline) */
#define PCT_DY_DIGITS (-34)
#define PCT_DY_DOTS   (-60)

enum { R_NONE, R_RUNNING, R_DONE, R_FAILED };

typedef struct {
	uint8_t type;
	const char *name;
	uint8_t state;            /* R_* in this session */
	uint32_t from, to;
	lv_obj_t *strip, *ver, *st;
} row_t;

static row_t s_rows[3] = {
	{ .type = DASH_DEV_ESP, .name = "Wheel ESP32" },
	{ .type = DASH_DEV_STM, .name = "Wheel STM32" },
	{ .type = DASH_DEV_DISPLAY, .name = "Display" },
};
static lv_obj_t *s_scr, *s_status, *s_arc, *s_pct, *s_sub, *s_step_bar[6], *s_step_txt[6];

static lv_color_t target_color(uint8_t type) {
	return type == DASH_DEV_ESP ? U_ESP : type == DASH_DEV_STM ? U_STM : type == DASH_DEV_DISPLAY ? U_DISP : C_TEXT;
}

static void fmt_version(char *buf, size_t len, uint32_t v) {
	if (v == 0) {
		snprintf(buf, len, "-");
	} else {
		snprintf(buf, len, "%u.%u.%u", (unsigned) (v >> 16) & 0xFFu, (unsigned) (v >> 8) & 0xFFu, (unsigned) v & 0xFFu);
	}
}

lv_obj_t *ui_fwupdate_create(void) {
	s_scr = lv_obj_create(NULL);
	lv_obj_remove_style_all(s_scr);
	lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x0B0D10), 0);
	lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
	lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

	lv_obj_t *t = ui_label(s_scr, &font_txt_l, C_TEXT_DIM, "FIRMWARE UPDATE");
	lv_obj_set_pos(t, 40, 26);
	s_status = ui_label(s_scr, &font_txt_m, U_HINT, "");
	lv_obj_align(s_status, LV_ALIGN_TOP_RIGHT, -40, 34);

	for (int i = 0; i < 3; i++) {
		row_t *r = &s_rows[i];
		int32_t y = 90 + i * 92;
		lv_obj_t *box = ui_box(s_scr, 40, y, 340, 72, U_ROW, 6);
		r->strip = ui_box(box, 0, 0, 6, 72, U_IDLE, 0);
		lv_obj_t *n = ui_label(box, &font_txt_l, C_TEXT, r->name);
		lv_obj_set_pos(n, 22, 4);
		r->ver = ui_label(box, &font_txt_m, C_TEXT_DIM, "-");
		lv_obj_set_pos(r->ver, 22, 40);
		r->st = ui_label(box, &font_txt_m, U_IDLE, "");
		lv_obj_align(r->st, LV_ALIGN_BOTTOM_RIGHT, -12, -8);
	}

	lv_obj_t *track = lv_arc_create(s_scr);
	lv_obj_remove_style_all(track);
	lv_obj_set_size(track, 2 * RING_R + RING_W, 2 * RING_R + RING_W);
	lv_obj_set_pos(track, RING_CX - RING_R - RING_W / 2, RING_CY - RING_R - RING_W / 2);
	lv_arc_set_bg_angles(track, 0, 360);
	lv_obj_set_style_arc_width(track, RING_W, LV_PART_MAIN);
	lv_obj_set_style_arc_color(track, U_TRACK, LV_PART_MAIN);
	lv_obj_set_style_arc_opa(track, LV_OPA_TRANSP, LV_PART_INDICATOR);
	lv_obj_remove_flag(track, LV_OBJ_FLAG_CLICKABLE);

	s_arc = lv_arc_create(s_scr);
	lv_obj_remove_style_all(s_arc);
	lv_obj_set_size(s_arc, 2 * RING_R + RING_W, 2 * RING_R + RING_W);
	lv_obj_set_pos(s_arc, RING_CX - RING_R - RING_W / 2, RING_CY - RING_R - RING_W / 2);
	lv_arc_set_rotation(s_arc, 270);
	lv_arc_set_bg_angles(s_arc, 0, 360);
	lv_obj_set_style_arc_opa(s_arc, LV_OPA_TRANSP, LV_PART_MAIN);
	lv_obj_set_style_arc_width(s_arc, RING_W, LV_PART_INDICATOR);
	lv_obj_set_style_arc_rounded(s_arc, true, LV_PART_INDICATOR);
	lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
	lv_arc_set_angles(s_arc, 0, 0);

	s_pct = ui_label(s_scr, &font_num_xl, C_TEXT, "");
	lv_obj_align(s_pct, LV_ALIGN_TOP_MID, RING_CX - UI_W / 2, RING_CY + PCT_DY_DIGITS);
	s_sub = ui_label(s_scr, &font_txt_m, C_TEXT_DIM, "");
	lv_obj_align(s_sub, LV_ALIGN_TOP_MID, RING_CX - UI_W / 2, RING_CY + RING_R + 26);

	static const char *const steps[6] = { "Announce", "Bootloader", "Erase", "Transfer", "Verify", "Restart" };
	for (int i = 0; i < 6; i++) {
		int32_t x = 40 + i * 122;
		s_step_bar[i] = ui_box(s_scr, x, 412, 112, 6, U_TRACK, 2);
		s_step_txt[i] = ui_label(s_scr, &font_txt_m, C_TEXT_MUTED, steps[i]);
		lv_obj_set_pos(s_step_txt[i], x, 424);
	}
	return s_scr;
}

void ui_fwupdate_update(const dash_data_t *d, uint32_t now) {
	const bool failed = d->upd_phase == DASH_UPD_FAILED;
	const bool done = d->upd_phase == DASH_UPD_DONE;
	const lv_color_t tcol = target_color(d->upd_target);
	const lv_color_t col = failed ? C_RED : done ? C_GREEN : tcol;
	char buf[48], a[16], b[16];

	/* rows: target live, the others keep their result of this session */
	for (int i = 0; i < 3; i++) {
		row_t *r = &s_rows[i];
		if (r->type == d->upd_target) {
			r->state = failed ? R_FAILED : done ? R_DONE : R_RUNNING;
			if (d->upd_old_version) r->from = d->upd_old_version;
			if (d->upd_new_version) r->to = d->upd_new_version;
		}
		static const char *const st[] = { "", "RUNNING", "DONE", "STOPPED" };
		lv_color_t c = r->state == R_DONE ? C_GREEN : r->state == R_FAILED ? C_RED
		             : r->state == R_RUNNING ? target_color(r->type) : U_IDLE;
		ui_set_bg(r->strip, c);
		ui_set_text_color(r->st, c);
		ui_set_text(r->st, st[r->state]);
		lv_obj_align(r->st, LV_ALIGN_BOTTOM_RIGHT, -12, -8);
		fmt_version(a, sizeof(a), r->from);
		fmt_version(b, sizeof(b), r->to);
		if (r->to) {
			snprintf(buf, sizeof(buf), "%s  >  %s", a, b);
		} else {
			snprintf(buf, sizeof(buf), "%s", a);
		}
		ui_set_text(r->ver, buf);
	}

	ui_set_text_color(s_status, failed ? C_RED : done ? C_GREEN : U_HINT);
	if (failed) {
		ui_set_text(s_status, "STOPPED - start the update again");
	} else if (done) {
		ui_set_text(s_status, "New firmware is running");
	} else {
		ui_set_text(s_status, "Keep the wheel switched on");
	}
	lv_obj_align(s_status, LV_ALIGN_TOP_RIGHT, -40, 34);

	/* ring: spins while nothing can be counted, otherwise percent */
	lv_obj_set_style_arc_color(s_arc, col, LV_PART_INDICATOR);
	const bool espBoot = d->upd_target == DASH_DEV_ESP && d->upd_phase == DASH_UPD_BOOTLOADER;
	if (!failed && !done && d->upd_phase <= DASH_UPD_ERASE) {
		int32_t s = (int32_t) ((now / 4u) % 360u);
		lv_arc_set_angles(s_arc, s, (s + 70) % 360);
	} else {
		lv_arc_set_angles(s_arc, 0, done ? 360 : d->upd_percent * 360 / 100);
	}

	bool dots = false;
	if (done) {
		ui_set_text(s_pct, "100%");
	} else if (!failed && d->upd_phase < DASH_UPD_TRANSFER) {
		ui_set_text(s_pct, "...");
		dots = true;
	} else {
		ui_set_textf(s_pct, "%u%%", d->upd_percent);
	}
	ui_set_text_color(s_pct, failed ? C_RED : done ? C_GREEN : C_TEXT);
	lv_obj_align(s_pct, LV_ALIGN_TOP_MID, RING_CX - UI_W / 2, RING_CY + (dots ? PCT_DY_DOTS : PCT_DY_DIGITS));

	if (espBoot) {
		ui_set_text(s_sub, "Progress on the wheel LEDs");
	} else if (d->upd_phase == DASH_UPD_ERASE) {
		ui_set_text(s_sub, "Erasing");
	} else if (d->upd_phase == DASH_UPD_TRANSFER && d->upd_kbps10) {
		if (d->upd_seconds_left != 0xFFFFu) {
			snprintf(buf, sizeof(buf), "%u.%u KB/s  -  %u s left", d->upd_kbps10 / 10u, d->upd_kbps10 % 10u,
			         d->upd_seconds_left);
		} else {
			snprintf(buf, sizeof(buf), "%u.%u KB/s", d->upd_kbps10 / 10u, d->upd_kbps10 % 10u);
		}
		ui_set_text(s_sub, buf);
	} else if (failed && d->upd_error == 0xFFu) {
		ui_set_text(s_sub, "No answer from the device");
	} else if (failed && d->upd_error) {
		snprintf(buf, sizeof(buf), "Device answered 0x%02X", d->upd_error);
		ui_set_text(s_sub, buf);
	} else {
		ui_set_text(s_sub, "");
	}
	lv_obj_align(s_sub, LV_ALIGN_TOP_MID, RING_CX - UI_W / 2, RING_CY + RING_R + 26);

	/* steps: the failed phase stays red */
	static uint8_t s_lastPhase = DASH_UPD_ANNOUNCE;
	if (!failed && !done) {
		s_lastPhase = d->upd_phase;
	}
	uint8_t cur = done ? 7 : failed ? s_lastPhase : d->upd_phase;
	for (int i = 0; i < 6; i++) {
		uint8_t ph = (uint8_t) (i + 1);
		bool isCur = ph == cur, isDone = ph < cur;
		ui_set_bg(s_step_bar[i], isCur ? (failed ? C_RED : tcol) : isDone ? (done ? C_GREEN : lv_color_hex(0x4B5563)) : U_TRACK);
		ui_set_text_color(s_step_txt[i], isCur ? C_TEXT : isDone ? C_TEXT_DIM : C_TEXT_MUTED);
	}
}
