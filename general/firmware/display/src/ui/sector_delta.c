/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/* sector_delta.c - see sector_delta.h */
#include <string.h>
#include "sector_delta.h"

void sector_delta_reset(sector_delta_t *s) {
	memset(s, 0, sizeof(*s));
	s->cur = 0xFF;
	s->count = 3;
	/* Reference: the sectors of the reference lap itself have delta 0 */
	for (int i = 0; i < SECTOR_MAX; i++) {
		s->best_ms[i] = 0;
	}
}

static void clear_lap(sector_delta_t *s) {
	for (int i = 0; i < SECTOR_MAX; i++) {
		s->view[i].state = SECTOR_EMPTY;
		s->view[i].color = SECTOR_C_NONE;
		s->view[i].delta_ms = 0;
	}
	s->done_mask = 0;
}

/* sector i is done, d = its delta */
static void finish(sector_delta_t *s, uint8_t i, int32_t d) {
	sector_view_t *v = &s->view[i];
	v->delta_ms = d;
	v->state = SECTOR_DONE;
	if (s->partial) {
		/* joined in the middle of the sector: delta is wrong, does not count */
		v->color = SECTOR_C_INVALID;
		s->partial = false;
		return;
	}
	if (s->lap_invalid) {
		v->color = SECTOR_C_INVALID;
	} else if (d < s->best_ms[i]) {
		v->color = SECTOR_C_BEST;
		s->best_ms[i] = d;
	} else {
		v->color = d <= 0 ? SECTOR_C_FASTER : SECTOR_C_SLOWER;
	}
	s->done_mask |= (uint8_t) (1u << i);
}

/* Lap done: if it was faster than the reference lap, it becomes the new reference lap */
static void lap_done(sector_delta_t *s) {
	uint8_t all = (uint8_t) ((1u << s->count) - 1u);
	if (s->lap_invalid || (s->done_mask & all) != all) {
		return;
	}
	int32_t sum = 0;
	for (int i = 0; i < s->count; i++) {
		sum += s->view[i].delta_ms;
	}
	if (sum >= 0) {
		return;
	}
	for (int i = 0; i < s->count; i++) {
		int32_t b = s->best_ms[i] - s->view[i].delta_ms;
		s->best_ms[i] = b < 0 ? b : 0;
	}
}

void sector_delta_update(sector_delta_t *s, bool present, uint8_t sector, uint8_t count, int32_t delta_ms,
                         bool lap_invalid) {
	if (!present || count < 1 || count > SECTOR_MAX || sector < 1 || sector > count) {
		s->visible = false;
		s->cur = 0xFF;           /* start over after the gap, best values stay */
		s->last_delta_ms = delta_ms;
		return;
	}
	if (count != s->count) {     /* different track */
		sector_delta_reset(s);
		s->count = count;
	}
	s->visible = true;
	uint8_t sec = (uint8_t) (sector - 1u);
	bool new_lap = false;

	if (s->cur == 0xFF) {
		/* Joined in the middle of the lap: count from here, the started sector does not count */
		clear_lap(s);
		s->cur = sec;
		s->start_ms[sec] = delta_ms;
		s->lap_invalid = lap_invalid;
		s->partial = true;
	} else if (sec != s->cur) {
		if (sec == (uint8_t) ((s->cur + 1u) % count)) {
			/* at the finish line the game resets the delta to 0: the value before counts there */
			int32_t end = (sec == 0) ? s->last_delta_ms : delta_ms;
			finish(s, s->cur, end - s->start_ms[s->cur]);
			if (sec == 0) {
				lap_done(s);
				/* New lap: results of the previous one stay dimmed until replaced */
				for (int i = 0; i < SECTOR_MAX; i++) {
					if (s->view[i].state == SECTOR_DONE) {
						s->view[i].state = SECTOR_OLD;
					}
				}
				s->done_mask = 0;
				/* the old lap's invalid flag may still be set briefly at the line */
				s->lap_invalid = false;
				new_lap = true;
			}
		} else {
			/* jump (restart, pit, reset): discard the lap */
			clear_lap(s);
			s->lap_invalid = lap_invalid;
			s->partial = true;
		}
		s->cur = sec;
		s->start_ms[sec] = delta_ms;
	}

	if (!new_lap) {
		s->lap_invalid = s->lap_invalid || lap_invalid;
	}

	s->last_delta_ms = delta_ms;

	sector_view_t *v = &s->view[s->cur];
	v->state = SECTOR_LIVE;
	v->delta_ms = delta_ms - s->start_ms[s->cur];
	v->color = s->lap_invalid ? SECTOR_C_INVALID : (v->delta_ms <= 0 ? SECTOR_C_FASTER : SECTOR_C_SLOWER);
}
