#!/usr/bin/env python3
"""UI1 update packager/uploader. Offline by default; never autodetect a port."""

import argparse
import base64
import hashlib
import hmac
import json
from pathlib import Path
import re
import stat
import struct
import time

BOARD = "MPSMV2"
LAYOUT = "1"
LIMIT = 0x100000
CHUNK = 48
MAX_PAYLOAD = 140


def crc16(data):
    value = 0xFFFF
    for byte in data:
        value ^= byte << 8
        for _ in range(8):
            value = ((value << 1) ^ (0x1021 if value & 0x8000 else 0)) & 0xFFFF
    return value


def frame(seq, verb, payload):
    if not 1 <= seq <= 65535 or not re.fullmatch(r"[A-Z_]{1,20}", verb):
        raise ValueError("invalid sequence/verb")
    if len(payload) > MAX_PAYLOAD or any(not 32 <= ord(c) <= 126 or c == "|" for c in payload):
        raise ValueError("invalid payload")
    body = f"UI1|{seq}|{verb}|{payload}".encode("ascii")
    wire = body + f"|{crc16(body):04X}\n".encode("ascii")
    if len(wire) > 192:
        raise ValueError("frame too long")
    return wire


def unframe(wire):
    if not wire.endswith(b"\n") or len(wire) > 192:
        raise ValueError("invalid line")
    try:
        body, checksum = wire[:-1].rsplit(b"|", 1)
        if not re.fullmatch(rb"[0-9A-F]{4}", checksum) or crc16(body) != int(checksum, 16):
            raise ValueError("CRC")
        prefix, seq, verb, payload = body.decode("ascii").split("|")
        if prefix != "UI1" or not re.fullmatch(r"[0-9]{1,5}", seq) or int(seq) > 65535:
            raise ValueError("sequence")
        if not re.fullmatch(r"[A-Z_]{1,20}", verb) or len(payload) > MAX_PAYLOAD:
            raise ValueError("verb/payload")
        if any(not 32 <= ord(c) <= 126 for c in payload):
            raise ValueError("payload")
        return int(seq), verb, payload
    except (UnicodeError, TypeError) as exc:
        raise ValueError("invalid frame") from exc


def crc8266(data):
    value = 0xFFFFFFFF
    for byte in data:
        for mask in (128, 64, 32, 16, 8, 4, 2, 1):
            bit = bool(value & 0x80000000) != bool(byte & mask)
            value = (value << 1) & 0xFFFFFFFF
            if bit:
                value ^= 0x04C11DB7
    return value


def validate_image(image):
    """Validate modern combined eboot/app, without stock fingerprints."""
    if not 0x1040 <= len(image) < LIMIT or len(image) % 16:
        raise ValueError("image must be modern combined boot/app, aligned, below 1 MiB")
    mode = image[2]
    if mode > 3:
        raise ValueError("flash mode")
    for start, count, limit in ((0, 2, 4096), (4096, 5, len(image))):
        magic, segments, flashmode, flags, entry = struct.unpack_from("<BBBBI", image, start)
        if magic != 0xE9 or segments != count or flashmode != mode or flags >> 4 != 4 or flags & 15 not in (0, 1, 2, 15):
            raise ValueError("wrong modern E9 header/profile")
        if entry % 4 or not 0x40100000 <= entry < 0x40110000:
            raise ValueError("entry")
        cursor = start + 8
        checksum = 0xEF
        ranges = []
        entry_loaded = False
        for index in range(count):
            if cursor + 8 > limit:
                raise ValueError("truncated segment")
            address, size = struct.unpack_from("<II", image, cursor)
            cursor += 8
            end = address + size
            iram = 0x40100000 <= address <= end <= 0x40110000
            dram = 0x3FFE8000 <= address <= end <= 0x40000000
            irom = start == 4096 and 0x40201010 <= address <= end <= 0x40300000
            if address % 4 or cursor + size > limit or not (iram or dram or irom):
                raise ValueError("segment address/size")
            if start == 4096 and index == 0 and (address != 0x40201010 or size < 8):
                raise ValueError("IROM header")
            if size and any(a < end and address < b for a, b in ranges):
                raise ValueError("overlapping segments")
            if size:
                ranges.append((address, end))
            entry_loaded |= iram and address <= entry < end
            for byte in image[cursor:cursor + size]:
                checksum ^= byte
            cursor += size
        checksum_pos = (cursor + 16) // 16 * 16 - 1
        if checksum_pos >= limit or any(image[cursor:checksum_pos]) or not entry_loaded:
            raise ValueError("padding/entry")
        if start == 0 and image[checksum_pos] != checksum:
            raise ValueError("boot XOR checksum")
        if start == 4096 and checksum_pos + 1 != len(image):
            raise ValueError("trailing/full-chip data")
    declared_size, declared_crc = struct.unpack_from("<II", image, 4112)
    zeroed = bytearray(image)
    zeroed[4112:4120] = b"\0" * 8
    if declared_size != len(image) or crc8266(zeroed) != declared_crc:
        raise ValueError("modern elf2bin length/CRC")
    return hashlib.sha256(image).hexdigest()


