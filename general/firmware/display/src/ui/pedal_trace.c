/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * pedal_trace.c - see pedal_trace.h
 */
#include <string.h>
#include "pedal_trace.h"

#define PT_MAX_CATCHUP 4u    /* several 0x205 between two GUI cycles: at most this many samples at once */
#define PT_MAX_DT_MS   200u  /* longer gaps (no telemetry) do not count as overlap time */

void pt_reset(pt_t *t) {
	memset(t, 0, sizeof(*t));
}

static uint16_t clamp16(uint32_t v) {
	return v > 0xFFFFu ? 0xFFFFu : (uint16_t) v;
}

static void add_sample(pt_t *t, uint8_t thr, uint8_t brk) {
	t->thr[t->head] = thr;
	t->brk[t->head] = brk;
	t->head = (uint16_t) ((t->head + 1u) % PT_SAMPLES);
	t->total++;
}

static void zone_step(pt_t *t, uint8_t thr, uint8_t brk, uint32_t now, uint32_t dt) {
	if (!t->in_zone) {
		if (brk >= PT_BRAKE_ON) {
			t->in_zone = true;
			t->zone_start_ms = now;
			t->zone_peak = brk;
			t->zone_peak_ms = now;
			t->zone_peak_sample = t->total - 1u;
			t->zone_overlap_ms = 0;
		}
		return;
	}
	if (brk > t->zone_peak) {
		t->zone_peak = brk;
		t->zone_peak_ms = now;
		t->zone_peak_sample = t->total - 1u;
	}
	if (thr >= PT_OVERLAP_ON && brk >= PT_OVERLAP_ON) {
		t->zone_overlap_ms += dt;
	}
	if (brk < PT_BRAKE_OFF) {
		t->in_zone = false;
		if (now - t->zone_start_ms >= PT_MIN_ZONE_MS) {
			t->have_zone = true;
			t->zone.peak = t->zone_peak;
			t->zone.to_peak_ms = clamp16(t->zone_peak_ms - t->zone_start_ms);
			t->zone.release_ms = clamp16(now - t->zone_peak_ms);
			t->zone.overlap_ms = clamp16(t->zone_overlap_ms);
			t->zone.peak_sample = t->zone_peak_sample;
		}
	}
}

void pt_update(pt_t *t, const dash_data_t *d, uint32_t now) {
	if (!t->seq_init) {
		t->seq_init = true;
		t->last_seq = d->pedal_seq;
		t->last_ms = now;
		return;
	}
	uint16_t n = (uint16_t) (d->pedal_seq - t->last_seq);
	if (n == 0) {
		return;
	}
	t->last_seq = d->pedal_seq;
	if (n > PT_MAX_CATCHUP) {
		n = PT_MAX_CATCHUP;
	}
	uint32_t dt = now - t->last_ms;
	if (dt > PT_MAX_DT_MS) {
		dt = 0;
	}
	t->last_ms = now;
	uint8_t thr = d->throttle > 100 ? 100 : d->throttle;
	uint8_t brk = d->brake > 100 ? 100 : d->brake;
	for (uint16_t i = 0; i < n; i++) {
		add_sample(t, thr, brk);
	}
	zone_step(t, thr, brk, now, dt);
}

uint16_t pt_count(const pt_t *t) {
	return t->total >= PT_SAMPLES ? PT_SAMPLES : (uint16_t) t->total;
}

static uint16_t index_of(const pt_t *t, uint16_t i) {
	uint16_t n = pt_count(t);
	return (uint16_t) ((t->head + PT_SAMPLES - n + i) % PT_SAMPLES);
}

uint8_t pt_throttle(const pt_t *t, uint16_t i) {
	return i < pt_count(t) ? t->thr[index_of(t, i)] : 0;
}

uint8_t pt_brake(const pt_t *t, uint16_t i) {
	return i < pt_count(t) ? t->brk[index_of(t, i)] : 0;
}

uint8_t pt_live_peak(const pt_t *t) {
	return t->in_zone ? t->zone_peak : 0;
}

bool pt_peak(const pt_t *t, uint8_t *peak, uint32_t *age) {
	uint8_t p = 0;
	uint32_t sample = 0;
	if (t->in_zone) {
		p = t->zone_peak;
		sample = t->zone_peak_sample;
	} else if (t->have_zone) {
		p = t->zone.peak;
		sample = t->zone.peak_sample;
	}
	if (p == 0 || t->total == 0) {
		return false;
	}
	uint32_t a = t->total - 1u - sample;
	if (a >= pt_count(t)) {
		return false;
	}
	*peak = p;
	*age = a;
	return true;
}
