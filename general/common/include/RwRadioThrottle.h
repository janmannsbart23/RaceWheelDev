/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * RwRadioThrottle.h - "send on change" for the ESP-NOW link (dongle <-> wheel ESP)
 *
 * A frame goes over the radio only if its data changed or the refresh time has passed.
 * minGapMs limits the rate while a value keeps changing (e.g. clutch being pulled); the
 * latest value still goes out as soon as the gap has passed, because it differs from the
 * last one sent.
 *
 *   RwRadioThrottle<8> t;
 *   if (t.Due(slot, data, dlc, now, refreshMs, minGapMs) && Send(...)) t.Sent(slot, data, dlc, now);
 *
 * Only the radio link uses this; the wheel CAN is not affected.
 */
#pragma once

#include <stdint.h>
#include <string.h>

template <int N>
class RwRadioThrottle
{
public:
	RwRadioThrottle() { Reset(); }

	/** Forget everything: the next Due() of every slot is true (e.g. new wheel). */
	void Reset()
	{
		memset(_data, 0, sizeof(_data));
		memset(_dlc, 0, sizeof(_dlc));
		memset(_valid, 0, sizeof(_valid));
		memset(_lastMs, 0, sizeof(_lastMs));
	}

	/** true = send now (changed and minGapMs passed, or refreshMs passed since the last send). */
	bool Due(int slot, const uint8_t *data, uint8_t dlc, uint32_t nowMs, uint32_t refreshMs, uint32_t minGapMs = 0) const
	{
		if (slot < 0 || slot >= N)
		{
			return true;
		}
		if (!_valid[slot])
		{
			return true;
		}
		uint32_t since = nowMs - _lastMs[slot];
		if (since >= refreshMs)
		{
			return true;
		}
		bool changed = dlc != _dlc[slot] || memcmp(data, _data[slot], dlc > 8 ? 8 : dlc) != 0;
		return changed && since >= minGapMs;
	}

	/** Call after a successful send (a failed send is simply retried on the next Due()). */
	void Sent(int slot, const uint8_t *data, uint8_t dlc, uint32_t nowMs)
	{
		if (slot < 0 || slot >= N)
		{
			return;
		}
		if (dlc > 8)
		{
			dlc = 8;
		}
		memset(_data[slot], 0, 8);
		memcpy(_data[slot], data, dlc);
		_dlc[slot] = dlc;
		_valid[slot] = true;
		_lastMs[slot] = nowMs;
	}

private:
	uint8_t _data[N][8];
	uint8_t _dlc[N];
	bool _valid[N];
	uint32_t _lastMs[N];
};
