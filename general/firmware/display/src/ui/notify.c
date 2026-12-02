/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * notify.c - see notify.h
 */
#include <stdio.h>
#include <string.h>
#include "notify.h"

#define NC_PURPLE 0xB45CFFu
#define NC_GREEN  0x22D36Bu
#define NC_RED    0xFF3B30u
#define NC_ORANGE 0xFF8A00u
#define NC_YELLOW 0xFFC400u
#define NC_BLUE   0x2F7BFFu
#define NC_GREY   0x8A94A3u
#define NC_WHITE  0xF2F4F7u
#define DEG "\xC2\xB0"   /* UTF-8 degree sign (in the fonts) */

static const char *const WHEEL_NAME[4] = { "FL", "FR", "RL", "RR" };

void nt_reset(notify_t *n) {
	memset(n, 0, sizeof(*n));
}

static void fmt_lap(char *buf, size_t len, uint32_t ms) {
	if (ms == 0) {
		snprintf(buf, len, "-:--.---");
		return;
	}
	snprintf(buf, len, "%u:%02u.%03u", (unsigned) (ms / 60000u), (unsigned) ((ms / 1000u) % 60u), (unsigned) (ms % 1000u));
}

static void fmt_gap(char *buf, size_t len, int32_t ms) {
	uint32_t a = (uint32_t) (ms < 0 ? -ms : ms);
	if (a > 99999u) a = 99999u;
	snprintf(buf, len, "%s%u.%03u", ms < 0 ? "-" : "+", (unsigned) (a / 1000u), (unsigned) (a % 1000u));
}

static void push(notify_t *n, nt_kind_t kind, uint32_t color, const char *title, const char *text, const char *value,
                 uint32_t value_color) {
	/* the same kind waiting already: replace it with the newer one */
	for (uint8_t i = 0; i < n->count; i++) {
		nt_msg_t *m = &n->q[(n->head + i) % NT_QUEUE];
		if (m->kind == kind) {
			snprintf(m->title, sizeof(m->title), "%s", title);
			snprintf(m->text, sizeof(m->text), "%s", text);
			snprintf(m->value, sizeof(m->value), "%s", value ? value : "");
			m->color = color;
			m->value_color = value_color;
			return;
		}
	}
	if (n->count == NT_QUEUE) {   /* full: drop the oldest */
		n->head = (uint8_t) ((n->head + 1) % NT_QUEUE);
		n->count--;
	}
	nt_msg_t *m = &n->q[(n->head + n->count) % NT_QUEUE];
	n->count++;
	m->kind = kind;
	m->color = color;
	m->value_color = value_color;
	snprintf(m->title, sizeof(m->title), "%s", title);
	snprintf(m->text, sizeof(m->text), "%s", text);
	snprintf(m->value, sizeof(m->value), "%s", value ? value : "");
}

bool nt_pop(notify_t *n, nt_msg_t *out) {
	if (n->count == 0) {
		return false;
	}
	*out = n->q[n->head];
	n->head = (uint8_t) ((n->head + 1) % NT_QUEUE);
	n->count--;
	return true;
}

/* ---------------------------------------------------------------- single checks */
static void lap_done(notify_t *n, const dash_data_t *d, const dash_settings_t *s) {
	uint32_t last = d->last_lap_ms, best = d->best_lap_ms, prevBest = n->best_ms;
	char t[24], v[16];
	bool isBest = best != 0 && best == last && (prevBest == 0 || best < prevBest);
	if (isBest && s->lap != DASH_LAP_OFF) {
		fmt_lap(t, sizeof(t), last);
		if (prevBest != 0) fmt_gap(v, sizeof(v), (int32_t) last - (int32_t) prevBest);
		else v[0] = 0;
		push(n, NT_BEST, NC_PURPLE, "NEW BEST LAP", t, v, NC_PURPLE);
	} else if (s->lap == DASH_LAP_EVERY) {
		char title[24];
		fmt_lap(t, sizeof(t), last);
		if (n->lap_no > 1) snprintf(title, sizeof(title), "LAP %u", (unsigned) (n->lap_no - 1));
		else snprintf(title, sizeof(title), "LAST LAP");
		int32_t gap = best ? (int32_t) last - (int32_t) best : 0;
		if (best) fmt_gap(v, sizeof(v), gap);
		else v[0] = 0;
		push(n, NT_LAP, NC_WHITE, title, t, v, gap <= 0 ? NC_GREEN : NC_RED);
	}
	if (best != 0) {
		n->best_ms = best;
	}
}

