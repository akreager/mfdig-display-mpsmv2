#!/usr/bin/env python3
"""Offline rotation after disclosed OTA password; preserve installed credentials.

Keeps the signing key, Wi-Fi settings and all unrelated manifest/header content.
Creates private immutable installed-build backup BEFORE changing pending-build
credentials. No device, network, flashing or automatic credential handover.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import secrets


def private_write(path, data):
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'wb') as out:
        out.write(data); out.flush(); os.fsync(out.fileno())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--header', type=Path, required=True)
    parser.add_argument('--installed-image', type=Path, required=True)
    parser.add_argument('--installed-sha256', required=True)
    parser.add_argument('--backup-dir', type=Path, required=True)
    parser.add_argument('--operator', required=True)
    parser.add_argument('--execute', action='store_true')
    args = parser.parse_args()
    if not args.execute:
        print('Offline description only: explicit rotation and private installed-build backup required.')
        return
    if not args.operator.strip(): parser.error('named operator required')
    for path in (args.manifest, args.header):
        if path.stat().st_mode & 0o077: parser.error('credentials must remain private')
    record_bytes = args.manifest.read_bytes(); header_bytes = args.header.read_bytes()
    old = json.loads(record_bytes); header = header_bytes.decode()
    image = args.installed_image.read_bytes()
    if hashlib.sha256(image).hexdigest() != args.installed_sha256:
        parser.error('installed frozen image hash mismatch')
    for key, define in (('ota_password', 'OTA_PASSWORD'), ('update_key_hex', 'UPDATE_KEY_HEX')):
        if not isinstance(old.get(key), str) or old[key].encode() not in image:
            parser.error('private credentials do not match frozen installed image')
        matches = re.findall(r'^\s*#define\s+' + define + r'\s+([^\n]+)', header, re.M)
        if len(matches) != 1 or matches[0].strip() != json.dumps(old[key]):
            parser.error('manifest/header mismatch; preserve unfamiliar contents')
    args.backup_dir.mkdir(mode=0o700, exist_ok=False)
    private_write(args.backup_dir/'installed_credentials.private.json', record_bytes)
    private_write(args.backup_dir/'installed_build_secrets.private.hpp', header_bytes)
    for path in args.backup_dir.iterdir(): path.chmod(0o400)
    new = dict(old)
    new['ap_recovery_wifi_only'] = True
    new['ota_password'] = secrets.token_hex(12)
    while len(set(new['ota_password'])) < 8 or new['ota_password'] == old['ota_password']:
        new['ota_password'] = secrets.token_hex(12)
    alphabet = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'
    new['ap_password'] = ''.join(secrets.choice(alphabet) for _ in range(12))
    while len(set(new['ap_password'])) < 8:
        new['ap_password'] = ''.join(secrets.choice(alphabet) for _ in range(12))
    header = re.sub(r'(^\s*#define\s+OTA_PASSWORD\s+)[^\n]+', lambda match: match[1] + json.dumps(new['ota_password']), header, count=1, flags=re.M)
    if re.search(r'^\s*#define\s+AP_PASSWORD\s+', header, re.M):
        header = re.sub(r'(^\s*#define\s+AP_PASSWORD\s+)[^\n]+', lambda match: match[1] + json.dumps(new['ap_password']), header, count=1, flags=re.M)
    else:
        header += '\n#define AP_PASSWORD ' + json.dumps(new['ap_password']) + '\n'
    new_record = args.manifest.with_name(args.manifest.name+'.rotation-pending')
    new_header = args.header.with_name(args.header.name+'.rotation-pending')
    private_write(new_record, (json.dumps(new, indent=2)+'\n').encode())
    private_write(new_header, header.encode())
    os.replace(new_header, args.header); os.replace(new_record, args.manifest)
    report = dict(operation='offline pending-build AP/OTA password rotation', operator=args.operator,
                  installed_image_sha256=args.installed_sha256, signing_key_unchanged=True,
                  ap_code_characters=12, ota_auth_characters=24, hardware_accessed=False,
                  installed_credentials_backup=str(args.backup_dir/'installed_credentials.private.json'),
                  installed_image_or_credentials_changed=False,
                  pending_manifest_sha256=hashlib.sha256(args.manifest.read_bytes()).hexdigest())
    private_write(args.backup_dir/'rotation_report.json', (json.dumps(report, indent=2)+'\n').encode())
    print(json.dumps(report, indent=2))


if __name__ == '__main__': main()
