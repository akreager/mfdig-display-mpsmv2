"""Stock ESP first-install tool. Dry-run by default; raw combined application only."""
import argparse
import hashlib
import importlib.util
import ipaddress
import json
from pathlib import Path
import secrets
import urllib.parse
import urllib.request

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('uart_update',ROOT/'tools/uart_update.py')
validator=importlib.util.module_from_spec(spec);spec.loader.exec_module(validator)

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--image',type=Path,required=True)
parser.add_argument('--host',required=True,help='explicit private IPv4 of the stock UI')
parser.add_argument('--expected-sha256',required=True)
parser.add_argument('--execute',action='store_true')
parser.add_argument('--idle-confirmed',action='store_true')
parser.add_argument('--report',type=Path,required=True)
args=parser.parse_args()
if args.report.exists():parser.error('report exists; refusing overwrite')
address=ipaddress.ip_address(args.host)
if address.version!=4 or not address.is_private or address.is_loopback:parser.error('explicit private IPv4 required')
image=args.image.read_bytes();digest=validator.validate_image(image)
if digest!=args.expected_sha256:parser.error('image hash mismatch')
if b'MPSM_UI1_FULL_APPLICATION_0.1.0' not in image:parser.error('not the full UI application')
if image[2]!=2 or image[3]!=0x40:parser.error('require validated DIO/4MiB/40MHz image')
rounded=(len(image)+4095)&~4095
# Target is the hash-pinned original stock image, whose POST reserves [68000,1MiB).
if rounded>0x68000 or len(image)>0x98000:parser.error('strict stock nonoverlap staging policy exceeded')
report={'target':args.host,'image_bytes':len(image),'sha256':digest,
        'stock_post_stage_start':0x68000,'touched_stage':[0x68000,0x68000+rounded],
        'touched_copy':[0,rounded],'preserve_flash':[0x100000,0x400000],
        'executed':False,'boot_verified':False,
        'warnings':['Stock API has weak validation, no authentication and no proven power-loss rollback.',
                    'HTTP200/OK is not post-reboot success. UI1 companion motion firmware is required.',
                    'ESP SDK may independently update RF/config sectors after boot.']}
if args.execute:
    if not args.idle_confirmed:parser.error('explicit idle/nonheating confirmation required')
    base='http://'+str(address)
    with urllib.request.urlopen(base+'/firmware',timeout=10) as response:
        html=response.read(16384)
    if b"action='/update'" not in html or b"name='update'" not in html:
        parser.error('stock update form does not match expected contract')
    boundary='MPSMUI1'+secrets.token_hex(16)
    start=('--'+boundary+'\r\nContent-Disposition: form-data; name="update"; filename="firmware.bin"\r\n'
           'Content-Type: application/octet-stream\r\n\r\n').encode('ascii')
    body=start+image+('\r\n--'+boundary+'--\r\n').encode('ascii')
    request=urllib.request.Request(base+'/update',data=body,method='POST',headers={
        'Content-Type':'multipart/form-data; boundary='+boundary,'Content-Length':str(len(body)),
        'Connection':'close'})
    report['executed']=True
    try:
        with urllib.request.urlopen(request,timeout=120) as response:
            report['http_status']=response.status
            report['response']=response.read(4096).decode('utf-8',errors='replace')
        report['api_reported_ok']=report['http_status']==200 and report['response'].strip()=='OK'
    except Exception as error:
        report['transport_error']=str(error)
        report['api_reported_ok']=False
        # A request may have reached the device. Never automatically replay it.
else:report['note']='Offline plan only; no network requests or writes.'
args.report.parent.mkdir(parents=True,exist_ok=True)
with args.report.open('x') as output:json.dump(report,output,indent=2)
args.report.chmod(0o600)
print(json.dumps(report,indent=2))
if args.execute and not report.get('api_reported_ok'):raise SystemExit(1)
