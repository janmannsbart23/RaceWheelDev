/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

namespace eCanBaudrate
{
    enum eCanBaudrate
    {
        BAUDRATE_500K
    };
}
namespace eCanFDBaudrate
{
    enum eCanFDBaudrate
    {
        BAUDRATE_500K,
        BAUDRATE_1000K,
        BAUDRATE_2000K
    };
}

namespace eCanError
{
    enum eCanError
    {
        NO_ERROR,
        NOT_INITIALIZED,
        CANNOT_INITIALIZE,
        WRONG_SYSTEM_CLOCK,
        CANNOT_START,
        SEND_ERROR,
        NO_MESSAGE_RECEIVED,
        NO_DATA_FRAME,
        RECEIVE_ERROR,
        TIMEOUT
    };
}
