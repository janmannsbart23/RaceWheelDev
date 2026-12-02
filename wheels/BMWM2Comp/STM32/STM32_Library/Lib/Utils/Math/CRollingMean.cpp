/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CRollingMean.hpp"

#include <stdlib.h>

CRollingMean::CRollingMean(unsigned int nItems)
{
    _filterArray = new int[nItems];
    _length = nItems;
    _offset = 0;
    _digitSum = 0;

    for (int i = 0; i < _length; i++)
    {
        _filterArray[i] = 0;
    }
}

CRollingMean::~CRollingMean()
{
    delete[] _filterArray;
}

void CRollingMean::InsertNewValue(int newValue)
{
    _digitSum = _digitSum + newValue - _filterArray[_offset];
    _filterArray[_offset] = newValue;

    _offset++;
    if (_offset == _length)
    {
        _offset = 0;
    }
}

int CRollingMean::GetValue(void)
{
    return (_digitSum / _length);
}
