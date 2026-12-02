/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#pragma once

namespace ePeripheralType
{
    enum ePeripheralType
    {
        I2C_DEVICE,
        SPI_DEVICE,
        OTHER,
        NOT_SET
    };
}

namespace ePeripheralError
{
    enum ePeripheralError
    {
        NO_ERROR,
        ERROR_NOT_INITIALIZED,
        ERROR_DEVICE_ADR_NOT_FOUND,
        ERROR_WHILE_INITIALIZING
    };
}

namespace ePeripheralEventMajor
{
    enum ePeripheralEventMajor
    {
        EVENT_PERIPHERAL,
        EVENT_DATA,
        NO_EVENT = 0xFF
    };
}
namespace ePeripheralEventDataType
{
    enum ePeripheralEventDataType
    {
        EVENT_DATA_STRING,
        EVENT_DATA_FLOAT,
        EVENT_DATA_INT
    };
}

namespace ePeripheralEvent
{
    struct sPeripheralEvent
    {
        ePeripheralType::ePeripheralType peripheralType;
        ePeripheralEventMajor::ePeripheralEventMajor eventMajorType;
        ePeripheralEventDataType::ePeripheralEventDataType eventDataType;
        int payloadInt;
    };
} // namespace ePeripheralEvent

class IPeripheralEventCallback
{
public:
    virtual void NewEvent(ePeripheralEvent::sPeripheralEvent *_event) = 0;
};

class IPeripheral
{
public:
    virtual ePeripheralType::ePeripheralType GetPeripheralType() = 0;
    virtual ePeripheralError::ePeripheralError InitDevice() = 0;
    virtual bool IsDeviceInitialized() = 0;
};
