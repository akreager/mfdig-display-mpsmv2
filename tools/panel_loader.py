#!/usr/bin/env python3
"""HW1.5 panel loader tool for the isolated Pi 2 bench. Loader-test branch only.

Puts a running panel into the ESP8266 ROM serial loader with the LDR frame,
then probes or flashes it with esptool and returns it to its application with a
software reset. No knob hold or EN cycle is needed while the installed panel
firmware understands LDR (hw15p-ldr-t1 and later from this branch).

It is a separate bench tool, not part of the supervisor or its bridge. Stop the
bridge first: the tool needs the UART to itself and refuses if anything holds it.

    panel_loader.py probe
        Enter the loader, read the chip and flash ID, return to the application
        and confirm a fresh HELLO from a new panel boot. Writes nothing.
    panel_loader.py flash IMAGE --sha256 HEX [--expect-fw LABEL]
        Same entry, then write-flash, a separate verify-flash on the running
        stub, return to the application and confirm its HELLO.
    panel_loader.py return
        Recovery: a panel already in the loader (for example after an
        interrupted run) is sent back to its application.

Guards on every run: the UART must have no holder, the Pi must report no active
power warning, GPIO14 is TXD0 only while the tool runs and is restored to an
input without pulls on every exit. GPIO17 is never touched. Any error stops the
run with the stage named. There is no retry or rollback.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import time
from pathlib import Path

import serial

PORT = "/dev/serial0"
BAUD = 115200
GUARD = 491520  # image size guard of the display build; never raise it
FLASH_ID = ("Manufacturer: ef", "Device: 4016")
ESPTOOL = [str(Path(sys.executable).with_name("esptool")), "--chip", "esp8266", "--port", PORT,
           "--baud", str(BAUD), "--before", "no-reset"]
KEEP = ["--flash-mode", "keep", "--flash-size", "keep", "--flash-freq", "keep"]
FRAME = re.compile(rb"([A-Z][A-Z0-9]{0,5}) (\d{1,5})((?: [^ ]+)*) \*([0-9A-F]{4})")


class Stop(Exception):
    pass


def crc16(data: bytes) -> int:
    value = 0xFFFF
    for byte in data:
        value ^= byte << 8
        for _ in range(8):
            value = ((value << 1) ^ 0x1021 if value & 0x8000 else value << 1) & 0xFFFF
    return value


def framed(body: str) -> bytes:
    raw = body.encode("ascii")
    return raw + b" *%04X\n" % crc16(raw)


def frames(data: bytes):
    """CRC-valid protocol 2 frames as (type, {key: value})."""
    for line in data.split(b"\n"):
        m = FRAME.fullmatch(line.strip(b"\r"))
        if not m or crc16(line.strip(b"\r")[:-6]) != int(m.group(4), 16):
            continue
        fields = dict(f.split(b"=", 1) for f in m.group(3).split() if b"=" in f)
        yield m.group(1).decode(), {k.decode(): v.decode().strip('"') for k, v in fields.items()}


def stage(name):
    print(f"== {name}", flush=True)


def run(cmd, what):
    print("$", " ".join(cmd), flush=True)
    result = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(result.stdout, end="", flush=True)
    if result.returncode:
        raise Stop(f"{what} failed with exit {result.returncode}")
    return result.stdout


def power():
    status = subprocess.check_output(["vcgencmd", "get_throttled"], text=True).strip()
    if int(status.split("=")[1], 16) & 0xF:
        raise Stop(f"active Pi power warning: {status}")
    return status


def pins(mode):
    subprocess.run(["pinctrl", "set", "14"] + (["a0"] if mode == "tx" else ["ip", "pn"]), check=True)
    print(subprocess.check_output(["pinctrl", "get", "14-15"], text=True), end="", flush=True)


def preflight():
    stage("preflight")
    if subprocess.run(["fuser", "-s", os.path.realpath(PORT)]).returncode != 1:
        raise Stop("UART in use or unavailable: stop the bridge first")
    print(power(), flush=True)


def listen(seconds, want):
    """Read 115200 for up to `seconds` until want(type, fields) returns a value."""
    with serial.Serial(PORT, BAUD, timeout=0.1, exclusive=True) as uart:
        buf, end = b"", time.monotonic() + seconds
        while time.monotonic() < end:
            buf += uart.read(256)
            for kind, fields in frames(buf):
                hit = want(kind, fields)
                if hit:
                    return hit
            buf = buf[buf.rfind(b"\n") + 1:] if b"\n" in buf else buf[-256:]
    return None


def enter_loader():
    stage("panel HELLO")
    hello = listen(3, lambda k, f: f if k == "HELLO" and "pb" in f else None)
    if not hello:
        raise Stop("no HELLO from the panel in 3 s: is it running LDR-capable firmware?")
    print(f"panel pb={hello['pb']} fw={hello.get('fw', '?')}", flush=True)
    stage("loader request")
    with serial.Serial(PORT, BAUD, timeout=0.1, exclusive=True) as uart:
        uart.write(framed(f"LDR 0 pb={hello['pb']} k=FLASH"))
        uart.flush()
        buf, end, reply = b"", time.monotonic() + 2, None
        while time.monotonic() < end and not reply:
            buf += uart.read(256)
            reply = next((f for k, f in frames(buf) if k == "LDR"), None)
    if not reply:
        raise Stop("no LDR reply in 2 s")
    if reply.get("r") != "ok" or reply.get("pb") != hello["pb"]:
        raise Stop(f"loader refused: r={reply.get('r')} e={reply.get('e', '-')}")
    print("panel accepted; rebooting into the ROM loader", flush=True)
    time.sleep(0.5)
    return hello


def check_flash_id(out):
    if not all(s in out for s in FLASH_ID):
        raise Stop("unexpected chip or flash ID")


def back_to_app(old):
    stage("return to application")
    out = run(ESPTOOL + ["--after", "soft-reset", "flash-id"], "soft reset")
    check_flash_id(out)
    stage("application HELLO")
    want = lambda k, f: f if k == "HELLO" and f.get("pb") and f["pb"] != (old or {}).get("pb") else None
    hello = listen(6, want)
    if not hello:
        raise Stop("no HELLO from a new panel boot within 6 s; the panel may still be in the loader")
    print(f"application running: pb={hello['pb']} fw={hello.get('fw', '?')}", flush=True)
    return hello


def check_image(path, sha):
    data = Path(path).read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != sha.lower():
        raise Stop(f"image SHA-256 {digest} does not match")
    if len(data) > GUARD or data[0] != 0xE9:
        raise Stop("image over the size guard or without an ESP8266 header")
    print(f"image {path}: {len(data)} bytes, SHA-256 OK", flush=True)


def main():
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=("probe", "flash", "return"))
    parser.add_argument("image", nargs="?")
    parser.add_argument("--sha256")
    parser.add_argument("--expect-fw")
    args = parser.parse_args()
    if args.action == "flash" and not (args.image and args.sha256):
        parser.error("flash needs IMAGE and --sha256")
    print(time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), args.action, flush=True)
    try:
        if args.image:
            check_image(args.image, args.sha256)
        preflight()
        pins("tx")
        hello = None
        if args.action != "return":
            hello = enter_loader()
        stage("loader probe")
        check_flash_id(run(ESPTOOL + ["--after", "no-reset-stub", "flash-id"], "loader probe"))
        if args.action == "flash":
            stage("write-flash")
            run(ESPTOOL + ["--after", "no-reset-stub", "write-flash"] + KEEP + ["0x0", args.image], "write-flash")
            print(power(), flush=True)
            stage("verify-flash")
            out = run(ESPTOOL + ["--after", "no-reset-stub", "verify-flash"] + KEEP + ["0x0", args.image], "verify-flash")
            if "Verification successful" not in out:
                raise Stop("verify-flash did not report success")
            print(power(), flush=True)
        new = back_to_app(hello)
        if args.expect_fw and new.get("fw") != args.expect_fw:
            raise Stop(f"running firmware is {new.get('fw')}, expected {args.expect_fw}")
        print("RESULT OK", flush=True)
        return 0
    except Stop as error:
        print(f"STOP: {error}", flush=True)
        return 1
    finally:
        pins("input")
        print(subprocess.check_output(["vcgencmd", "get_throttled"], text=True).strip(), flush=True)


if __name__ == "__main__":
    sys.exit(main())
