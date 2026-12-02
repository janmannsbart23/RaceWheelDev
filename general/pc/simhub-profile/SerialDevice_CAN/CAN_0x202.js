/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x202 - km/h, rpm, BBal, position, lap, gear (character)
// SimHub Custom Serial Device, update message (JavaScript), recommended 30 Hz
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

var gear = String($prop('Gear') || 'N');
return frame(0x202, [].concat(u16(Math.round(num($prop('SpeedKmh')))), u16(Math.round(num($prop('Rpms')))),
  u8($prop('BrakeBias')), u8($prop('Position')), u8($prop('CurrentLap')), [gear.charCodeAt(0) & 0xFF]));
