/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// RaceWheel 0x20A - F1 25: ERS, DRS, active aero, overtake for the display's F1 page (ADW_Display 1.4.0+, page 4)
// [0] flags: bit 0 DRS allowed, 1 DRS open, 2 aero available, 3 aero straight mode, 4 overtake available,
//            5 overtake active, 6 2026 rules, 7 aero track only partial
// [1] ERS charge % x2  [2] deploy mode  [3] deployed this lap %  [4] harvested this lap % of limit
// [5..6] metres until active aero or DRS available  [7] metres until overtake available / 10
// In game: telemetry on, UDP format 2026 (otherwise active aero and overtake are missing). SimHub 9.11.14+.
// Outside F1 the script sends nothing, the display then shows DRS/ERS grey.
// SimHub Custom Serial Device, update message (JavaScript), recommended 10 Hz
//
// !!! The raw data names below are NOT verified. In SimHub with the game running, search
// !!! "Available properties" for the field names (m_drsAllowed, m_activeAeroMode, ...) and enter them here.
var RAW = 'DataCorePlugin.GameRawData.';
var P = {
  drsAllowed:  RAW + 'PlayerCarStatusData.m_drsAllowed',
  drsDistance: RAW + 'PlayerCarStatusData.m_drsActivationDistance',
  drsOpen:     RAW + 'PlayerCarTelemetryData.m_drs',
  ersStore:    RAW + 'PlayerCarStatusData.m_ersStoreEnergy',            // Joule
  deployMode:  RAW + 'PlayerCarStatusData.m_ersDeployMode',
  deployed:    RAW + 'PlayerCarStatusData.m_ersDeployedThisLap',        // Joule
  harvestK:    RAW + 'PlayerCarStatusData.m_ersHarvestedThisLapMGUK',   // Joule
  harvestH:    RAW + 'PlayerCarStatusData.m_ersHarvestedThisLapMGUH',   // Joule
  harvestLim:  RAW + 'PlayerCarStatusData.m_ersHarvestLimitPerLap',     // joules, new in 2026
  aeroMode:    RAW + 'PlayerCarTelemetry2Data.m_activeAeroMode',        // 0 corner, 1 straight
  aeroAvail:   RAW + 'PlayerCarTelemetry2Data.m_activeAeroAvailable',
  aeroDist:    RAW + 'PlayerCarTelemetry2Data.m_activeAeroActivationDistance',
  otAvail:     RAW + 'PlayerCarTelemetry2Data.m_overtakeAvailable',
  otActive:    RAW + 'PlayerCarTelemetry2Data.m_overtakeActive',
  otDist:      RAW + 'PlayerCarTelemetry2Data.m_overtakeActivationDistance',
  reg2026:     RAW + 'PlayerCarTelemetry2Data.m_2026Regulations',
  aeroPartial: RAW + 'PacketSessionData.m_activeAeroTrackStatus'      // 0 full, 1 partial
};
var ERS_MAX_J = 4000000;      // capacity is not in the telemetry; F1 25: 4 MJ, check with a full battery
var DEPLOY_MAX_J = 4000000;   // deployment per lap = 100 %

function num(v) { var n = Number(v); return isFinite(n) ? n : 0; }
function i(v) { var n = num(v); return n < 0 ? Math.ceil(n) : Math.floor(n); }
function p(name) { var v = $prop(name); return (v === null || v === undefined) ? 0 : v; }
function clamp(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
function hex2(v) { var s = (v & 0xFF).toString(16).toUpperCase(); return s.length < 2 ? '0' + s : s; }
function frame(id, bytes) {
  var s = 't' + ('00' + id.toString(16).toUpperCase()).slice(-3) + '8';
  for (var k = 0; k < 8; k++) { s += hex2(k < bytes.length ? bytes[k] : 0); }
  return s + '\r';
}

var game = String($prop('DataCorePlugin.CurrentGame') || '');
if (game.indexOf('F1') !== 0) { return ''; }

var reg = num(p(P.reg2026)) ? 1 : 0;
var flags = (num(p(P.drsAllowed)) ? 0x01 : 0) | (num(p(P.drsOpen)) ? 0x02 : 0)
          | (num(p(P.aeroAvail)) ? 0x04 : 0) | (num(p(P.aeroMode)) ? 0x08 : 0)
          | (num(p(P.otAvail)) ? 0x10 : 0) | (num(p(P.otActive)) ? 0x20 : 0)
          | (reg ? 0x40 : 0) | (num(p(P.aeroPartial)) ? 0x80 : 0);
var ers = clamp(Math.round(num(p(P.ersStore)) * 200 / ERS_MAX_J), 0, 200);
var deployed = clamp(Math.round(num(p(P.deployed)) * 100 / DEPLOY_MAX_J), 0, 100);
var lim = num(p(P.harvestLim));
var harvest = lim > 0 ? clamp(Math.round((num(p(P.harvestK)) + num(p(P.harvestH))) * 100 / lim), 0, 100) : 0;
var dist = clamp(i(reg ? p(P.aeroDist) : p(P.drsDistance)), 0, 65535);
var ot = clamp(Math.round(num(p(P.otDist)) / 10), 0, 255);
return frame(0x20A, [flags, ers, clamp(i(p(P.deployMode)), 0, 3), deployed, harvest, (dist >> 8) & 0xFF, dist & 0xFF, ot]);
