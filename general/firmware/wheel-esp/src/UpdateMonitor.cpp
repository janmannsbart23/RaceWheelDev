/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "UpdateMonitor.hpp"
#include <string.h>

void UpdateMonitor::SetOwnVersion(uint8_t type, uint32_t version)
{
    if (type < 16)
        _versions[type] = version;
}

void UpdateMonitor::SetPhase(uint8_t phase, uint32_t nowMs)
{
    if (_s.phase == phase)
        return;
    _s.phase = phase;
    _s.phaseMs = nowMs;
    if (phase == RW_UPD_VERIFY || phase == RW_UPD_RESTART || phase == RW_UPD_DONE)
    {
        if (_s.total)
            _s.bytes = _s.total;
        _s.percent = 100;
        _s.secondsLeft = 0;
    }
    _forceStatus = true;
}

void UpdateMonitor::Start(uint8_t type, uint32_t nowMs)
{
    _s = SUpdateState();
    _s.target = type;
    _s.oldVersion = VersionOf(type);
    _verified = false;
    _ended = false;
    _blockPending = false;
    _countedCtr = -1;
    _reqTotal = 0;
    _reqLen = 0;
    _sendIdle = false;
    _lastTrafficMs = nowMs;
    _lastVersionMs = nowMs - UPD_VERSION_PERIOD_MS;
    _s.phase = 0xFF; // SetPhase always takes ANNOUNCE
    SetPhase(RW_UPD_ANNOUNCE, nowMs);
}

void UpdateMonitor::Fail(uint8_t error, uint32_t nowMs)
{
    if (error)
        _s.error = error;
    SetPhase(RW_UPD_FAILED, nowMs);
}

void UpdateMonitor::ReportSelf(bool ok, uint32_t oldVersion, uint32_t newVersion, uint32_t nowMs)
{
    Start(RW_DEVICE_TYPE_ESP, nowMs);
    _s.oldVersion = oldVersion;
    _s.newVersion = newVersion;
    if (ok)
        SetPhase(RW_UPD_DONE, nowMs);
    else
        Fail(0, nowMs);
}

void UpdateMonitor::OnFrame(uint32_t id, bool ext, const uint8_t *d, uint8_t dlc, uint32_t nowMs)
{
    if (!ext || (id & 0xFFFF0000u) != 0x11440000u || dlc == 0)
        return;
    const uint8_t b2 = (id >> 8) & 0xFF;
    const uint8_t nn = id & 0xFF;
    const bool tracking = _s.Active() && !_s.Finished();

    if ((b2 & 0xF0) == 0xF0) // heartbeat 0x1144FTNN
    {
        const uint8_t type = b2 & 0x0F;
        if (dlc < 7)
            return;
        const bool boot = (d[1] & 0x10) != 0;
        if (tracking && type == _s.target)
            _lastTrafficMs = nowMs;
        if (boot)
            return;
        _versions[type] = UpdVersion(d[4], d[5], d[6]);
        if (tracking && type == _s.target && (_verified || _s.phase == RW_UPD_RESTART))
        {
            _s.newVersion = _versions[type];
            SetPhase(RW_UPD_DONE, nowMs);
        }
        return;
    }

    const uint8_t type = b2;
    if (nn == 0xFF) // flash broadcast 0x1144TTFF
    {
        if (d[0] == 1 && !(tracking && type == _s.target))
            Start(type, nowMs);
        else if (d[0] == 0 && tracking && type == _s.target)
        {
            _ended = true;
            _endMs = nowMs;
            if (!_verified && _s.phase < RW_UPD_RESTART)
                Fail(0, nowMs);
        }
        return;
    }

    if (nn >= 0x40 && nn < 0x80) // response
    {
        if (tracking && type == _s.target)
            OnResponse(d, dlc, nowMs);
        return;
    }
    if (nn >= 0x40)
        return;

    // request: 10 02 without a broadcast (UDS tool) starts as well
    if (!tracking && (d[0] >> 4) == 0 && dlc >= 3 && d[1] == 0x10 && d[2] == 0x02 &&
        (type == RW_DEVICE_TYPE_STM || type == RW_DEVICE_TYPE_ESP || type == RW_DEVICE_TYPE_DISPLAY))
        Start(type, nowMs);
    if (_s.Active() && !_s.Finished() && type == _s.target)
        OnRequest(d, dlc, nowMs);
}

