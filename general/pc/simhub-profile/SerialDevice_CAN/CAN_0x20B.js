/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x20B + 0x20D - tyre temperature inner / middle / outer for the RACE page (ADW_Display 1.4.1+)
// 0x20B: [0..2] front left inner, middle, outer  [3..5] front right inner, middle, outer   (°C, 0 = unknown)
// 0x20D: same for rear left / rear right
// The message sends both frames (two SLCAN lines).
// Check the property names in SimHub (Available properties): TyreTemperatureFrontLeftInner / ...Middle / ...Outer etc.
// If a game provides no zones, the tyre temperature TyreTemperatureFrontLeft etc. is used for all three.
// Colours on the display: below 65 blue, below 80 turquoise, up to 105 green, up to 115 yellow, above red
// (limits in general/firmware/display/src/ui/ui_race.c, TYRE_COLD ... TYRE_LIMIT).
// SimHub Custom Serial Device, update message (JavaScript), recommended 2 Hz
function num(v) { var n = Number(v); return isFinite(n) ? n : 0; }
function t(v) { var n = Math.round(num(v)); return n < 0 ? 0 : (n > 255 ? 255 : n); }
function hex2(v) { var s = (v & 0xFF).toString(16).toUpperCase(); return s.length < 2 ? '0' + s : s; }
function frame(id, bytes) {
  var s = 't' + ('00' + id.toString(16).toUpperCase()).slice(-3) + '8';
  for (var k = 0; k < 8; k++) { s += hex2(k < bytes.length ? bytes[k] : 0); }
  return s + '\r';
}
// [inner, middle, outer] of a tyre, e.g. tyre('FrontLeft')
function tyre(name) {
  var avg = t($prop('TyreTemperature' + name));
  var z = [t($prop('TyreTemperature' + name + 'Inner')), t($prop('TyreTemperature' + name + 'Middle')),
           t($prop('TyreTemperature' + name + 'Outer'))];
  if (!z[0] && !z[1] && !z[2]) { z = [avg, avg, avg]; }
  return z;
}

return frame(0x20B, tyre('FrontLeft').concat(tyre('FrontRight')))
     + frame(0x20D, tyre('RearLeft').concat(tyre('RearRight')));
