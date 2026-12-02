/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef UpdateMonitor_H
#define UpdateMonitor_H

// Follows a firmware update of a wheel node from the UDS traffic that passes the wheel ESP
// (web flasher -> dongle -> radio -> wheel CAN and back). Nothing changes on the PC side:
//   flash broadcast 0x1144TTFF byte 0 = 1 / 0   start / end, TT = target type
//   10 02, 34 (size), 36 + 76 <counter>, 37, 11 01   phases and bytes written
//   heartbeat 0x1144FTNN of the target          new version once the application runs again
// The state drives the LEDs (WheelUpdateLeds), the AdvancedGT3 TFT and the status frames
// 0x230/0x231 (RaceWheelCan.h) for the AdvancedDisplayWheel screen.
//
// Portable (host test), not thread-safe: the caller locks. Time comes from outside.

#include <stdint.h>
#include <RaceWheelCan.h>

#define UPD_TIMEOUT_MS 30000      // no UDS traffic of the target -> FAILED
#define UPD_RESTART_WAIT_MS 20000 // 11 01 / broadcast end without a heartbeat of the application -> FAILED
#define UPD_DONE_HOLD_MS 3000
#define UPD_FAILED_HOLD_MS 30000
#define UPD_STATUS_PERIOD_MS 100
#define UPD_VERSION_PERIOD_MS 500

static inline uint32_t UpdVersion(uint8_t major, uint8_t minor, uint8_t bugfix)
{
    return ((uint32_t)major << 16) | ((uint32_t)minor << 8) | bugfix;
}

struct SUpdateState
{
    uint8_t target = 0; // RW_DEVICE_TYPE_*
    uint8_t phase = RW_UPD_IDLE;
    uint8_t percent = 0;
    uint8_t error = 0;      // last negative response code, RW_UPD_ERR_TIMEOUT
    uint16_t kbps10 = 0;    // KB/s x10
    uint16_t secondsLeft = 0xFFFF;
    uint32_t bytes = 0;
    uint32_t total = 0;
    uint32_t oldVersion = 0; // UpdVersion(), 0 = unknown
    uint32_t newVersion = 0;
    uint32_t phaseMs = 0; // time of the last phase change

    bool Active() const { return phase != RW_UPD_IDLE; }
    bool Finished() const { return phase == RW_UPD_DONE || phase == RW_UPD_FAILED; }
};

class UpdateMonitor
{
public:
    /** own type/version (the wheel ESP itself sends no heartbeat on the CAN) */
    void SetOwnVersion(uint8_t type, uint32_t version);
    /** offer every frame: from the dongle (radio) and from the wheel CAN */
    void OnFrame(uint32_t id, bool ext, const uint8_t *data, uint8_t dlc, uint32_t nowMs);
    /** timeouts and hold times */
    void Tick(uint32_t nowMs);
    /** result of an update of the wheel ESP itself (after the restart into the new or old application) */
    void ReportSelf(bool ok, uint32_t oldVersion, uint32_t newVersion, uint32_t nowMs);
    /** next status frame to send on the wheel CAN; false = nothing due */
    bool NextFrame(uint32_t nowMs, uint32_t &id, uint8_t data[8]);

    const SUpdateState &State() const { return _s; }
    uint32_t VersionOf(uint8_t type) const { return type < 16 ? _versions[type] : 0; }

private:
    SUpdateState _s;
    uint32_t _versions[16] = {};
    uint32_t _lastTrafficMs = 0;
    uint32_t _transferStartMs = 0;
    bool _verified = false; // 77 received
    bool _ended = false;    // broadcast 0 received
    uint32_t _endMs = 0;
    // pending 36 block
    uint8_t _blockCtr = 0;
    uint16_t _blockLen = 0;
    bool _blockPending = false;
    int _countedCtr = -1;
    // request reassembly (only the first bytes are needed: 34 carries the size in the CF)
    uint8_t _req[16] = {};
    uint8_t _reqLen = 0;
    uint16_t _reqTotal = 0;
    // status frames
    bool _sendIdle = false;
    bool _forceStatus = false;
    uint32_t _lastStatusMs = 0;
    uint32_t _lastVersionMs = 0;

    void SetPhase(uint8_t phase, uint32_t nowMs);
    void Start(uint8_t type, uint32_t nowMs);
    void Fail(uint8_t error, uint32_t nowMs);
    void OnRequest(const uint8_t *data, uint8_t dlc, uint32_t nowMs);
    void OnRequestPdu(const uint8_t *p, uint16_t len, uint16_t total, uint32_t nowMs);
    void OnResponse(const uint8_t *data, uint8_t dlc, uint32_t nowMs);
    void CountBlock(uint32_t nowMs);
    void UpdateRate(uint32_t nowMs);
};

#endif