void UpdateMonitor::OnRequest(const uint8_t *d, uint8_t dlc, uint32_t nowMs)
{
    _lastTrafficMs = nowMs;
    switch (d[0] >> 4)
    {
    case 0: // single frame
    {
        uint8_t len = d[0] & 0x0F;
        if (len > dlc - 1)
            len = dlc - 1;
        _reqTotal = 0;
        OnRequestPdu(d + 1, len, len, nowMs);
        break;
    }
    case 1: // first frame
    {
        if (dlc < 3)
            return;
        _reqTotal = ((d[0] & 0x0F) << 8) | d[1];
        _reqLen = 0;
        for (uint8_t i = 2; i < dlc && _reqLen < sizeof(_req); i++)
            _req[_reqLen++] = d[i];
        if (_req[0] != 0x34) // 36 only needs counter and length
        {
            OnRequestPdu(_req, _reqLen, _reqTotal, nowMs);
            _reqTotal = 0;
        }
        break;
    }
    case 2: // consecutive frame
        if (!_reqTotal)
            return;
        for (uint8_t i = 1; i < dlc && _reqLen < sizeof(_req) && _reqLen < _reqTotal; i++)
            _req[_reqLen++] = d[i];
        if (_reqLen >= 11 || _reqLen >= _reqTotal)
        {
            OnRequestPdu(_req, _reqLen, _reqTotal, nowMs);
            _reqTotal = 0;
        }
        break;
    default: // flow control
        break;
    }
}

void UpdateMonitor::OnRequestPdu(const uint8_t *p, uint16_t len, uint16_t total, uint32_t nowMs)
{
    if (len == 0)
        return;
    switch (p[0])
    {
    case 0x10:
        if (len >= 2 && p[1] == 0x02 && _s.phase < RW_UPD_BOOTLOADER)
            SetPhase(RW_UPD_BOOTLOADER, nowMs);
        break;
    case 0x34: // 34 00 44 <address 4> <size 4>
        if (len >= 11)
        {
            _s.total = ((uint32_t)p[7] << 24) | ((uint32_t)p[8] << 16) | ((uint32_t)p[9] << 8) | p[10];
            _s.bytes = 0;
            _s.percent = 0;
            _countedCtr = -1;
            SetPhase(RW_UPD_ERASE, nowMs);
        }
        break;
    case 0x36:
        if (len >= 2 && total >= 2)
        {
            _blockCtr = p[1];
            _blockLen = total - 2;
            _blockPending = true;
        }
        break;
    case 0x37:
        SetPhase(RW_UPD_VERIFY, nowMs);
        break;
    case 0x11:
        if (_verified)
            SetPhase(RW_UPD_RESTART, nowMs);
        break;
    default:
        break;
    }
}

void UpdateMonitor::OnResponse(const uint8_t *d, uint8_t dlc, uint32_t nowMs)
{
    _lastTrafficMs = nowMs;
    const uint8_t pci = d[0] >> 4;
    if (pci > 1)
        return;
    const uint8_t *p = pci == 0 ? d + 1 : d + 2;
    const uint8_t len = pci == 0 ? (d[0] & 0x0F) : (uint8_t)(dlc - 2);
    if (len == 0 || len > dlc - (p - d))
        return;
    switch (p[0])
    {
    case 0x74:
        _transferStartMs = nowMs;
        _s.bytes = 0;
        SetPhase(RW_UPD_TRANSFER, nowMs);
        break;
    case 0x76:
        if (len >= 2 && _blockPending && p[1] == _blockCtr)
            CountBlock(nowMs);
        break;
    case 0x77:
        _verified = true;
        break;
    case 0x51:
        if (_verified)
            SetPhase(RW_UPD_RESTART, nowMs);
        break;
    case 0x7F:
        if (len < 3)
            break;
        if (p[2] == 0x78) // response pending
            break;
        if (p[1] == 0x36 && p[2] == 0x73 && _blockPending) // block had already been written
            CountBlock(nowMs);
        else
            _s.error = p[2];
        break;
    default:
        break;
    }
}

