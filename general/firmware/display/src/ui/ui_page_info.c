/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui_page_info.c - tab INFO of the settings position: one card per wheel node (wheel ESP32, STM32, display)
 * with version and state, below the radio and CAN figures.
 *   wheel ESP   0x232 (wheel ESP 1.6.2 and later), radio link from 0x201
 *   STM32       heartbeat 0x1144F501 (version, bootloader bit), paddles from 0x199, buttons from 0x19D
 *   display     its own version, uptime and memory (filled in by the firmware)
 */
#include <stdio.h>
#include <string.h>
#include "ui_internal.h"

#ifndef ADW_FW_VERSION
#define ADW_FW_VERSION "dev"
#endif

#define IC_W   248
#define IC_H   200
#define ROWS   3

typedef struct {
	lv_obj_t *tile, *state, *ver, *val[ROWS];
} card_t;

static lv_obj_t *s_cont;
static card_t s_card[3];
static lv_obj_t *s_rv[3], *s_rbar[2], *s_cv[3];

static lv_obj_t *dim_label(lv_obj_t *p, const char *t, int32_t x, int32_t y) {
	lv_obj_t *l = ui_label(p, &font_txt_s, C_TEXT_DIM, t);
	lv_obj_set_style_text_letter_space(l, 1, 0);
	lv_obj_set_pos(l, x, y);
	return l;
}

static void card_create(card_t *c, int32_t x, lv_color_t col, const char *title, const char *const rows[ROWS]) {
	c->tile = ui_tile(s_cont, x, 10, IC_W, IC_H);
	ui_box(c->tile, 0, 0, IC_W, 5, col, 0);
	lv_obj_t *t = ui_label(c->tile, &font_txt_m, col, title);
	lv_obj_set_style_text_letter_space(t, 1, 0);
	lv_obj_set_pos(t, 16, 14);
	c->state = ui_label(c->tile, &font_txt_s, C_GREEN, "");
	lv_obj_align(c->state, LV_ALIGN_TOP_RIGHT, -14, 18);
	c->ver = ui_label(c->tile, &font_num_m, C_TEXT, "-");
	lv_obj_set_pos(c->ver, 16, 40);
	for (int i = 0; i < ROWS; i++) {
		dim_label(c->tile, rows[i], 16, 104 + i * 30);
		c->val[i] = ui_label(c->tile, &font_txt_m, C_TEXT, "-");
		lv_obj_align(c->val[i], LV_ALIGN_TOP_RIGHT, -16, 100 + i * 30);
	}
}

lv_obj_t *ui_page_info_create(lv_obj_t *parent) {
	s_cont = ui_box(parent, 0, 62, UI_W, 362, C_BG, 0);
	lv_obj_set_style_bg_opa(s_cont, LV_OPA_TRANSP, 0);
	static const char *const r_esp[ROWS] = { "DONGLE LINK", "CAN", "UPTIME" };
	static const char *const r_stm[ROWS] = { "PADDLES", "BUTTON DATA", "UDS ID" };
	static const char *const r_dsp[ROWS] = { "UPTIME", "FREE HEAP", "FREE PSRAM" };
	card_create(&s_card[0], 16, C_BLUE, "WHEEL ESP32", r_esp);
	card_create(&s_card[1], 276, C_ORANGE, "WHEEL STM32", r_stm);
	card_create(&s_card[2], 536, C_PURPLE, "DISPLAY", r_dsp);

	lv_obj_t *b = ui_tile(s_cont, 16, 220, UI_W - 32, 134);
	static const char *const left[3] = { "RADIO SENDS FAILED", "RADIO FRAMES / S", "SIMHUB TELEMETRY" };
	static const char *const right[3] = { "CAN FRAMES / S", "WHEEL CAN", "HEARTBEATS" };
	for (int i = 0; i < 3; i++) {
		dim_label(b, left[i], 16, 18 + i * 38);
		s_rv[i] = ui_label(b, &font_txt_m, C_TEXT, "-");
		lv_obj_set_pos(s_rv[i], 190, 14 + i * 38);
		if (i < 2) {
			s_rbar[i] = ui_hbar(b, 290, 22 + i * 38, 170, 10, C_OFF, C_GREEN);
		}
		dim_label(b, right[i], 500, 18 + i * 38);
		s_cv[i] = ui_label(b, &font_txt_m, C_TEXT, "-");
		lv_obj_set_pos(s_cv[i], 640, 14 + i * 38);
	}
	return s_cont;
}

static void set_state(lv_obj_t *l, const char *t, lv_color_t c) {
	ui_set_text(l, t);
	ui_set_text_color(l, c);
	lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -14, 18);
}

static void set_val(card_t *c, int i, const char *t, lv_color_t col) {
	ui_set_text(c->val[i], t);
	ui_set_text_color(c->val[i], col);
	lv_obj_align(c->val[i], LV_ALIGN_TOP_RIGHT, -16, 100 + i * 30);
}

static void fmt_ver(char *b, size_t n, uint32_t v) {
	snprintf(b, n, "%u.%u.%u", (unsigned) (v >> 16), (unsigned) ((v >> 8) & 0xFF), (unsigned) (v & 0xFF));
}

static void fmt_uptime(char *b, size_t n, uint32_t min) {
	snprintf(b, n, "%u:%02u H", (unsigned) (min / 60u), (unsigned) (min % 60u));
}

