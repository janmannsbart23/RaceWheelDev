/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test of the notifications (notify.c): tests/host/build.sh
#include <cstdio>
#include <cstring>
#include <string>
#include "ui/notify.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static notify_t n;
static dash_data_t d;
static dash_settings_t s;
static uint32_t now = 1000;

static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 25) { now += 25; nt_update(&n, &d, &s, now); } }
static std::string pop() { nt_msg_t m; if (!nt_pop(&n, &m)) return ""; return std::string(m.title) + "|" + m.text + "|" + m.value; }

int main() {
	nt_reset(&n);
	memset(&d, 0, sizeof(d));
	s.version = DASH_SETTINGS_VERSION; s.lap = DASH_LAP_EVERY; s.fuel_laps = 2; s.lap_invalid = 1; s.position = 1;
	s.tyre_hot = 110; s.brake_hot_10 = 80; s.flags = 1; s.link = 1; s.banner_s = 3; s.brightness = 100;
	d.telemetry_ok = d.link_ok = true;
	d.lap = 3; d.last_lap_ms = 106000; d.best_lap_ms = 105000; d.position = 5; d.fuel_laps_d = 80; d.fuel_l_d = 300;
	run(100);
	CHECK(pop() == "");   // start: values are only the reference

	// normal lap: gap to best, red
	d.lap = 4; d.last_lap_ms = 105363; run(300);
	CHECK(pop() == "");   // waits for the best lap
	run(400);
	CHECK(pop() == "LAP 3|1:45.363|+0.363");
	// new best: best arrives a little later than the last lap
	d.lap = 5; d.last_lap_ms = 104871; run(200); d.best_lap_ms = 104871; run(600);
	CHECK(pop() == "NEW BEST LAP|1:44.871|-0.129");
	// best only: normal lap does not report
	s.lap = DASH_LAP_BEST; d.lap = 6; d.last_lap_ms = 105500; run(700);
	CHECK(pop() == "");
	s.lap = DASH_LAP_EVERY;

	// fuel: threshold 2 laps, again at 1, re-armed by refuelling
	d.fuel_laps_d = 21; run(100); CHECK(pop() == "");
	d.fuel_laps_d = 20; d.fuel_l_d = 64; run(100); CHECK(pop() == "LOW FUEL|2.0 LAPS LEFT|6.4 L");
	d.fuel_laps_d = 15; run(100); CHECK(pop() == "");
	d.fuel_laps_d = 9; d.fuel_l_d = 30; run(100); CHECK(pop() == "FUEL CRITICAL|0.9 LAP LEFT|3.0 L");
	d.fuel_laps_d = 120; run(100); d.fuel_laps_d = 20; run(100); CHECK(pop().rfind("LOW FUEL", 0) == 0);

	// lap invalid (only with sector data)
	d.sector_ok = true; d.lap_invalid = true; run(100); CHECK(pop() == "LAP INVALID|TRACK LIMITS|");
	run(500); CHECK(pop() == "");
	d.lap_invalid = false; run(100);

	// position: stable 1.5 s
	d.position = 4; run(1000); CHECK(pop() == "");
	run(600); CHECK(pop() == "POSITION GAINED|P5  >  P4|UP");
	d.position = 6; run(200); d.position = 4; run(2000); CHECK(pop() == "");   // short dip: nothing
	s.position = 0; d.position = 7; run(2000); CHECK(pop() == ""); s.position = 1;

	// tyres / brakes hot, re-armed below the limit
	d.tyre_temp[1][1] = 112; run(100); CHECK(pop() == "TYRES HOT|FR 112\xC2\xB0" "C|> 110\xC2\xB0");
	d.tyre_temp[1][1] = 108; run(100); CHECK(pop() == "");   // still within 5 °C: not re-armed
	d.tyre_temp[1][1] = 100; run(100); d.tyre_temp[1][1] = 115; run(100); CHECK(pop().rfind("TYRES HOT", 0) == 0);
	d.brake_temp[2] = 812; run(100); CHECK(pop() == "BRAKES HOT|RL 812\xC2\xB0" "C|> 800\xC2\xB0");
	s.brake_hot_10 = 0; d.brake_temp[2] = 100; run(100); d.brake_temp[2] = 900; run(100); CHECK(pop() == "");

	// flags: rising bit only, most important first
	d.flags = DASH_FLAG_YELLOW; run(100); CHECK(pop() == "YELLOW FLAG|NO OVERTAKING|");
	run(500); CHECK(pop() == "");
	d.flags = DASH_FLAG_YELLOW | DASH_FLAG_BLUE; run(100); CHECK(pop() == "BLUE FLAG|LET THEM PASS|");
	d.flags = 0; run(100);

	// queue: same kind replaced, order kept
	d.flags = DASH_FLAG_GREEN; run(50); d.flags = 0; run(50); d.flags = DASH_FLAG_WHITE; run(50);
	d.position = 3; run(1600);
	CHECK(pop() == "WHITE FLAG|SLOW CAR AHEAD|");
	CHECK(pop().rfind("POSITION GAINED", 0) == 0);
	CHECK(pop() == "");

	// link lost after it was there for 5 s
	run(5000);
	d.telemetry_ok = false; run(100); CHECK(pop() == "TELEMETRY LOST|SIMHUB STOPPED|");
	d.telemetry_ok = true; run(1000); d.telemetry_ok = false; run(100); CHECK(pop() == "");   // only 1 s back

	// preview
	nt_preview(&n, NT_FUEL); CHECK(pop() == "LOW FUEL|2.0 LAPS LEFT|6.4 L");

	puts(fails ? "notify: FAIL" : "ok   notifications (lap, best, fuel, invalid, position, tyres, brakes, flags, link)");
	return fails ? 1 : 0;
}
