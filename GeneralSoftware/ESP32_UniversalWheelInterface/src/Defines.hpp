/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef Defines_H
#define Defines_H

#define PIN_SDA 8
#define PIN_SCL 9
#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels
#define SCREEN_ADDRESS 0x3C

#define CAN_RX_PIN 13
#define CAN_TX_PIN 14
#define GPIO_OUTPUT_PIN_SEL ((1ULL << 14) | (1ULL << 13))

#endif