def load_key(path):
    path = Path(path)
    if path.stat().st_mode & 0o077:
        raise ValueError("key file must be private (chmod 600)")
    text = path.read_text().strip()
    if not re.fullmatch(r"[0-9a-f]{64}", text):
        raise ValueError("key file must contain exactly 64 lowercase hex characters")
    key = bytes.fromhex(text)
    if not any(key):
        raise ValueError("zero key refused")
    return key


def manifest_text(domain, nonce, size, digest):
    if not re.fullmatch(r"[0-9a-f]{32}", nonce) or not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ValueError("nonce/digest")
    return f"{domain}\n{nonce}\n{BOARD}\n{LAYOUT}\n{size}\n{digest}"


def auth(key, text):
    return base64.b64encode(hmac.digest(key, text.encode("ascii"), "sha256")).decode("ascii")


def begin_payload(key, nonce, image):
    digest = hashlib.sha256(image).hexdigest()
    tag = auth(key, manifest_text("UI1-UPDATE-BEGIN", nonce, len(image), digest))
    return f"{BOARD},{LAYOUT},{len(image)},{digest},{tag}"


def end_payload(key, nonce, image):
    return auth(key, manifest_text("UI1-UPDATE-END", nonce, len(image), hashlib.sha256(image).hexdigest()))


def ota_package(key, image):
    digest = validate_image(image)
    if len(image) + 36 >= LIMIT:
        raise ValueError("signed OTA image exceeds application update boundary")
    text = f"UI1-OTA-IMAGE\n{BOARD}\n{LAYOUT}\n{len(image)}\n{digest}"
    return image + hmac.digest(key, text.encode("ascii"), "sha256") + struct.pack("<I", 32)


def verify_ota_package(key, package):
    """Offline equivalent of Update's signed staging readback check."""
    if not 36 <= len(package) < LIMIT or struct.unpack("<I", package[-4:])[0] != 32:
        raise ValueError("OTA signature length")
    image, signature = package[:-36], package[-36:-4]
    digest = validate_image(image)
    text = f"UI1-OTA-IMAGE\n{BOARD}\n{LAYOUT}\n{len(image)}\n{digest}"
    if not hmac.compare_digest(signature, hmac.digest(key, text.encode("ascii"), "sha256")):
        raise ValueError("OTA signature mismatch")
    return digest


def chunks(image):
    for offset in range(0, len(image), CHUNK):
        yield offset, base64.b64encode(image[offset:offset + CHUNK]).decode("ascii")


