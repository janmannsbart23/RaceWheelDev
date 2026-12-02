/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// SimHubLeds.hpp - button/encoder LEDs of the wheel from SimHub (dongle 5.1.0)
//
// SimHub sends the LED colours as HID report 0x68 ("SimHub Standard HID", see SimHubLedHid).
// The wheel code stays unchanged: the colours go via UDS to the existing DIDs of the STM32
// (SideLeds.cpp, 0x1110..0x111D, u32 0x00RRGGBB little endian, RAM only):
//
//   Extended session (10 03) -> seed/key (27 01 / 27 02, AES-128-CMAC) -> 2E 11xx colour ...
//   If a write response is lost (150 ms), only this LED is repeated; only after 3 losses
//   in a row is the session checked. The most recently changed LED is written first.
//   every 2 s 22 F186 (active session) as alive signal; if the session is gone (S3/reset),
//   it unlocks again and rewrites everything.
//   SimHub gone (report flag 3 or nothing for 6 s): 2E 111F 02 (stored colours) and 10 01.
//
// LED-Index i (0..13) in SimHub = DID 0x1110 + i:
//    0 encoder thumb left      4..6  buttons top left 0..2      9..11 buttons top right 0..2
//    1 encoder side left       7..8  buttons bottom left 0..1  12..13 buttons bottom right 0..1
//    2 encoder thumb right     (AdvancedGT3 with new mapping: 4..8 buttons left 0..4,
//    3 encoder side right       9..13 buttons right 0..4)
// DIDs a wheel does not have (BasicGT3: 1, 3, 8, 13) answer with NRC 0x31 and are
// skipped afterwards.
//
// The dongle only talks while the PC is not talking UDS to the wheel itself: every
// diagnostic message (0x1144xxxx) from the PC pauses it for 10 s (the UDS tool has priority).
// Responses to our own requests do not go to the PC.
//
// Portable (no Arduino), host test: tests/host/test_simhub.cpp

#ifndef SIMHUB_LEDS_HPP
#define SIMHUB_LEDS_HPP

#include <cstdint>
#include <Lib/Bussystems/CAN/ICanBus.hpp>
#include <Lib/Bussystems/CAN/SCANMessage.hpp>

class CISOTP;

#define SIMHUB_LED_COUNT 14
#define SIMHUB_LED_DID_FIRST 0x1110u
#define SIMHUB_LED_DID_SAVE 0x111Fu     // write: 2 = stored colours
#define SIMHUB_DID_ACTIVE_SESSION 0xF186u

#define SIMHUB_HID_TIMEOUT_MS 6000u      // SimHub sends at least every 5 s ("keep alive draw")
#define SIMHUB_PC_UDS_PAUSE_MS 10000u    // pause while the PC talks UDS itself
#define SIMHUB_RSP_TIMEOUT_MS 400u       // response over radio (session, seed/key)
#ifndef SIMHUB_WRITE_TIMEOUT_MS
#define SIMHUB_WRITE_TIMEOUT_MS 150u     // response to LED write / alive signal (changeable via build flag)
#endif
#define SIMHUB_LOST_BEFORE_CHECK 3       // this many lost writes in a row -> check the session
#define SIMHUB_LOST_BEFORE_RELINK 3      // this many lost checks -> unlock again
#define SIMHUB_RSP_OWN_MS 1500u          // responses belong to us for this long after the last request
#define SIMHUB_RSP_PENDING_MS 5000u      // after NRC 0x78
#define SIMHUB_KEEPALIVE_MS 2000u        // < S3 (5 s)
#define SIMHUB_RETRY_MS 300u
#define SIMHUB_LOCKOUT_RETRY_MS 11000u   // seed/key lockout of the ECU: 10 s
#define SIMHUB_MAX_KEY_FAILURES 2        // then quiet until SimHub/wheel reconnect
#define SIMHUB_WHEEL_ALIVE_MS 3500u      // the STM32 heartbeat arrives every second

// Wheel STM32 in the FlexHub scheme: request 0x114405NN, response +0x40, heartbeat 0x1144F5NN
#define SIMHUB_WHEEL_UDS_BASE 0x11440500u
#define SIMHUB_WHEEL_HEARTBEAT_BASE 0x1144F500u
#define SIMHUB_UDS_RSP_OFFSET 0x40u

