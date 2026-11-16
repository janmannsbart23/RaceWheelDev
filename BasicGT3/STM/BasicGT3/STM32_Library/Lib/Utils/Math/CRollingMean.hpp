/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_ROLLING_MEAN_HPP
#define C_ROLLING_MEAN_HPP

#include "IRolling.hpp"

class CRollingMean: public IRolling
{
public:
    /**
     * This constructor create an object of the RolingMean Filter in dependency of its filter depth
     * @param nItems	the filter depth of the Filter
     */
    CRollingMean(unsigned int nItems);

    /**
     * Destructor
     */
    ~CRollingMean();

    /**
     * this function add a new Filter Value
     * @param newValue	the value which shall be added to the filtered Values
     */
    void InsertNewValue(int newValue);

    /**
     * this function return the result of all filter values in dependency of the input
     * the first few calls are wrong because the filterValues are set to 0
     *
     * @return	the result of all filter values
     */
    int GetValue(void);

private:
    unsigned int _length;
    int *_filterArray;
    unsigned int _offset;
    int _digitSum;
};

#endif // C_ROLLING_MEAN_HPP
