/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// SimHubLeds.cpp - see SimHubLeds.hpp
#include "SimHubLeds.hpp"
#include <Lib/Protocols/CISOTP.hpp>
#include <Lib/Security/CAES128.hpp>
#include <Lib/Platform/Platform.hpp>
#include <cstring>

// Colour order (UDS path only): the STM32 sends GRB (correct for the encoders' WS2812B, index
// 0..3). The buttons have WS2811 drivers with RGB order -> swap R and G there (index 4..13).
// Bit i = LED index i gets R and G swapped. Changeable per variant via build flag.
#ifndef SIMHUB_GRB_MASK_V1
#define SIMHUB_GRB_MASK_V1 0x3FF0u // BasicGT3
#endif
#ifndef SIMHUB_GRB_MASK_V2
#define SIMHUB_GRB_MASK_V2 0x3FF0u // AdvancedGT3, AdvancedDisplayWheelClutch
#endif
#ifndef SIMHUB_GRB_MASK_V3
#define SIMHUB_GRB_MASK_V3 0x3FF0u // AdvancedDisplayWheel
#endif

static bool TimeReached(uint32_t now, uint32_t at)
{
	return (int32_t) (now - at) >= 0;
}

// time elapsed since t; if t is "in the future" (from a millis() value read later): 0
static uint32_t Since(uint32_t now, uint32_t t)
{
	int32_t d = (int32_t) (now - t);
	return d < 0 ? 0u : (uint32_t) d;
}

CSimHubLeds::CSimHubLeds(ICanBus *air, const uint8_t secret[16]) :
		_air(air)
{
	memcpy(_secret, secret, 16);
	_grbMask[0] = SIMHUB_GRB_MASK_V3; // variant unknown
	_grbMask[1] = SIMHUB_GRB_MASK_V1;
	_grbMask[2] = SIMHUB_GRB_MASK_V2;
	_grbMask[3] = SIMHUB_GRB_MASK_V3;
}

CSimHubLeds::~CSimHubLeds()
{
	delete _tp;
}

// ------------------------------------------------------------------ Inputs
void CSimHubLeds::OnHidReport(const uint8_t *d, uint16_t len, uint32_t nowMs)
{
	if (len < 3)
	{
		return;
	}
	uint8_t start = d[0];
	uint8_t count = d[1];
	uint8_t flag = d[2];
	for (uint16_t k = 0; k < count && 3u + 3u * k + 2u < len; k++)
	{
		uint16_t idx = (uint16_t) start + k;
		if (idx < SIMHUB_LED_COUNT)
		{
			memcpy(_frame[idx], &d[3 + 3 * k], 3);
		}
	}
	_lastHidMs = nowMs;
	switch (flag)
	{
	case 1: // last packet: show
	case 2: // SimHub connected
		for (int i = 0; i < SIMHUB_LED_COUNT; i++)
		{
			if (memcmp(_desired[i], _frame[i], 3) != 0)
			{
				_stamp[i] = ++_seq; // write the most recently changed LED first (blinking)
			}
		}
		memcpy(_desired, _frame, sizeof(_desired));
		if (flag == 2 || !_simhubActive)
		{
			_securityBlocked = false; // (re)connected: try unlocking again
			_keyFailures = 0;
		}
		_simhubActive = true;
		break;
	case 3: // SimHub disconnects
		_simhubActive = false;
		break;
	default: // 0: more packets follow
		_simhubActive = true;
		break;
	}
}

bool CSimHubLeds::OnAirFrame(SCANMessage &m, uint32_t nowMs)
{
	_now = nowMs;
	if ((m.id & 0xFFFFFF00u) == SIMHUB_WHEEL_HEARTBEAT_BASE)
	{
		uint8_t nr = (uint8_t) (m.id & 0xFF);
		if (!_hasWheel || nr != _wheelNr)
		{
			SetWheel(nr);
		}
		_lastHeartbeatMs = nowMs;
		return false;
	}
	if (_tp == nullptr || m.id != _rspId)
	{
		return false;
	}
	// Responses belong to us only while we have a request open (or just had one)
	// (do not pass late responses after a timeout to the PC either)
	bool ours = !Paused(nowMs) && (_pending != Pending::None || Since(nowMs, _lastReqMs) < SIMHUB_RSP_OWN_MS);
	if (ours)
	{
		_tp->ProcessNewMessage(&m);
	}
	return ours;
}

