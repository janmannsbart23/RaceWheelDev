/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef ZEROLIB_INC_BUSSYSTEMS_CLINDEFINES_HPP_
#define ZEROLIB_INC_BUSSYSTEMS_CLINDEFINES_HPP_


namespace eLINError
{
    enum eLINError
    {
        NO_ERROR = 0U,
        NOT_INITIALIZED = 1,
        CANNOT_INITIALIZE = 2,
        WRONG_SYSTEM_CLOCK = 3,
        CANNOT_START = 4,
        SEND_ERROR = 5,
        NO_MESSAGE_RECEIVED = 6,
        NO_DATA_FRAME = 7,
        RECEIVE_ERROR = 8,
        TIMEOUT = 9,
		UNDEFINED = 0xFF
    };
}


namespace eLINMode
{
	enum eLINMode
	{
		LINMode_Slave = 0U,
		LINMode_Master
	};
}


#endif /* ZEROLIB_INC_BUSSYSTEMS_CLINDEFINES_HPP_ */
