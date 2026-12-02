/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * clutch_setup.h - logic of the clutch page (no LVGL, tested on the PC: tests/host/test_clutch.cpp)
 *
 * Controls on the wheel (from 0x200): the left large encoder - push and turn (since 1.7.1).
 *   hold push 1 s        start the wizard / cancel it
 *   wizard               1 release both levers -> 2 pull left fully -> 3 pull right fully
 *                        each step captures by itself once the lever has been still for 1 s
 *                        (a short push captures right away); at the end the 4 end points go to the
 *                        STM32, which stores them in flash
 *   short push           next field: bite point, left released/pulled, right released/pulled, dead zone
 *   turn the encoder     change the selected field (bite point -> wheel ESP, rest -> STM32, both store it)
 * While the page is shown, a SESSION keep-alive makes the STM32 send its raw values (0x19A/0x19C).
 */
#ifndef ADW_CLUTCH_SETUP_H
#define ADW_CLUTCH_SETUP_H

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CS_HOLD_MS          1000u   /* lever still this long -> captured */
#define CS_STABLE_TOL       15u     /* raw counts that still count as "still" */
#define CS_MIN_TRAVEL       250u    /* pulled must be this far from released (raw counts) */
#define CS_LONG_PUSH_MS     1000u
#define CS_DONE_MS          2500u
#define CS_SESSION_MS       300u    /* keep-alive period */
#define CS_EDIT_IDLE_MS     400u    /* after this pause the field value is taken from the wheel again */
#define CS_STEP_RAW         4       /* raw counts per encoder step (end points) */
#define CS_MAX_DEADZONE     20

typedef enum {
	CS_STEP_NONE,       /* fine tuning */
	CS_STEP_RELEASE,
	CS_STEP_PULL_LEFT,
	CS_STEP_PULL_RIGHT,
	CS_STEP_DONE,
} cs_step_t;

typedef enum {
	CS_FIELD_BITE,
	CS_FIELD_L_REL,
	CS_FIELD_L_PUL,
	CS_FIELD_R_REL,
	CS_FIELD_R_PUL,
	CS_FIELD_DEADZONE,
	CS_FIELD_COUNT,
} cs_field_t;

typedef struct {
	cs_step_t step;
	cs_field_t field;
	uint8_t hold_pct;            /* progress of the current capture 0..100 (for the GUI) */
	uint16_t cap_rel[2];         /* captured in the wizard */
	uint16_t cap_pul[2];
	/* internal */
	uint32_t step_ms;
	uint16_t ref[2];             /* reference for "still" */
	uint32_t still_ms;
	bool still;
	uint16_t last_enc;
	bool enc_init;
	bool push_prev;
	uint32_t push_ms;
	bool long_fired;
	uint32_t session_ms;
	bool session_sent;
	int32_t edit_value;          /* value of the selected field while turning */
	uint32_t edit_ms;
	bool editing;
} clutch_setup_t;

void cs_reset(clutch_setup_t *s);

/* active = page shown. Sends the commands via ui_clutch_cmd(). */
void cs_update(clutch_setup_t *s, const dash_data_t *d, uint32_t now, bool active);

/* value of a field as currently stored on the wheel (or being edited) */
int32_t cs_field_value(const clutch_setup_t *s, const dash_data_t *d, cs_field_t f);

#ifdef __cplusplus
}
#endif

#endif
