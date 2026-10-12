#!/usr/bin/env python3
"""Verify vendored UI1 snapshots locally; optional companion equality, no devices."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--companion',type=Path)
    args=parser.parse_args()
    manifest=json.loads((ROOT/'SHARED_SOURCES.json').read_text())
    for name,digest in manifest.items():
        data=(ROOT/name).read_bytes()
        if hashlib.sha256(data).hexdigest()!=digest:raise ValueError('Shared source changed without reviewed manifest: '+name)
        if args.companion and (args.companion/name).read_bytes()!=data:raise ValueError('Companion source differs: '+name)
    if args.companion and json.loads((args.companion/'SHARED_SOURCES.json').read_text())!=manifest:
        raise ValueError('Companion shared manifest differs')
    print(f'Verified {len(manifest)} shared snapshots'+(' and companion equality.' if args.companion else '; no companion required.'))
if __name__=='__main__':main()