static void check_fuel(notify_t *n, const dash_data_t *d, const dash_settings_t *s) {
	uint16_t laps10 = d->fuel_laps_d;
	if (s->fuel_laps == 0 || laps10 == 0) {
		return;
	}
	uint16_t limit = (uint16_t) (s->fuel_laps * 10u);
	if (laps10 > limit + 10u) {          /* refuelled: arm again */
		n->fuel_warned = false;
		n->fuel_crit_warned = false;
		return;
	}
	char t[24], v[16];
	snprintf(v, sizeof(v), "%u.%u L", (unsigned) (d->fuel_l_d / 10u), (unsigned) (d->fuel_l_d % 10u));
	if (!n->fuel_warned && laps10 <= limit) {
		n->fuel_warned = true;
		if (laps10 <= 10u) n->fuel_crit_warned = true;
		snprintf(t, sizeof(t), "%u.%u LAPS LEFT", (unsigned) (laps10 / 10u), (unsigned) (laps10 % 10u));
		push(n, laps10 <= 10u ? NT_FUEL_CRIT : NT_FUEL, laps10 <= 10u ? NC_RED : NC_ORANGE,
		     laps10 <= 10u ? "FUEL CRITICAL" : "LOW FUEL", t, v, NC_WHITE);
	} else if (!n->fuel_crit_warned && laps10 <= 10u) {
		n->fuel_crit_warned = true;
		snprintf(t, sizeof(t), "%u.%u LAP LEFT", (unsigned) (laps10 / 10u), (unsigned) (laps10 % 10u));
		push(n, NT_FUEL_CRIT, NC_RED, "FUEL CRITICAL", t, v, NC_WHITE);
	}
}

static void check_position(notify_t *n, const dash_data_t *d, uint32_t now, bool enabled) {
	uint8_t p = d->position;
	if (p == 0) {
		return;
	}
	if (n->pos_shown == 0) {
		n->pos_shown = n->pos_cand = p;   /* first value: reference only */
		return;
	}
	if (p != n->pos_cand) {
		n->pos_cand = p;
		n->pos_since = now;
		return;
	}
	if (p != n->pos_shown && now - n->pos_since >= NT_POS_STABLE_MS) {
		if (enabled) {
			char t[24];
			snprintf(t, sizeof(t), "P%u  >  P%u", (unsigned) n->pos_shown, (unsigned) p);
			bool up = p < n->pos_shown;
			push(n, NT_POSITION, up ? NC_GREEN : NC_RED, up ? "POSITION GAINED" : "POSITION LOST", t,
			     up ? "UP" : "DOWN", up ? NC_GREEN : NC_RED);
		}
		n->pos_shown = p;
	}
}

static void check_tyres(notify_t *n, const dash_data_t *d, const dash_settings_t *s) {
	if (s->tyre_hot == 0) {
		return;
	}
	int hot = -1;
	uint8_t hotT = 0;
	bool allCool = true;
	for (int w = 0; w < 4; w++) {
		uint8_t m = 0;
		for (int k = 0; k < 3; k++) {
			if (d->tyre_temp[w][k] > m) m = d->tyre_temp[w][k];
		}
		if (m > s->tyre_hot && m > hotT) {
			hot = w;
			hotT = m;
		}
		if (m + 5u > s->tyre_hot) allCool = false;
	}
	if (hot >= 0 && !n->tyre_warned) {
		n->tyre_warned = true;
		char t[24], v[16];
		snprintf(t, sizeof(t), "%s %u" DEG "C", WHEEL_NAME[hot], (unsigned) hotT);
		snprintf(v, sizeof(v), "> %u" DEG, (unsigned) s->tyre_hot);
		push(n, NT_TYRES, NC_RED, "TYRES HOT", t, v, NC_RED);
	} else if (allCool) {
		n->tyre_warned = false;
	}
}

static void check_brakes(notify_t *n, const dash_data_t *d, const dash_settings_t *s) {
	if (s->brake_hot_10 == 0) {
		return;
	}
	uint16_t limit = (uint16_t) (s->brake_hot_10 * 10u);
	int hot = -1;
	uint16_t hotT = 0;
	bool allCool = true;
	for (int w = 0; w < 4; w++) {
		uint16_t t = d->brake_temp[w];
		if (t > limit && t > hotT) {
			hot = w;
			hotT = t;
		}
		if (t + 50u > limit) allCool = false;
	}
	if (hot >= 0 && !n->brake_warned) {
		n->brake_warned = true;
		char t[24], v[16];
		snprintf(t, sizeof(t), "%s %u" DEG "C", WHEEL_NAME[hot], (unsigned) hotT);
		snprintf(v, sizeof(v), "> %u" DEG, (unsigned) limit);
		push(n, NT_BRAKES, NC_ORANGE, "BRAKES HOT", t, v, NC_ORANGE);
	} else if (allCool) {
		n->brake_warned = false;
	}
}

static void check_flags(notify_t *n, const dash_data_t *d, bool enabled) {
	uint8_t rose = (uint8_t) (d->flags & ~n->flags_prev);
	n->flags_prev = d->flags;
	if (!enabled || rose == 0) {
		return;
	}
	/* most important first; one banner per change */
	if (rose & DASH_FLAG_CHECKERED) push(n, NT_FLAG, NC_WHITE, "CHECKERED FLAG", "SESSION OVER", "", 0);
	else if (rose & DASH_FLAG_BLACK) push(n, NT_FLAG, NC_GREY, "BLACK FLAG", "PIT NOW", "", 0);
	else if (rose & DASH_FLAG_YELLOW) push(n, NT_FLAG, NC_YELLOW, "YELLOW FLAG", "NO OVERTAKING", "", 0);
	else if (rose & DASH_FLAG_BLUE) push(n, NT_FLAG, NC_BLUE, "BLUE FLAG", "LET THEM PASS", "", 0);
	else if (rose & DASH_FLAG_WHITE) push(n, NT_FLAG, NC_WHITE, "WHITE FLAG", "SLOW CAR AHEAD", "", 0);
	else if (rose & DASH_FLAG_GREEN) push(n, NT_FLAG, NC_GREEN, "GREEN FLAG", "TRACK CLEAR", "", 0);
}

