/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * ui.c - flow control of the dashboard GUI
 *
 *   BOOT   Logo-Animation (ui_boot.c)
 *   CHECK  dashboard fades in, the active page runs through RPM + gear once
 *   LIVE   show values; without telemetry "Waiting for data" appears (ui_overlays.c)
 *   While a wheel node is updated (upd_phase != IDLE) the update screen replaces everything (ui_fwupdate.c).
 *
 * Pages (dash_data_t.page = 0x205 byte 6, multiswitch PAGE on the wheel):
 *   0 Original MainScreen   1 Original SecondScreen   2 RACE
 *   3 A round gauge         4 F1 2026                 5 F night race/neon
 *   6 H endurance           7 L delta traffic light   8 pedal trace
 * Multiswitch position 6 shows the clutch setup (analog levers, bite point), 7 the settings (tabs SETTINGS,
 * INFO, TEST) instead.
 * Notifications (lap, fuel, flags ...) slide in at the top on the dashboard pages (ui_notify.c).
 */
#include <string.h>
#include "ui_internal.h"

#define CHECK_UP_MS     650
#define CHECK_HOLD_MS   200
#define CHECK_DOWN_MS   650
#define CHECK_TOTAL_MS  (CHECK_UP_MS + CHECK_HOLD_MS + CHECK_DOWN_MS + 150)
#define PAGE_FADE_MS    220

/* UI_PAGE_OVERLAYS: shared popup, pit card and flag frame (original pages have their own) */
#define UI_PAGE_OVERLAYS 0x01u

typedef struct {
	ui_page_create_fn create;
	ui_page_update_fn update;
	uint8_t flags;
	ui_focus_t focus;     /* centre for popup/pit card (gear box of the page) */
} ui_page_t;

static const ui_page_t PAGES[DASH_VIEW_COUNT] = {
	[DASH_PAGE_ORIG_MAIN] = { ui_orig_main_create, ui_orig_main_update, 0 },
	[DASH_PAGE_ORIG_SECOND] = { ui_orig_second_create, ui_orig_second_update, 0 },
	[DASH_PAGE_RACE] = { ui_race_create, ui_race_update, UI_PAGE_OVERLAYS, { 0, 0, 0, 0, 400, 198 } },  /* gear tile */
	[DASH_PAGE_A] = { ui_page_a_create, ui_page_a_update, UI_PAGE_OVERLAYS, { 0, 0, 0, 0, 400, 252 } },     /* Bogenmitte */
	[DASH_PAGE_F1] = { ui_page_f1_create, ui_page_f1_update, UI_PAGE_OVERLAYS, { 215, 44, 370, 356, 400, 222 } },
	[DASH_PAGE_F] = { ui_page_f_create, ui_page_f_update, UI_PAGE_OVERLAYS, { 0, 0, 0, 0, 400, 200 } },     /* Ring */
	[DASH_PAGE_H] = { ui_page_h_create, ui_page_h_update, UI_PAGE_OVERLAYS },
	[DASH_PAGE_L] = { ui_page_l_create, ui_page_l_update, UI_PAGE_OVERLAYS },
	[DASH_PAGE_TRACE] = { ui_page_trace_create, ui_page_trace_update, UI_PAGE_OVERLAYS },
	[DASH_PAGE_CLUTCH] = { ui_page_clutch_create, ui_page_clutch_update, 0 },   /* own status, no popups */
	[DASH_PAGE_SETTINGS] = { ui_page_settings_create, ui_page_settings_update, 0 },
};

typedef enum { ST_BOOT, ST_CHECK, ST_LIVE } ui_state_t;

static ui_state_t s_state;
static uint32_t s_state_t0;
static lv_obj_t *s_dash;
static lv_obj_t *s_page[DASH_VIEW_COUNT];
static uint8_t s_page_shown;
static lv_obj_t *s_boot;
static lv_obj_t *s_upd;
static bool s_upd_shown;

static void enter(ui_state_t st) {
	s_state = st;
	s_state_t0 = lv_tick_get();
}

static uint8_t valid_page(uint8_t p) {
	return p < DASH_PAGE_COUNT ? p : DASH_PAGE_ORIG_MAIN;
}

/* what to show: the clutch setup while the multiswitch is in its position, otherwise the selected page */
static uint8_t view_for(const dash_data_t *d) {
	if (d->mode == DASH_MODE_CLUTCH) return DASH_PAGE_CLUTCH;
	if (d->mode == DASH_MODE_SETTINGS) return DASH_PAGE_SETTINGS;
	return valid_page(d->page);
}

void ui_init(void) {
	s_dash = lv_obj_create(NULL);
	lv_obj_remove_style_all(s_dash);
	lv_obj_set_style_bg_color(s_dash, C_BG, 0);
	lv_obj_set_style_bg_opa(s_dash, LV_OPA_COVER, 0);
	lv_obj_remove_flag(s_dash, LV_OBJ_FLAG_SCROLLABLE);

	/* order = drawing order: pages, flag frame, overlays */
	for (unsigned i = 0; i < DASH_VIEW_COUNT; i++) {
		s_page[i] = PAGES[i].create(s_dash);
		lv_obj_add_flag(s_page[i], LV_OBJ_FLAG_HIDDEN);
	}
	s_page_shown = DASH_PAGE_ORIG_MAIN;
	ui_frame_create(s_dash);
	ui_overlays_create(s_dash);
	ui_notify_create(s_dash);   /* on top of everything */

	s_upd = ui_fwupdate_create();
	s_boot = ui_boot_create();
	lv_screen_load(s_boot);
	ui_boot_start();
	enter(ST_BOOT);
}

