/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#ifndef CANBUS_H
#define CANBUS_H

// CAN bus to the STM32 (ESP32 TWAI controller) - same usage as EspNowCanBus:
//
//   CanBus canBus(CAN_RX_PIN, CAN_TX_PIN, GPIO_OUTPUT_PIN_SEL);
//   canBus.initialize();
//   canBus.sendMessage(msg);                        // send a message
//   while (canBus.receiveMessage(msg)) { ... }      // fetch received messages
//
// Receive: the TWAI driver puts every received message into a queue in the interrupt
// (RX_QUEUE_LENGTH messages), receiveMessage() fetches them from there. timeoutMs = 0: do not wait.
// If the queue is full, new messages are lost (getRxMissedCount()).

#include <driver/twai.h> // include for the CAN bus (ESP32)

class CanBus
{
public:
    static const uint32_t RX_QUEUE_LENGTH = 128; // flashing the STM: long CF sequences
    static const uint32_t TX_QUEUE_LENGTH = 32;

    CanBus(int rxPin, int txPin, uint64_t gpioOutputPinSel);
    bool initialize();

    // put a message into the TX queue; waits at most timeoutMs for a free slot
    bool sendMessage(const twai_message_t &msg, uint32_t timeoutMs = 100);

    // Fetch the next received message. timeoutMs = 0: do not wait. false = none available
    bool receiveMessage(twai_message_t &msg, uint32_t timeoutMs = 0);

    // Counters (diagnostics)
    uint32_t getRxCount() const { return _rxCount; }
    uint32_t getTxCount() const { return _txCount; }
    uint32_t getTxErrorCount() const { return _txErrors; }
    uint32_t getRxMissedCount() const; // lost because the queue was full

private:
    int rxPin;
    int txPin;
    uint64_t gpioOutputPinSel;
    bool _initialized = false;
    uint32_t _rxCount = 0;
    uint32_t _txCount = 0;
    uint32_t _txErrors = 0;
};

#endif
