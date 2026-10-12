#!/usr/bin/env python3
"""Run native/synthetic display tests only; never opens a device or network."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
temporary=ROOT/'.build-tmp';temporary.mkdir(exist_ok=True)
environment=dict(os.environ,TMPDIR=str(temporary))
commands=[[sys.executable,'-B',str(ROOT/'tools/check_shared_sources.py')],
          ['cmake','-S',str(ROOT),'-B',str(ROOT/'build/host'),'-DUI_SANITIZE=ON'],
          ['cmake','--build',str(ROOT/'build/host'),'-j','2'],
          ['ctest','--test-dir',str(ROOT/'build/host'),'--output-on-failure']]
commands += [[sys.executable,'-B',str(path)] for path in sorted((ROOT/'tests').glob('*tests.py'))]
output=ROOT/'artifacts';output.mkdir(exist_ok=True)
report={'hardware_accessed':False,'completed':False,'checks':[]}
for index,command in enumerate(commands):
    with (output/f'host-test-{index}.log').open('w') as log:
        result=subprocess.run(command,cwd=ROOT,env=environment,stdout=log,stderr=subprocess.STDOUT)
    report['checks'].append({'command':command,'exit_status':result.returncode})
    (output/'host-tests.json').write_text(json.dumps(report,indent=2)+'\n')
    if result.returncode:
        print(f'FAILED: {output}/host-test-{index}.log');raise SystemExit(result.returncode)
report['completed']=True
(output/'host-tests.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'Display native/synthetic tests passed ({len(commands)} checks); no hardware accessed.')