void CSimHubLeds::OnPcFrame(uint32_t id, uint32_t nowMs)
{
	if ((id & 0xFFFF0000u) != 0x11440000u)
	{
		return; // telemetry etc.
	}
	if (!Paused(nowMs) && (_pending != Pending::None || _inExtended))
	{
		ResetLink(); // the PC changes the session itself, we start over afterwards
	}
	_pcUdsSeen = true;
	_lastPcUdsMs = nowMs;
}

void CSimHubLeds::SetVariant(uint8_t variant)
{
	if (variant != _variant)
	{
		_variant = variant;
		_appliedValid = 0; // the GRB mapping may have changed
	}
}

void CSimHubLeds::SetGrbMask(uint8_t variant, uint16_t mask)
{
	if (variant < 4)
	{
		_grbMask[variant] = mask;
		_appliedValid = 0;
	}
}

uint32_t CSimHubLeds::WheelColor(uint8_t idx) const
{
	uint32_t r = _desired[idx][0], g = _desired[idx][1], b = _desired[idx][2];
	uint16_t mask = _grbMask[_variant < 4 ? _variant : 0];
	if (mask & (1u << idx))
	{
		return (g << 16) | (r << 8) | b;
	}
	return (r << 16) | (g << 8) | b;
}

// ------------------------------------------------------------------ Connection
void CSimHubLeds::SetWheel(uint8_t nr)
{
	delete _tp;
	_hasWheel = true;
	_wheelNr = nr;
	_reqId = SIMHUB_WHEEL_UDS_BASE | nr;
	_rspId = _reqId + SIMHUB_UDS_RSP_OFFSET;
	_tp = new CISOTP(nullptr, _air, _rspId, _reqId, [this](uint8_t *d, uint16_t n) {
		OnResponse(d, n);
	});
	_unsupported = 0;
	_securityBlocked = false;
	_keyFailures = 0;
	ResetLink();
}

void CSimHubLeds::ResetLink()
{
	_pending = Pending::None;
	_checkSession = false;
	_lostInRow = 0;
	_inExtended = false;
	_unlocked = false;
	_appliedValid = 0;
	_retryArmed = false;
}

void CSimHubLeds::RetryLater(uint32_t ms)
{
	_retryAt = _now + ms;
	_retryArmed = true;
}

bool CSimHubLeds::Send(Pending what, const uint8_t *req, uint16_t len)
{
	uint8_t buf[32];
	memcpy(buf, req, len);
	if (_tp == nullptr || !_tp->SendMessage(buf, len))
	{
		RetryLater(SIMHUB_RETRY_MS);
		return false;
	}
	_pending = what;
	_pendingSid = req[0];
	_pendingDid = len >= 3 ? (uint16_t) ((req[1] << 8) | req[2]) : 0;
	_pendingSince = _now;
	// LED write/alive signal: the response normally arrives within a few ms -> wait briefly, repeat only this
	// request. Session/seed/key (multi-frame): longer.
	_pendingTimeout = (what == Pending::Write || what == Pending::Keepalive) ? SIMHUB_WRITE_TIMEOUT_MS : SIMHUB_RSP_TIMEOUT_MS;
	_lastReqMs = _now;
	return true;
}

bool CSimHubLeds::Paused(uint32_t nowMs) const
{
	return _pcUdsSeen && Since(nowMs, _lastPcUdsMs) < SIMHUB_PC_UDS_PAUSE_MS;
}

bool CSimHubLeds::NeedApply() const
{
	return _simhubActive && NextDirtyIndex() >= 0;
}

// Of the LEDs whose colour on the wheel is not yet correct, the most recently changed one (round robin when
// equal). This keeps a blinking LED current; the others get their turn in the gaps.
int CSimHubLeds::NextDirtyIndex() const
{
	int best = -1;
	for (int k = 0; k < SIMHUB_LED_COUNT; k++)
	{
		int i = (_nextIdx + k) % SIMHUB_LED_COUNT;
		if (_unsupported & (1u << i))
		{
			continue;
		}
		if (!(_appliedValid & (1u << i)) || _applied[i] != WheelColor((uint8_t) i))
		{
			if (best < 0 || (int32_t) (_stamp[i] - _stamp[best]) > 0)
			{
				best = i;
			}
		}
	}
	return best;
}

