/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef C_ROLLING_MEDIAN_HPP
#define C_ROLLING_MEDIAN_HPP

#include "IRolling.hpp"

struct Mediator;

class CRollingMedian: public IRolling
{
public:
    /**
     * This constructor create an object of the RolingMean Filter in dependency of its filter depth
     * @param nItems	the filter depth of the Filter
     */
    CRollingMedian(unsigned int nItems);

    /**
     * Destructor
     */
    ~CRollingMedian();

    /**
     * this function add a new Filter Value
     * @param newValue	the value which shall be added to the filtered Values
     */
    void InsertNewValue(int newValue);

    /**
     * this function return the result of all filter values in dependency of the input
     * @return	the result of all filter values
     */
    int GetValue(void);

private:
    struct Mediator *_m;

};

#endif // C_ROLLING_MEDIAN_HPP
