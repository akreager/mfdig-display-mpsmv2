#!/usr/bin/env python3
"""Build panel_reset.bin, the RAM reset program for return method B.

Compiles reset.c with the PlatformIO Xtensa toolchain into one IRAM segment and
packs it as an ESP8266 v1 image for esptool load-ram. Fails if the program grows
a data segment or leaves its IRAM window.
"""
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BIN = Path.home() / ".platformio/packages/toolchain-xtensa/bin"
OUT = HERE / "build"


def main():
    OUT.mkdir(exist_ok=True)
    elf = OUT / "panel_reset.elf"
    subprocess.run([str(BIN / "xtensa-lx106-elf-gcc"), "-Os", "-nostdlib", "-ffreestanding",
                    "-mtext-section-literals", "-mlongcalls", "-Wall", "-Werror", "-T", str(HERE / "reset.ld"),
                    "-o", str(elf), str(HERE / "reset.c")], check=True)
    text = OUT / "text.bin"
    subprocess.run([str(BIN / "xtensa-lx106-elf-objcopy"), "-O", "binary", "-j", ".text", str(elf), str(text)], check=True)
    syms = subprocess.check_output([str(BIN / "xtensa-lx106-elf-nm"), str(elf)], text=True)
    entry = int(next(l.split()[0] for l in syms.splitlines() if l.endswith(" mfdig_ram_reset")), 16)
    heads = subprocess.check_output([str(BIN / "xtensa-lx106-elf-objdump"), "-h", str(elf)], text=True)
    loaded = [l.split()[1] for l in heads.splitlines() if l.strip()[:1].isdigit()]
    if loaded != [".text"]:
        sys.exit(f"unexpected sections: {loaded}")
    data = text.read_bytes()
    data += b"\0" * (-len(data) % 4)
    if not 0x4010B000 <= entry < 0x4010B000 + len(data) or len(data) > 0x1000:
        sys.exit(f"entry {entry:#x} or size {len(data)} outside the IRAM window")
    image = struct.pack("<BBBBI", 0xE9, 1, 0, 0, entry) + struct.pack("<II", 0x4010B000, len(data)) + data
    checksum = 0xEF
    for byte in data:
        checksum ^= byte
    image += b"\0" * (15 - len(image) % 16) + bytes([checksum])
    (OUT / "panel_reset.bin").write_bytes(image)
    print(f"panel_reset.bin: {len(image)} bytes, entry {entry:#x}, code {len(data)} bytes")


if __name__ == "__main__":
    main()
