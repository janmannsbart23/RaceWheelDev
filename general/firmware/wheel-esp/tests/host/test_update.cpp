/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Host test of the update display: UpdateMonitor follows the UDS frames of the web flasher
// (same order and ISO-TP framing as js/core.js flashDevice), WheelUpdateLeds draws the LEDs.
//   ./build.sh
#include "../../src/UpdateMonitor.hpp"
#include "../../src/WheelUpdateLeds.hpp"
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

// LED chain in memory (only headers of the ESP32_Library needed, also with the prebuilt library)
class FakeStrip : public ILEDStrip
{
public:
    explicit FakeStrip(int n) : _c(n, 0) {}
    void SetLed(int i, int r, int g, int b) override { SetLed(i, (uint32_t)((r << 16) | (g << 8) | b)); }
    void SetLed(int i, uint32_t rgb) override
    {
        if (i >= 0 && i < (int)_c.size())
            _c[i] = rgb;
        else
            outOfRange++;
    }
    void SetAllLeds(int r, int g, int b) override { SetAllLeds((uint32_t)((r << 16) | (g << 8) | b)); }
    void SetAllLeds(uint32_t rgb) override { std::fill(_c.begin(), _c.end(), rgb); }
    uint32_t GetLed(int i) const override { return i >= 0 && i < (int)_c.size() ? _c[i] : 0; }
    void SetBrightness(uint8_t) override {}
    uint8_t GetBrightness() const override { return 255; }
    void Show() override {}
    int GetLedCount() const override { return (int)_c.size(); }
    int outOfRange = 0;

private:
    std::vector<uint32_t> _c;
};

static int g_fail = 0, g_ok = 0;
#define CHECK(c) do { if (c) { g_ok++; } else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint32_t now = 1000;
static UpdateMonitor mon;

static void Frame(uint32_t id, std::vector<uint8_t> d)
{
    d.resize(8, 0xAA);
    mon.OnFrame(id, true, d.data(), 8, now);
}

static uint32_t Req(uint8_t type) { return RW_UDS_REQUEST_ID(type, 1); }
static uint32_t Resp(uint8_t type) { return RW_UDS_RESPONSE_ID(type, 1); }

static void Broadcast(uint8_t type, uint8_t v)
{
    for (int i = 0; i < 5; i++)
    {
        Frame(0x114400FFu | ((uint32_t)type << 8), {v});
        now += 100;
    }
}

static void Heartbeat(uint8_t type, bool boot, uint8_t a, uint8_t b, uint8_t c)
{
    Frame(RW_HEARTBEAT_ID(type, 1), {0, (uint8_t)(boot ? 0x10 : 0), 0, 0, a, b, c, 0});
}

// request with ISO-TP framing (SF or FF + CFs)
static void Request(uint8_t type, const std::vector<uint8_t> &pdu)
{
    if (pdu.size() <= 7)
    {
        std::vector<uint8_t> f{(uint8_t)pdu.size()};
        f.insert(f.end(), pdu.begin(), pdu.end());
        Frame(Req(type), f);
        return;
    }
    std::vector<uint8_t> f{(uint8_t)(0x10 | (pdu.size() >> 8)), (uint8_t)pdu.size()};
    f.insert(f.end(), pdu.begin(), pdu.begin() + 6);
    Frame(Req(type), f);
    Frame(Resp(type), {0x30, 0, 0}); // flow control of the device
    size_t pos = 6;
    uint8_t sn = 1;
    while (pos < pdu.size())
    {
        std::vector<uint8_t> cf{(uint8_t)(0x20 | (sn++ & 0x0F))};
        for (int i = 0; i < 7 && pos < pdu.size(); i++)
            cf.push_back(pdu[pos++]);
        Frame(Req(type), cf);
    }
}

static void Response(uint8_t type, const std::vector<uint8_t> &pdu)
{
    std::vector<uint8_t> f{(uint8_t)pdu.size()};
    f.insert(f.end(), pdu.begin(), pdu.end());
    Frame(Resp(type), f);
}