void ui_skip_boot(void) {
	ui_overlays_set_focus(&PAGES[s_page_shown].focus);
	lv_obj_remove_flag(s_page[s_page_shown], LV_OBJ_FLAG_HIDDEN);
	lv_screen_load(s_dash);
	enter(ST_LIVE);
}

static void show_page(uint8_t page) {
	if (page >= DASH_VIEW_COUNT) {
		page = DASH_PAGE_ORIG_MAIN;
	}
	if (page == s_page_shown) {
		return;
	}
	ui_fade(s_page[s_page_shown], false, PAGE_FADE_MS, 0);
	ui_fade(s_page[page], true, PAGE_FADE_MS, PAGE_FADE_MS / 2);
	s_page_shown = page;
	ui_overlays_set_focus(&PAGES[page].focus);
}

/* System check: the active page gets game values - RPM 0..100..0 %, gear N..7 */
static void run_check(uint32_t t, uint32_t now) {
	static const char gears[] = "N1234567";
	uint32_t pct;
	if (t < CHECK_UP_MS) {
		pct = t * 100u / CHECK_UP_MS;
	} else if (t < CHECK_UP_MS + CHECK_HOLD_MS) {
		pct = 96;   /* just below the shift flash */
	} else if (t < CHECK_UP_MS + CHECK_HOLD_MS + CHECK_DOWN_MS) {
		pct = 96u - (t - CHECK_UP_MS - CHECK_HOLD_MS) * 96u / CHECK_DOWN_MS;
	} else {
		pct = 0;
	}
	if (pct > 96) pct = 96;
	dash_data_t f;
	memset(&f, 0, sizeof(f));
	f.rpm_pct = (uint8_t) pct;
	f.rpm = (uint16_t) (pct * 85u);
	f.speed = (uint16_t) (pct * 28u / 10u);
	f.gear = gears[pct * 7u / 96u];
	f.throttle = (uint8_t) pct;
	f.brake = (uint8_t) (96u - pct);
	f.page = s_page_shown;
	PAGES[s_page_shown].update(&f, now);
}

static sector_delta_t s_sectors = { .cur = 0xFF, .count = 3 };
static pt_t s_trace;

const pt_t *ui_trace(void) {
	return &s_trace;
}

const sector_delta_t *ui_sectors(void) {
	return &s_sectors;
}

void ui_update(const dash_data_t *d) {
	uint32_t now = lv_tick_get();
	uint32_t t = now - s_state_t0;
	bool overlays = (PAGES[s_page_shown].flags & UI_PAGE_OVERLAYS) != 0;

	ui_page_h_track(d, now);   /* lap list/consumption/stint also when page H is not visible */
	pt_update(&s_trace, d, now);   /* pedal trace: full 10 s as soon as the page appears */
	/* clutch page: keep-alive/wizard only while it is visible on the live dashboard */
	ui_page_clutch_track(d, now, s_state == ST_LIVE && d->upd_phase == DASH_UPD_IDLE &&
	                             view_for(d) == DASH_PAGE_CLUTCH);
	ui_page_settings_track(d, now, s_state == ST_LIVE && d->upd_phase == DASH_UPD_IDLE &&
	                               view_for(d) == DASH_PAGE_SETTINGS);
	/* banners only on the dashboard pages (previews from the settings page are shown there as well) */
	ui_notify_update(d, now, s_state == ST_LIVE && d->upd_phase == DASH_UPD_IDLE && view_for(d) < DASH_PAGE_COUNT);
	sector_delta_update(&s_sectors, d->sector_ok && d->telemetry_ok, d->sector, d->sector_count, d->delta_ms,
	                    d->lap_invalid);

	/* firmware update: own screen, afterwards straight back to the dashboard */
	if (d->upd_phase != DASH_UPD_IDLE) {
		if (!s_upd_shown) {
			s_upd_shown = true;
			lv_screen_load(s_upd);
		}
		ui_fwupdate_update(d, now);
		return;
	}
	if (s_upd_shown) {
		s_upd_shown = false;
		if (s_state != ST_BOOT) {
			lv_screen_load(s_dash);
		} else {
			lv_screen_load(s_boot);
		}
	}

	switch (s_state) {
	case ST_BOOT:
		if (ui_boot_done(t)) {
			s_page_shown = view_for(d);
			ui_overlays_set_focus(&PAGES[s_page_shown].focus);
			lv_obj_remove_flag(s_page[s_page_shown], LV_OBJ_FLAG_HIDDEN);
			/* no cross-fade: the splash screen has already faded to black, the page fades in itself */
			lv_screen_load_anim(s_dash, LV_SCR_LOAD_ANIM_NONE, 0, 0, true);
			if (s_page_shown == DASH_PAGE_RACE) {
				ui_race_intro(250);
			} else {
				ui_intro(s_page[s_page_shown], 150);
			}
			enter(ST_CHECK);
		}
		break;

	case ST_CHECK:
		run_check(t, now);
		ui_overlays_update(d, now, false, overlays);
		if (t >= CHECK_TOTAL_MS) {
			enter(ST_LIVE);
		}
		break;

	case ST_LIVE:
		show_page(view_for(d));
		overlays = (PAGES[s_page_shown].flags & UI_PAGE_OVERLAYS) != 0;
		PAGES[s_page_shown].update(d, now);
		ui_frame_update(d, now, overlays);
		ui_overlays_update(d, now, true, overlays);
		break;
	}
}
