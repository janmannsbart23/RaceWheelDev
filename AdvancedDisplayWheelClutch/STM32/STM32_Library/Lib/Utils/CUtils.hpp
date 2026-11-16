/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * CUtils.h
 *
 *  Created on: 13.12.2021
 *      Author: Jan Lenz
 */

#ifndef LIB_SYSTEM_CUtils_HPP_
#define LIB_SYSTEM_CUtils_HPP_

#include "stm32g4xx_hal.h"

class CUtils {
public:

	static int Map(int x, int in_min, int in_max, int out_min,
			int out_max);

	static uint32_t Map(uint32_t x, uint32_t in_min, uint32_t in_max, uint32_t out_min,
			uint32_t out_max);

	static long Map(long x, long in_min, long in_max, long out_min,
			long out_max);

	static float Map(float x, float in_min, float in_max, float out_min,
			float out_max);

	static float GetPhysicalValue(uint64_t rawValue, float factor, uint64_t offset);

	static uint64_t GetRawValue(float physicalValue, float factor,uint64_t offset);

};

#endif /* LIB_SYSTEM_CUtils_HPP_ */