void UpdateMonitor::CountBlock(uint32_t nowMs)
{
    _blockPending = false;
    if ((int)_blockCtr == _countedCtr)
        return;
    _countedCtr = _blockCtr;
    if (_s.phase < RW_UPD_TRANSFER)
    {
        _transferStartMs = nowMs;
        SetPhase(RW_UPD_TRANSFER, nowMs);
    }
    _s.bytes += _blockLen;
    if (_s.total && _s.bytes > _s.total)
        _s.bytes = _s.total;
    _s.percent = _s.total ? (uint8_t)((uint64_t)_s.bytes * 100 / _s.total) : 0;
    UpdateRate(nowMs);
}

void UpdateMonitor::UpdateRate(uint32_t nowMs)
{
    const uint32_t el = nowMs - _transferStartMs;
    if (el < 500 || _s.bytes == 0)
        return;
    uint64_t k = (uint64_t)_s.bytes * 10000 / 1024 / el; // KB/s x10
    _s.kbps10 = k > 0xFFFF ? 0xFFFF : (uint16_t)k;
    if (_s.total >= _s.bytes)
    {
        uint64_t left = (uint64_t)(_s.total - _s.bytes) * el / _s.bytes / 1000;
        _s.secondsLeft = left > 0xFFFE ? 0xFFFE : (uint16_t)left;
    }
}

void UpdateMonitor::Tick(uint32_t nowMs)
{
    if (!_s.Active())
        return;
    const uint32_t inPhase = nowMs - _s.phaseMs;
    if (_s.phase == RW_UPD_DONE || _s.phase == RW_UPD_FAILED)
    {
        if (inPhase >= (_s.phase == RW_UPD_DONE ? UPD_DONE_HOLD_MS : UPD_FAILED_HOLD_MS))
        {
            _s.phase = RW_UPD_IDLE;
            _s.phaseMs = nowMs;
            _sendIdle = true;
        }
        return;
    }
    const uint32_t quiet = nowMs - _lastTrafficMs;
    if (_verified || _s.phase == RW_UPD_RESTART)
    {
        if (quiet >= UPD_RESTART_WAIT_MS)
            Fail(RW_UPD_ERR_TIMEOUT, nowMs);
    }
    else if (quiet >= UPD_TIMEOUT_MS)
        Fail(RW_UPD_ERR_TIMEOUT, nowMs);
}

bool UpdateMonitor::NextFrame(uint32_t nowMs, uint32_t &id, uint8_t data[8])
{
    memset(data, 0, 8);
    if (!_s.Active())
    {
        if (!_sendIdle)
            return false;
        _sendIdle = false;
        id = RW_CAN_UPDATE_STATUS;
        data[0] = _s.target;
        data[1] = RW_UPD_IDLE;
        RwPutU16(data + 6, 0xFFFF);
        return true;
    }
    if (_forceStatus || (uint32_t)(nowMs - _lastStatusMs) >= UPD_STATUS_PERIOD_MS)
    {
        _forceStatus = false;
        _lastStatusMs = nowMs;
        id = RW_CAN_UPDATE_STATUS;
        data[0] = _s.target;
        data[1] = _s.phase;
        data[2] = _s.percent;
        data[3] = _s.error;
        RwPutU16(data + 4, _s.kbps10);
        RwPutU16(data + 6, _s.secondsLeft);
        return true;
    }
    if ((uint32_t)(nowMs - _lastVersionMs) >= UPD_VERSION_PERIOD_MS)
    {
        _lastVersionMs = nowMs;
        id = RW_CAN_UPDATE_VERSION;
        data[0] = _s.target;
        data[1] = (uint8_t)(_s.oldVersion >> 16);
        data[2] = (uint8_t)(_s.oldVersion >> 8);
        data[3] = (uint8_t)_s.oldVersion;
        data[4] = (uint8_t)(_s.newVersion >> 16);
        data[5] = (uint8_t)(_s.newVersion >> 8);
        data[6] = (uint8_t)_s.newVersion;
        return true;
    }
    return false;
}
