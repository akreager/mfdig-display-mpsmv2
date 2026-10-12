"""Bounded stop-and-wait ARQ for CRC-protected updater RAM fragments only."""
import re
import time
import uart_update

def next_id(packet):return 1 if packet==65535 else packet+1

def command(kind,packet,seq,offset,total,data):
    body=f'{kind}{packet},{seq},{offset},{total},'.encode()+data.hex().upper().encode()
    checksum=uart_update.crc16(body)
    wire=b'M995 '+body+f',{checksum:04X}\n'.encode()
    if len(wire)>64:raise ValueError('ARQ carrier exceeds one USB packet')
    return wire,checksum

def state(payload):
    fields=payload.split(',')
    if len(fields)!=11 or fields[0]!='1' or not all(re.fullmatch(r'\d{1,5}',x) for x in fields[1:-1]) or not re.fullmatch('[0-9A-F]{4}',fields[-1]):raise ValueError('invalid carrier state')
    values=list(map(int,fields[1:-1]));mode,expected,seq,offset,total,last_id,last_seq,end,last_total=values
    if mode>2 or not 1<=expected<=65535 or max(seq,last_id,last_seq)>65535 or max(offset,total,end,last_total)>177:raise ValueError('carrier state bounds')
    return dict(mode=mode,expected=expected,seq=seq,offset=offset,total=total,last_id=last_id,last_seq=last_seq,end=end,last_total=last_total,crc=int(fields[-1],16))

class FrameRestart(Exception):pass

