/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * RwSlcan.h - CAN frame as an SLCAN line (Lawicel), classic CAN only (no CAN FD)
 *
 * Used by the dongle and the wheel ESP: every ESP-NOW packet contains exactly one SLCAN line,
 * exactly as it runs over USB between PC and dongle.
 *
 *   t<ID 3 hex><DLC><data 2*DLC hex>\r     standard ID (11 bit), e.g. "t22080102030405060708\r"
 *   T<ID 8 hex><DLC><data 2*DLC hex>\r     extended ID (29 bit)
 */
#ifndef RW_SLCAN_H
#define RW_SLCAN_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* A CAN frame (like SCANMessage, without CAN FD) */
typedef struct {
	uint32_t id;
	bool ext;          /* true = 29-Bit-ID */
	uint8_t dlc;       /* 0..8 */
	uint8_t data[8];
} RwCanFrame;

/* longest line: 'T' + 8 + 1 + 16 + '\r' */
#define RW_SLCAN_MAX_LINE 27

static inline int RwSlcanHex(char c) {
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

/* Check and parse an SLCAN line (a trailing '\r' is allowed). true = valid frame */
static inline bool RwSlcanParse(const char *line, size_t len, RwCanFrame *f) {
	if (len > 0 && line[len - 1] == '\r') {
		len--;
	}
	if (len < 5 || (line[0] != 't' && line[0] != 'T')) {
		return false;
	}
	bool ext = line[0] == 'T';
	size_t idLen = ext ? 8 : 3;
	if (len < 1 + idLen + 1) {
		return false;
	}
	uint32_t id = 0;
	for (size_t i = 0; i < idLen; i++) {
		int h = RwSlcanHex(line[1 + i]);
		if (h < 0) return false;
		id = (id << 4) | (uint32_t) h;
	}
	int dlc = RwSlcanHex(line[1 + idLen]);
	if (dlc < 0 || dlc > 8 || len != 1 + idLen + 1 + 2 * (size_t) dlc) {
		return false;
	}
	if (id > (ext ? 0x1FFFFFFFu : 0x7FFu)) {
		return false;
	}
	const char *p = line + 2 + idLen;
	memset(f->data, 0, sizeof(f->data));
	for (int i = 0; i < dlc; i++) {
		int hi = RwSlcanHex(p[2 * i]);
		int lo = RwSlcanHex(p[2 * i + 1]);
		if (hi < 0 || lo < 0) return false;
		f->data[i] = (uint8_t) ((hi << 4) | lo);
	}
	f->id = id;
	f->ext = ext;
	f->dlc = (uint8_t) dlc;
	return true;
}

/* Write a frame as an SLCAN line with '\r' (out: at least RW_SLCAN_MAX_LINE characters). Returns the length */
static inline size_t RwSlcanFormat(const RwCanFrame *f, char *out) {
	static const char RW_HEX_DIGITS[] = "0123456789ABCDEF"; // not HEX: macro from Arduino Print.h
	size_t n = 0;
	size_t idLen = f->ext ? 8 : 3;
	uint8_t dlc = f->dlc > 8 ? 8 : f->dlc;
	out[n++] = f->ext ? 'T' : 't';
	for (size_t i = 0; i < idLen; i++) {
		out[n++] = RW_HEX_DIGITS[(f->id >> (4 * (idLen - 1 - i))) & 0x0F];
	}
	out[n++] = RW_HEX_DIGITS[dlc];
	for (uint8_t i = 0; i < dlc; i++) {
		out[n++] = RW_HEX_DIGITS[f->data[i] >> 4];
		out[n++] = RW_HEX_DIGITS[f->data[i] & 0x0F];
	}
	out[n++] = '\r';
	return n;
}

/* Fill helper: standard ID, 8 data bytes */
static inline void RwCanFrameInit(RwCanFrame *f, uint32_t id, const uint8_t *data, uint8_t dlc) {
	f->id = id;
	f->ext = id > 0x7FFu;
	f->dlc = dlc > 8 ? 8 : dlc;
	memset(f->data, 0, sizeof(f->data));
	if (data != NULL) {
		memcpy(f->data, data, f->dlc);
	}
}

#endif /* RW_SLCAN_H */
