/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// SimHubLedForward.cpp - see SimHubLedForward.hpp
#include "SimHubLedForward.hpp"
#include <string.h>
#include <Lib/Bussystems/Wireless/EspNowLedFrame.hpp>

static uint32_t Since(uint32_t now, uint32_t t)
{
    int32_t d = (int32_t)(now - t);
    return d < 0 ? 0u : (uint32_t)d;
}

void CSimHubLedForward::OnHidReport(const uint8_t *d, uint16_t len, uint32_t nowMs)
{
    if (len < 3)
    {
        return;
    }
    uint8_t start = d[0];
    uint8_t count = d[1];
    uint8_t flag = d[2];
    _lastHidMs = nowMs;
    if (flag == 3) // SimHub disconnects
    {
        if (_active)
        {
            _active = false;
            _offToSend = SIMHUB_FWD_OFF_REPEAT;
            ResetFrame();
        }
        return;
    }
    for (uint16_t k = 0; k < count && 3u + 3u * k + 2u < len; k++)
    {
        uint16_t idx = (uint16_t)start + k;
        if (idx < SIMHUB_FWD_MAX_LEDS)
        {
            memcpy(&_work[idx * 3], &d[3 + 3 * k], 3);
            if (idx + 1 > _workMax)
            {
                _workMax = idx + 1;
            }
        }
    }
    _active = true;
    _offToSend = 0;
    if (flag == 1 || flag == 2) // frame complete
    {
        _ledCount = _workMax;
        memcpy(_frame, _work, (size_t)_ledCount * 3);
        _pending = !_sentValid || memcmp(_frame, _sent, (size_t)_ledCount * 3) != 0;
    }
}

bool CSimHubLedForward::SendFrame(uint32_t nowMs)
{
    uint8_t pkt[LEDFRAME_MAX_PACKET];
    _frameNo++;
    bool ok = true;
    for (uint16_t start = 0; start < _ledCount; start += LEDFRAME_MAX_LEDS_PER_PACKET)
    {
        uint16_t n = _ledCount - start;
        if (n > LEDFRAME_MAX_LEDS_PER_PACKET)
        {
            n = LEDFRAME_MAX_LEDS_PER_PACKET;
        }
        uint8_t flags = (start + n >= _ledCount) ? LEDFRAME_FLAG_LAST : 0;
        size_t len = LedFrameBuild(pkt, _frameNo, flags, start, (uint8_t)n, &_frame[start * 3]);
        if (!_send(pkt, len))
        {
            ok = false;
        }
    }
    _lastSendMs = nowMs;
    if (ok)
    {
        memcpy(_sent, _frame, (size_t)_ledCount * 3);
        _sentValid = true;
        _framesSent++;
    }
    else
    {
        _sendErrors++;
    }
    return ok;
}

// forget the frame (SimHub gone): a later profile with fewer LEDs does not send old ones along
void CSimHubLedForward::ResetFrame()
{
    memset(_work, 0, sizeof(_work));
    _workMax = 0;
    _ledCount = 0;
}

void CSimHubLedForward::SendOff()
{
    uint8_t pkt[LEDFRAME_HEADER];
    size_t len = LedFrameBuild(pkt, ++_frameNo, LEDFRAME_FLAG_OFF | LEDFRAME_FLAG_LAST, 0, 0, nullptr);
    _send(pkt, len);
}

void CSimHubLedForward::Cyclic(uint32_t nowMs)
{
    if (_active && Since(nowMs, _lastHidMs) > SIMHUB_FWD_HID_TIMEOUT_MS)
    {
        _active = false; // SimHub stopped/crashed
        _offToSend = SIMHUB_FWD_OFF_REPEAT;
        ResetFrame();
    }
    if (!_active)
    {
        _pending = false;
        _sentValid = false;
        if (_offToSend > 0 && Since(nowMs, _lastSendMs) >= SIMHUB_FWD_MIN_PERIOD_MS)
        {
            _offToSend--;
            _lastSendMs = nowMs;
            SendOff();
        }
        return;
    }
    uint32_t minGap = _lastFailed ? SIMHUB_FWD_FAIL_BACKOFF_MS : SIMHUB_FWD_MIN_PERIOD_MS;
    if (_ledCount == 0 || Since(nowMs, _lastSendMs) < minGap)
    {
        return; // (wait longer after an error: unicast attempts would otherwise block the loop)
    }
    if (_pending || Since(nowMs, _lastSendMs) >= SIMHUB_FWD_REFRESH_MS)
    {
        _lastFailed = !SendFrame(nowMs);
        _pending = _lastFailed; // not sent: try again after SIMHUB_FWD_FAIL_BACKOFF_MS
    }
}
