# Copyright (c) 2024-2026 Jan Lenz
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#
# Free for personal and other noncommercial use. Commercial use requires permission.
# License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0

# After building: also write firmware.bin as firmware.srec (Motorola S-record) for the UDS tool.
#
# The ESP32 app image is firmware.bin (not the .elf). The SREC contains exactly this image,
# starting at the address of the app partition ota_0 (0x150000). The UDS bootloader accepts
# 0 or exactly this address in RequestDownload.
#
#   .pio/build/<env>/firmware.srec
Import("env")

RECORD_BYTES = 32


def _record(rec_type, address, data, addr_len):
    body = address.to_bytes(addr_len, "big") + bytes(data)
    count = len(body) + 1
    checksum = (~(count + sum(body))) & 0xFF
    return "S%d%02X%s%02X\n" % (rec_type, count, body.hex().upper(), checksum)


def make_srec(source, target, env):
    bin_path = env.subst("$BUILD_DIR/${PROGNAME}.bin")
    srec_path = env.subst("$BUILD_DIR/${PROGNAME}.srec")
    address = int(env.subst("$ESP32_APP_OFFSET") or "0x150000", 16)
    with open(bin_path, "rb") as f:
        data = f.read()
    lines = [_record(0, 0, b"firmware.bin", 2)]
    for off in range(0, len(data), RECORD_BYTES):
        lines.append(_record(3, address + off, data[off:off + RECORD_BYTES], 4))
    lines.append(_record(7, address, b"", 4))
    with open(srec_path, "w", newline="\n") as f:
        f.writelines(lines)
    print("SREC: %s (%d Byte ab 0x%06X)" % (srec_path, len(data), address))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", make_srec)
