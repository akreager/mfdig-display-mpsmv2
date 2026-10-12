"""OFFLINE ONLY: overlay the validated UI on two identical full-chip reads.

No programmer/device access. Obtain fresh reads only after operator approval.
Firmware binaries contain embedded private update credentials; keep private.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import uart_update

FLASH_BYTES=0x400000
PRESERVE_FROM=0x100000

def compose(base,second,image,expected_base):
    if len(base)!=FLASH_BYTES or len(second)!=FLASH_BYTES:raise ValueError('two full 4 MiB reads required')
    if base!=second:raise ValueError('independent chip reads differ')
    digest=hashlib.sha256(base).hexdigest()
    if digest!=expected_base:raise ValueError('base read hash mismatch')
    image_digest=uart_update.validate_image(image)
    if b'MPSM_UI1_FULL_APPLICATION_0.1.0' not in image:raise ValueError('full UI application marker absent')
    if image[2:4]!=b'\x02\x40':raise ValueError('DIO / 4 MiB / 40 MHz profile required')
    result=image+base[len(image):]
    if result[PRESERVE_FROM:]!=base[PRESERVE_FROM:] or len(result)!=FLASH_BYTES:
        raise ValueError('preservation invariant failed')
    return result,{'base_sha256':digest,'application_sha256':image_digest,
                  'application_bytes':len(image),'full_chip_sha256':hashlib.sha256(result).hexdigest(),
                  'full_chip_bytes':len(result),'overlay_range':[0,len(image)],
                  'unchanged_range':[len(image),FLASH_BYTES],
                  'preserved_resource_sdk_range':[PRESERVE_FROM,FLASH_BYTES],
                  'two_reads_identical':True,'hardware_accessed':False,'programmed':False}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base-read',type=Path,required=True)
    p.add_argument('--second-read',type=Path,required=True)
    p.add_argument('--expected-base-sha256',required=True)
    p.add_argument('--image',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    if a.base_read.resolve()==a.second_read.resolve():p.error('two distinct independent read files required')
    report_path=a.output.with_suffix(a.output.suffix+'.json')
    if a.output.exists() or report_path.exists():p.error('refusing to overwrite output or report')
    result,report=compose(a.base_read.read_bytes(),a.second_read.read_bytes(),a.image.read_bytes(),a.expected_base_sha256)
    report['base_read']=str(a.base_read);report['second_read']=str(a.second_read);report['application']=str(a.image)
    fd=os.open(a.output,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
    with os.fdopen(fd,'wb') as f:f.write(result);f.flush();os.fsync(f.fileno())
    if a.output.read_bytes()!=result:raise IOError('output readback mismatch')
    fd=os.open(report_path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
    with os.fdopen(fd,'w') as f:json.dump(report,f,indent=2);f.write('\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
