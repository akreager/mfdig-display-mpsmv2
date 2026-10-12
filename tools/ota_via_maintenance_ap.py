"""Operator-authorized temporary NM connection, signed OTA, always restore LAN."""
import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import time
import socket
import hashlib
import ota_update
import uart_update

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--image',type=Path,required=True)
p.add_argument('--credentials',type=Path,required=True)
p.add_argument('--operator',required=True)
p.add_argument('--authorized-switch',action='store_true')
p.add_argument('--idle-heaters-zero',action='store_true')
p.add_argument('--maintenance-confirmed',action='store_true')
p.add_argument('--report',type=Path,required=True)
p.add_argument('--diagnostic-only',action='store_true',help='ping and unauthenticated OTA challenge only; no transfer')
a=p.parse_args()
if not(a.authorized_switch and a.idle_heaters_zero and a.maintenance_confirmed):p.error('all operator gates required')
if a.report.exists():p.error('report exists')
def command(*args,timeout=45):
    result=subprocess.run(['nmcli',*args],capture_output=True,text=True,timeout=timeout)
    if result.returncode:raise RuntimeError('NetworkManager command failed: '+result.stderr.strip())
    return result.stdout.strip()
active=command('-t','-f','NAME,UUID,DEVICE','connection','show','--active')
lines=[line for line in active.splitlines() if line.endswith(':wlan0')]
if len(lines)!=1:raise RuntimeError('cannot uniquely identify current wlan0 connection')
old_uuid=lines[0].split(':')[-2]
key,password=ota_update.credentials(a.credentials)
raw=a.image.read_bytes();package=uart_update.ota_package(key,raw)
digest=uart_update.verify_ota_package(key,package)
name='MPSM-OTA-TEMP-'+str(int(time.time()))
report={'image_sha256':digest,'image_bytes':len(raw),'temporary_profile':name,'original_uuid':old_uuid,
        'ota_attempted':False,'ota_result':None,'network_restored':False,'boot_verified':False}
created=False;attempted=False
try:
    command('connection','add','type','wifi','ifname','wlan0','con-name',name,'ssid','MPSMV2-maintenance',
            'connection.autoconnect','no','wifi-sec.key-mgmt','wpa-psk')
    created=True
    with tempfile.TemporaryDirectory(prefix='mpsm-network-',dir='/tmp/opencode') as directory:
        password_file=Path(directory)/'nm.private'
        with password_file.open('x') as f:
            password_file.chmod(0o600)
            f.write('802-11-wireless-security.psk:'+password+'\n')
        attempted=True
        command('connection','up',name,'ifname','wlan0','passwd-file',str(password_file),timeout=60)
        addresses=command('-g','IP4.ADDRESS','device','show','wlan0').splitlines()
        local=next(address.split('/')[0] for address in addresses if address.startswith('192.168.4.'))
        report['local_address']=local
        report['route']=subprocess.run(['ip','-4','route','get','192.168.4.1'],capture_output=True,text=True).stdout.strip()
        probe=subprocess.run(['ping','-c','3','-W','2','192.168.4.1'],capture_output=True,text=True,timeout=10)
        report['ping_exit']=probe.returncode;report['ping_output']=probe.stdout.strip()
        script=Path.home()/'.platformio/packages/framework-arduinoespressif8266/tools/espota.py'
        if a.diagnostic_only:
            udp=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);udp.bind((local,0));udp.settimeout(5)
            invitation=f"0 3232 {len(package)} {hashlib.md5(package).hexdigest()}\n".encode('ascii')
            replies=[]
            for attempt in range(3):
                udp.sendto(invitation,('192.168.4.1',8266))
                try:
                    answer=udp.recv(128)
                    replies.append('AUTH challenge' if answer.startswith(b'AUTH ') else answer.decode('ascii',errors='replace'))
                    # Reset WAITAUTH back to IDLE without authenticating or beginning an update.
                    udp.sendto(b'0\n',('192.168.4.1',8266));break
                except socket.timeout:replies.append('no UDP answer')
            udp.close();report['udp_probe']=replies;report['diagnostic_only']=True
        else:
            report['ota_attempted']=True
            report['ota_result']=ota_update.execute(package,password,'192.168.4.1',script,local,3232)
except Exception as error:report['error']=str(error)
finally:
    if attempted:
        try:
            command('connection','up','uuid',old_uuid,'ifname','wlan0',timeout=60)
            report['network_restored']=True
        except Exception as error:report['restore_error']=str(error)
    else:report['network_restored']=True
    if created:
        try:command('connection','delete',name)
        except Exception as error:report['profile_cleanup_error']=str(error)
    a.report.parent.mkdir(parents=True,exist_ok=True)
    with a.report.open('x') as f:json.dump(report,f,indent=2)
    a.report.chmod(0o600)
print(json.dumps(report,indent=2))
if (not a.diagnostic_only and report.get('ota_result')!=0) or not report['network_restored']:raise SystemExit(1)
