/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x201 - status: [0] ESP [1] TC [2] ABS [3] TC|ABS active [4] limiter|pit [5] map [6] flags [7] RPM %
// [4] bit 0 = limiter on, blinking (STM/LEDs), bit 1 = pit lane, bit 2 = limiter on, steady (display 1.4.1+)
// SimHub Custom Serial Device, update message (JavaScript), recommended 20 Hz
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

var limiter = blink(Boolean($prop('PitLimiterOn')), 250, Boolean($prop('PitLimiterOn')));
var flags = b(num($prop('Flag_Black'))) | (b(num($prop('Flag_Blue'))) << 1) | (b(num($prop('Flag_Checkered'))) << 2)
  | (b(num($prop('Flag_Green'))) << 3) | (b(num($prop('Flag_White'))) << 4) | (b(num($prop('Flag_Yellow'))) << 5);
return frame(0x201, [0, i($prop('TCLevel')), i($prop('ABSLevel')),
  b(num($prop('TCActive'))) | (b(num($prop('ABSActive'))) << 1),
  b(limiter) | (b($prop('IsInPitLane')) << 1) | (b($prop('PitLimiterOn')) << 2),
  i($prop('EngineMap')), flags, i(Math.round(num($prop('CarSettings_CurrentDisplayedRPMPercent'))))]);
