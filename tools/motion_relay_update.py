"""Signed ESP update through a verified new Marlin M995 relay. Offline default."""
import argparse
import json
from pathlib import Path
import time
import re
import os
import signal
import math
import carrier_arq
from datetime import datetime, timezone
import ota_update
import uart_update
from capture_guard_status import guard as decode_guard

def guard_admission(mask,fault_service=False):
    return mask==0 or (fault_service and mask==8192)

def carrier_status(payload):
    fields=payload.split(',')
    if (fields[0:1]==['1'] and len(fields)==4):modes=1
    elif fields[0:1]==['2'] and len(fields)==5:modes=int(fields[4])
    else:raise ValueError('unsupported carrier diagnostic schema')
    count,chars,reason=map(int,fields[1:4]);names=['none','length','hex','envelope','crc','fields','zero_sequence','verb']
    if not 0<=count<=65535 or not 0<=chars<=384 or not 0<=reason<len(names) or bool(count)!=bool(reason):raise ValueError('invalid carrier diagnostic fields')
    if modes not in (1,3,7,15,31,63,71,79,95,127,223,255):raise ValueError('unsupported carrier capability mask')
    return {'schema':int(fields[0]),'rejections':count,'first_hex_characters':chars,'first_failure':names[reason],'fragmented_carrier_supported':bool(modes&2),'validation_carrier_supported':bool(modes&4),'rx_evidence_supported':bool(modes&8),'pma_volatile_supported':bool(modes&16),'hal_receive_ownership_supported':bool(modes&32),'carrier_arq_supported':bool(modes&64),'usb_uart_entry_supported':bool(modes&128),'image_or_credential_bytes_logged':False}

def native_status(port,command,expected,decode):
    if port.write(command)!=len(command):raise IOError('short diagnostic query; not retried')
    port.flush();end=time.monotonic()+4;result=None;size=0
    while time.monotonic()<end:
        line=port.read_until(b'\n',512);size+=len(line)
        if size>8192:raise RuntimeError('diagnostic response exceeded bound')
        if line.startswith(b'UI1|'):
            seq,verb,payload=uart_update.unframe(line)
            if seq==0 and verb==expected:result=decode(payload)
            elif verb=='ERROR':raise RuntimeError('diagnostic refused: '+payload)
        if line.strip().startswith(b'ok'):
            if result is None:raise RuntimeError('no required versioned native diagnostic; do not infer success/safe')
            return result
    raise RuntimeError('diagnostic unacknowledged; no automatic retry or reset')

def native_guard_status(port):return native_status(port,b'M995 Q0\n','GUARD',decode_guard)
def native_carrier_status(port):return native_status(port,b'M995 Q2\n','CARRIER_FAULT',carrier_status)

def usb_entry_ack(port,report,observed=None):
    deadline=time.monotonic()+5;buffer=bytearray()
    while observed is None and time.monotonic()<deadline:
        buffer.extend(port.read_until(b'\n',512))
        if len(buffer)>2048:raise RuntimeError('bounded USB entry response exceeded')
        if b'\n' not in buffer:continue
        end=buffer.index(b'\n')+1;line=bytes(buffer[:end]);del buffer[:end]
        if not line.startswith(b'UI1|'):continue
        try:seq,verb,payload=uart_update.unframe(line)
        except ValueError:continue
        if seq==65534 and verb=='UPDATE_ENTER_ACK':observed=payload
        elif verb in ('ERROR','UPDATE_ERROR'):raise RuntimeError('ESP refused USB-led entry; no image data sent')
    if observed!='1,MPSMV2,1,UART':raise RuntimeError('actual supported ESP UART-entry acknowledgment absent; no image data sent')
    report['esp_usb_entry_acknowledged']=True

