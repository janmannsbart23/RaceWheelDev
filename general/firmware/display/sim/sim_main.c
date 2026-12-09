/*
 * sim_main.c - renders the dashboard GUI without hardware and saves screenshots (out/<name>.bmp)
 *
 * Time is simulated (5 ms steps), ui_update() is called every 25 ms as on the ESP.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "lvgl.h"
#include "ui.h"

#define W 800
#define H 480

static uint16_t s_fb[W * H];
static uint16_t s_buf[W * H];
static uint32_t s_ms;
static dash_data_t s_d;

static uint32_t tick_cb(void) { return s_ms; }

/* clutch page -> wheel: in the simulator just count (and log values) */
static int s_clutch_cmds;
void ui_clutch_cmd(uint8_t cmd, uint8_t lever, uint8_t which, uint16_t value) {
	s_clutch_cmds++;
	if (cmd != DASH_CLUTCH_CMD_SESSION) printf("    0x19B cmd %u lever %u which %u value %u\n", cmd, lever, which, value);
}

static void flush_cb(lv_display_t *disp, const lv_area_t *a, uint8_t *px) {
	const uint16_t *p = (const uint16_t *) px;
	int32_t w = a->x2 - a->x1 + 1;
	for (int32_t y = a->y1; y <= a->y2; y++) {
		memcpy(&s_fb[y * W + a->x1], p + (y - a->y1) * w, (size_t) w * 2);
	}
	lv_display_flush_ready(disp);
}

static void save_bmp(const char *name) {
	char path[128];
	snprintf(path, sizeof(path), "out/%s.bmp", name);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	uint32_t row = W * 3, size = 54 + row * H;
	uint8_t hdr[54] = { 'B', 'M' };
	memcpy(hdr + 2, &size, 4);
	hdr[10] = 54; hdr[14] = 40;
	int32_t w = W, h = -H;  /* top to bottom */
	memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
	hdr[26] = 1; hdr[28] = 24;
	fwrite(hdr, 1, 54, f);
	uint8_t line[W * 3];
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			uint16_t c = s_fb[y * W + x];
			line[x * 3 + 2] = (uint8_t) (((c >> 11) & 0x1F) << 3);
			line[x * 3 + 1] = (uint8_t) (((c >> 5) & 0x3F) << 2);
			line[x * 3 + 0] = (uint8_t) ((c & 0x1F) << 3);
		}
		fwrite(line, 1, sizeof(line), f);
	}
	fclose(f);
	printf("  %s  (t=%u ms)\n", path, (unsigned) s_ms);
}

/* let time run, ui_update every 25 ms */
static void run(uint32_t dur) {
	uint32_t end = s_ms + dur;
	while (s_ms < end) {
		s_ms += 5;
		if (s_ms % 25 == 0) ui_update(&s_d);
		lv_timer_handler();
	}
}

static void race_data(void) {
	s_d.can_ok = s_d.link_ok = s_d.telemetry_ok = true;
	s_d.mode = 0; s_d.page = 0; s_d.bitepoint = 45;
	s_d.rpm_pct = 72; s_d.rpm = 7340; s_d.speed = 212; s_d.gear = '4';
	s_d.tc = 4; s_d.abs = 3; s_d.bbal = 56; s_d.map = 2;
	s_d.position = 3; s_d.lap = 12;
	uint16_t p[4] = { 186, 188, 181, 183 }, b[4] = { 512, 498, 361, 377 };
	memcpy(s_d.tyre_press_c, p, sizeof(p)); memcpy(s_d.brake_temp, b, sizeof(b));
	static const uint8_t tt[4][3] = { { 96, 92, 88 }, { 104, 99, 93 }, { 84, 81, 76 }, { 118, 109, 101 } };
	memcpy(s_d.tyre_temp, tt, sizeof(tt));
	s_d.throttle = 100; s_d.brake = 0;
	s_d.fuel_laps_d = 84; s_d.fuel_l_d = 423; s_d.air_temp_d = 241; s_d.road_temp_d = 318;
	s_d.delta_ms = -234; s_d.last_lap_ms = 105234; s_d.best_lap_ms = 104871;
	s_d.race_info_ok = true; s_d.gap_ahead_cs = 87; s_d.gap_behind_cs = 214;   /* 0x20E */
	s_d.session_left_s = 1425; s_d.session_laps_left = DASH_LAPS_NONE;
}

