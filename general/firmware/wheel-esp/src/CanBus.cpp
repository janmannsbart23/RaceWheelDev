/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "CanBus.hpp"
#include <Arduino.h>

CanBus::CanBus(int rxPin, int txPin, uint64_t gpioOutputPinSel)
    : rxPin(rxPin), txPin(txPin), gpioOutputPinSel(gpioOutputPinSel) {}

bool CanBus::initialize()
{
    pinMode(12, OUTPUT);
    digitalWrite(12, LOW);
    // No own GPIO configuration for TX/RX any more: the TWAI driver sets up the pins itself.
    // From ESP-IDF 5 (Arduino core 3.x) it only connects the input on the RX pin; an output set earlier
    // via gpio_config would stay active and hold the RX line
    // (no reception, error counters rise, bus-off).

    // CAN driver configuration
    twai_timing_config_t timing_config = {
        .brp = 10,
        .tseg_1 = 13,
        .tseg_2 = 2,
        .sjw = 1, // synchronisation jump width, usually <= tseg_2
        .triple_sampling = false};

    // Initialize configuration structures using macro initializers
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)txPin, (gpio_num_t)rxPin, TWAI_MODE_NORMAL);
    g_config.rx_queue_len = RX_QUEUE_LENGTH; // the default would be only 5 messages
    g_config.tx_queue_len = TX_QUEUE_LENGTH;
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS(); // Look in the api-reference for other speed sets.
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    // initialisation
    if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK || twai_start() != ESP_OK)
    {
        return false;
    }
    _initialized = true;

    // alerts for receive, errors and full RX queue (diagnostics with twai_read_alerts)
    twai_reconfigure_alerts(TWAI_ALERT_RX_DATA | TWAI_ALERT_ERR_PASS | TWAI_ALERT_BUS_ERROR | TWAI_ALERT_RX_QUEUE_FULL, NULL);
    return true;
}

bool CanBus::sendMessage(const twai_message_t &msg, uint32_t timeoutMs)
{
    if (!_initialized)
    {
        return false;
    }
    if (twai_transmit(&msg, pdMS_TO_TICKS(timeoutMs)) != ESP_OK)
    {
        _txErrors++;
        return false;
    }
    _txCount++;
    return true;
}

bool CanBus::receiveMessage(twai_message_t &msg, uint32_t timeoutMs)
{
    if (!_initialized || twai_receive(&msg, pdMS_TO_TICKS(timeoutMs)) != ESP_OK)
    {
        return false;
    }
    _rxCount++;
    return true;
}

uint32_t CanBus::getRxMissedCount() const
{
    twai_status_info_t status;
    if (!_initialized || twai_get_status_info(&status) != ESP_OK)
    {
        return 0;
    }
    return status.rx_missed_count + status.rx_overrun_count;
}