static void Tick(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10)
    {
        now += 10;
        mon.Tick(now);
    }
}

// whole flash process up to the end broadcast; stopAt = abort after this many blocks
static void Flash(uint8_t type, uint32_t size, uint32_t block, int stopAt = -1)
{
    Broadcast(type, 1);
    CHECK(mon.State().phase == RW_UPD_ANNOUNCE && mon.State().target == type);
    now += 700;
    Request(type, {0x10, 0x02});
    CHECK(mon.State().phase == RW_UPD_BOOTLOADER);
    Response(type, {0x7F, 0x10, 0x78});
    Heartbeat(type, true, 9, 9, 9); // bootloader: no version change
    Response(type, {0x50, 0x02});
    Request(type, {0x27, 0x01});
    Response(type, {0x67, 0x01, 0, 0});
    Request(type, {0x34, 0x00, 0x44, 0x08, 0x00, 0x80, 0x00, (uint8_t)(size >> 24), (uint8_t)(size >> 16), (uint8_t)(size >> 8), (uint8_t)size});
    CHECK(mon.State().phase == RW_UPD_ERASE && mon.State().total == size);
    Tick(3000);
    Response(type, {0x7F, 0x34, 0x78});
    Tick(3000);
    Response(type, {0x74, 0x20, 0x04, 0x02});
    CHECK(mon.State().phase == RW_UPD_TRANSFER);
    uint32_t pos = 0;
    uint8_t ctr = 1;
    int nr = 0;
    while (pos < size)
    {
        if (nr == stopAt)
            break;
        uint32_t n = size - pos < block ? size - pos : block;
        std::vector<uint8_t> pdu{0x36, ctr};
        pdu.resize(2 + n, 0x5A);
        Request(type, pdu);
        now += 150;
        if (nr == 2) // answer lost, repeated block -> 7F 36 73, must not count twice
        {
            Response(type, {0x76, ctr});
            Request(type, pdu);
            Response(type, {0x7F, 0x36, 0x73});
        }
        else
            Response(type, {0x76, ctr});
        pos += n;
        ctr++;
        nr++;
        mon.Tick(now);
        if (pos < size)
            CHECK(mon.State().bytes == pos);
    }
    if (pos >= size)
    {
        CHECK(mon.State().percent == 100);
        Request(type, {0x37});
        CHECK(mon.State().phase == RW_UPD_VERIFY);
        Response(type, {0x77});
        Request(type, {0x11, 0x01});
        Response(type, {0x51, 0x01});
        CHECK(mon.State().phase == RW_UPD_RESTART);
    }
    Broadcast(type, 0);
}

static int CountFrames(uint32_t ms, uint32_t id)
{
    int c = 0;
    for (uint32_t t = 0; t < ms; t += 10)
    {
        now += 10;
        mon.Tick(now);
        uint32_t fid;
        uint8_t d[8];
        while (mon.NextFrame(now, fid, d))
            if (fid == id)
                c++;
    }
    return c;
}

static void TestStmOk()
{
    Heartbeat(RW_DEVICE_TYPE_STM, false, 2, 3, 0);
    Flash(RW_DEVICE_TYPE_STM, 100000, 1024);
    const SUpdateState &s = mon.State();
    CHECK(s.phase == RW_UPD_RESTART);
    CHECK(s.oldVersion == UpdVersion(2, 3, 0));
    CHECK(s.kbps10 > 0 && s.secondsLeft == 0);
    uint32_t id;
    uint8_t d[8];
    CHECK(mon.NextFrame(now, id, d) && id == RW_CAN_UPDATE_STATUS && d[0] == RW_DEVICE_TYPE_STM && d[1] == RW_UPD_RESTART && d[2] == 100);
    CHECK(mon.NextFrame(now, id, d) && id == RW_CAN_UPDATE_VERSION && d[1] == 2 && d[2] == 3 && d[3] == 0);
    Heartbeat(RW_DEVICE_TYPE_STM, false, 2, 4, 0);
    CHECK(s.phase == RW_UPD_DONE && s.newVersion == UpdVersion(2, 4, 0));
    int st = CountFrames(1000, RW_CAN_UPDATE_STATUS);
    CHECK(st >= 9 && st <= 11);
    Tick(UPD_DONE_HOLD_MS);
    CHECK(s.phase == RW_UPD_IDLE);
    CHECK(mon.NextFrame(now, id, d) && id == RW_CAN_UPDATE_STATUS && d[1] == RW_UPD_IDLE);
    CHECK(!mon.NextFrame(now, id, d));
    CHECK(mon.VersionOf(RW_DEVICE_TYPE_STM) == UpdVersion(2, 4, 0));
}