int main(void) {
	mkdir("out", 0755);
	lv_init();
	lv_tick_set_cb(tick_cb);
	lv_display_t *disp = lv_display_create(W, H);
	lv_display_set_buffers(disp, s_buf, NULL, sizeof(s_buf), LV_DISPLAY_RENDER_MODE_FULL);
	lv_display_set_flush_cb(disp, flush_cb);

	memset(&s_d, 0, sizeof(s_d));
	s_d.can_ok = true;      /* wheel present, radio/SimHub not yet */
	ui_init();

	if (getenv("BOOT_FRAMES")) {
		/* Boot animation as single frames (30 fps) for a preview: out/boot/fNNN.bmp */
		mkdir("out/boot", 0755);
		char fn[48];
		for (int f = 0; f < 80; f++) {
			snprintf(fn, sizeof(fn), "boot/f%03d", f);
			save_bmp(fn);
			run(33);
		}
		return 0;
	}

	puts("Start:");
	run(250);  save_bmp("01_boot_logo_a");
	run(450);  save_bmp("02_boot_logo_b");
	run(700);  save_bmp("03_boot_logo_c");
	s_d.page = 2;
	run(800);  save_bmp("04_check_a");          /* dashboard settling in */
	run(500);  save_bmp("05_check_b");          /* sweep at the top */
	run(1500); save_bmp("06_waiting");          /* no telemetry */
	s_d.link_ok = true;
	run(300);  save_bmp("07_waiting_link");

	puts("Dashboard:");
	race_data();
	static const char *const names[8] = { "orig_main", "orig_second", "race", "a_rund", "f1", "f_neon", "h_endurance", "l_ampel" };
	char nm[64];
	/* Page H: two lap changes for lap list/consumption */
	s_d.lap = 10; s_d.fuel_l_d = 524; run(300);
	s_d.lap = 11; s_d.last_lap_ms = 104871; s_d.fuel_l_d = 473; run(300);
	s_d.lap = 12; s_d.last_lap_ms = 105234; s_d.fuel_l_d = 423; run(300);
	for (int p = 0; p < 8; p++) {
		s_d.page = (uint8_t) p;
		s_d.flags = 0; s_d.tc_active = false; s_d.rpm_pct = 72; s_d.delta_ms = -234; s_d.in_pit = false;
		run(700);
		snprintf(nm, sizeof(nm), "%d0_%s", p + 1, names[p]); save_bmp(nm);
		s_d.flags = DASH_FLAG_YELLOW; s_d.tc_active = true; s_d.rpm_pct = 98; s_d.delta_ms = 412;
		run(140);
		snprintf(nm, sizeof(nm), "%d1_%s_shift_yellow", p + 1, names[p]); save_bmp(nm);
		s_d.flags = 0; s_d.tc_active = false; s_d.rpm_pct = 55; s_d.tc = (uint8_t) (s_d.tc == 4 ? 5 : 4);
		run(180);
		snprintf(nm, sizeof(nm), "%d2_%s_popup", p + 1, names[p]); save_bmp(nm);
		run(2000);
		s_d.in_pit = true; s_d.limiter = false; s_d.speed = 64;
		run(500);
		snprintf(nm, sizeof(nm), "%d3_%s_pit", p + 1, names[p]); save_bmp(nm);
		s_d.in_pit = false; s_d.speed = 212;
	}
	puts("Sectors (Original Second):");
	s_d.page = 1; s_d.sector_ok = true; s_d.sector_count = 3;
	/* Start in the middle of S3 (does not count), then lap 1: S1 -0.150, S2 -0.040, S3 +0.300 (reference stays) */
	s_d.sector = 3; s_d.delta_ms = 40; run(200);
	s_d.sector = 1; s_d.delta_ms = 0; run(200);
	s_d.delta_ms = -150; run(100);
	s_d.sector = 2; run(100); s_d.delta_ms = -190; run(100);
	s_d.sector = 3; run(100); s_d.delta_ms = 110; run(100);
	/* lap 2 */
	s_d.sector = 1; s_d.delta_ms = 0; run(100); s_d.delta_ms = -60; run(300);
	save_bmp("24_orig_second_sectors_lapstart");
	s_d.delta_ms = -142; run(100);
	s_d.sector = 2; run(100); s_d.delta_ms = -202; run(100);
	s_d.sector = 3; run(100); s_d.delta_ms = -148; run(300);
	save_bmp("25_orig_second_sectors");
	s_d.page = 2; run(500); save_bmp("35_race_sectors");
	s_d.page = 1; run(500);
	s_d.lap_invalid = true; run(200);
	save_bmp("26_orig_second_sectors_invalid");
	s_d.page = 2; run(6000); save_bmp("36_race_lap_invalid");
	s_d.lap_invalid = false; s_d.gap_ahead_cs = DASH_GAP_NONE; s_d.gap_behind_cs = 64;   /* leading, under pressure */
	s_d.session_left_s = DASH_GAP_NONE; s_d.session_laps_left = 3; run(300); save_bmp("37_race_leader_laps");
	s_d.gap_ahead_cs = 1234; s_d.gap_behind_cs = 12000; s_d.session_left_s = 4980; s_d.session_laps_left = DASH_LAPS_NONE;
	run(300); save_bmp("38_race_big_gaps_hours");
	s_d.race_info_ok = false; run(300); save_bmp("39_race_without_0x20E");
	s_d.race_info_ok = true; s_d.gap_ahead_cs = 87; s_d.gap_behind_cs = 214; s_d.session_left_s = 1425;
	s_d.lap_invalid = false;

	puts("F1 (page 4):");
	s_d.page = 4; s_d.gear = '7'; s_d.speed = 298; s_d.rpm_pct = 80;
	s_d.f1_ok = true; s_d.ers_pct = 72; s_d.deploy_mode = 1; s_d.ers_deployed_pct = 38; s_d.ers_harvest_pct = 61;
	s_d.f1_flags = DASH_F1_REG_2026 | DASH_F1_AERO_STRAIGHT | DASH_F1_AERO_AVAILABLE | DASH_F1_OT_AVAILABLE;
	s_d.aero_dist_m = 0; s_d.ot_dist_m = 0;
	run(400); save_bmp("54_f1_2026_straight");
	s_d.f1_flags = DASH_F1_REG_2026 | DASH_F1_OT_ACTIVE; s_d.aero_dist_m = 340; s_d.deploy_mode = 3; s_d.ers_pct = 41;
	run(400); save_bmp("55_f1_2026_corner_ot");
	s_d.f1_flags = DASH_F1_REG_2026; s_d.aero_dist_m = 0; s_d.ot_dist_m = 120; s_d.deploy_mode = 2; s_d.ers_pct = 88;
	run(400); save_bmp("56_f1_2026_ot_in");
	s_d.f1_flags = DASH_F1_DRS_ALLOWED; s_d.aero_dist_m = 82; s_d.deploy_mode = 1; s_d.ers_pct = 72;
	run(400); save_bmp("57_f1_drs_2025");
	s_d.f1_flags = DASH_F1_DRS_ALLOWED | DASH_F1_DRS_OPEN; s_d.aero_dist_m = 0;
	run(400); save_bmp("58_f1_drs_open");
	s_d.sector_ok = false; s_d.f1_ok = false;
	run(400); save_bmp("59_f1_without_f1_data");
	s_d.gear = '4'; s_d.speed = 212;

	puts("Firmware update (0x230/0x231):");
	/* wheel ESP first: it goes quiet in its bootloader, then reports DONE after the restart */
	s_d.upd_target = DASH_DEV_ESP; s_d.upd_phase = DASH_UPD_BOOTLOADER; s_d.upd_old_version = 0x010200;
	run(600); save_bmp("90_update_esp_bootloader");
	s_d.upd_phase = DASH_UPD_DONE; s_d.upd_percent = 100; s_d.upd_new_version = 0x010300;
	run(300);
	/* then the STM32 */
	s_d.upd_target = DASH_DEV_STM; s_d.upd_old_version = 0x020300; s_d.upd_new_version = 0;
	s_d.upd_phase = DASH_UPD_ERASE; s_d.upd_percent = 0; s_d.upd_kbps10 = 0; s_d.upd_seconds_left = 0xFFFF;
	run(400); save_bmp("91_update_stm_erase");
	s_d.upd_phase = DASH_UPD_TRANSFER; s_d.upd_percent = 57; s_d.upd_kbps10 = 62; s_d.upd_seconds_left = 38;
	run(300); save_bmp("92_update_stm_transfer");
	s_d.upd_phase = DASH_UPD_DONE; s_d.upd_percent = 100; s_d.upd_new_version = 0x020400;
	run(300); save_bmp("93_update_stm_done");
	s_d.upd_phase = DASH_UPD_TRANSFER; s_d.upd_percent = 63;
	run(100);
	s_d.upd_phase = DASH_UPD_FAILED; s_d.upd_error = 0xFF;
	run(300); save_bmp("94_update_stm_failed");
	s_d.upd_phase = DASH_UPD_IDLE;
	run(300); save_bmp("95_update_back_to_dash");

	puts("Clutch setup (multiswitch position 6):");
	s_d.page = 2; s_d.mode = DASH_MODE_CLUTCH; s_d.clutch_present = false;
	run(600); save_bmp("a0_clutch_no_levers");
	s_d.clutch_present = true; s_d.clutch_live_ok = true; s_d.bitepoint = 45; s_d.clutch = 0;
	s_d.clutch_raw[0] = 2780; s_d.clutch_raw[1] = 2790; s_d.clutch_cal_pct[0] = s_d.clutch_cal_pct[1] = 0xFF;
	s_d.clutch_left_pct = 0; s_d.clutch_right_pct = 0; s_d.clutch_flags = 0; s_d.clutch_deadzone = 0;
	run(400); save_bmp("a1_clutch_auto");
	/* wizard: hold the push button 1 s */
	s_d.enc_push = true; run(1100); s_d.enc_push = false; run(500);
	save_bmp("a2_clutch_step1_release");
	run(800);
	s_d.clutch_raw[0] = 2350; s_d.clutch_left_pct = 70; run(150); s_d.clutch_raw[0] = 2190; s_d.clutch_left_pct = 100;
	run(600); save_bmp("a3_clutch_step2_pull_left");
	run(600);
	s_d.clutch_raw[0] = 2780; s_d.clutch_left_pct = 0;
	s_d.clutch_raw[1] = 2200; s_d.clutch_right_pct = 100; run(1200);
	save_bmp("a4_clutch_done");
	/* the STM32 reports the stored values back */
	s_d.clutch_released[0] = 2780; s_d.clutch_pulled[0] = 2190; s_d.clutch_released[1] = 2790; s_d.clutch_pulled[1] = 2200;
	s_d.clutch_flags = DASH_CLUTCH_CAL_LEFT | DASH_CLUTCH_CAL_RIGHT | DASH_CLUTCH_SAVED; s_d.clutch_deadzone = 2;
	s_d.clutch_raw[0] = 2485; s_d.clutch_cal_pct[0] = 50; s_d.clutch_raw[1] = 2790; s_d.clutch_cal_pct[1] = 0;
	s_d.clutch = 23;
	run(2600); save_bmp("a5_clutch_calibrated_bite");
	s_d.enc_push = true; run(100); s_d.enc_push = false; run(100);
	s_d.enc_push = true; run(100); s_d.enc_push = false; run(100);   /* field: left pulled */
	s_d.enc_count = (uint16_t) (s_d.enc_count + 2); run(100);
	s_d.clutch_flags |= DASH_CLUTCH_SAVE_PENDING;
	run(200); save_bmp("a6_clutch_finetune_saving");
	printf("  clutch commands: %d\n", s_clutch_cmds);

	s_d.mode = 0; run(600); save_bmp("a7_clutch_left_back_to_race");

	puts("Settings (multiswitch position 7):");
	s_d.mode = DASH_MODE_SETTINGS; run(500); save_bmp("b0_settings");
	/* next field (low fuel), turn right: 3 laps -> example banner */
	s_d.enc_push = true; run(100); s_d.enc_push = false; run(100);
	s_d.enc_count = (uint16_t) (s_d.enc_count + 1); run(400); save_bmp("b1_settings_fuel_preview");
	s_d.enc_count = (uint16_t) (s_d.enc_count - 1); run(3500);
	s_d.mode = 0;

	puts("Pedal trace (page 8):");
	{
		race_data();
		s_d.page = DASH_PAGE_TRACE; s_d.gear = '3'; s_d.speed = 118;
		/* 10 s: full throttle, hard braking with a long release, exit, second braking with overlap */
		for (int i = 0; i < 200; i++) {
			float t = i * 0.05f;
			float thr, brk;
			if (t < 2.2f) thr = 100; else if (t < 2.5f) thr = 100 - (t - 2.2f) / 0.3f * 100;
			else if (t < 4.6f) thr = 0; else if (t < 6.2f) thr = (t - 4.6f) / 1.6f * 100; else if (t < 7.0f) thr = 100;
			else if (t < 7.4f) thr = 100 - (t - 7.0f) / 0.4f * 100; else if (t < 8.4f) thr = 0; else thr = (t - 8.4f) * 38;
			if (t < 2.35f) brk = 0; else if (t < 2.55f) brk = (t - 2.35f) / 0.2f * 94; else if (t < 3.0f) brk = 94 - (t - 2.55f) * 8;
			else if (t < 4.8f) brk = 90 - (t - 3.0f) / 1.8f * 90; else if (t < 7.2f) brk = 0;
			else if (t < 7.35f) brk = (t - 7.2f) / 0.15f * 78; else if (t < 8.6f) brk = 78 - (t - 7.35f) / 1.25f * 78; else brk = 0;
			s_d.throttle = (uint8_t) (thr < 0 ? 0 : thr > 100 ? 100 : thr);
			s_d.brake = (uint8_t) (brk < 0 ? 0 : brk > 100 ? 100 : brk);
			s_d.pedal_seq++;
			run(50);
		}
		save_bmp("d0_pedal_trace");

		/* RACE: gear tile and tyre tile showing the pedals (the same 10 s, of which the last 5 s) */
		s_d.page = DASH_PAGE_RACE;
		dash_settings_t vs = *ui_settings();
		vs.race_gear_view = DASH_GEAR_VIEW_PEDALS;
		ui_settings_update(&vs); run(300); save_bmp("d3_race_gear_pedals");
		vs.race_gear_view = DASH_GEAR_VIEW_GEAR; vs.race_tyre_view = DASH_TYRE_VIEW_PEDALS;
		ui_settings_update(&vs); run(300); save_bmp("d4_race_tyre_pedals");
		vs.race_tyre_view = DASH_TYRE_VIEW_BRAKES;
		ui_settings_update(&vs); run(300); save_bmp("d5_race_tyre_brakes");
		vs.race_tyre_view = DASH_TYRE_VIEW_TYRES;
		ui_settings_update(&vs); run(300);

		/* shift cue setting: frame + flash (two frames, one of them flashing), off */
		uint8_t rp = s_d.rpm_pct; s_d.rpm_pct = 98;
		vs.shift_cue = DASH_SHIFT_BLINK; ui_settings_update(&vs);
		run(300); save_bmp("d6_race_shift_flash_a"); run(75); save_bmp("d6_race_shift_flash_b");
		vs.shift_cue = DASH_SHIFT_OFF; ui_settings_update(&vs); run(100); save_bmp("d7_race_shift_off");
		vs.shift_cue = DASH_SHIFT_FRAME; ui_settings_update(&vs); s_d.rpm_pct = rp; run(100);
	}

	puts("Settings tabs INFO and TEST:");
	s_d.page = 2; s_d.mode = DASH_MODE_SETTINGS; s_d.can_ok = s_d.link_ok = s_d.telemetry_ok = true;
	s_d.esp_info_ok = true; s_d.esp_version = 0x010602; s_d.esp_can_state = 0; s_d.esp_tx_fail_pm = 4;
	s_d.esp_rx_rate = 46; s_d.esp_uptime_min = 72;
	s_d.stm_ok = true; s_d.stm_version = 0x010402; s_d.stm_nr = 1; s_d.hb_seen = (1u << 5) | (1u << 8); s_d.clutch_present = true; s_d.buttons_ok = true;
	s_d.can_rate = 412; s_d.sys_uptime_s = 4380; s_d.sys_heap_kb = 214; s_d.sys_psram_kb = 27650;
	run(500);
	s_d.enc_push = true; s_d.enc_push_bits = 0x04; run(1100); s_d.enc_push = false; s_d.enc_push_bits = 0; run(400);
	save_bmp("d1_settings_info");
	s_d.enc_push = true; s_d.enc_push_bits = 0x04; run(1100); s_d.enc_push = false; s_d.enc_push_bits = 0; run(400);
	s_d.enc_sum[0] = (int16_t) (s_d.enc_sum[0] + 3); run(100);
	s_d.enc_sum[4] = (int16_t) (s_d.enc_sum[4] - 1); run(500);
	s_d.buttons = (1ull << 1) | (1ull << (DASH_BTN_JOY_R + 1)); s_d.enc_push_bits = 0x02;
	s_d.clutch_left_pct = 62; s_d.clutch_right_pct = 4;
	s_d.enc_sum[4] = (int16_t) (s_d.enc_sum[4] - 1); run(150);
	save_bmp("d2_settings_test");
	s_d.buttons = 0; s_d.enc_push_bits = 0; s_d.buttons_ok = false; s_d.clutch_present = false;
	s_d.mode = 0; run(300); s_d.mode = DASH_MODE_SETTINGS; run(300);
	s_d.enc_push = true; run(1100); s_d.enc_push = false; run(100);
	s_d.enc_push = true; run(1100); s_d.enc_push = false; run(400);
	save_bmp("d3_settings_test_old_stm");
	s_d.mode = 0; s_d.buttons_ok = true; s_d.clutch_present = false; run(300);

	puts("Notifications (page RACE):");
	s_d.page = 2; s_d.lap = 13; run(800);
	s_d.lap = 14; s_d.last_lap_ms = 104512; run(200); s_d.best_lap_ms = 104512; run(700);
	save_bmp("c0_banner_best_lap");
	run(3500);
	s_d.fuel_laps_d = 20; s_d.fuel_l_d = 64; run(500); save_bmp("c1_banner_low_fuel");
	run(3500);
	s_d.flags = DASH_FLAG_BLUE; run(500); save_bmp("c2_banner_blue_flag");
	s_d.flags = 0; run(3500);
	s_d.page = 0; s_d.lap = 15; s_d.last_lap_ms = 105020; run(1100); save_bmp("c3_banner_lap_orig_main");
	run(3500);
	s_d.fuel_laps_d = 84; s_d.fuel_l_d = 423;

	s_d.page = 2;
	s_d.telemetry_ok = false; s_d.link_ok = false;
	run(2500); save_bmp("99_lost_link");
	return 0;
}