static const char *can_state_text(uint8_t s) {
	switch (s) {
	case 0: return "ACTIVE";
	case 1: return "WARNING";
	case 2: return "PASSIVE";
	case 4: return "BUS-OFF";
	default: return "?";
	}
}

void ui_page_info_update(const dash_data_t *d, uint32_t now) {
	char b[24];
	(void) now;

	/* wheel ESP32 */
	card_t *c = &s_card[0];
	if (d->esp_info_ok) {
		set_state(c->state, "RUNNING", C_GREEN);
		fmt_ver(b, sizeof(b), d->esp_version);
		ui_set_text(c->ver, b);
		set_val(c, 1, can_state_text(d->esp_can_state), d->esp_can_state == 0 ? C_TEXT : C_ORANGE);
		fmt_uptime(b, sizeof(b), d->esp_uptime_min);
		set_val(c, 2, b, C_TEXT);
	} else {
		set_state(c->state, d->can_ok ? "NO STATUS" : "NO DATA", C_ORANGE);
		ui_set_text(c->ver, d->can_ok ? "< 1.6.2" : "-");
		set_val(c, 1, "-", C_TEXT_MUTED);
		set_val(c, 2, "-", C_TEXT_MUTED);
	}
	set_val(c, 0, d->link_ok ? "YES" : "NO", d->link_ok ? C_GREEN : C_RED);

	/* STM32 */
	c = &s_card[1];
	if (d->stm_ok) {
		set_state(c->state, d->stm_boot ? "BOOTLOADER" : "RUNNING", d->stm_boot ? C_ORANGE : C_GREEN);
		fmt_ver(b, sizeof(b), d->stm_version);
		ui_set_text(c->ver, b);
	} else {
		set_state(c->state, (d->hb_seen & (1u << 5)) ? "HEARTBEAT LOST" : "NO HEARTBEAT", C_RED);
		ui_set_text(c->ver, "-");
	}
	set_val(c, 0, d->clutch_present ? "ANALOG" : "DIGITAL", C_TEXT);
	set_val(c, 1, d->buttons_ok ? "OK" : "UPDATE STM32", d->buttons_ok ? C_GREEN : C_ORANGE);
	if (d->stm_ok) {
		snprintf(b, sizeof(b), "0x114405%02X", (unsigned) d->stm_nr);
		set_val(c, 2, b, C_TEXT);
	} else {
		set_val(c, 2, "-", C_TEXT_MUTED);
	}

	/* display */
	c = &s_card[2];
	set_state(c->state, "RUNNING", C_GREEN);
	ui_set_text(c->ver, ADW_FW_VERSION);
	fmt_uptime(b, sizeof(b), d->sys_uptime_s / 60u);
	set_val(c, 0, b, C_TEXT);
	snprintf(b, sizeof(b), "%u KB", (unsigned) d->sys_heap_kb);
	set_val(c, 1, b, C_TEXT);
	snprintf(b, sizeof(b), "%u.%u MB", (unsigned) (d->sys_psram_kb / 1024u), (unsigned) (d->sys_psram_kb % 1024u * 10u / 1024u));
	set_val(c, 2, b, C_TEXT);

	/* radio, telemetry */
	if (d->esp_info_ok) {
		unsigned pm = d->esp_tx_fail_pm;
		snprintf(b, sizeof(b), "%u.%u %%", pm / 10u, pm % 10u);
		ui_set_text(s_rv[0], b);
		lv_color_t col = pm < 20 ? C_GREEN : (pm < 80 ? C_YELLOW : C_RED);
		lv_bar_set_value(s_rbar[0], pm > 100 ? 100 : (int32_t) pm, LV_ANIM_OFF);   /* bar: 0..10 % */
		lv_obj_set_style_bg_color(s_rbar[0], col, LV_PART_INDICATOR);
		snprintf(b, sizeof(b), "%u", (unsigned) d->esp_rx_rate);
		ui_set_text(s_rv[1], b);
		lv_bar_set_value(s_rbar[1], d->esp_rx_rate > 200 ? 100 : d->esp_rx_rate / 2, LV_ANIM_OFF);
	} else {
		ui_set_text(s_rv[0], "-");
		ui_set_text(s_rv[1], "-");
		lv_bar_set_value(s_rbar[0], 0, LV_ANIM_OFF);
		lv_bar_set_value(s_rbar[1], 0, LV_ANIM_OFF);
	}
	ui_set_text(s_rv[2], d->telemetry_ok ? "LIVE" : "NONE");
	ui_set_text_color(s_rv[2], d->telemetry_ok ? C_GREEN : C_TEXT_MUTED);

	snprintf(b, sizeof(b), "%u", (unsigned) d->can_rate);
	ui_set_text(s_cv[0], b);
	ui_set_text(s_cv[1], d->can_ok ? "OK" : "LOST");
	ui_set_text_color(s_cv[1], d->can_ok ? C_GREEN : C_RED);
	/* heartbeats seen since start (device types): helps when a node is missing */
	b[0] = 0;
	static const struct { uint8_t type; const char *name; } HB[] = { { 5, "STM " }, { 6, "ESP " }, { 8, "DSP " } };
	for (unsigned i = 0; i < sizeof(HB) / sizeof(HB[0]); i++) {
		if (d->hb_seen & (1u << HB[i].type)) {
			strncat(b, HB[i].name, sizeof(b) - strlen(b) - 1);
		}
	}
	ui_set_text(s_cv[2], b[0] ? b : "NONE");
	ui_set_text_color(s_cv[2], b[0] ? C_TEXT : C_TEXT_MUTED);
}
