#!/usr/bin/env python3
"""Build/audit approved display with private output and workspace temp; no upload."""
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
temporary=ROOT/'.build-tmp';temporary.mkdir(exist_ok=True)
output=ROOT/'.pio';output.mkdir(mode=0o700,exist_ok=True);output.chmod(0o700)
environment=dict(os.environ,TMPDIR=str(temporary))
subprocess.run([sys.executable,'-m','platformio','run','-e','display_approved','-j','2'],
               cwd=ROOT,env=environment,check=True)
subprocess.run([sys.executable,'-B',str(ROOT/'tools/validate_build.py')],cwd=ROOT,env=environment,check=True)