void CSimHubLeds::Cyclic(uint32_t nowMs)
{
	_now = nowMs;
	if (_tp != nullptr)
	{
		_tp->Cyclic(Platform::NowMs()); // ISO-TP uses Platform::NowMs() internally
	}
	if (_simhubActive && Since(nowMs, _lastHidMs) > SIMHUB_HID_TIMEOUT_MS)
	{
		_simhubActive = false; // SimHub stopped/crashed
	}
	if (!_hasWheel || Paused(nowMs))
	{
		return;
	}
	bool wheelAlive = Since(nowMs, _lastHeartbeatMs) <= SIMHUB_WHEEL_ALIVE_MS;
	if (_pending != Pending::None)
	{
		if (Since(nowMs, _pendingSince) > _pendingTimeout)
		{
			stats.timeouts++;
			Pending was = _pending;
			_pending = Pending::None;
			if (was == Pending::Write)
			{
				// packet lost: repeat only this LED (stays "dirty"). After several losses
				// in a row, check whether the session is still up.
				if (++_lostInRow >= SIMHUB_LOST_BEFORE_CHECK)
				{
					_checkSession = true;
				}
			}
			else if (was == Pending::Keepalive && ++_lostInRow < SIMHUB_LOST_BEFORE_RELINK)
			{
				_checkSession = true; // alive signal again
			}
			else
			{
				ResetLink();
				RetryLater(SIMHUB_RETRY_MS);
			}
		}
		return;
	}
	if (_retryArmed)
	{
		if (!TimeReached(nowMs, _retryAt))
		{
			return;
		}
		_retryArmed = false;
	}
	if (_tp->IsTransmitting())
	{
		return;
	}
	if (!wheelAlive)
	{
		if (_inExtended || _unlocked)
		{
			ResetLink(); // wheel off/out of range: unlock again later
		}
		return; // do not transmit into the void
	}

	if (_checkSession && _unlocked)
	{
		const uint8_t req[] = { 0x22, SIMHUB_DID_ACTIVE_SESSION >> 8, SIMHUB_DID_ACTIVE_SESSION & 0xFF };
		Send(Pending::Keepalive, req, sizeof(req));
		return;
	}
	bool needApply = NeedApply();
	bool needRestore = !_simhubActive && _wheelDirty;

	if (!needApply && !needRestore)
	{
		if (_simhubActive && _unlocked)
		{
			if (Since(nowMs, _lastReqMs) >= SIMHUB_KEEPALIVE_MS)
			{
				const uint8_t req[] = { 0x22, SIMHUB_DID_ACTIVE_SESSION >> 8, SIMHUB_DID_ACTIVE_SESSION & 0xFF };
				Send(Pending::Keepalive, req, sizeof(req));
			}
		}
		else if (!_simhubActive && _inExtended)
		{
			const uint8_t req[] = { 0x10, 0x01 }; // back to the default session (locks again)
			Send(Pending::Leave, req, sizeof(req));
		}
		return;
	}

	if (_securityBlocked)
	{
		return; // wrong key: stop trying (otherwise the wheel gets locked for the UDS tool)
	}
	if (!_inExtended)
	{
		const uint8_t req[] = { 0x10, 0x03 };
		Send(Pending::Session, req, sizeof(req));
		return;
	}
	if (!_unlocked)
	{
		const uint8_t req[] = { 0x27, 0x01 };
		Send(Pending::Seed, req, sizeof(req));
		return;
	}
	if (needApply)
	{
		int i = NextDirtyIndex();
		uint32_t c = WheelColor((uint8_t) i);
		uint16_t did = (uint16_t) (SIMHUB_LED_DID_FIRST + i);
		const uint8_t req[] = { 0x2E, (uint8_t) (did >> 8), (uint8_t) did, (uint8_t) c, (uint8_t) (c >> 8),
				(uint8_t) (c >> 16), (uint8_t) (c >> 24) };
		_pendingIdx = (uint8_t) i;
		_pendingValue = c;
		_nextIdx = (uint8_t) ((i + 1) % SIMHUB_LED_COUNT);
		Send(Pending::Write, req, sizeof(req));
		return;
	}
	// SimHub gone: restore the stored colours
	const uint8_t req[] = { 0x2E, SIMHUB_LED_DID_SAVE >> 8, SIMHUB_LED_DID_SAVE & 0xFF, 0x02 };
	Send(Pending::Save, req, sizeof(req));
}

