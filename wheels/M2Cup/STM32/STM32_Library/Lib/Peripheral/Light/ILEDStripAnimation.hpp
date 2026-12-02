/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "cmsis_os.h"

class ILEDStripAnimation
{
public:
    virtual bool Loop() = 0;
    virtual bool IsAnimationDone() = 0;
    virtual void Reset() = 0;
    virtual bool DoesAnimationNeedShow() = 0;
    virtual void ResetDoesAnimationNeedShow() = 0;
};
