"""Offline synthetic fixtures, UART mocks and native updater tests. No devices."""
import base64
import hashlib
import hmac
import importlib.util
import contextlib
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
TMP_ROOT = os.environ.get('TMPDIR', '/tmp/opencode')
spec = importlib.util.spec_from_file_location("uart_update", ROOT / "tools/uart_update.py")
update = importlib.util.module_from_spec(spec)
spec.loader.exec_module(update)
otaspec = importlib.util.spec_from_file_location("ota_update", ROOT / "tools/ota_update.py")
ota = importlib.util.module_from_spec(otaspec)
with mock.patch.dict("sys.modules", {"uart_update": update}):
    otaspec.loader.exec_module(ota)
KEY = bytes([0x11] * 32)
NONCE = "22" * 16
PASSWORD = "0123456789abcdef01234567"


def fixture():
    def image(entry, segments):
        result = bytearray(struct.pack("<BBBBI", 0xE9, len(segments), 2, 0x40, entry))
        checksum = 0xEF
        for address, data in segments:
            result += struct.pack("<II", address, len(data)) + data
            for byte in data:
                checksum ^= byte
        while (len(result) + 1) % 16:
            result.append(0)
        result.append(checksum)
        return result
    boot = image(0x4010F000, [(0x4010F000, bytes(range(16))), (0x4010F010, b"boot")])
    result = boot + bytearray([0xAA] * (4096 - len(boot)))
    result += image(0x40100000, [(0x40201010, bytes(64)), (0x40100000, bytes(range(17))),
                                (0x40100014, b"text!"), (0x3FFE8000, b"data"), (0x3FFE8004, b"read")])
    crc = update.crc8266(result)
    struct.pack_into("<II", result, 4112, len(result), crc)
    return bytes(result)


class MockTransport:
    def __init__(self, image, drop_data_ack=False, wrong_offset=False):
        self.image = image
        self.drop = drop_data_ack
        self.wrong_offset = wrong_offset
        self.pending = []
        self.requests = []
        self.offset = 0
        self.last = None
        self.writes = 0
        self.committed = False
        self.signed = False

    def write(self, wire):
        self.requests.append(wire)
        seq, verb, payload = update.unframe(wire)
        if verb == "UPDATE_HELLO":
            replyverb, reply = verb, f"1,MPSMV2,1,{NONCE},48"
        elif verb == "UPDATE_BEGIN":
            self.signed = payload == update.begin_payload(KEY, NONCE, self.image)
            replyverb, reply = "UPDATE_ACK", "UPDATE_BEGIN,0"
        elif verb == "UPDATE_DATA":
            assert self.signed
            offset, data = payload.split(",")
            data = base64.b64decode(data, validate=True)
            if wire != self.last:
                assert int(offset) == self.offset
                assert data == self.image[self.offset:self.offset + len(data)]
                self.offset += len(data)
                self.writes += 1
                self.last = wire
                if self.drop:
                    self.drop = False
                    return len(wire)
            replyverb, reply = "UPDATE_ACK", f"UPDATE_DATA,{self.offset + int(self.wrong_offset)}"
        elif verb == "UPDATE_END":
            assert self.offset == len(self.image)
            assert payload == update.end_payload(KEY, NONCE, self.image)
            self.committed = True
            replyverb, reply = "UPDATE_ACK", f"UPDATE_END,{self.offset}"
        elif verb == "UPDATE_ABORT":
            replyverb, reply = "UPDATE_ACK", "UPDATE_ABORT,0"
        else:
            raise AssertionError(verb)
        self.pending.append(update.frame(seq, replyverb, reply))
        return len(wire)

    def flush(self):
        pass

    def read_until(self, delimiter, maximum):
        return self.pending.pop(0) if self.pending else b""


