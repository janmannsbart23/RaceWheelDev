/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

struct SCANMessage
{
    unsigned int id;
    unsigned char data[64]={0};
    unsigned char dlc;
    bool extendedID;
    bool brs;
    bool isFD;
};
