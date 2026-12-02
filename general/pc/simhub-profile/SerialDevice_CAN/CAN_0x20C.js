/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x20C - sector for the display's sector deltas (ADW_Display 1.4.0+, page 1)
// [0] current sector 1..n (0 = unknown) [1] number of sectors [2] bit 0 = lap invalid
// The display computes the sector deltas itself from the delta in 0x207. The reference is the lap
// the delta in CAN_0x207.js refers to (currently session best: PersistantTrackerPlugin.SessionBestLiveDeltaSeconds).
// Eigenschaftsnamen in SimHub pruefen (Available properties): CurrentSectorIndex, SectorsCount, LapInvalidated.
// SimHub Custom Serial Device, update message (JavaScript), recommended 10 Hz
function num(v) { var n = Number(v); return isFinite(n) ? n : 0; }
function i(v) { var n = num(v); return n < 0 ? Math.ceil(n) : Math.floor(n); }
function hex2(v) { var s = (v & 0xFF).toString(16).toUpperCase(); return s.length < 2 ? '0' + s : s; }
function frame(id, bytes) {
  var s = 't' + ('00' + id.toString(16).toUpperCase()).slice(-3) + '8';
  for (var k = 0; k < 8; k++) { s += hex2(k < bytes.length ? bytes[k] : 0); }
  return s + '\r';
}

var sector = i($prop('DataCorePlugin.GameData.CurrentSectorIndex'));   // 1-based
var count = i($prop('DataCorePlugin.GameData.SectorsCount'));
if (count <= 0) { count = 3; }                                          // game reports no count
if (sector < 0 || sector > count) { sector = 0; }
var invalid = $prop('DataCorePlugin.GameData.LapInvalidated') ? 1 : 0;
return frame(0x20C, [sector, count, invalid]);
