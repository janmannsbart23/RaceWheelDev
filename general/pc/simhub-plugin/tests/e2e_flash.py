"""Ende-zu-Ende-Test: Plugin-Flasher (C#, CoreTests.exe) -> SLCAN (TCP) -> echter STM32-UDS-Bootloader
(Host-Simulation aus C:\\GIT\\STM32_UdsBootloader\\tests\\host) als Lenkrad-STM32 (Typ 5).

Voraussetzungen: tests/build.sh (Mono), Bootloader-Host-Lib (RaceWheel-Preset):
    cd <STM32_UdsBootloader>/tests/host
    EXTRA="-DBOOT_DEFAULT_BOARD=2 -DBOOT_DEVICE_TYPE=3" VARIANT=rw ./build.sh
Aufruf:
    python e2e_flash.py [<STM32_UdsBootloader>] [<RaceWheel>/GeneralSoftware/UDS_Tool]
"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
BOOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "..", "..", "STM32_UdsBootloader")
TOOL = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "..", "..", "UDS_Tool")
sys.path.insert(0, os.path.join(BOOT, "tests", "host"))
sys.path.insert(0, os.path.join(TOOL, "tests"))
os.environ.setdefault("FHBOOT_LIB", os.path.join(BOOT, "tests", "host", "build", "rw", "libfhboot.so"))

import fhboot_host as fh  # noqa: E402
from fake_slcan import FakeSlcan  # noqa: E402

MONO = [] if os.name == "nt" else ["mono"]
EXE = os.path.join(HERE, "build", "CoreTests.exe")


def ihex(addr: int, data: bytes) -> str:
    out, upper = [], None
    for off in range(0, len(data), 16):
        a = addr + off
        if a >> 16 != upper:
            upper = a >> 16
            rec = bytes([2, 0, 0, 4]) + upper.to_bytes(2, "big")
            out.append(":" + (rec + bytes([(-sum(rec)) & 0xFF])).hex().upper())
        chunk = data[off:off + 16]
        rec = bytes([len(chunk)]) + (a & 0xFFFF).to_bytes(2, "big") + b"\x00" + chunk
        out.append(":" + (rec + bytes([(-sum(rec)) & 0xFF])).hex().upper())
    out.append(":00000001FF")
    return "\n".join(out) + "\n"


def run(*args) -> subprocess.CompletedProcess:
    return subprocess.run(MONO + [EXE, *args], capture_output=True, text=True, timeout=300)


def main() -> int:
    ch = "rw_e2e_%d" % os.getpid()
    ecu = fh.HostBootloader(channel=ch)
    slcan = FakeSlcan(0, ch)
    fails = 0
    try:
        ecu.write(fh.PROFILE_ADDR, fh.make_profile(dev_type=5, number=1, layout=1))
        ecu.power_on()
        time.sleep(0.3)
        if ecu.state != "boot":
            print("Bootloader nicht aktiv:", ecu.state)
            return 1

        r = run("read", str(slcan.port), "05", "F180")
        name = bytes.fromhex(r.stdout.strip() or "00").split(b"\0")[0].decode(errors="replace")
        print("F180:", name, r.stderr.strip())
        fails += not name.startswith("RaceWheelUdsBoot")

        size = 120 * 1024
        img = fh.make_image(fh.APP1, size, seed=7)
        path = os.path.join(tempfile.mkdtemp(), "app.hex")
        with open(path, "w") as f:
            f.write(ihex(fh.APP1, img))
        t0 = time.monotonic()
        r = run("flash", str(slcan.port), path, "05")
        print(r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr)
        print("Flash: rc=%d in %.1f s" % (r.returncode, time.monotonic() - t0))
        fails += r.returncode != 0
        same = ecu.read(fh.APP1, size) == img
        print("Image im Flash identisch:", same)
        fails += not same
        ok_app = ecu.wait_state("app", 3.0) and ecu.app_address == fh.APP1
        print("App gestartet:", ok_app)
        fails += not ok_app

        # zu gross (RaceWheel: App-Ende 0x08031000 = 164 KB) -> Bootloader lehnt ab
        ecu.power_on(fh.REQ_STAY)
        time.sleep(0.3)
        big = fh.make_image(fh.APP1, 170 * 1024, seed=8)
        with open(path, "w") as f:
            f.write(ihex(fh.APP1, big))
        r = run("flash", str(slcan.port), path, "05")
        print("Zu grosses Image:", "abgelehnt" if r.returncode != 0 else "ANGENOMMEN")
        # die Datei selbst ist schon ungueltig (164 KB) -> rc 2
        fails += r.returncode == 0
    finally:
        ecu.close()
    print("E2E:", "OK" if fails == 0 else "%d Fehler" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
