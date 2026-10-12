"""Create local-only update credentials; no device/network access or overwrite."""
from pathlib import Path
import json
import secrets

root = Path(__file__).resolve().parents[1]
key = secrets.token_hex(32)
password = secrets.token_hex(12)
alphabet = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'
ap_password = ''.join(secrets.choice(alphabet) for _ in range(12))
while len(set(ap_password)) < 8:
    ap_password = ''.join(secrets.choice(alphabet) for _ in range(12))
manifest = {'update_key_hex': key, 'ota_password': password, 'ap_password': ap_password,
            'ap_recovery_wifi_only': True,
            'wifi_ssid': '', 'wifi_password': '',
            'note': 'Local credentials. Do not publish or include in source archives.'}
header = root / 'app/build_secrets.hpp'
record = root / 'build_credentials.private.json'
if header.exists() or record.exists():
    raise RuntimeError('credentials already exist; refusing replacement')
with header.open('x') as file:
    file.write('#pragma once\n#define UPDATE_KEY_HEX "' + key + '"\n'
                '#define OTA_PASSWORD "' + password + '"\n'
                '#define AP_PASSWORD "' + ap_password + '"\n'
               '#define WIFI_SSID ""\n#define WIFI_PASSWORD ""\n')
header.chmod(0o600)
with record.open('x') as file:
    json.dump(manifest, file, indent=2)
record.chmod(0o600)
root.chmod(0o700)
print('Created private build credentials; secret values not printed.')
