"""Offline synthetic credential-rotation fixtures; no real credentials/devices."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class RotationTests(unittest.TestCase):
    def test_preserves_installed_credentials_and_signing_key(self):
        with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR', '/tmp/opencode')) as directory:
            folder = Path(directory)
            record = dict(update_key_hex='11'*32, ota_password='0123456789abcdef01234567',
                          wifi_ssid='', wifi_password='', unrelated={'keep': True})
            header = '#pragma once\n#define OTA_PASSWORD ' + json.dumps(record['ota_password']) + '\n#define UPDATE_KEY_HEX ' + json.dumps(record['update_key_hex']) + '\n#define USER_CONTENT_PRESERVED 42\n'
            manifest_path = folder/'credentials.json'; header_path = folder/'secrets.hpp'; image_path = folder/'synthetic.bin'
            manifest_path.write_text(json.dumps(record)); header_path.write_text(header)
            manifest_path.chmod(0o600); header_path.chmod(0o600)
            image = (record['ota_password'] + record['update_key_hex']).encode(); image_path.write_bytes(image)
            backup = folder/'backup'
            command = ['python3', '-B', str(ROOT/'tools/rotate_maintenance_secrets.py'),
                       '--manifest', str(manifest_path), '--header', str(header_path),
                       '--installed-image', str(image_path), '--installed-sha256', hashlib.sha256(image).hexdigest(),
                       '--backup-dir', str(backup), '--operator', 'offline synthetic test', '--execute']
            result = subprocess.run(command, text=True, capture_output=True, check=True)
            new = json.loads(manifest_path.read_text())
            self.assertEqual(new['update_key_hex'], record['update_key_hex'])
            self.assertEqual(new['unrelated'], record['unrelated'])
            self.assertEqual(len(new['ap_password']), 12)
            self.assertGreaterEqual(len(set(new['ap_password'])), 8)
            self.assertFalse(set(new['ap_password']) & set('01IO'))
            self.assertEqual(len(new['ota_password']), 24)
            self.assertNotEqual(new['ota_password'], record['ota_password'])
            self.assertIn('USER_CONTENT_PRESERVED 42', header_path.read_text())
            self.assertEqual(json.loads((backup/'installed_credentials.private.json').read_text()), record)
            self.assertEqual((backup/'installed_build_secrets.private.hpp').read_text(), header)
            self.assertEqual((backup/'installed_credentials.private.json').stat().st_mode & 0o777, 0o400)
            self.assertEqual(manifest_path.stat().st_mode & 0o777, 0o600)
            for value in (record['ota_password'], new['ota_password'], new['ap_password'], new['update_key_hex']):
                self.assertNotIn(value, result.stdout + result.stderr)


if __name__ == '__main__': unittest.main()