class UpdateTests(unittest.TestCase):
    def setUp(self):
        self.image = fixture()

    def test_valid_modern_image(self):
        self.assertEqual(update.validate_image(self.image), hashlib.sha256(self.image).hexdigest())

    def test_crc16_known_vector(self):
        self.assertEqual(update.crc16(b"123456789"), 0x29B1)

    def test_frame_roundtrip(self):
        for verb, payload in (("UPDATE_BEGIN", update.begin_payload(KEY, NONCE, self.image)),
                              ("UPDATE_DATA", "0," + base64.b64encode(self.image[:48]).decode())):
            wire = update.frame(65535, verb, payload)
            self.assertLessEqual(len(wire), 192)
            self.assertLessEqual(len(payload), 140)
            self.assertEqual(update.unframe(wire), (65535, verb, payload))

    def test_bad_frames(self):
        good = update.frame(1, "UPDATE_HELLO", "1")
        for bad in (good[:-1], good[:-2] + b"0\n", good.replace(b"UI1", b"UI2"), b"\n", b"a" * 193 + b"\n"):
            with self.assertRaises(ValueError):
                update.unframe(bad)
        for bad in ("x|y", "x\ny", "a" * 141):
            with self.assertRaises(ValueError):
                update.frame(1, "UPDATE_DATA", bad)

    def test_full_flash_app_only_gzip_and_stock_refused(self):
        for bad in (bytes(0x400000), self.image[4096:], b"\x1f\x8b" + self.image[2:],
                    self.image[:4112] + bytes(8) + self.image[4120:]):
            with self.assertRaises(ValueError):
                update.validate_image(bad)

    def test_tampered_and_truncated(self):
        for position in (0, 2, 3, 20, 4096, 4112, 4150):
            bad = bytearray(self.image)
            bad[position] ^= 1
            with self.assertRaises(ValueError):
                update.validate_image(bad)
        with self.assertRaises(ValueError):
            update.validate_image(self.image[:-16])

    def test_signed_ota_format_and_domain(self):
        signed = update.ota_package(KEY, self.image)
        self.assertEqual(signed[:-36], self.image)
        self.assertEqual(struct.unpack("<I", signed[-4:])[0], 32)
        text = f"UI1-OTA-IMAGE\nMPSMV2\n1\n{len(self.image)}\n{hashlib.sha256(self.image).hexdigest()}"
        self.assertTrue(hmac.compare_digest(signed[-36:-4], hmac.digest(KEY, text.encode(), "sha256")))
        self.assertNotEqual(signed[-36:-4], base64.b64decode(update.end_payload(KEY, NONCE, self.image)))
        self.assertEqual(update.verify_ota_package(KEY, signed), hashlib.sha256(self.image).hexdigest())

    def test_ota_readback_tamper_and_key_checks(self):
        signed = update.ota_package(KEY, self.image)
        # Mock the core's 128-byte staged readback, including an odd final block.
        staged = b"".join(signed[i:i + 128] for i in range(0, len(signed), 128))
        self.assertEqual(update.verify_ota_package(KEY, staged), hashlib.sha256(self.image).hexdigest())
        for position in (0, 4096, 4112, 4150, len(signed) - 36, len(signed) - 1):
            bad = bytearray(staged)
            bad[position] ^= 1
            with self.assertRaises(ValueError):
                update.verify_ota_package(KEY, bad)
        with self.assertRaisesRegex(ValueError, "signature mismatch"):
            update.verify_ota_package(bytes([0x33] * 32), staged)
        for bad in (self.image, staged[:-1], b"", bytes(0x100000)):
            with self.assertRaises(ValueError):
                update.verify_ota_package(KEY, bad)

    def test_private_ota_credentials_sanity(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            path = Path(directory) / "credentials.json"
            def save(key=KEY.hex(), password=PASSWORD):
                path.write_text(json.dumps({"update_key_hex": key, "ota_password": password}))
                path.chmod(0o600)
            save()
            self.assertEqual(ota.credentials(path), (KEY, PASSWORD))
            for key, password in (("0" * 64, PASSWORD), ("bad", PASSWORD), (KEY.hex(), ""),
                                  (KEY.hex(), "short"), (KEY.hex(), "a" * 24),
                                  (KEY.hex(), "password" * 3), (KEY.hex(), PASSWORD + "\n"),
                                  (KEY.hex(), "a" * 64)):
                save(key, password)
                with self.assertRaises(ValueError):
                    ota.credentials(path)
            save()
            path.chmod(0o644)
            with self.assertRaises(ValueError):
                ota.credentials(path)

    def test_ota_cli_offline_default_and_no_overwrite(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            directory = Path(directory)
            image, config, output = directory / "firmware.bin", directory / "private.json", directory / "signed.bin"
            image.write_bytes(self.image)
            config.write_text(json.dumps({"update_key_hex": KEY.hex(), "ota_password": PASSWORD}))
            config.chmod(0o600)
            args = [str(image), "--credentials", str(config), "--output", str(output)]
            captured = io.StringIO()
            with mock.patch.object(ota, "execute", side_effect=AssertionError("network forbidden")), contextlib.redirect_stdout(captured):
                self.assertEqual(ota.main(args), 0)
            self.assertIn("offline-package", captured.getvalue())
            self.assertNotIn(PASSWORD, captured.getvalue())
            self.assertNotIn(KEY.hex(), captured.getvalue())
            self.assertEqual(output.stat().st_mode & 0o077, 0)
            self.assertEqual(update.verify_ota_package(KEY, output.read_bytes()), hashlib.sha256(self.image).hexdigest())
            with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(FileExistsError):
                ota.main(args)

    def test_ota_execution_gates_and_named_target(self):
        # Invalid authorization is rejected before any file or network access.
        with mock.patch.object(ota, "execute", side_effect=AssertionError("network forbidden")), contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit):
                ota.main(["missing.bin", "--credentials", "missing.json", "--output", "missing.signed.bin", "--execute"])
        self.assertEqual(ota.target("192.168.4.1"), "192.168.4.1")
        for invalid in ("mpsm.local", "192.168.4.*", "0.0.0.0", "224.0.0.1", "255.255.255.255"):
            with self.assertRaises(ValueError):
                ota.target(invalid)

    def test_ota_inprocess_espota_invocation_mock_only(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            script = Path(directory) / "espota_mock.py"
            # This module has no socket/network imports or hardware operations.
            script.write_text("from pathlib import Path\nFLASH=0\n"
                              "def serve(host,local,port,localport,password,filename,command):\n"
                              " assert host == '192.168.4.1' and port == 8266 and command == 0\n"
                              f" assert password == '{PASSWORD}'\n"
                              " assert Path(filename).stat().st_mode & 0o077 == 0\n"
                              " assert not Path(filename+'.signed').exists()\n"
                              " assert Path(filename).read_bytes()[-4:] == bytes([32,0,0,0])\n"
                              " return 0\n")
            with contextlib.redirect_stdout(io.StringIO()) as captured:
                self.assertEqual(ota.execute(update.ota_package(KEY, self.image), PASSWORD,
                                            "192.168.4.1", script, "0.0.0.0", 3232), 0)
            self.assertNotIn(PASSWORD, captured.getvalue())

    def test_hmac_nonce_and_manifest_binding(self):
        tag = update.begin_payload(KEY, NONCE, self.image).split(",")[-1]
        text = update.manifest_text("UI1-UPDATE-BEGIN", NONCE, len(self.image), hashlib.sha256(self.image).hexdigest())
        self.assertEqual(base64.b64decode(tag), hmac.digest(KEY, text.encode(), "sha256"))
        for mutated in (text.replace(NONCE, "33" * 16), text.replace("MPSMV2", "OTHER"),
                        text.replace("\n1\n", "\n2\n"), text + "\n"):
            self.assertNotEqual(base64.b64decode(tag), hmac.digest(KEY, mutated.encode(), "sha256"))

    def test_mock_upload_and_exact_retry(self):
        transport = MockTransport(self.image, drop_data_ack=True)
        update.Uploader(transport, timeout=0.001).upload(KEY, self.image)
        self.assertTrue(transport.committed)
        self.assertEqual(transport.writes, (len(self.image) + 47) // 48)
        self.assertEqual(transport.requests[2], transport.requests[3])

    def test_wrong_ack_aborts(self):
        transport = MockTransport(self.image, wrong_offset=True)
        with self.assertRaisesRegex(RuntimeError, "ACK offset"):
            update.Uploader(transport, timeout=0.001).upload(KEY, self.image)
        self.assertFalse(transport.committed)
        self.assertEqual(update.unframe(transport.requests[-1])[1], "UPDATE_ABORT")

    def test_key_permissions_and_zero_key(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            path = Path(directory) / "key"
            path.write_text(KEY.hex())
            path.chmod(0o600)
            self.assertEqual(update.load_key(path), KEY)
            path.chmod(0o644)
            with self.assertRaises(ValueError):
                update.load_key(path)
            path.chmod(0o600)
            path.write_text("0" * 64)
            with self.assertRaises(ValueError):
                update.load_key(path)

    def test_cli_defaults_to_offline_and_execution_fails_without_gates(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            path = Path(directory) / "firmware.bin"
            path.write_bytes(self.image)
            result = subprocess.run(["python3", str(ROOT / "tools/uart_update.py"), str(path)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("offline-validation", result.stdout)
            result = subprocess.run(["python3", str(ROOT / "tools/uart_update.py"), str(path), "--execute"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("execution requires", result.stderr)

    def test_portable_cpp_fsm(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            directory = Path(directory)
            path = directory / "fixture.bin"
            path.write_bytes(self.image)
            binary = directory / "update-tests"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g",
                            str(ROOT / "tests/update_tests.cpp"), str(ROOT / "app/update_manager.cpp"),
                            "-lcrypto", "-o", str(binary)], check=True)
            result = subprocess.run([str(binary), str(path)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("42 portable update tests passed", result.stdout)

    def test_vendored_ota_arduino_stack_regressions(self):
        package,digest=ota.ap_recovery_package(self.image)
        self.assertEqual(package[:-36],self.image)
        self.assertEqual(package[-36:-4],hashlib.sha256(self.image).digest())
        self.assertEqual(package[-4:],struct.pack('<I',32))
        self.assertEqual(digest,hashlib.sha256(self.image).hexdigest())
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            directory = Path(directory)
            path = directory / "fixture.bin"
            path.write_bytes(self.image)
            binary = directory / "ota-stack-tests"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g",
                            str(ROOT / "tests/update_ota_stack_tests.cpp"), str(ROOT / "app/update_manager.cpp"),
                            "-lcrypto", "-o", str(binary)], check=True)
            result = subprocess.run([str(binary), str(path)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("18 Arduino-stack OTA transfer regression tests passed", result.stdout)

    def test_dedicated_maintenance_safety_monitor(self):
        with tempfile.TemporaryDirectory(dir=TMP_ROOT) as directory:
            binary = Path(directory) / "maintenance-monitor-tests"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g",
                            "-I", str(ROOT / "common"), str(ROOT / "tests/update_maintenance_monitor_tests.cpp"),
                            "-o", str(binary)], check=True)
            result = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("15 dedicated maintenance monitor tests passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
