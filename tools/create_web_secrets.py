#!/usr/bin/env python3
"""Create separate private web credentials; no device/network operations."""
import json
import secrets
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
header=ROOT/'app/web_secrets.hpp'
record=ROOT/'web_credentials.private.json'
if header.exists() or record.exists():
    if header.exists() and record.exists():
        print('Existing private web credentials retained; no values printed.')
    else:
        raise RuntimeError('Partial web credential files exist; refusing overwrite')
else:
    password=secrets.token_hex(12)
    with header.open('x') as out:out.write('#pragma once\n#define WEB_USERNAME "operator"\n#define WEB_PASSWORD "'+password+'"\n')
    with record.open('x') as out:json.dump({'username':'operator','password':password,'note':'Private LAN web login; separate from firmware-update credentials. Do not publish.'},out,indent=2)
    header.chmod(0o600);record.chmod(0o600)
    print('Created separate private web credentials; no values printed.')