def relay_off_ack(port,report):
    """Release granted ownership once; require actual native receipt, not stale ok."""
    report['relay_off_acknowledged']=False
    command=b'M995 B0\n'
    if port.write(command)!=len(command):raise IOError('short relay release; never retry')
    port.flush();deadline=time.monotonic()+5;buffer=bytearray();size=0;ack=False
    while time.monotonic()<deadline:
        chunk=port.read_until(b'\n',512);size+=len(chunk);buffer.extend(chunk)
        if size>8192:raise RuntimeError('relay release response exceeded bound')
        while b'\n' in buffer:
            end=buffer.index(b'\n')+1;line=bytes(buffer[:end]);del buffer[:end]
            if line.startswith(b'UI1|'):
                try:seq,verb,payload=uart_update.unframe(line)
                except ValueError:continue
                if seq==0 and verb=='ACK' and payload=='RELAY_OFF':ack=True
                elif verb=='ERROR' and payload!='RELAY_EXIT,USB relay rejected':
                    raise RuntimeError('native relay release refused')
            if ack and line.strip()==b'ok':
                report['relay_off_acknowledged']=True;return
    raise RuntimeError('actual relay release acknowledgment absent; do not infer ownership cleared')

def cold_preflight(port,report):
    """Optional fresh acknowledged cold/SD checks and drain, never moves/heats."""
    port.reset_input_buffer()
    def query(command):
        if port.write((command+'\n').encode())!=len(command)+1:raise IOError('short preflight request; never retried')
        port.flush();end=time.monotonic()+5;data=bytearray()
        while time.monotonic()<end:
            line=port.read_until(b'\n',512);data.extend(line)
            if len(data)>8192:raise RuntimeError('oversized native preflight response')
            if line.strip().startswith(b'ok'):
                text=data.decode('ascii',errors='replace')
                if 'refused' in text or 'Error:' in text:raise RuntimeError('native owner/fault refused planner drain; do not bypass')
                return text
        raise RuntimeError('unacknowledged cold preflight; no relay entry')
    records={};report['cold_preflight']=records
    records['M27_before']=query('M27');report.save()
    if 'Not SD printing' not in records['M27_before']:raise RuntimeError('active/unknown SD job; refusing planner drain')
    records['M105_before']=query('M105');report.save()
    def cold(text):
        match=re.search(r'T:([-\d.]+)\s*/([-\d.]+).*B:([-\d.]+)\s*/([-\d.]+).*@:(\d+)\s+B@:(\d+)',text)
        if not match:return False
        hot,ht,bed,bt,pwm,bpwm=map(float,match.groups())
        return all(math.isfinite(n) for n in [hot,ht,bed,bt,pwm,bpwm]) and 0<=hot<=35 and 0<=bed<=35 and not (ht or bt or pwm or bpwm)
    if not cold(records['M105_before']):raise RuntimeError('not cold/heaters off; refusing relay')
    records['M400']=query('M400');records['M27_after']=query('M27');records['M105_after']=query('M105');report.save()
    if 'Not SD printing' not in records['M27_after'] or not cold(records['M105_after']):raise RuntimeError('cold/SD state changed during drain; refusing relay')

class DurableReport(dict):
    """Private atomic progress evidence, surviving host termination mid-transfer."""
    def __init__(self,path,initial):
        super().__init__(initial);self.path=path
        if path:
            fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
            with os.fdopen(fd,'w') as f:json.dump(self,f,indent=2);f.write('\n')
    def save(self):
        if not self.path:return
        temporary=self.path.with_name(self.path.name+'.tmp')
        fd=os.open(temporary,os.O_WRONLY|os.O_CREAT|os.O_TRUNC,0o600)
        with os.fdopen(fd,'w') as f:json.dump(self,f,indent=2);f.write('\n');f.flush();os.fsync(f.fileno())
        os.replace(temporary,self.path)
    def __setitem__(self,key,value):
        super().__setitem__(key,value)
        if key=='last_carrier':return
        if key=='acknowledged_bytes' and value%16384 and value!=self.get('image_bytes'):return
        self.save()

