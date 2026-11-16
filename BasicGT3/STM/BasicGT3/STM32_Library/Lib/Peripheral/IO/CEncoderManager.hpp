/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

#include "main.h"
#include <Lib/Peripheral/IO/NewEncoder.h>
#include <array>
#include <optional>

// One ID per encoder so queries in the code stay readable
enum class EncoderID {
    LEFT,
    RIGHT,
    MID,
    LEFT_SIDE,
    LEFT_TOP,
    RIGHT_SIDE,
    RIGHT_TOP,
    JOY_LEFT,
    JOY_RIGHT
};

template <size_t MaxEncoders = 12>
class CEncoderManager {
public:
    // This struct holds all parameters the NewEncoder constructor needs
    struct Config {
        EncoderID id;
        GPIO_TypeDef* portA;
        uint16_t pinA;
        GPIO_TypeDef* portB;
        uint16_t pinB;
        int16_t minValue;
        int16_t maxValue;
        int16_t initialValue;
        eEncoderType::eEncoderType type;
        bool isCW;
    };

private:
    // Internal struct linking the configuration to the real instance
    struct EncoderInstance {
        EncoderID id;
        uint16_t pinA;
        uint16_t pinB;
        NewEncoder encoder;
    };

    std::array<EncoderInstance, MaxEncoders> m_encoders;
    size_t m_encoderCount = 0;

public:
    CEncoderManager() = default;

    /**
     * @brief Adds an encoder and instantiates it directly in internal storage.
     */
    bool addEncoder(const Config& cfg) {
        if (m_encoderCount >= MaxEncoders) return false;

        // We do not use placement new here but initialise the array element directly,
        // because NewEncoder has a fully parameterised constructor.
        m_encoders[m_encoderCount] = EncoderInstance {
            cfg.id,
            cfg.pinA,
            cfg.pinB,
            NewEncoder(cfg.portA, cfg.pinA, cfg.portB, cfg.pinB, cfg.minValue, cfg.maxValue, cfg.initialValue, cfg.type, cfg.isCW)
        };

        m_encoderCount++;
        return true;
    }

    /**
     * @brief The central call for HAL_GPIO_EXTI_Callback.
     * @return true if the pin belonged to an encoder and was processed.
     */
    inline bool handleInterrupt(uint16_t GPIO_Pin) {
        for (size_t i = 0; i < m_encoderCount; ++i) {
            if (GPIO_Pin == m_encoders[i].pinA) {
                m_encoders[i].encoder.aPinChange();
                return true; // stop immediately, pin found
            }
            if (GPIO_Pin == m_encoders[i].pinB) {
                m_encoders[i].encoder.bPinChange();
                return true; // stop immediately, pin found
            }
        }
        return false;
    }

    /**
     * @brief Gets the current value of a given encoder by its ID.
     */
    int16_t getValue(EncoderID id) {
        for (size_t i = 0; i < m_encoderCount; ++i) {
            if (m_encoders[i].id == id) {
                return m_encoders[i].encoder.getValue();
            }
        }
        return 0; // fallback if the ID does not exist
    }

    /**
     * @brief Allows overriding an encoder's value manually (e.g. resets to 127).
     */
    void setValue(EncoderID id, int16_t value) {
        for (size_t i = 0; i < m_encoderCount; ++i) {
            if (m_encoders[i].id == id) {
                m_encoders[i].encoder.setValue(value);
                return;
            }
        }
    }

    /**
     * @brief Initial trigger (was called in the task in the old code)
     */
    void initAll() {
        for (size_t i = 0; i < m_encoderCount; ++i) {
            m_encoders[i].encoder.aPinChange();
        }
    }
};
