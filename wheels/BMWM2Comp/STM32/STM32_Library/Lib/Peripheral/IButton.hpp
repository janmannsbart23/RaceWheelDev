/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

namespace eButtonEvent
{
    enum eButtonEvent
    {
        NO_PRESS,
        SHORT_PRESS,
        LONG_PRESS,
    };
}

class IButton
{
public:
    virtual eButtonEvent::eButtonEvent Loop(bool newValue, bool inverted = false) = 0;
};
