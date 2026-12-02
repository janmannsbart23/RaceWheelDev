/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * clutch_setup.c - see clutch_setup.h
 */
#include <string.h>
#include "clutch_setup.h"

#define LEFT  0
#define RIGHT 1

void cs_reset(clutch_setup_t *s) {
	memset(s, 0, sizeof(*s));
	s->step = CS_STEP_NONE;
	s->field = CS_FIELD_BITE;
}

static uint16_t udiff(uint16_t a, uint16_t b) {
	return a > b ? (uint16_t) (a - b) : (uint16_t) (b - a);
}

static void enter(clutch_setup_t *s, cs_step_t st, uint32_t now) {
	s->step = st;
	s->step_ms = now;
	s->still = false;
	s->hold_pct = 0;
}

int32_t cs_field_value(const clutch_setup_t *s, const dash_data_t *d, cs_field_t f) {
	if (s->editing && f == s->field) {
		return s->edit_value;
	}
	switch (f) {
	case CS_FIELD_BITE: return d->bitepoint;
	case CS_FIELD_L_REL: return d->clutch_released[LEFT];
	case CS_FIELD_L_PUL: return d->clutch_pulled[LEFT];
	case CS_FIELD_R_REL: return d->clutch_released[RIGHT];
	case CS_FIELD_R_PUL: return d->clutch_pulled[RIGHT];
	case CS_FIELD_DEADZONE: return d->clutch_deadzone;
	default: return 0;
	}
}

static void send_field(cs_field_t f, int32_t v) {
	switch (f) {
	case CS_FIELD_BITE:
		ui_clutch_cmd(DASH_CLUTCH_CMD_SET_BITE, 0, 0, (uint16_t) v);
		break;
	case CS_FIELD_DEADZONE:
		ui_clutch_cmd(DASH_CLUTCH_CMD_SET_DEADZONE, 0, 0, (uint16_t) v);
		break;
	default: {
		uint8_t lever = (f == CS_FIELD_L_REL || f == CS_FIELD_L_PUL) ? LEFT : RIGHT;
		uint8_t which = (f == CS_FIELD_L_PUL || f == CS_FIELD_R_PUL) ? 1 : 0;
		ui_clutch_cmd(DASH_CLUTCH_CMD_SET_ENDPOINT, lever, which, (uint16_t) v);
		break;
	}
	}
}

/* encoder steps in the fine tuning */
static void turn(clutch_setup_t *s, const dash_data_t *d, int32_t steps, uint32_t now) {
	if (!s->editing || now - s->edit_ms > CS_EDIT_IDLE_MS) {
		s->edit_value = cs_field_value(s, d, s->field);
	}
	int32_t v = s->edit_value, lo = 0, hi;
	switch (s->field) {
	case CS_FIELD_BITE: v += steps; hi = 100; break;
	case CS_FIELD_DEADZONE: v += steps; hi = CS_MAX_DEADZONE; break;
	default:
		if (v == 0) {
			return;            /* end point not set yet: run the wizard first */
		}
		v += steps * CS_STEP_RAW; lo = 1; hi = 4095;
		break;
	}
	if (v < lo) v = lo;
	if (v > hi) v = hi;
	s->editing = true;
	s->edit_ms = now;
	if (v != s->edit_value || s->field == CS_FIELD_BITE) {
		s->edit_value = v;
		send_field(s->field, v);
	}
}

/* lever still for CS_HOLD_MS? Returns true once */
static bool held_still(clutch_setup_t *s, const uint16_t raw[2], bool both, int lever, uint32_t now) {
	bool moved = both ? (udiff(raw[0], s->ref[0]) > CS_STABLE_TOL || udiff(raw[1], s->ref[1]) > CS_STABLE_TOL)
	                  : udiff(raw[lever], s->ref[lever]) > CS_STABLE_TOL;
	if (!s->still || moved) {
		s->ref[0] = raw[0];
		s->ref[1] = raw[1];
		s->still = true;
		s->still_ms = now;
		s->hold_pct = 0;
		return false;
	}
	uint32_t t = now - s->still_ms;
	s->hold_pct = (uint8_t) (t >= CS_HOLD_MS ? 100 : t * 100u / CS_HOLD_MS);
	return t >= CS_HOLD_MS;
}