static void TestDisplayAbort()
{
    Flash(RW_DEVICE_TYPE_DISPLAY, 50000, 2048, 10);
    const SUpdateState &s = mon.State();
    CHECK(s.phase == RW_UPD_FAILED && s.target == RW_DEVICE_TYPE_DISPLAY);
    CHECK(s.percent == 40);
    Tick(UPD_FAILED_HOLD_MS - 1000);
    CHECK(s.phase == RW_UPD_FAILED);
    // new attempt replaces the stopped one
    Broadcast(RW_DEVICE_TYPE_DISPLAY, 1);
    CHECK(s.phase == RW_UPD_ANNOUNCE && s.percent == 0);
    Request(RW_DEVICE_TYPE_DISPLAY, {0x10, 0x02});
    Tick(UPD_TIMEOUT_MS + 100); // radio gone, no end broadcast
    CHECK(s.phase == RW_UPD_FAILED && s.error == RW_UPD_ERR_TIMEOUT);
    Tick(UPD_FAILED_HOLD_MS + 100);
    CHECK(s.phase == RW_UPD_IDLE);
}

static void TestNegativeAndOther()
{
    // frames of other nodes do not disturb
    Broadcast(RW_DEVICE_TYPE_STM, 1);
    Request(RW_DEVICE_TYPE_STM, {0x10, 0x02});
    Request(RW_DEVICE_TYPE_DISPLAY, {0x22, 0xF1, 0x90});
    Response(RW_DEVICE_TYPE_DISPLAY, {0x7F, 0x22, 0x31});
    CHECK(mon.State().error == 0);
    Response(RW_DEVICE_TYPE_STM, {0x7F, 0x27, 0x35}); // wrong key
    CHECK(mon.State().error == 0x35);
    Broadcast(RW_DEVICE_TYPE_STM, 0);
    CHECK(mon.State().phase == RW_UPD_FAILED && mon.State().error == 0x35);
    Tick(UPD_FAILED_HOLD_MS + 100);
    // UDS tool without a broadcast: 10 02 starts it
    Request(RW_DEVICE_TYPE_STM, {0x10, 0x02});
    CHECK(mon.State().phase == RW_UPD_BOOTLOADER);
    Tick(UPD_TIMEOUT_MS + UPD_FAILED_HOLD_MS + 200);
    // no application after the restart
    Flash(RW_DEVICE_TYPE_STM, 4096, 1024);
    Tick(UPD_RESTART_WAIT_MS + 100);
    CHECK(mon.State().phase == RW_UPD_FAILED && mon.State().error == RW_UPD_ERR_TIMEOUT);
    Tick(UPD_FAILED_HOLD_MS + 100);
    // own update reported after the restart
    mon.ReportSelf(true, UpdVersion(1, 2, 0), UpdVersion(1, 3, 0), now);
    CHECK(mon.State().phase == RW_UPD_DONE && mon.State().target == RW_DEVICE_TYPE_ESP);
    Tick(UPD_DONE_HOLD_MS + 100);
    CHECK(!mon.State().Active());
}