static void check_link(notify_t *n, const dash_data_t *d, uint32_t now, bool enabled) {
	if (d->telemetry_ok && !n->tel_prev) n->tel_since = now;
	if (d->link_ok && !n->link_prev) n->link_since = now;
	if (enabled && !d->link_ok && n->link_prev && now - n->link_since >= NT_LINK_ARM_MS) {
		push(n, NT_LINK, NC_RED, "RADIO LINK LOST", "NO DONGLE", "", 0);
	} else if (enabled && !d->telemetry_ok && n->tel_prev && d->link_ok && now - n->tel_since >= NT_LINK_ARM_MS) {
		push(n, NT_LINK, NC_RED, "TELEMETRY LOST", "SIMHUB STOPPED", "", 0);
	}
	n->tel_prev = d->telemetry_ok;
	n->link_prev = d->link_ok;
}

void nt_update(notify_t *n, const dash_data_t *d, const dash_settings_t *s, uint32_t now) {
	if (!n->init) {
		/* first call: take the values as they are, report only changes */
		n->init = true;
		n->last_lap_ms = d->last_lap_ms;
		n->best_ms = d->best_lap_ms;
		n->lap_no = d->lap;
		n->invalid_prev = d->lap_invalid;
		n->flags_prev = d->flags;
		n->tel_prev = d->telemetry_ok;
		n->link_prev = d->link_ok;
		n->tel_since = n->link_since = now;
		return;
	}
	check_link(n, d, now, s->link != 0);
	if (!d->telemetry_ok) {
		n->lap_pending = false;
		return;
	}

	/* lap: last lap changed -> evaluate a moment later (best lap arrives in the same frame or shortly after) */
	if (d->last_lap_ms != n->last_lap_ms) {
		n->last_lap_ms = d->last_lap_ms;
		if (d->last_lap_ms != 0) {
			n->lap_pending = true;
			n->lap_changed_ms = now;
			n->lap_no = d->lap;
		}
	}
	if (n->lap_pending && now - n->lap_changed_ms >= NT_LAP_SETTLE_MS) {
		n->lap_pending = false;
		lap_done(n, d, s);
	} else if (!n->lap_pending && d->best_lap_ms != 0 && (n->best_ms == 0 || d->best_lap_ms < n->best_ms)) {
		n->best_ms = d->best_lap_ms;   /* best lap without a lap change (e.g. joined a session) */
	}

	check_fuel(n, d, s);

	if (d->lap_invalid && !n->invalid_prev && d->sector_ok && s->lap_invalid) {
		push(n, NT_INVALID, NC_GREY, "LAP INVALID", "TRACK LIMITS", "", 0);
	}
	n->invalid_prev = d->lap_invalid;

	check_position(n, d, now, s->position != 0);
	check_tyres(n, d, s);
	check_brakes(n, d, s);
	check_flags(n, d, s->flags != 0);
}

void nt_preview(notify_t *n, nt_kind_t kind) {
	switch (kind) {
	case NT_LAP: push(n, NT_LAP, NC_WHITE, "LAP 12", "1:45.234", "+0.363", NC_RED); break;
	case NT_BEST: push(n, NT_BEST, NC_PURPLE, "NEW BEST LAP", "1:44.871", "-0.412", NC_PURPLE); break;
	case NT_FUEL: push(n, NT_FUEL, NC_ORANGE, "LOW FUEL", "2.0 LAPS LEFT", "6.4 L", NC_WHITE); break;
	case NT_FUEL_CRIT: push(n, NT_FUEL_CRIT, NC_RED, "FUEL CRITICAL", "1.0 LAP LEFT", "3.2 L", NC_WHITE); break;
	case NT_INVALID: push(n, NT_INVALID, NC_GREY, "LAP INVALID", "TRACK LIMITS", "", 0); break;
	case NT_POSITION: push(n, NT_POSITION, NC_GREEN, "POSITION GAINED", "P5  >  P4", "UP", NC_GREEN); break;
	case NT_TYRES: push(n, NT_TYRES, NC_RED, "TYRES HOT", "FR 112" DEG "C", "> 105" DEG, NC_RED); break;
	case NT_BRAKES: push(n, NT_BRAKES, NC_ORANGE, "BRAKES HOT", "RL 812" DEG "C", "> 750" DEG, NC_ORANGE); break;
	case NT_FLAG: push(n, NT_FLAG, NC_YELLOW, "YELLOW FLAG", "NO OVERTAKING", "", 0); break;
	case NT_LINK: push(n, NT_LINK, NC_RED, "TELEMETRY LOST", "SIMHUB STOPPED", "", 0); break;
	}
}
