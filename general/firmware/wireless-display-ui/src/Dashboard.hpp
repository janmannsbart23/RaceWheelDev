/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Dashboard.hpp - the sim racing dashboard page: speed/rpm/gear/TC/ABS, four function buttons
 * (own standalone USB joystick, see WdwGamepad.hpp) and a track map placeholder (car dots: needs
 * a telemetry source - see README; fed through `link` via SimHub vendor messages, not a UART).
 */
#pragma once

#include "lvgl.h"
#include "UartLink.hpp"

// Builds the dashboard on `parent` (a freshly created, not-yet-shown screen).
void Dashboard_Create(lv_obj_t *parent, UartLink *link);

// Call every GUI tick (under the LVGL lock) to refresh telemetry/track map from `link`.
void Dashboard_Update(UartLink *link);
