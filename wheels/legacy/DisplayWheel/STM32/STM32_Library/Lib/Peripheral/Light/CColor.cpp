/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CColor.hpp"

CColor::CColor(int r, int g, int b)
{
    _r = r;
    _g = g;
    _b = b;


}
CColor::CColor(int rawColorCode)
{

    _r = (rawColorCode >> 16) & 0xFF;
    _g = (rawColorCode >> 8) & 0xFF;
    _b = (rawColorCode >> 0) & 0xFF;
}


CColor::~CColor()
{
}