class RelayTransport:
    def __init__(self,serial,report=None,carrier_gap_ms=5,fragment_carrier=False,validate_only=False,write_observer=None,arq=False,validation_faults=None):
        if not 1<=carrier_gap_ms<=20:raise ValueError('carrier gap must be1..20ms; explicit hardware qualification required below5ms')
        self.serial=serial;self.buffer=bytearray();self.report=report;self.carrier_gap_ms=carrier_gap_ms
        if validate_only and not fragment_carrier:raise ValueError('validation requires acknowledged fragments')
        self.fragment_carrier=fragment_carrier;self.validate_only=validate_only;self.deferred=[]
        self.write_observer=write_observer
        if validation_faults and not(validate_only and arq):raise ValueError('fault injection is permitted only in read-only ARQ qualification')
        self.validation_faults=validation_faults
        if arq and not fragment_carrier:raise ValueError('ARQ requires fragmented carrier')
        self.arq=carrier_arq.CarrierArq(self) if arq else None
    def count(self,category):
        if self.report is not None:
            counts=self.report.setdefault('transport_counts',{})
            counts[category]=counts.get(category,0)+1
    def write(self,frame):
        if not frame.endswith(b'\n') or len(frame)>192:raise ValueError('invalid UI1 relay frame')
        # Decode/CRC before any native G-code forwarding; update verbs only.
        seq,verb,_=uart_update.unframe(frame)
        if not verb.startswith('UPDATE_'):raise ValueError('relay rejects motion/heat commands')
        if self.arq:return self.arq.write(frame,seq)
        if self.fragment_carrier:
            raw=frame[:-1]
            if len(raw)>177:raise ValueError('fragmented frame exceeds bounded target buffer')
            for offset in range(0,len(raw),16):
                part=raw[offset:offset+16]
                kind='V' if self.validate_only else 'F'
                command=f'M995 {kind}{seq},{offset},{len(raw)},'.encode()+part.hex().upper().encode()+b'\n'
                if len(command)>64:raise ValueError('fragment exceeds one native USB packet')
                if self.report is not None:self.report['last_carrier']={'seq':seq,'verb':verb,'bytes':len(command),'encoding':'acknowledged-fragments','fragment_offset':offset,'raw_frame_bytes':len(raw)}
                if self.serial.write(command)!=len(command):raise IOError('short acknowledged fragment write; no retry')
                if self.write_observer:self.write_observer(command)
                self.serial.flush()
                try:self.fragment_ack(seq,offset+len(part),len(raw))
                except Exception:
                    if self.report is not None:
                        self.report['failed_fragment']=dict(self.report.get('last_carrier',{}))
                        self.report['failed_fragment_response']={**self.fragment_evidence,
                            'incomplete_line_bytes':len(self.buffer),
                            'deferred_reply_count':len(self.deferred)}
                    raise
            return len(frame)
        command=b'M995 D'+frame[:-1].hex().upper().encode('ascii')+b'\n'
        if len(command)>384:raise ValueError('relay command too long')
        if self.report is not None:self.report['last_carrier']={'seq':seq,'verb':verb,'bytes':len(command)}
        # Live closed-relay probes demonstrate that a 307-byte burst can vanish
        # in this native-CDC receive path, while the same line paced in 32-byte
        # writes is parsed correctly. MAX_CMD_SIZE alone does not solve it.
        # Keep a single logical G-code line/CRC; never split into commands or
        # replay a short write. Flush each fragment before the bounded gap.
        if len(command)<=128:
            if self.serial.write(command)!=len(command):raise IOError('short USB relay write; not retried')
        else:
            for offset in range(0,len(command),32):
                part=command[offset:offset+32]
                if self.serial.write(part)!=len(part):raise IOError('short USB relay write; not retried')
                self.serial.flush()
                if offset+32<len(command):time.sleep(self.carrier_gap_ms/1000)
        return len(frame)
    def fragment_ack(self,seq,end,total):
        self.fragment_evidence={'received_bytes':0,'ram_receipt_seen':False,'native_ok_seen':False,'other_native_lines':0}
        deadline=time.monotonic()+4;ack=False
        while time.monotonic()<deadline:
            while b'\n' not in self.buffer:
                received=self.serial.read_until(b'\n',512)
                self.fragment_evidence['received_bytes']+=len(received);self.buffer.extend(received)
                if len(self.buffer)>1024:raise RuntimeError('oversized fragment response')
                if time.monotonic()>=deadline:raise TimeoutError('fragment unacknowledged; no automatic retry')
            index=self.buffer.index(b'\n')+1;line=bytes(self.buffer[:index]);del self.buffer[:index]
            if line.strip()==b'ok':
                self.count('native_ok')
                self.fragment_evidence['native_ok_seen']=True
                if ack:return # native command completion AND bounded RAM receipt
                continue
            if line.startswith(b'UI1|'):
                rseq,verb,payload=uart_update.unframe(line)
                if verb=='ERROR':
                    code=payload.split(',')[0];safe=code if re.fullmatch(r'[A-Z_]{1,40}',code) else 'UNRECOGNIZED'
                    raise RuntimeError('motion/relay error: '+safe)
                if verb=='CARRIER_ACK':
                    if rseq!=seq or payload!=f'1,{end},{total}':raise RuntimeError('fragment receipt mismatch; no retry')
                    ack=True;self.count('CARRIER_ACK')
                    self.fragment_evidence['ram_receipt_seen']=True
                else:
                    if len(self.deferred)>=4:raise RuntimeError('bounded deferred reply queue exceeded')
                    self.deferred.append(line) # ESP receipt is not a RAM-fragment receipt
            elif line.startswith(b'Error:'):raise RuntimeError('native fragment command error')
            else:self.fragment_evidence['other_native_lines']+=1
        raise TimeoutError('fragment native completion unacknowledged; no retry')
    def flush(self):self.serial.flush()
    def read_until(self,delimiter=b'\n',size=193):
        if self.deferred:self.buffer=bytearray(self.deferred.pop(0))+self.buffer
        deadline=time.monotonic()+2
        while time.monotonic()<deadline:
            while b'\n' not in self.buffer:
                fragment=self.serial.read_until(b'\n',512)
                if fragment and not fragment.endswith(b'\n'):self.count('partial_reads')
                self.buffer.extend(fragment)
                if len(self.buffer)>1024:raise RuntimeError('oversized native USB response')
                if time.monotonic()>=deadline and b'\n' not in self.buffer:return b''
            end=self.buffer.index(b'\n')+1
            line=bytes(self.buffer[:end]);del self.buffer[:end]
            if line.startswith(b'UI1|'):
                try:seq,verb,payload=uart_update.unframe(line)
                except ValueError:self.count('invalid_ui1');continue
                self.count(verb)
                if self.report is not None:
                    recent=self.report.setdefault('recent_response_metadata',[])
                    entry={'seq':seq,'verb':verb}
                    if verb in ('ERROR','UPDATE_ERROR'):
                        code=payload.split(',')[0]
                        entry['error_code']=code if re.fullmatch(r'[A-Z_]{1,40}',code) else 'UNRECOGNIZED'
                    recent.append(entry);del recent[:-16]
                if verb=='ERROR':
                    code=payload.split(',')[0]
                    safe_code=code if re.fullmatch(r'[A-Z_]{1,40}',code) else 'UNRECOGNIZED'
                    if self.report is not None and safe_code=='RELAY_PACKET':self.report['rejected_carrier']=dict(self.report.get('last_carrier',{}))
                    raise RuntimeError('motion/relay error: '+safe_code)
                return line
            if line.strip()==b'ok':self.count('native_ok')
            elif line.startswith(b'Error:'):self.count('native_error');raise RuntimeError('native USB command error; no command text logged')
            else:self.count('other_native_line')
            if b'UI1_RELAY_ERROR' in line:raise RuntimeError(line.decode('ascii',errors='replace').strip())
        return b''

