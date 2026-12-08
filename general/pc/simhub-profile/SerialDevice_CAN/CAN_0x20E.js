/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x20E - gaps and session for the info strip of the RACE page (ADW_Display 1.10.0+)
// [0..1] gap to the car ahead [2..3] to the car behind, each 1/100 s, 0xFFFF = no car / unknown
// [4..5] session time left in s, 0xFFFF = unknown or no time limit  [6] laps left, 0xFF = unknown
// The display shows the time left; without it (lap race) the laps left.
// Gaps: SimHub's relative gap of the persistent tracker. For live gaps set the gap calculation in
// SimHub to "Microsectors" - with "distance to time" some games only update it once per lap.
// Eigenschaftsnamen in SimHub pruefen (Available properties): PersistantTrackerPlugin.DriverAhead_00_Gap,
// DriverBehind_00_Gap, DriverAhead_00_Name, DataCorePlugin.GameData.SessionTimeLeft, RemainingLaps.
// SimHub Custom Serial Device, update message (JavaScript), recommended 5 Hz
function num(v) { var n = Number(v); return isFinite(n) ? n : 0; }
function hex2(v) { var s = (v & 0xFF).toString(16).toUpperCase(); return s.length < 2 ? '0' + s : s; }
function frame(id, bytes) {
  var s = 't' + ('00' + id.toString(16).toUpperCase()).slice(-3) + '8';
  for (var k = 0; k < 8; k++) { s += hex2(k < bytes.length ? bytes[k] : 0); }
  return s + '\r';
}
function u16(v) { return [(v >> 8) & 0xFF, v & 0xFF]; }

var NONE = 0xFFFF;
function gap(dir) {
  var name = $prop('PersistantTrackerPlugin.Driver' + dir + '_00_Name');
  if (name === null || name === undefined || String(name) === '') { return NONE; }
  var g = $prop('PersistantTrackerPlugin.Driver' + dir + '_00_Gap');
  if (g === null || g === undefined) { return NONE; }
  var cs = Math.round(Math.abs(num(g)) * 100);
  return cs >= NONE ? NONE - 1 : cs;
}

var left = num(timespantoseconds($prop('DataCorePlugin.GameData.SessionTimeLeft')));
var leftS = left > 0 ? Math.min(Math.round(left), NONE - 1) : NONE;   // 0 = lap race / no time limit
var laps = $prop('DataCorePlugin.GameData.RemainingLaps');
var lapsLeft = (laps === null || laps === undefined || num(laps) <= 0) ? 0xFF : Math.min(Math.round(num(laps)), 0xFE);

return frame(0x20E, [].concat(u16(gap('Ahead')), u16(gap('Behind')), u16(leftS), [lapsLeft, 0]));