// ------------------------------------------------------------------ Responses
void CSimHubLeds::OnResponse(const uint8_t *d, uint16_t len)
{
	if (len < 1 || _pending == Pending::None)
	{
		return;
	}
	Pending was = _pending;
	// late response to an earlier request (repeated after a timeout): do not match it
	if (d[0] == 0x7F ? (len < 2 || d[1] != _pendingSid) : (d[0] != (uint8_t) (_pendingSid + 0x40)))
	{
		return;
	}
	if ((d[0] == 0x6E || d[0] == 0x62) && (len < 3 || (uint16_t) ((d[1] << 8) | d[2]) != _pendingDid))
	{
		return;
	}
	if (d[0] == 0x7F)
	{
		if (len >= 3 && d[2] == 0x78)
		{
			_pendingSince = _now; // responsePending: keep waiting
			_pendingTimeout = SIMHUB_RSP_PENDING_MS;
			return;
		}
		_pending = Pending::None;
		stats.nrcs++;
		OnNegative(was, len >= 2 ? d[1] : 0, len >= 3 ? d[2] : 0);
		return;
	}
	_pending = Pending::None;

	switch (was)
	{
	case Pending::Session:
		if (d[0] == 0x50)
		{
			_inExtended = true;
			_unlocked = false;
		}
		break;
	case Pending::Seed:
		if (d[0] == 0x67 && len >= 2 + 16)
		{
			bool zero = true;
			for (int i = 0; i < 16; i++)
			{
				zero = zero && d[2 + i] == 0;
			}
			if (zero) // already unlocked
			{
				_unlocked = true;
				_appliedValid = 0;
				break;
			}
			uint8_t req[2 + 16] = { 0x27, 0x02 };
			CAES128::Cmac(_secret, &d[2], 16, &req[2]);
			Send(Pending::Key, req, sizeof(req));
		}
		break;
	case Pending::Key:
		if (d[0] == 0x67)
		{
			_unlocked = true;
			_appliedValid = 0; // after (re)unlocking write everything once
			_keyFailures = 0;
			stats.unlocks++;
		}
		break;
	case Pending::Write:
		if (d[0] == 0x6E)
		{
			_applied[_pendingIdx] = _pendingValue;
			_appliedValid |= (uint16_t) (1u << _pendingIdx);
			_wheelDirty = true;
			_lostInRow = 0;
			stats.writes++;
		}
		break;
	case Pending::Save:
		if (d[0] == 0x6E)
		{
			_wheelDirty = false;
			_appliedValid = 0;
			stats.restores++;
		}
		break;
	case Pending::Keepalive:
		// 62 F1 86 <session>: no longer extended -> S3 timeout or STM32 reset
		_checkSession = false;
		_lostInRow = 0;
		if (d[0] == 0x62 && len >= 4 && d[3] != 0x03)
		{
			ResetLink();
		}
		break;
	case Pending::Leave:
		_inExtended = false;
		_unlocked = false;
		break;
	default:
		break;
	}
}

void CSimHubLeds::OnNegative(Pending was, uint8_t sid, uint8_t nrc)
{
	switch (sid)
	{
	case 0x2E:
		if (nrc == 0x33 || nrc == 0x7F || nrc == 0x7E || nrc == 0x22)
		{
			ResetLink(); // session/unlock lost
			RetryLater(100);
		}
		else if (nrc == 0x31)
		{
			if (was == Pending::Save)
			{
				_wheelDirty = false; // no 0x111F: nothing to restore
			}
			else
			{
				_unsupported |= (uint16_t) (1u << _pendingIdx); // DID missing on this wheel
			}
		}
		else if (was == Pending::Save)
		{
			_wheelDirty = false; // do not repeat endlessly
		}
		else
		{
			// other error: do not try the value again until SimHub changes it
			_applied[_pendingIdx] = _pendingValue;
			_appliedValid |= (uint16_t) (1u << _pendingIdx);
		}
		break;
	case 0x27:
		ResetLink();
		if (nrc == 0x35 || nrc == 0x36) // invalidKey / exceededNumberOfAttempts
		{
			if (++_keyFailures >= SIMHUB_MAX_KEY_FAILURES)
			{
				_securityBlocked = true;
			}
		}
		RetryLater((nrc == 0x36 || nrc == 0x37) ? SIMHUB_LOCKOUT_RETRY_MS : SIMHUB_RETRY_MS);
		break;
	case 0x22:
		ResetLink();
		RetryLater(100);
		break;
	default:
		ResetLink();
		RetryLater(SIMHUB_RETRY_MS);
		break;
	}
}
