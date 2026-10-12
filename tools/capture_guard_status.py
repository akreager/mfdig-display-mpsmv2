#!/usr/bin/env python3
"""Finite nativeUSB Q0/M105 diagnostic capture. No relay/clear/reset/heat/motion.
Explicit by-id port and --execute. Persists every sample privately; stops on fault.
"""
import argparse
import json
import math
import os
from pathlib import Path
import re
import time
import uart_update

BITS={1:'stopped',2:'calibration_owner',4:'extrusion_owner',8:'pid_owner',16:'killed',32:'homing',64:'operation',128:'job',256:'moving',512:'babysteps',1024:'open_file',2048:'hotend_target',4096:'bed_target',8192:'fan_fault_latched',16384:'queue_busy'}
CAUSES={0:'none',1:'invalid_hotend_sample',2:'temperature_error',3:'kill',255:'unknown'}
def guard(payload):
    f=payload.split(',')
    if len(f)!=8 or f[0]!='1':raise ValueError('unsupported native guard schema')
    mask,cause,heater,at,raw=map(int,f[1:6]);count=int(f[7]);value=None if f[6]=='invalid' else float(f[6])
    if not 0<=mask<=32767 or cause not in CAUSES or not -127<=heater<=7 or not 0<=at<=0xffffffff or not -0x80000000<=raw<=0x7fffffff or not 0<=count<=0xffffffff or (value is not None and not math.isfinite(value)):raise ValueError('out-of-range guard evidence')
    return {'schema':1,'mask':mask,'blocks':[name for bit,name in BITS.items() if mask&bit],'first_fault':None if not cause else {'cause':CAUSES[cause],'heater':heater,'milliseconds':at,'raw_adc':raw,'celsius':value},'invalid_hotend_samples':count}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port',required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--execute',action='store_true');p.add_argument('--seconds',type=int,default=300);p.add_argument('--interval',type=float,default=1);a=p.parse_args()
    if not a.port.startswith('/dev/serial/by-id/') or not 1<=a.seconds<=600 or not .5<=a.interval<=10:p.error('explicit by-id port and bounded duration/interval required')
    if not a.execute:print('Offline description: native read-only guard/M105; no hardware accessed.');return
    if a.output.exists():p.error('preserve existing diagnostic report')
    report={'operation':'finite read-only native Q0/M105 monitoring; stop-on-fault, no reset or replay','port':a.port,'heat_motion_flash_reset_or_fault_clear_requested':False,'samples':[]}
    def save():
        temporary=a.output.with_name(a.output.name+'.tmp')
        with os.fdopen(os.open(temporary,os.O_WRONLY|os.O_CREAT|os.O_TRUNC,0o600),'w') as f:json.dump(report,f,indent=2,allow_nan=False);f.flush();os.fsync(f.fileno())
        os.replace(temporary,a.output)
    import serial
    port=serial.Serial(port=None,baudrate=115200,timeout=.1,write_timeout=2,exclusive=True);port.dtr=True;port.rts=False;port.port=a.port
    def query(command):
        if port.write((command+'\n').encode())!=len(command)+1:raise IOError('short query; never retried')
        port.flush();lines=[];end=time.monotonic()+4;size=0
        while time.monotonic()<end:
            line=port.read_until(b'\n',512);size+=len(line)
            if size>8192:raise RuntimeError('native response exceeded bound')
            if line:lines.append(line)
            if line.strip().startswith(b'ok'):return lines
        raise RuntimeError('query unacknowledged; no automatic reset/retry')
    try:
        save();port.open();port.reset_input_buffer();start=time.monotonic()
        while time.monotonic()-start<a.seconds:
            result=None
            for line in query('M995 Q0'):
                if line.startswith(b'UI1|'):
                    seq,verb,payload=uart_update.unframe(line)
                    if seq==0 and verb=='GUARD':result=guard(payload)
                    elif verb=='ERROR':raise RuntimeError('native guard query refused: '+payload)
            if result is None:raise RuntimeError('no versioned guard response; diagnostic candidate not proved installed')
            temperature=b''.join(query('M105')).decode('ascii',errors='replace')
            result['temperature_response']=temperature;result['elapsed_seconds']=round(time.monotonic()-start,3);report['samples'].append(result);save()
            if result['mask']&(1|16|8192):report['fault_observed']=True;report['stopped_reason']='guard fault recorded; no clear/reset attempted';break
            if result['mask']&(2|4|8|32|64|128|256|512|1024|2048|4096):report['stopped_reason']='conflicting owner/job/target; no control actions attempted';break
            time.sleep(a.interval)
        else:report['fault_observed']=False;report['stopped_reason']='bounded observation ended; no claim against rare faults'
    except Exception as error:report['error']=str(error);save();raise
    finally:
        if port.is_open:port.close()
        save()
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
