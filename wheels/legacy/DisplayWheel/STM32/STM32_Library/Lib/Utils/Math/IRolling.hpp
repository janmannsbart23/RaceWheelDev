/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef I_ROLLING_HPP
#define I_ROLLING_HPP

class IRolling
{
public:
    /**
     * this function add a new Filter Value
     * @param newValue	the value which shall be added to the filtered Values
     */
    virtual void InsertNewValue(int newValue) = 0;

    /**
     * this function return the result of all filter values in dependency of the input
     * the first few calls are wrong because the filterValues are set to 0
     *
     * @return	the result of all filter values
     */
    virtual int GetValue(void) = 0;
};

#endif // I_ROLLING_HPP
