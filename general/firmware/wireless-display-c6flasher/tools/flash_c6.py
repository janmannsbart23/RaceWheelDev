#!/usr/bin/env python3
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
"""
flash_c6.py - PC side of WirelessDisplay_C6Flasher (see its main.cpp for the serial protocol).

Usage:
    python flash_c6.py COM23 ../../wireless-display-radio/.pio/build/esp32-c6-wireless-display-radio/firmware.bin

Flash WirelessDisplay_C6Flasher onto the P4 first (pio run -t upload --upload-port COMxx), then run
this against the SAME port and WirelessDisplay_Radio's built firmware.bin. Asks for confirmation
before the final activate step (which reboots the C6 into the new firmware).
"""
import sys
import time
import serial

CHUNK_SIZE = 1400
BAUD = 460800
ACK = 0x06
NAK = 0x15


class LinkReader:
    """One persistent receive buffer for the whole session - a one-shot helper that discards
    whatever trails its match (as an earlier version of this script did) loses exactly the bytes
    the next call needs, since the P4 can race ahead and queue the next message immediately."""

    def __init__(self, ser):
        self.ser = ser
        self.buf = bytearray()

    def _fill(self, timeout):
        end = time.time() + timeout
        while time.time() < end:
            d = self.ser.read(512)
            if d:
                self.buf += d
                return True
        return False

    def read_line(self, timeout=15.0):
        """Return the next complete line (without the newline), or None on timeout."""
        end = time.time() + timeout
        while True:
            nl = self.buf.find(b"\n")
            if nl != -1:
                line = bytes(self.buf[:nl]).decode("utf-8", errors="replace").rstrip("\r")
                del self.buf[:nl + 1]
                return line
            if time.time() >= end:
                return None
            self._fill(min(0.5, max(0.0, end - time.time())))

    def read_marker(self, timeout=5.0):
        """Return ACK or NAK (int) once one turns up, printing any text before it as P4 debug
        output; None on timeout."""
        end = time.time() + timeout
        while True:
            for i, b in enumerate(self.buf):
                if b in (ACK, NAK):
                    text = bytes(self.buf[:i])
                    del self.buf[:i + 1]
                    if text.strip():
                        print("\n  P4:", text.decode("utf-8", errors="replace").rstrip("\r\n"))
                    return b
            if time.time() >= end:
                return None
            self._fill(min(0.5, max(0.0, end - time.time())))


def main():
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <COM port> <firmware.bin>")
        sys.exit(1)

    port, fw_path = sys.argv[1], sys.argv[2]
    with open(fw_path, "rb") as f:
        fw = f.read()
    print(f"Firmware: {fw_path} ({len(fw)} bytes)")

    ser = serial.Serial(port, BAUD, timeout=0.5)
    # reset the P4 so main.cpp's setup() runs fresh (classic esptool-style DTR/RTS reset)
    ser.dtr = False
    ser.rts = True
    time.sleep(0.1)
    ser.rts = False
    time.sleep(0.3)

    link = LinkReader(ser)

    print("Waiting for the P4 flasher (READY) ...")
    ready = False
    while True:
        line = link.read_line(timeout=20.0)
        if line is None:
            break
        print("  P4:", line)
        if line.startswith("ERR"):
            print("Aborting - the P4 reported an error above.")
            sys.exit(1)
        if line == "READY":
            ready = True
            break
    if not ready:
        print("Timed out waiting for READY - check the port and that WirelessDisplay_C6Flasher is running.")
        sys.exit(1)

    time.sleep(0.2)  # let the P4 finish flushing any reset-related line noise (see main.cpp)
    size = len(fw)
    ser.write(size.to_bytes(4, "little"))

    sent = 0
    while sent < size:
        chunk = fw[sent:sent + CHUNK_SIZE]
        ser.write(chunk)
        marker = link.read_marker()
        if marker != ACK:
            print(f"\nWrite failed at byte {sent} (marker={marker!r}) - aborting.")
            sys.exit(1)
        sent += len(chunk)
        print(f"\r  {sent}/{size} bytes ({100 * sent // size}%)", end="", flush=True)
    print()

    end_ok = False
    while True:
        line = link.read_line(timeout=15.0)
        if line is None:
            break
        print("  P4:", line)
        if line.startswith("END"):
            end_ok = "ok" in line
            break
    if not end_ok:
        print("hostedEndUpdate() failed - not activating.")
        sys.exit(1)

    answer = input("Activate now? This reboots the C6 into the new firmware. [y/N] ")
    ser.write(b"A" if answer.strip().lower() == "y" else b"\x00")

    while True:
        line = link.read_line(timeout=15.0)
        if line is None:
            break
        print("  P4:", line)
        if line.startswith("ACTIVATE") or line.startswith("END"):
            break

    ser.close()


if __name__ == "__main__":
    main()