static void finish(clutch_setup_t *s, uint32_t now) {
	for (uint8_t l = 0; l < 2; l++) {
		ui_clutch_cmd(DASH_CLUTCH_CMD_SET_ENDPOINT, l, 0, s->cap_rel[l]);
		ui_clutch_cmd(DASH_CLUTCH_CMD_SET_ENDPOINT, l, 1, s->cap_pul[l]);
	}
	enter(s, CS_STEP_DONE, now);
}

/* one wizard step; capture = short push (capture right away if possible) */
static void wizard(clutch_setup_t *s, const dash_data_t *d, bool capture, uint32_t now) {
	if (!d->clutch_live_ok) {
		s->still = false;
		s->hold_pct = 0;
		return;
	}
	const uint16_t *raw = d->clutch_raw;
	switch (s->step) {
	case CS_STEP_RELEASE:
		if (held_still(s, raw, true, 0, now) || capture) {
			s->cap_rel[LEFT] = raw[LEFT];
			s->cap_rel[RIGHT] = raw[RIGHT];
			enter(s, CS_STEP_PULL_LEFT, now);
		}
		break;
	case CS_STEP_PULL_LEFT:
	case CS_STEP_PULL_RIGHT: {
		int l = s->step == CS_STEP_PULL_LEFT ? LEFT : RIGHT;
		bool far = udiff(raw[l], s->cap_rel[l]) >= CS_MIN_TRAVEL;
		bool still = held_still(s, raw, false, l, now);
		if (!far) {
			s->hold_pct = 0;   /* not pulled yet: no progress */
		}
		if (far && (still || capture)) {
			s->cap_pul[l] = raw[l];
			if (l == LEFT) {
				enter(s, CS_STEP_PULL_RIGHT, now);
			} else {
				finish(s, now);
			}
		}
		break;
	}
	case CS_STEP_DONE:
		if (now - s->step_ms >= CS_DONE_MS) {
			enter(s, CS_STEP_NONE, now);
		}
		break;
	default:
		break;
	}
}

void cs_update(clutch_setup_t *s, const dash_data_t *d, uint32_t now, bool active) {
	if (!active) {
		/* page left: cancel the wizard, re-read the encoder when coming back */
		if (s->step != CS_STEP_NONE && s->step != CS_STEP_DONE) {
			enter(s, CS_STEP_NONE, now);
		}
		s->enc_init = false;
		s->push_prev = d->enc_push;
		s->long_fired = d->enc_push;   /* a push held while switching pages does not count */
		s->editing = false;
		return;
	}

	/* keep-alive: the STM32 sends raw values and end points only while we ask for them */
	if (!s->session_sent || now - s->session_ms >= CS_SESSION_MS) {
		s->session_sent = true;
		s->session_ms = now;
		ui_clutch_cmd(DASH_CLUTCH_CMD_SESSION, 0, 0, 0);
	}
	if (!d->clutch_present) {
		return;
	}

	/* push button: short = next field / capture, long = start / cancel the wizard */
	bool shortPush = false;
	if (d->enc_push && !s->push_prev) {
		s->push_ms = now;
		s->long_fired = false;
	}
	if (d->enc_push && !s->long_fired && now - s->push_ms >= CS_LONG_PUSH_MS) {
		s->long_fired = true;
		if (s->step == CS_STEP_NONE || s->step == CS_STEP_DONE) {
			memset(s->cap_rel, 0, sizeof(s->cap_rel));
			memset(s->cap_pul, 0, sizeof(s->cap_pul));
			enter(s, CS_STEP_RELEASE, now);
		} else {
			enter(s, CS_STEP_NONE, now);   /* cancelled: nothing was sent */
		}
	}
	if (!d->enc_push && s->push_prev && !s->long_fired) {
		shortPush = true;
	}
	s->push_prev = d->enc_push;

	/* encoder */
	int32_t steps = 0;
	if (!s->enc_init) {
		s->enc_init = true;
		s->last_enc = d->enc_count;
	} else {
		steps = (int16_t) (uint16_t) (d->enc_count - s->last_enc);
		s->last_enc = d->enc_count;
	}

	if (s->step == CS_STEP_NONE) {
		if (shortPush) {
			s->field = (cs_field_t) ((s->field + 1) % CS_FIELD_COUNT);
			s->editing = false;
		}
		if (steps != 0) {
			turn(s, d, steps, now);
		}
		if (s->editing && now - s->edit_ms > CS_EDIT_IDLE_MS) {
			s->editing = false;   /* show the value the wheel reports again */
		}
	} else {
		wizard(s, d, shortPush, now);
	}
}
