/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include "Diagnostics.hpp"
#include <Lib/System/CEspDiagNode.hpp>
#include <Lib/System/CEspBoot.hpp>
#include <Lib/Platform/Platform.hpp>
#include <Preferences.h>
#include "Config.hpp"
#include "Gamepad.hpp"

// SecurityAccess key (16 bytes), same as in the UDS tool and the UDS bootloader
static const uint8_t UDS_SECRET[16] = {0xBD, 0xD0, 0xD8, 0x9C, 0x87, 0xCC, 0x8A, 0x0B,
                                       0x61, 0x33, 0x8F, 0x95, 0x44, 0xDA, 0xE2, 0x51};

// NVS location of the dongle MAC, read from here by the UDS bootloader (UDS_BOOT_PEER_NVS_NAMESPACE/_KEY)
#define DONGLE_MAC_NVS_NAMESPACE "wheel"
#define DONGLE_MAC_NVS_KEY "dongleMac"

// Keep a new app only once it has confirmed itself (CEspBoot::ConfirmApp in Cyclic).
// extern "C", otherwise it does not replace the Arduino core's weak function.
extern "C" bool verifyRollbackLater()
{
    return true;
}

// ------------------------------------------------------------------ own DIDs (0x1000..)
extern Gamepad gamepad;
extern WirelessCom wirelessCom;

UDS_EXPOSE_GETTER(0x1000, "espnow_connected", []() { return (uint8_t)wirelessCom.IsEspNowConnected(1000); });
UDS_EXPOSE_GETTER(0x1001, "bitepoint", []() { return (uint8_t)gamepad.GetBitepoint(); });
UDS_EXPOSE_GETTER(0x1002, "active_page", []() { return (uint8_t)gamepad.GetActivePage(); });
UDS_EXPOSE_GETTER(0x1003, "combined_clutch", []() { return (uint8_t)gamepad.GetCombinedClutch(); });

// ------------------------------------------------------------------ Channel for the library
// Responses and heartbeat go to the dongle as an SLCAN line via ESP-NOW. Receiving does
// not use the channel: main passes the messages in with Process().
class CWirelessCanBus : public ICanBus
{
public:
    explicit CWirelessCanBus(WirelessCom &com) : _com(com) {}

    eCanError::eCanError SendMessage(SCANMessage *msg) override
    {
        twai_message_t m = {};
        m.identifier = msg->id;
        m.extd = msg->id > 0x7FF ? 1 : 0;
        m.data_length_code = msg->dlc > 8 ? 8 : msg->dlc;
        memcpy(m.data, msg->data, m.data_length_code);
        if (!_com.SendCanMessage(m))
        {
            return eCanError::SEND_ERROR;
        }
        _tx++;
        return eCanError::NO_ERROR;
    }

    eCanError::eCanError TryGetMessage(SCANMessage *) override { return eCanError::NO_MESSAGE_RECEIVED; }
    bool IsReady() const override { return true; }
    uint32_t TxCount() const override { return _tx; }
    uint32_t RxCount() const override { return _rx; }
    void CountRx() { _rx++; }

private:
    WirelessCom &_com;
    uint32_t _tx = 0;
    uint32_t _rx = 0;
};

// ------------------------------------------------------------------ Diagnostics
void Diagnostics::Begin(WirelessCom &com)
{
    CEspBoot::Begin(); // boot counter, device profile from NVS

    SEspDiagConfig cfg;
    cfg.deviceType = 0x06; // RACEWHEEL_ESP
    cfg.deviceNumber = 0x01;
    cfg.versionMajor = FW_VERSION_MAJOR;
    cfg.versionMinor = FW_VERSION_MINOR;
    cfg.versionBugfix = FW_VERSION_BUGFIX;
    cfg.secret = UDS_SECRET;
    cfg.updateViaBootloader = true; // "10 02" -> UDS-Bootloader

    Preferences prefs;
    if (prefs.begin(DONGLE_MAC_NVS_NAMESPACE, true))
    {
        prefs.getBytes(DONGLE_MAC_NVS_KEY, _storedDongleMac, sizeof(_storedDongleMac));
        prefs.end();
    }

    _com = &com;
    _bus = new CWirelessCanBus(com);
    _node = new CEspDiagNode();
    _node->Begin(_bus, cfg);
    _node->SendHeartbeat();
}

bool Diagnostics::Process(const twai_message_t &msg)
{
    if (_node == nullptr || msg.rtr)
    {
        return false;
    }
    SCANMessage m;
    CanInitFrame(m, msg.identifier, msg.data_length_code > 8 ? 8 : msg.data_length_code);
    memcpy(m.data, msg.data, m.dlc);
    if (!_node->Process(m))
    {
        return false;
    }
    _bus->CountRx();
    return true;
}

void Diagnostics::Cyclic()
{
    if (_node == nullptr)
    {
        return;
    }
    _node->Cyclic();
    StoreDongleMac();

    // running stable -> keep the new app (cancel rollback)
    if (!_appConfirmed && Platform::NowMs() >= CONFIRM_APP_MS)
    {
        CEspBoot::ConfirmApp();
        _appConfirmed = true;
    }
}

// store the dongle MAC (learned by WirelessCom) in NVS, only if it changed
void Diagnostics::StoreDongleMac()
{
    if (!_com->HasDongleMac() || memcmp(_com->GetDongleMac(), _storedDongleMac, 6) == 0)
    {
        return;
    }
    memcpy(_storedDongleMac, _com->GetDongleMac(), 6);
    Preferences prefs;
    if (prefs.begin(DONGLE_MAC_NVS_NAMESPACE, false))
    {
        prefs.putBytes(DONGLE_MAC_NVS_KEY, _storedDongleMac, sizeof(_storedDongleMac));
        prefs.end();
    }
}