class CarrierArq:
    def __init__(self,parent,retries=6,timeout=1):
        self.parent=parent;self.packet=1;self.retries=retries;self.timeout=timeout;self.started=False;self.packet_deadline=0
    def send(self,wire):
        if self.parent.validation_faults:
            wire=self.parent.validation_faults.transmit(wire)
            if wire is None:return # explicit synthetic-only dropped packet, no observer/write
        written=self.parent.serial.write(wire)
        if self.parent.write_observer and written:self.parent.write_observer(wire[:written])
        if written!=len(wire):self.parent.count('arq_short_writes');raise IOError('short carrier write')
        self.parent.serial.flush()
    def wait(self,packet,verb,expected=None):
        deadline=time.monotonic()+self.timeout;reply=None
        while time.monotonic()<deadline:
            while b'\n' not in self.parent.buffer:
                self.parent.buffer.extend(self.parent.serial.read_until(b'\n',512))
                if len(self.parent.buffer)>1024:raise RuntimeError('bounded ARQ response exceeded')
                if time.monotonic()>=deadline:raise TimeoutError('carrier receipt missing')
            end=self.parent.buffer.index(b'\n')+1;line=bytes(self.parent.buffer[:end]);del self.parent.buffer[:end]
            if line.strip()==b'ok':
                self.parent.count('native_ok')
                if reply is not None:return reply
                continue
            if not line.startswith(b'UI1|'):continue
            try:seq,name,payload=uart_update.unframe(line)
            except ValueError:self.parent.count('arq_corrupt_replies');continue
            if self.parent.validation_faults and self.parent.validation_faults.discard_reply(seq,name):continue
            if name=='ERROR':
                code=payload.split(',')[0]
                safe=code if re.fullmatch('[A-Z_]{1,40}',code) else 'UNRECOGNIZED'
                raise RuntimeError('relay refused ARQ: '+safe)
            if name=='CARRIER_NACK':
                fields=payload.split(',')
                if len(fields)!=6 or fields[0]!='1' or not all(x.isdigit() for x in fields[1:]):continue
                if seq not in (0,packet) and int(fields[2])!=packet:self.parent.count('arq_stale_receipts');continue
                if int(fields[1])==4:raise RuntimeError('carrier ID reused with different bytes; refuse replay')
                self.parent.count('CARRIER_NACK')
                if verb!='CARRIER_STATE':reply=('nack',fields)
                continue
            if name==verb and seq==packet:
                if verb=='CARRIER_STATE':reply=('state',state(payload))
                elif payload==expected:self.parent.count('CARRIER_ACK');reply=('ack',None)
                else:self.parent.count('arq_stale_receipts')
                continue
            if name.startswith('CARRIER_'):self.parent.count('arq_stale_receipts');continue
            if len(self.parent.deferred)>=4:raise RuntimeError('bounded deferred reply queue exceeded')
            self.parent.deferred.append(line) # real ESP flash receipt remains separate
        raise TimeoutError('carrier completion missing')
    def recover(self,seq,offset,end,total,checksum):
        for _ in range(self.retries):
            if time.monotonic()>=self.packet_deadline:raise TimeoutError('bounded20-second carrier recovery exceeded')
            try:
                # End ONLY a known P/Z carrier line, then obtain a tagged RAM
                # cursor. No image restart, relay entry, fault clear or reboot.
                self.send(b'\n');self.send(f'M995 R{self.packet}\n'.encode())
                result,data=self.wait(self.packet,'CARRIER_STATE')
                if result!='state':continue
                if not self.parent.validate_only and data['mode']!=1:raise RuntimeError('update relay no longer active; no automatic re-entry')
                if data['expected']==next_id(self.packet) and (data['last_id'],data['last_seq'],data['end'],data['last_total'],data['crc'])==(self.packet,seq,end,total,checksum):
                    self.parent.count('arq_ack_recovered');return True
                if data['expected']==self.packet:
                    if (data['seq'],data['offset'],data['total'])==(seq,offset,total) or (offset==0 and not(data['seq'] or data['offset'] or data['total'])):return False
                    if offset and not(data['seq'] or data['offset'] or data['total']):raise FrameRestart()
                raise RuntimeError('receiver cursor disagrees with outstanding carrier; no unsafe replay')
            except (TimeoutError,IOError):self.parent.count('arq_status_retries')
        raise TimeoutError('carrier state unavailable after bounded recovery')
    def write(self,frame,seq):
        if self.parent.validate_only and not self.started:
            for attempt in range(self.retries):
                try:
                    self.send(b'\n');self.send(b'M995 Z0\n');result,initial=self.wait(0,'CARRIER_STATE')
                    if result=='state' and initial['mode']==2 and initial['expected']==1:break
                except (TimeoutError,IOError):pass
            else:raise TimeoutError('RAM-only ARQ test session unavailable')
            self.parent.count('arq_test_session_starts');self.started=True
        raw=frame[:-1];offset=0;restarts=0
        if len(raw)>177:raise ValueError('ARQ frame exceeds target buffer')
        while offset<len(raw):
            self.packet_deadline=time.monotonic()+20
            data=raw[offset:offset+16];end=offset+len(data)
            wire,checksum=command('Z' if self.parent.validate_only else 'P',self.packet,seq,offset,len(raw),data)
            expected=f'2,{self.packet},{next_id(self.packet)},{seq},{end},{len(raw)},{checksum:04X}'
            if self.parent.report is not None:self.parent.report['last_carrier']={'packet_id':self.packet,'seq':seq,'bytes':len(wire),'fragment_offset':offset,'raw_frame_bytes':len(raw),'encoding':'ordered-crc-arq'}
            try:
                for attempt in range(self.retries+1):
                    try:self.send(wire);result,_=self.wait(self.packet,'CARRIER_ACK',expected)
                    except (TimeoutError,IOError):result='missing'
                    if result=='ack':break
                    self.parent.count('arq_recovery_requests')
                    if self.recover(seq,offset,end,len(raw),checksum):break
                    if attempt==self.retries:raise TimeoutError('carrier unreceived after bounded retries')
                    self.parent.count('arq_retransmissions')
                if self.packet==65535:self.parent.count('arq_packet_id_wraps')
                self.packet=next_id(self.packet);offset=end
            except FrameRestart:
                restarts+=1
                if restarts>2:raise RuntimeError('bounded RAM frame CRC restarts exceeded')
                self.parent.count('arq_ram_frame_restarts');offset=0
        return len(frame)
