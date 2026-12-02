/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef SRC_SLINMESSAGE_HPP_
#define SRC_SLINMESSAGE_HPP_

struct SLINMessage
{
    unsigned char    id;      //
    unsigned char   MSGTYPE; //!< Type of the message
    unsigned char   dlc;     //!< Data Length Code of the message (0..8)
    unsigned char   data[8] = {0}; //!< Data of the message (DATA[0]..DATA[7])
    unsigned char   ACTIVE;   // if active, msg will be sent
    unsigned char   SLAVE_ID;   // for master requests
    bool   isEnhancedChksum;
};



#endif /* SRC_SLINMESSAGE_HPP_ */