class ObservedUploader(uart_update.Uploader):
    def __init__(self,transport,report,wait_local=0):
        super().__init__(transport,timeout=10,retries=2)
        self.report=report;self.last_progress=0
        self.wait_local=wait_local
    def exchange(self,verb,payload,expect,offset=None):
        if verb=='UPDATE_HELLO' and self.wait_local:
            # Local physical entry is still required by the ESP. Repeat only
            # this no-write query, with one fixed sequence and no auth/data.
            self.seq=self.seq%65535+1;seq=self.seq
            packet=uart_update.frame(seq,verb,payload)
            deadline=time.monotonic()+self.wait_local;send_at=0
            print('Waiting for local UART maintenance entry (no firmware data sent).',flush=True)
            while time.monotonic()<deadline:
                if time.monotonic()>=send_at:
                    if self.transport.write(packet)!=len(packet):raise IOError('short HELLO write')
                    self.transport.flush();send_at=time.monotonic()+3
                try:rseq,rverb,reply=uart_update.unframe(self.transport.read_until(b'\n',193))
                except ValueError:continue
                if rseq not in (0,seq):continue
                if rverb=='UPDATE_ERROR' and reply in ('LOCAL_REQUIRED','UNSAFE','TIMEOUT','STATE'):
                    self.report['local_entry_not_ready_count']=self.report.get('local_entry_not_ready_count',0)+1
                    continue
                if rverb=='UPDATE_ERROR':raise RuntimeError(f'update refused: {reply}')
                if rseq==seq and rverb==expect:break
            else:raise TimeoutError('local UART entry was not observed; no image data sent')
        else:reply=super().exchange(verb,payload,expect,offset)
        if verb=='UPDATE_HELLO':self.report['esp_hello_verified']=True
        if verb=='UPDATE_BEGIN':self.report['begin_acknowledged']=True
        if verb=='UPDATE_DATA':
            self.report['acknowledged_bytes']=offset
            if offset-self.last_progress>=16384 or offset==self.report['image_bytes']:
                print(f'ESP acknowledged {offset} / {self.report["image_bytes"]} bytes',flush=True)
                self.last_progress=offset
                if hasattr(self.report,'save'):self.report.save()
        if verb=='UPDATE_END':self.report['commit_acknowledged']=True
        if verb=='UPDATE_ABORT':self.report['abort_acknowledged']=True
        return reply

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('image',type=Path)
    p.add_argument('--credentials',type=Path,required=True)
    p.add_argument('--port')
    p.add_argument('--execute',action='store_true')
    p.add_argument('--operator')
    p.add_argument('--idle-heaters-zero',action='store_true')
    p.add_argument('--local-uart-enabled',action='store_true')
    p.add_argument('--computer-led',action='store_true',help='explicit guarded native U1 entry; actual MCU capability and ESP entry ACK required, UART only')
    p.add_argument('--report',type=Path,help='new diagnostic report; never includes credentials or authentication packets')
    p.add_argument('--handshake-only',action='store_true',help='authenticate BEGIN then ABORT without any image chunks or flash write')
    p.add_argument('--wait-local-seconds',type=int,default=0,help='repeat only HELLO while waiting for local operator entry (maximum 180 seconds)')
    p.add_argument('--carrier-gap-ms',type=int,default=5,help='explicit USB fragment gap; default qualified5ms,1..20ms')
    p.add_argument('--carrier-proof',type=Path,help='read-only closed-relay pacing evidence required for a gap below5ms')
    p.add_argument('--cold-preflight',action='store_true',help='fresh M27/M105, acknowledged M400 drain, then recheck before guarded relay; no motion/heat')
    p.add_argument('--guard-diagnostics',action='store_true',help='require actual native Q0 guard-clear proof, and capture first-fault evidence on transfer failure; diagnostic motion candidate required')
    p.add_argument('--carrier-diagnostics',action='store_true',help='require actual native Q2 receipt and capture rejection kind/length; new diagnostic motion app required, no carrier bytes logged')
    p.add_argument('--fragment-carrier',action='store_true',help='flow-controlled <=64-byte native commands,16raw bytes/fragment; requires actual Q2 capability and waits for RAM receipt/native ok, no fragment replay')
    p.add_argument('--carrier-arq',action='store_true',help='require fault-tolerant ordered/CRC packet carrier with bounded recovery; never replay ordinary controls')
    p.add_argument('--fault-service',action='store_true',help='explicit operator-authorized display-only B2 session; ignores only latchedfan bit for transport, never thermal/fan protection or other guards')
    a=p.parse_args()
    if a.carrier_arq and not a.fragment_carrier:p.error('carrier ARQ requires fragmented carrier and actual diagnostics')
    if a.computer_led and (not(a.guard_diagnostics and a.carrier_diagnostics and a.cold_preflight) or a.fault_service):p.error('computer-led entry requires normal cold/idle diagnostics, not fault-service override')
    if a.fragment_carrier and not a.carrier_diagnostics:p.error('fragmentcarrier requires actualnative Q2 capability proof')
    if a.carrier_diagnostics and not (a.guard_diagnostics and a.cold_preflight):p.error('carrierdiagnostics require actualguard diagnostics and coldpreflight')
    if a.fault_service and not (a.guard_diagnostics and a.cold_preflight):p.error('faultservice requires real guarddiagnostics and coldpreflight; no blind admission')
    if not 1<=a.carrier_gap_ms<=20:p.error('carrier gap must be1..20ms')
    if a.execute and not a.fragment_carrier and a.carrier_gap_ms<5:
        if not a.carrier_proof:p.error('below5ms requires exact-port closed-relay proof')
        proof=json.loads(a.carrier_proof.read_text())
        if not proof.get('passed') or proof.get('port')!=a.port or proof.get('carrier_gap_ms')!=a.carrier_gap_ms or proof.get('max_carrier_bytes',0)<341 or proof.get('trials',0)<32 or not all(row.get('refused_no_forward') for row in proof.get('trial_results',[])):p.error('unqualified faster carrier pacing')
    if not 0<=a.wait_local_seconds<=180:p.error('local-entry wait must be 0..180 seconds')
    image=a.image.read_bytes();digest=uart_update.validate_image(image)
    key,_=ota_update.credentials(a.credentials)
    if not a.execute:
        print(json.dumps({'mode':'offline','sha256':digest,'image_bytes':len(image),
                           'requires':'paired new Marlin M995 + guarded USB entry or explicit local ESP UART maintenance','device_opened':False}));return
    if not(a.port and a.port.startswith('/dev/serial/by-id/') and a.operator and a.idle_heaters_zero and (a.local_uart_enabled or a.computer_led)):
        p.error('named by-id device, operator, idle and local maintenance confirmations required')
    if a.report and a.report.exists():p.error('refusing to overwrite an existing report')
    report=DurableReport(a.report,{'started_utc':datetime.now(timezone.utc).isoformat(),'port':a.port,
            'image_sha256':digest,'image_bytes':len(image),'relay_granted':False,
            'esp_hello_verified':False,'begin_acknowledged':False,'acknowledged_bytes':0,
            'commit_acknowledged':False,'abort_acknowledged':False,'boot_verified':False,
            'handshake_only':a.handshake_only,'carrier_gap_ms':None if a.fragment_carrier else a.carrier_gap_ms,'carrier_proof':str(a.carrier_proof) if a.carrier_proof else None,'fault_service_explicitly_requested':a.fault_service,'fragment_carrier_requested':a.fragment_carrier})
    def terminated(signum,frame):
        raise TimeoutError('host process terminated; no automatic transfer restart or reboot')
    signal.signal(signal.SIGTERM,terminated)
    import serial
    port=serial.Serial(port=None,baudrate=115200,timeout=.2,write_timeout=2,rtscts=False,dsrdtr=False,exclusive=True)
    port.dtr=True;port.rts=False;port.port=a.port
    enabled=False;entry_observed=None
    failed=False
    try:
        port.open()
        if a.cold_preflight:cold_preflight(port,report)
        if a.guard_diagnostics:
            report['guard_before']=native_guard_status(port)
            mask=report['guard_before']['mask']
            if not guard_admission(mask,a.fault_service):raise RuntimeError('native guard is not clear; no relay/image entry')
            report['fan_bit_ignored_for_transport_only']=bool(a.fault_service and mask&8192)
        if a.carrier_diagnostics:
            report['carrier_before']=native_carrier_status(port)
            if a.fragment_carrier and not report['carrier_before']['fragmented_carrier_supported']:raise RuntimeError('installed motion app lacks acknowledged fragment support; no relay/image entry')
            if a.carrier_arq and not report['carrier_before']['carrier_arq_supported']:raise RuntimeError('installed motion app lacks fault-tolerant carrier; no relay/image entry')
            if a.computer_led and not report['carrier_before']['usb_uart_entry_supported']:raise RuntimeError('installed motion app lacks USB-led UART entry; no relay/image entry')
        entry=b'M995 U1\n' if a.computer_led else b'M995 B2\n' if a.fault_service else b'M995 B1\n'
        if port.write(entry)!=len(entry):raise IOError('short relay entry; never retry')
        port.flush()
        deadline=time.monotonic()+5;ready=False
        while time.monotonic()<deadline:
            line=port.read_until(b'\n',512)
            if line.startswith(b'UI1|'):
                try:seq,verb,payload=uart_update.unframe(line)
                except ValueError:continue
                if a.computer_led and seq==65534 and verb=='UPDATE_ENTER_ACK':entry_observed=payload;continue
                expected='RELAY_ON_USB_ENTRY' if a.computer_led else 'RELAY_ON_FAULT_SERVICE' if a.fault_service else 'RELAY_ON'
                if seq==0 and verb=='ACK' and payload==expected:ready=True;break
                if verb=='ERROR' and payload.startswith('RELAY_'):raise RuntimeError(payload)
            if b'Unknown command' in line or b'UI1_RELAY_ERROR' in line:break
        if not ready:raise RuntimeError('motion firmware has not granted the guarded relay; no image data sent')
        enabled=True
        report['relay_granted']=True
        report['computer_led_requested']=a.computer_led
        if a.computer_led:usb_entry_ack(port,report,entry_observed)
        report['fault_service_granted']=a.fault_service
        print('Guarded motion relay granted; checking ESP updater.',flush=True)
        report['carrier_flow_control']='per-fragment RAM/native completion receipt' if a.fragment_carrier else 'legacy paced long line'
        use_arq=bool(a.fragment_carrier and report.get('carrier_before',{}).get('carrier_arq_supported'))
        report['carrier_arq_enabled']=use_arq
        uploader=ObservedUploader(RelayTransport(port,report,a.carrier_gap_ms,a.fragment_carrier,arq=use_arq),report,a.wait_local_seconds)
        if a.handshake_only:
            hello=uploader.exchange('UPDATE_HELLO','1','UPDATE_HELLO').split(',')
            if len(hello)!=5 or hello[:3]!=['1',uart_update.BOARD,uart_update.LAYOUT] or hello[4]!='48':
                raise RuntimeError('wrong ESP updater identity')
            nonce=hello[3]
            try:
                uploader.exchange('UPDATE_BEGIN',uart_update.begin_payload(key,nonce,image),'UPDATE_ACK',0)
            finally:
                uploader.exchange('UPDATE_ABORT',uart_update.auth(key,f'UI1-UPDATE-ABORT\n{nonce}'),'UPDATE_ACK',0)
            print('Authenticated BEGIN/ABORT verified; no image chunks, flash writes or reboot.')
        else:
            uploader.upload(key,image)
            print('ESP image authenticated/committed through relay; explicit UI reboot required; boot not yet verified.')
    except Exception as error:
        failed=True
        if a.carrier_diagnostics and port.is_open:
            try:report['carrier_after_failure']=native_carrier_status(port)
            except Exception as diagnostic_error:report['carrier_capture_error']=str(diagnostic_error)
        if a.guard_diagnostics and port.is_open:
            try:report['guard_after_failure']=native_guard_status(port)
            except Exception as diagnostic_error:report['guard_capture_error']=str(diagnostic_error)
        report['error_type']=type(error).__name__
        report['error']=str(error)
        raise
    finally:
        try:
            if port.is_open:
                try:
                    if enabled:relay_off_ack(port,report)
                except Exception as cleanup_error:
                    report['relay_cleanup_error_type']=type(cleanup_error).__name__
                    report['relay_cleanup_error']=str(cleanup_error)
                    if not failed:raise
                finally:port.close()
        finally:
            report['finished_utc']=datetime.now(timezone.utc).isoformat()
            report.save()
if __name__=='__main__':main()
