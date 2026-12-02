/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test of the clutch page logic (wizard, fine tuning, keep-alive): tests/host/build.sh
#include <cstdio>
#include <cstring>
#include <vector>
#include "ui/clutch_setup.h"

struct Cmd { uint8_t cmd, lever, which; uint16_t value; };
static std::vector<Cmd> g_cmds;
extern "C" void ui_clutch_cmd(uint8_t cmd, uint8_t lever, uint8_t which, uint16_t value) {
	g_cmds.push_back({ cmd, lever, which, value });
}

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static clutch_setup_t s;
static dash_data_t d;
static uint32_t now;

static void run(uint32_t ms, bool active = true) {
	for (uint32_t t = 0; t < ms; t += 25) {
		now += 25;
		cs_update(&s, &d, now, active);
	}
}
static void push(uint32_t ms) { d.enc_push = true; run(ms); d.enc_push = false; run(50); }
static int count(uint8_t cmd) { int n = 0; for (auto &c : g_cmds) n += c.cmd == cmd; return n; }

int main() {
	cs_reset(&s);
	memset(&d, 0, sizeof(d));
	d.clutch_present = true;
	d.clutch_live_ok = true;
	d.clutch_raw[0] = 2780; d.clutch_raw[1] = 2790;
	d.bitepoint = 50;

	// keep-alive only while active
	run(1000);
	CHECK(count(DASH_CLUTCH_CMD_SESSION) >= 3 && count(DASH_CLUTCH_CMD_SESSION) <= 5);
	g_cmds.clear();
	run(1000, false);
	CHECK(g_cmds.empty());

	// short push cycles the fields
	CHECK(s.field == CS_FIELD_BITE);
	push(100);
	CHECK(s.field == CS_FIELD_L_REL);
	for (int i = 0; i < CS_FIELD_COUNT - 1; i++) push(100);
	CHECK(s.field == CS_FIELD_BITE);

	// bite point: two steps -> 52, sent to the ESP
	g_cmds.clear();
	d.enc_count = (uint16_t) (d.enc_count + 2); run(50);
	CHECK(count(DASH_CLUTCH_CMD_SET_BITE) == 1 && g_cmds.back().value == 52);
	CHECK(cs_field_value(&s, &d, CS_FIELD_BITE) == 52);
	d.enc_count = (uint16_t) (d.enc_count - 5); run(50);      // turn back below the start, wraps
	CHECK(g_cmds.back().value == 47);
	d.bitepoint = 47; run(600);
	CHECK(!s.editing);

	// end point not calibrated yet -> turning does nothing
	push(100);                                     // L_REL
	g_cmds.clear();
	d.enc_count++; run(50);
	CHECK(count(DASH_CLUTCH_CMD_SET_ENDPOINT) == 0);

	// wizard: hold push 1 s
	push(1100);
	CHECK(s.step == CS_STEP_RELEASE);
	run(500); CHECK(s.step == CS_STEP_RELEASE && s.hold_pct > 30);
	d.clutch_raw[0] = 2800; run(100);               // moved -> starts again
	CHECK(s.hold_pct < 20);
	run(1100);
	CHECK(s.step == CS_STEP_PULL_LEFT && s.cap_rel[0] == 2800 && s.cap_rel[1] == 2790);
	run(2000); CHECK(s.step == CS_STEP_PULL_LEFT);   // not pulled: stays
	d.clutch_raw[0] = 2400; run(300);
	d.clutch_raw[0] = 2190; run(1100);
	CHECK(s.step == CS_STEP_PULL_RIGHT && s.cap_pul[0] == 2190);
	d.clutch_raw[1] = 2200; run(200);
	g_cmds.clear();
	push(100);                                     // short push captures right away
	CHECK(s.step == CS_STEP_DONE && s.cap_pul[1] == 2200);
	CHECK(count(DASH_CLUTCH_CMD_SET_ENDPOINT) == 4);
	run(2600);
	CHECK(s.step == CS_STEP_NONE);

	// fine tuning of an end point (STM reports it back)
	d.clutch_released[0] = 2800; d.clutch_pulled[0] = 2190;
	s.field = CS_FIELD_L_PUL;
	g_cmds.clear();
	d.enc_count = (uint16_t) (d.enc_count + 3); run(50);
	CHECK(count(DASH_CLUTCH_CMD_SET_ENDPOINT) == 1 && g_cmds.back().lever == 0 && g_cmds.back().which == 1 &&
	      g_cmds.back().value == 2190 + 3 * CS_STEP_RAW);

	// dead zone limited to 0..20
	s.field = CS_FIELD_DEADZONE;
	d.enc_count = (uint16_t) (d.enc_count + 40); run(50);
	CHECK(g_cmds.back().cmd == DASH_CLUTCH_CMD_SET_DEADZONE && g_cmds.back().value == CS_MAX_DEADZONE);

	// cancel the wizard with a long push: nothing sent
	push(1100); CHECK(s.step == CS_STEP_RELEASE);
	g_cmds.clear();
	push(1100); CHECK(s.step == CS_STEP_NONE);
	CHECK(count(DASH_CLUTCH_CMD_SET_ENDPOINT) == 0);

	// leaving the page cancels the wizard
	push(1100); CHECK(s.step == CS_STEP_RELEASE);
	run(100, false); CHECK(s.step == CS_STEP_NONE);

	// no raw values -> no progress
	push(1100);
	d.clutch_live_ok = false; run(2000);
	CHECK(s.step == CS_STEP_RELEASE && s.hold_pct == 0);

	puts(fails ? "clutch: FAIL" : "ok   clutch page (wizard, fields, keep-alive)");
	return fails ? 1 : 0;
}