class CSimHubLeds {
public:
	/** air: radio to the wheel, secret: UDS secret (16 bytes, like WHEEL_UDS_SECURITY_SECRET) */
	CSimHubLeds(ICanBus *air, const uint8_t secret[16]);
	~CSimHubLeds();

	/** HID report 0x68 without report ID: [0] first LED [1] count [2] flag [3..] RGB per LED */
	void OnHidReport(const uint8_t *data, uint16_t len, uint32_t nowMs);

	/** Frame from the wheel. true = belongs to our own UDS connection, do not pass to the PC */
	bool OnAirFrame(SCANMessage &m, uint32_t nowMs);

	/** Frame from the PC (SLCAN) towards the wheel */
	void OnPcFrame(uint32_t id, uint32_t nowMs);

	/** variant from 0x401 byte 4 (for the GRB LEDs) */
	void SetVariant(uint8_t variant);

	/** bit i = LED i has GRB colour order (R and G are swapped) */
	void SetGrbMask(uint8_t variant, uint16_t mask);

	void Cyclic(uint32_t nowMs);

	bool SimHubActive() const { return _simhubActive; }
	bool Unlocked() const { return _unlocked; }
	bool SecurityBlocked() const { return _securityBlocked; }
	bool HasWheel() const { return _hasWheel; }
	uint8_t WheelNumber() const { return _wheelNr; }
	uint16_t UnsupportedMask() const { return _unsupported; }
	bool Paused(uint32_t nowMs) const;
	/** colour as it goes to the DID (after the GRB swap) */
	uint32_t WheelColor(uint8_t idx) const;

	struct SStats {
		uint32_t writes = 0;
		uint32_t unlocks = 0;
		uint32_t timeouts = 0;
		uint32_t nrcs = 0;
		uint32_t restores = 0;
	} stats;

private:
	enum class Pending : uint8_t {
		None, Session, Seed, Key, Write, Save, Keepalive, Leave
	};

	ICanBus *_air;
	uint8_t _secret[16];
	CISOTP *_tp = nullptr;
	bool _hasWheel = false;
	uint8_t _wheelNr = 0;
	uint32_t _reqId = 0, _rspId = 0;
	uint32_t _lastHeartbeatMs = 0;

	// SimHub
	bool _simhubActive = false;
	uint32_t _lastHidMs = 0;
	uint8_t _frame[SIMHUB_LED_COUNT][3] = {};    // filled until the "last packet" flag arrives
	uint8_t _desired[SIMHUB_LED_COUNT][3] = {};
	uint8_t _variant = 0;
	uint16_t _grbMask[4] = {};

	// Wheel
	bool _inExtended = false;
	bool _unlocked = false;
	bool _securityBlocked = false;
	uint8_t _keyFailures = 0;
	bool _wheelDirty = false;                     // colours in the STM's RAM changed by us
	uint32_t _applied[SIMHUB_LED_COUNT] = {};
	uint16_t _appliedValid = 0;
	uint16_t _unsupported = 0;
	uint8_t _nextIdx = 0;
	uint32_t _stamp[SIMHUB_LED_COUNT] = {};     // change counter per LED (most recently changed first)
	uint32_t _seq = 0;
	uint8_t _lostInRow = 0;
	bool _checkSession = false;

	// request in progress
	Pending _pending = Pending::None;
	uint8_t _pendingIdx = 0;
	uint8_t _pendingSid = 0;
	uint16_t _pendingDid = 0;
	uint32_t _pendingValue = 0;
	uint32_t _pendingSince = 0;
	uint32_t _pendingTimeout = 0;
	uint32_t _lastReqMs = 0;
	uint32_t _retryAt = 0;
	bool _retryArmed = false;
	bool _pcUdsSeen = false;
	uint32_t _lastPcUdsMs = 0;
	uint32_t _now = 0;

	void SetWheel(uint8_t nr);
	void ResetLink();
	bool Send(Pending what, const uint8_t *req, uint16_t len);
	void OnResponse(const uint8_t *d, uint16_t len);
	void OnNegative(Pending was, uint8_t sid, uint8_t nrc);
	void RetryLater(uint32_t ms);
	bool NeedApply() const;
	int NextDirtyIndex() const;
};

#endif
