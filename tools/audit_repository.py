#!/usr/bin/env python3
"""Audit the Git index for private files/generated output; never prints secrets."""
import argparse
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
UPSTREAM_BASE='1cd56c4ccd483045eb5a92c99e3ad3b5ab1bea6d'
UPSTREAM_BINARY='buildroot/share/PlatformIO/scripts/jgaurora_bootloader.bin'
FORBIDDEN_DIRS={'.pio','.venv','.build-tmp','build','artifacts','acquisition','__pycache__'}

def private_values(value):
    result=[]
    if isinstance(value,dict):
        for key,item in value.items():
            if isinstance(item,str) and len(item)>=8 and ('password' in key.lower() or key.lower().endswith('key_hex')):
                result.append(item.encode())
            result.extend(private_values(item))
    elif isinstance(value,list):
        for item in value:result.extend(private_values(item))
    return result

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--private-manifest',type=Path,action='append',default=[],help='extra local credentials to detect, values never printed')
    args=parser.parse_args()
    records=args.private_manifest+[ROOT/'build_credentials.private.json',ROOT/'web_credentials.private.json']
    secrets=[]
    for path in records:
        if path.is_file():secrets.extend(private_values(json.loads(path.read_text())))
    paths=subprocess.check_output(['git','ls-files','--cached','-z'],cwd=ROOT).split(b'\0')
    failures=[];count=0
    for raw in paths:
        if not raw:continue
        name=raw.decode();path=Path(name);count+=1
        if (any(part in FORBIDDEN_DIRS or part.startswith('build-') for part in path.parts)
                or '.private.' in path.name or path.name in {'build_secrets.hpp','web_secrets.hpp','compile_commands.json'}
                or path.suffix.lower() in {'.bin','.elf','.map','.o','.pyc','.log'}):
            if name==UPSTREAM_BINARY:
                original=subprocess.check_output(['git','show',UPSTREAM_BASE+':'+name],cwd=ROOT)
                current=subprocess.check_output(['git','show',':'+name],cwd=ROOT)
                if current==original:continue  # Preserve the exact existing upstream blob/history.
            failures.append(name+' (private/generated path)');continue
        data=subprocess.check_output(['git','show',':'+name],cwd=ROOT)
        if any(secret in data for secret in secrets):failures.append(name+' (private credential content)')
    if failures:
        for failure in failures:print('Refuse commit: '+failure)
        raise SystemExit(1)
    print(f'Source index audit passed ({count} paths); credentials and generated/private evidence excluded.')

if __name__=='__main__':main()