class Uploader:
    """Transport can be a localhost/mock object. Retries reuse exact wire bytes."""
    def __init__(self, transport, timeout=2.0, retries=3):
        self.transport = transport
        self.timeout = timeout
        self.retries = retries
        self.seq = 0

    def exchange(self, verb, payload, expect, offset=None):
        self.seq = self.seq % 65535 + 1
        seq = self.seq
        wire = frame(seq, verb, payload)
        for _ in range(self.retries):
            if self.transport.write(wire) != len(wire):
                raise IOError("short transport write")
            self.transport.flush()
            deadline = time.monotonic() + self.timeout
            while time.monotonic() < deadline:
                line = self.transport.read_until(b"\n", 193)
                try:
                    rseq, rverb, reply = unframe(line)
                except ValueError:
                    continue
                if rverb == "UPDATE_ERROR" and rseq in (0, seq):
                    raise RuntimeError(f"update refused: {reply}")
                if rseq != seq:
                    continue
                if rverb != expect:
                    raise RuntimeError("unexpected update response")
                if offset is not None and reply != f"{verb},{offset}":
                    raise RuntimeError("ACK offset/verb mismatch")
                return reply
        raise TimeoutError("no matching ACK; firmware will time out without reboot")

    def upload(self, key, image):
        validate_image(image)
        hello = self.exchange("UPDATE_HELLO", "1", "UPDATE_HELLO").split(",")
        if len(hello) != 5 or hello[:3] != ["1", BOARD, LAYOUT] or hello[4] != "48" or not re.fullmatch(r"[0-9a-f]{32}", hello[3]):
            raise RuntimeError("wrong board/protocol/chunk limit")
        nonce = hello[3]
        try:
            self.exchange("UPDATE_BEGIN", begin_payload(key, nonce, image), "UPDATE_ACK", 0)
            for offset, chunk in chunks(image):
                self.exchange("UPDATE_DATA", f"{offset},{chunk}", "UPDATE_ACK", min(offset + CHUNK, len(image)))
            self.exchange("UPDATE_END", end_payload(key, nonce, image), "UPDATE_ACK", len(image))
        except Exception:
            # Do not send new data after failure, and never issue a reboot.
            try:
                self.exchange("UPDATE_ABORT", auth(key, f"UI1-UPDATE-ABORT\n{nonce}"), "UPDATE_ACK", 0)
            except Exception:
                pass
            raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--key-file", type=Path)
    parser.add_argument("--ota-package", type=Path, help="offline signed OTA output; refuses overwrite")
    parser.add_argument("--execute", action="store_true", help="explicitly permit opening the named UART")
    parser.add_argument("--port", help="physically identified /dev/serial/by-id/... port; no discovery")
    parser.add_argument("--operator", help="operator identity required for execution")
    parser.add_argument("--isolated-exclusive", action="store_true", help="confirm motion bus isolation/exclusive relay owner")
    args = parser.parse_args(argv)
    image = args.image.read_bytes()
    digest = validate_image(image)
    if args.ota_package:
        if args.execute or not args.key_file:
            parser.error("OTA packaging is offline and requires --key-file, not --execute")
        signed = ota_package(load_key(args.key_file), image)
        with args.ota_package.open("xb") as output:
            output.write(signed)
        print("Created signed OTA package; no network/device access.")
        return 0
    print(json.dumps({"board": BOARD, "layout": LAYOUT, "bytes": len(image), "sha256": digest,
                      "mode": "execute" if args.execute else "offline-validation"}))
    if not args.execute:
        return 0
    if not args.key_file or not args.operator or not args.operator.strip() or not args.isolated_exclusive:
        parser.error("execution requires key file, named operator and isolation/exclusive-owner confirmation")
    if not args.port or not re.fullmatch(r"/dev/serial/by-id/[^/\x00*?]+", args.port) or Path(args.port).name in (".", ".."):
        parser.error("execution requires a physically identified /dev/serial/by-id/... port")
    key = load_key(args.key_file)
    resolved = Path(args.port).resolve(strict=True)
    if not stat.S_ISCHR(resolved.stat().st_mode):
        parser.error("named port must resolve to a character device")
    # Import and port open occur ONLY after every explicit authorization gate.
    import serial
    transport = serial.Serial(port=None, baudrate=115200, bytesize=8, parity="N", stopbits=1,
                              timeout=0.1, write_timeout=2, exclusive=True)
    transport.dtr = False
    transport.rts = False
    transport.port = str(args.port)
    try:
        transport.open()
        Uploader(transport).upload(key, image)
    finally:
        transport.close()
    print("Authenticated image committed; parent/operator must explicitly reboot. No boot success claimed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
