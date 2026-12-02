/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

namespace eNetworkDeviceType {
enum eNetworkDeviceType {
	TJA_1145, TJA_1043
};
}

class INetworkDevice {
public:
	virtual int SetToNormal() = 0;
	virtual int SetToSleep() = 0;
	virtual int GetNetworkDeviceType() = 0;

};
