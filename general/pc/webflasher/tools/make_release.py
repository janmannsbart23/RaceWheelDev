#!/usr/bin/env python3
# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

"""Builds the publishable page: <out>/ = web flasher, <out>/firmware/<product>/… + manifest.json.

    python tools/make_release.py                                   # uses release.json next to this folder
    python tools/make_release.py --out C:/GIT/RaceWheel_Released/docs  # straight into the public repo

Build the firmware first (pio run …); this script builds nothing itself. It copies the page (index.html,
style.css, js/, vendor/) and the finished binaries, reads version/chip from the images and writes the
manifest the web flasher loads. No source code ends up in the output folder.

With "udsKeyFile" in release.json (hex text file or C header) the UDS key is written to the manifest
as "udsKey".

Output per product:
  update   file for the update via dongle (UDS): firmware.bin (ESP) or app.hex (STM32)
  install  parts for the USB installation (esptool): bootloader, partition table, empty otadata,
           UDS bootloader (factory), app (ota_0) – or firmware.factory.bin at 0

Standard library only (Python 3.9+).
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import re
import shutil
import struct
import sys
from pathlib import Path

# partition layouts of the ESP32_Library (partitions/uds_single_*.csv)
LAYOUTS = {
    "uds_4MB": {"otadata": 0xE000, "factory": 0x10000, "app": 0x150000, "app_max": 0x2A0000, "flash": "4MB"},
    "uds_16MB": {"otadata": 0xE000, "factory": 0x10000, "app": 0x200000, "app_max": 0x800000, "flash": "16MB"},
}
# offset of the 2nd stage bootloader per chip
BOOTLOADER_OFFSET = {"ESP32": 0x1000, "ESP32-S2": 0x1000, "ESP32-S3": 0x0, "ESP32-C3": 0x0, "ESP32-C6": 0x0,
                     "ESP32-P4": 0x2000}
SITE_FILES = ["index.html", "style.css", "js", "vendor", "THIRD_PARTY.md"]
CHIP_IDS = {0: "ESP32", 2: "ESP32-S2", 5: "ESP32-C3", 9: "ESP32-S3", 13: "ESP32-C6", 16: "ESP32-H2", 18: "ESP32-P4"}


def fail(msg: str) -> None:
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def esp_image_info(data: bytes) -> dict:
    if len(data) < 24 or data[0] != 0xE9:
        fail("not an ESP32 application (first byte is not 0xE9)")
    chip_id, = struct.unpack_from("<H", data, 12)
    min_rev, max_rev = struct.unpack_from("<HH", data, 15)
    info = {"chip": CHIP_IDS.get(chip_id, f"Chip {chip_id}"), "minRev": min_rev,
            "maxRev": None if max_rev in (0, 0xFFFF) else max_rev}
    if len(data) >= 288 and struct.unpack_from("<I", data, 32)[0] == 0xABCD5432:
        info["project"] = data[80:112].split(b"\0")[0].decode(errors="replace")
    return info


def elf_to_ihex(path: Path) -> tuple[int, bytes]:
    """PT_LOAD segments (physical address, file content) of a 32 bit ELF -> (start address, bytes with 0xFF gaps)."""
    b = path.read_bytes()
    if b[:4] != b"\x7fELF" or b[4] != 1:
        fail(f"{path}: not a 32 bit ELF")
    e_phoff, = struct.unpack_from("<I", b, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", b, 42)
    segs = []
    for i in range(e_phnum):
        p_type, p_offset, _vaddr, p_paddr, p_filesz = struct.unpack_from("<IIIII", b, e_phoff + i * e_phentsize)
        if p_type == 1 and p_filesz:
            segs.append((p_paddr, b[p_offset:p_offset + p_filesz]))
    if not segs:
        fail(f"{path}: no loadable segments")
    lo = min(a for a, _ in segs)
    hi = max(a + len(d) for a, d in segs)
    out = bytearray(b"\xFF" * (hi - lo))
    for a, d in segs:
        out[a - lo:a - lo + len(d)] = d
    return lo, bytes(out)


def ihex(address: int, data: bytes) -> str:
    lines, upper = [], None

    def rec(addr: int, typ: int, payload: bytes) -> str:
        r = bytes([len(payload), addr >> 8 & 0xFF, addr & 0xFF, typ]) + payload
        return ":" + (r + bytes([(-sum(r)) & 0xFF])).hex().upper()

    for off in range(0, len(data), 16):
        a = address + off
        if a >> 16 != upper:
            upper = a >> 16
            lines.append(rec(0, 4, struct.pack(">H", upper)))
        lines.append(rec(a & 0xFFFF, 0, data[off:off + 16]))
    lines.append(":00000001FF")
    return "\n".join(lines) + "\n"


def read_version(spec, base: Path) -> str:
    if isinstance(spec, str):
        return spec
    f = (base / spec["file"]).resolve()
    text = f.read_text(encoding="utf-8", errors="replace")
    m = re.search(spec["regex"], text, re.S)
    if not m:
        fail(f"version not found in {f} ({spec['regex']})")
    return ".".join(g for g in m.groups() if g is not None)


def sha256(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main() -> None:
    here = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config", default=str(here / "release.json"))
    ap.add_argument("--out", help="output folder (overrides \"out\" from the configuration)")
    ap.add_argument("--only", nargs="*", help="only these product IDs")
    args = ap.parse_args()

    cfg_path = Path(args.config).resolve()
    cfg = json.loads(cfg_path.read_text(encoding="utf-8"))
    base = cfg_path.parent
    out = Path(args.out).resolve() if args.out else (base / cfg["out"]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    for name in SITE_FILES:
        src = here / name
        if src.is_dir():
            shutil.copytree(src, out / name, dirs_exist_ok=True)
        elif src.exists():
            shutil.copyfile(src, out / name)
    # the license (required notice) belongs to the page and the binaries
    for name in ("LICENSE.md", "LICENSE-HARDWARE.md"):
        lic = here.parent.parent / name
        if lic.exists():
            shutil.copyfile(lic, out / name)
        elif name == "LICENSE.md":
            print(f"Note: {lic} missing – no license copied")
    site_out = out
    out = site_out / "firmware"
    out.mkdir(exist_ok=True)

    manifest_path = out / "manifest.json"
    old = {p["id"]: p for p in json.loads(manifest_path.read_text("utf-8")).get("products", [])} \
        if manifest_path.exists() else {}

    key = None
    if cfg.get("udsKeyFile"):
        # hex text file or C header with "{0x.., ...}" (e.g. common/include/RaceWheelUdsKey.h)
        kf = (base / cfg["udsKeyFile"]).resolve()
        if kf.exists():
            text = kf.read_text(encoding="utf-8")
            m = re.search(r"\{([^}]*)\}", text)
            key = re.sub(r"0x|[^0-9A-Fa-f]", "", m.group(1) if m else text).upper()
            if len(key) != 32:
                fail(f"{kf}: the key must have 32 hex characters")
        else:
            print(f"Note: {kf} missing – manifest without UDS key (the web flasher will ask for it)")

    products = []
    for p in cfg["products"]:
        if args.only and p["id"] not in args.only:
            if p["id"] in old:
                products.append(old[p["id"]])
            continue
        pid = p["id"]
        dst = out / pid
        if dst.exists():
            shutil.rmtree(dst)
        dst.mkdir(parents=True)
        version = read_version(p["version"], base)
        entry = {k: p[k] for k in ("id", "type", "variant", "name", "notes") if k in p}
        entry["version"] = version

        def copy(src: Path, name: str) -> str:
            if not src.exists():
                fail(f"{pid}: {src} missing – build it first")
            shutil.copyfile(src, dst / name)
            return f"{pid}/{name}"

        def ref(rel: str) -> dict:
            f = out / rel
            return {"file": rel, "size": f.stat().st_size, "sha256": sha256(f)}

        if p.get("kind", "esp") == "esp":
            build = (base / p["build"]).resolve()
            app_src = build / "firmware.bin"
            if not app_src.exists():
                fail(f"{pid}: {app_src} missing – build it first")
            info = esp_image_info(app_src.read_bytes())
            entry.update({"chip": info["chip"], "chipRev": {"min": info["minRev"], "max": info["maxRev"]}})
            if p.get("chip") and p["chip"] != info["chip"]:
                fail(f"{pid}: image is for {info['chip']}, expected {p['chip']}")
            app = copy(app_src, "firmware.bin")
            layout = p.get("layout")
            if layout in LAYOUTS:
                lay = LAYOUTS[layout]
                if app_src.stat().st_size > lay["app_max"]:
                    fail(f"{pid}: application larger than ota_0")
                udsb = (base / p["udsBootloader"]).resolve()
                # PlatformIO build folder (firmware.bin) or prebuilt folder (uds_bootloader.bin)
                ub_bin = udsb / "firmware.bin" if (udsb / "firmware.bin").exists() else udsb / "uds_bootloader.bin"
                if not ub_bin.exists():
                    fail(f"{pid}: UDS bootloader missing in {udsb} – build it first (UdsBootloader: pio run -e …)")
                ub = esp_image_info(ub_bin.read_bytes())
                if ub["chip"] != info["chip"] or ub["minRev"] != info["minRev"]:
                    fail(f"{pid}: UDS bootloader ({ub['chip']} rev ≥ {ub['minRev']}) does not match the application")
                parts = [
                    {"offset": BOOTLOADER_OFFSET[info["chip"]], **ref(copy(build / "bootloader.bin", "bootloader.bin"))},
                    {"offset": 0x8000, **ref(copy(build / "partitions.bin", "partitions.bin"))},
                    {"offset": lay["otadata"], "fill": 255, "size": 0x2000},
                    {"offset": lay["factory"], **ref(copy(ub_bin, "uds_bootloader.bin"))},
                    {"offset": lay["app"], **ref(app)},
                ]
                entry["update"] = ref(app)
                entry["install"] = {"flashSize": lay["flash"], "parts": parts}
            elif layout == "plain":
                # without UDS bootloader (dongle): installation/update via USB only
                fac = build / "firmware.factory.bin"
                if fac.exists():
                    parts = [{"offset": 0, **ref(copy(fac, "firmware.factory.bin"))}]
                else:
                    parts = [
                        {"offset": BOOTLOADER_OFFSET[info["chip"]], **ref(copy(build / "bootloader.bin", "bootloader.bin"))},
                        {"offset": 0x8000, **ref(copy(build / "partitions.bin", "partitions.bin"))},
                        {"offset": 0x10000, **ref(app)},
                    ]
                entry["install"] = {"flashSize": p.get("flashSize", "keep"), "parts": parts}
            else:
                fail(f"{pid}: unknown layout {layout!r} (uds_4MB, uds_16MB, plain)")
        elif p["kind"] == "stm32":
            if "elf" in p:
                addr, data = elf_to_ihex((base / p["elf"]).resolve())
                (dst / "app.hex").write_text(ihex(addr, data))
            else:
                copy((base / p["hex"]).resolve(), "app.hex")
                addr = None
            if addr is not None and addr != 0x08008000:
                fail(f"{pid}: application starts at 0x{addr:08X}, expected 0x08008000")
            entry["update"] = ref(f"{pid}/app.hex")
        else:
            fail(f"{pid}: unknown kind {p['kind']!r}")
        products.append(entry)
        print(f"{pid:32} {version:10} {entry.get('chip', 'STM32')}")

    manifest = {
        "format": 1,
        "name": cfg.get("name", "RaceWheel"),
        "generated": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "products": products,
    }
    if key:
        manifest["udsKey"] = key
    manifest_path.write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"→ {manifest_path}")


if __name__ == "__main__":
    main()
