/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <Lib/Utils/CUtils.hpp>

int CUtils::Map(int x, int in_min, int in_max, int out_min, int out_max) {
	const int dividend = out_max - out_min;
	const int divisor = in_max - in_min;
	const int delta = x - in_min;

	return (delta * dividend + (divisor / 2)) / divisor + out_min;
}

uint32_t CUtils::Map(uint32_t x, uint32_t in_min, uint32_t in_max, uint32_t out_min, uint32_t out_max) {
	const uint32_t dividend = out_max - out_min;
	const uint32_t divisor = in_max - in_min;
	const uint32_t delta = x - in_min;

	return (delta * dividend + (divisor / 2)) / divisor + out_min;
}

long CUtils::Map(long x, long in_min, long in_max, long out_min, long out_max) {
	const long dividend = out_max - out_min;
	const long divisor = in_max - in_min;
	const long delta = x - in_min;

	return (delta * dividend + (divisor / 2)) / divisor + out_min;
}

float CUtils::Map(float x, float in_min, float in_max, float out_min, float out_max) {
	const float dividend = out_max - out_min;
	const float divisor = in_max - in_min;
	const float delta = x - in_min;

	return (delta * dividend + (divisor / 2.0)) / divisor + out_min;
}

/**
 * The raw value of a signal is the value as it is transmitted in the network.
 * The physical value of a signal is the value of the physical quantity (e.g. speed, rpm, temperature, etc.) that represents the signal.
 *
 * [Physical value] = ( [Raw value] * [Factor] ) + [Offset]
 */
float CUtils::GetPhysicalValue(uint64_t rawValue, float factor,
		uint64_t offset) {

	return (rawValue * factor) + offset;
}

/**
 * The raw value of a signal is the value as it is transmitted in the network.
 * The physical value of a signal is the value of the physical quantity (e.g. speed, rpm, temperature, etc.) that represents the signal.
 *
 *
 * [Physical value] = ([Raw value] * [Factor]) + [Offset]
 *
 * [Physical value] - [Offset] =  [Raw value] * [Factor]
 *
 * ([Physical value] - [Offset])/[Factor] =  [Raw value]
 */
uint64_t CUtils::GetRawValue(float physicalValue, float factor,
		uint64_t offset) {

	return (uint64_t) (physicalValue - offset) / factor;

}
