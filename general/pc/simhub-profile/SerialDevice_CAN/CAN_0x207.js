/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x207 - Delta in ms (int32), positive = slower than the reference lap (as in the game)
// SimHub Custom Serial Device, update message (JavaScript), recommended 10 Hz
function num(v) { var n = Number(v); return isFinite(n) ? n : 0; }
function i(v) { var n = num(v); return n < 0 ? Math.ceil(n) : Math.floor(n); }
function b(v) { return v ? 1 : 0; }
function hex2(v) { var s = (v & 0xFF).toString(16).toUpperCase(); return s.length < 2 ? '0' + s : s; }
function u8(v) { return [i(v) & 0xFF]; }
function u16(v) { var x = i(v); return [(x >> 8) & 0xFF, x & 0xFF]; }               // big endian, also negative
function u32(v) { var x = i(v); return [(x >>> 24) & 0xFF, (x >>> 16) & 0xFF, (x >>> 8) & 0xFF, x & 0xFF]; }
function frame(id, bytes) {
  var s = 't' + ('00' + id.toString(16).toUpperCase()).slice(-3) + '8';
  for (var k = 0; k < 8; k++) { s += hex2(k < bytes.length ? bytes[k] : 0); }
  return s + '\r';
}

// SessionBestLiveDeltaSeconds already has the sign of the in-game delta (positive = slower).
// DELTA_SIGN = -1 would invert it.
var DELTA_SIGN = 1;
// limited to +-9.999 s (larger values, e.g. without a reference lap, are sent as +-9999 ms)
var ms = Math.round(DELTA_SIGN * num($prop('PersistantTrackerPlugin.SessionBestLiveDeltaSeconds')) * 1000);
if (ms > 9999) { ms = 9999; }
if (ms < -9999) { ms = -9999; }
return frame(0x207, u32(ms));