static void TestLeds()
{
    const SWheelLedMap &M = WHEEL_LED_MAP;
    FakeStrip strip(M.ledCount);
    SUpdateState s;
    s.target = RW_DEVICE_TYPE_STM;
    s.phase = RW_UPD_TRANSFER;
    s.percent = 50;
    WheelUpdateLeds::Draw(&strip, M, s, 0);
    const SLedSegment *shift = nullptr, *left = nullptr, *mid = nullptr;
    for (int g = 0; g < M.segmentCount; g++)
    {
        const SLedSegment &seg = M.segments[g];
        if (seg.group == eLedGroup::SHIFT)
            shift = &seg;
        if (seg.group == eLedGroup::RING && !left)
            left = &seg;
        if (seg.group == eLedGroup::MIDDLE)
            mid = &seg;
        if (seg.group == eLedGroup::BUTTON)
            CHECK(strip.GetLed(seg.start) == WHEEL_UPD_DIM);
    }
    int lit = 0;
    for (int i = 0; i < shift->count; i++)
        lit += strip.GetLed(shift->start + i) == WHEEL_UPD_CYAN;
    CHECK(lit == shift->count / 2 || lit == shift->count / 2 + 1);
    int midLit = 0, leftLit = 0;
    for (int i = 0; i < mid->count; i++)
        midLit += strip.GetLed(mid->start + i) == WheelUpdateLeds::TargetColor(RW_DEVICE_TYPE_STM);
    for (int i = 0; i < left->count; i++)
        leftLit += strip.GetLed(left->start + i) != 0;
    CHECK(midLit >= 3 && midLit < mid->count);
    CHECK(leftLit == 0);
    s.phase = RW_UPD_DONE;
    WheelUpdateLeds::Draw(&strip, M, s, 0);
    CHECK(strip.GetLed(shift->start) == WHEEL_UPD_GREEN && strip.GetLed(left->start) == WHEEL_UPD_GREEN);
    s.phase = RW_UPD_FAILED;
    s.percent = 30;
    WheelUpdateLeds::Draw(&strip, M, s, 0);
    lit = 0;
    for (int i = 0; i < shift->count; i++)
        lit += strip.GetLed(shift->start + i) == WHEEL_UPD_RED;
    CHECK(lit == (int)(shift->count * 0.3f + 0.5f));
    for (int i = 0; i < M.ledCount; i++)
        CHECK((strip.GetLed(i) & 0xFF000000u) == 0);
    CHECK(strip.outOfRange == 0);
}

// layout for the UDS bootloader: same LEDs as the application, the bootloader draws only with it
static void TestBootMap()
{
    const SWheelLedMap &M = WHEEL_LED_MAP;
    SBootLedMap b;
    WheelUpdateLeds::MakeBootMap(M, b);
    CHECK(b.Valid());
    CHECK(b.ledCount == M.ledCount && b.shift.count > 0 && b.ring.count == 8 && b.flagCount >= 1);
    CHECK(b.rgbRunCount == M.rgbRunCount);
    FakeStrip strip(M.ledCount);
    BootLeds::Draw(&strip, b, BootLeds::TRANSFER, 50, 0);
    int lit = 0;
    for (int i = 0; i < M.ledCount; i++)
    {
        bool inShift = i >= b.shift.start && i < b.shift.start + b.shift.count;
        if (strip.GetLed(i) == BootLeds::CYAN)
            lit += inShift ? 1 : 1000;
    }
    CHECK(lit >= b.shift.count / 2 && lit <= b.shift.count / 2 + 1);
    BootLeds::Draw(&strip, b, BootLeds::DONE, 100, 0);
    CHECK(strip.GetLed(b.ring.start) == BootLeds::GREEN && strip.GetLed(b.flags[0].start) == BootLeds::GREEN);
    SBootLedMap bad = b;
    bad.shift.count = 200;
    CHECK(!bad.Valid());
    bad = b;
    bad.version = 0;
    CHECK(!bad.Valid());
}

int main()
{
    TestStmOk();
    TestDisplayAbort();
    TestNegativeAndOther();
    TestLeds();
    TestBootMap();
    printf("update %s: %d ok, %d failed\n", WHEEL_LED_MAP.wheel, g_ok, g_fail);
    return g_fail ? 1 : 0;
}
