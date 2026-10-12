"""Fault injection for host ARQ; no device/serial module imports."""
from pathlib import Path
import sys
import unittest
from unittest import mock
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import carrier_arq as arq
import motion_relay_update as relay
import uart_update


def response(seq,verb,payload):
    body=f'UI1|{seq}|{verb}|{payload}'.encode()
    return body+f'|{uart_update.crc16(body):04X}\n'.encode()


class Peer:
    def __init__(self,fault=None,persistent=False):
        self.fault=fault;self.persistent=persistent;self.faulted=False;self.lines=[];self.writes=[];self.input=bytearray()
        self.expected=1;self.seq=self.total=0;self.raw=bytearray();self.last=(0,0,0,0,0);self.last_wire=None;self.forwarded=[]
    def read_until(self,*args):return self.lines.pop(0) if self.lines else b''
    def flush(self):pass
    def nack(self,id,reason):self.lines.extend([response(id,'CARRIER_NACK',f'1,{reason},{self.expected},{self.seq},{len(self.raw)},{self.total}'),b'ok\n'])
    def write(self,wire):
        self.writes.append(wire)
        if wire.startswith(b'M995 P') and self.fault and (self.persistent or not self.faulted):
            self.faulted=True
            if self.fault=='drop':return len(wire)
            if self.fault=='truncate':wire_received=wire[:3]
            elif self.fault=='short':self.input.extend(wire[:-5]);return len(wire)-5
            elif self.fault=='crc':wire_received=wire[:-3]+b'00\n'
            else:wire_received=wire
        else:wire_received=wire
        self.input.extend(wire_received)
        while b'\n' in self.input:
            end=self.input.index(b'\n')+1;line=bytes(self.input[:end-1]);del self.input[:end]
            if not line:continue
            if line in (b'M',b'M9',b'M99',b'M995'):self.nack(0,2);continue
            if line.startswith(b'M995 R'):
                id=int(line[6:]);last_id,last_seq,last_end,last_total,crc=self.last
                self.lines.extend([response(id,'CARRIER_STATE',f'1,1,{self.expected},{self.seq},{len(self.raw)},{self.total},{last_id},{last_seq},{last_end},{last_total},{crc:04X}'),b'ok\n']);continue
            assert line.startswith(b'M995 P')
            body,checksum=line[5:].rsplit(b',',1)
            if len(checksum)!=4 or int(checksum,16)!=uart_update.crc16(body):self.nack(0,2);continue
            id,seq,offset,total,hexdata=body[1:].decode().split(',');id,seq,offset,total=map(int,(id,seq,offset,total));data=bytes.fromhex(hexdata);crc=int(checksum,16)
            if id==self.last[0]:
                assert line==self.last_wire
            else:
                if id!=self.expected:self.nack(id,1);continue
                if offset!=len(self.raw):self.nack(id,3);continue
                if not offset:self.seq=seq;self.total=total
                self.raw.extend(data)
                if self.fault=='ram' and offset==0 and not getattr(self,'ram_corrupted',False):self.raw[0]^=1;self.ram_corrupted=True
                if len(self.raw)==total:
                    try:uart_update.unframe(bytes(self.raw)+b'\n')
                    except ValueError:self.raw.clear();self.seq=self.total=0;self.nack(id,5);continue
                    self.forwarded.append(bytes(self.raw)+b'\n');self.raw.clear();self.seq=self.total=0
                self.last=(id,seq,offset+len(data),total,crc);self.last_wire=line;self.expected=arq.next_id(id)
            if self.fault=='ack' and self.faulted and not getattr(self,'ack_dropped',False):self.ack_dropped=True;continue
            self.lines.extend([response(id,'CARRIER_ACK',f'2,{id},{self.expected},{seq},{offset+len(data)},{total},{crc:04X}'),b'ok\n'])
        return len(wire)


class Tests(unittest.TestCase):
    def run_fault(self,fault,persistent=False):
        peer=Peer(fault,persistent);report={};transport=relay.RelayTransport(peer,report,fragment_carrier=True,arq=True)
        clock=[0.0]
        def monotonic():clock[0]+=.01;return clock[0]
        wire=uart_update.frame(1,'UPDATE_DATA','0,'+'A'*64)
        with mock.patch.object(arq.time,'monotonic',side_effect=monotonic):
            if persistent:
                with self.assertRaises(TimeoutError):transport.write(wire)
            else:self.assertEqual(transport.write(wire),len(wire))
        if not persistent:self.assertEqual(peer.forwarded,[wire])
        self.assertTrue(all(command.startswith((b'M995 P',b'M995 R')) or command==b'\n' for command in peer.writes))
        return report,peer
    def test_lost_packet_is_requested_and_retransmitted(self):
        report,_=self.run_fault('drop');self.assertEqual(report['transport_counts']['arq_retransmissions'],1)
    def test_lost_ack_recovered_without_duplicate_forward(self):
        report,_=self.run_fault('ack');self.assertEqual(report['transport_counts']['arq_ack_recovered'],1)
        self.assertNotIn('arq_retransmissions',report['transport_counts'])
    def test_truncated_line_is_resynchronized_and_packet_resent(self):self.run_fault('truncate')
    def test_packet_crc_rejection_is_recoverable(self):self.run_fault('crc')
    def test_short_host_write_is_not_a_transfer_abort(self):self.run_fault('short')
    def test_ram_crc_failure_restarts_only_unforwarded_frame(self):
        report,_=self.run_fault('ram');self.assertEqual(report['transport_counts']['arq_ram_frame_restarts'],1)
    def test_persistent_loss_is_bounded_not_infinite(self):
        _,peer=self.run_fault('drop',True);self.assertLessEqual(sum(x.startswith(b'M995 P') for x in peer.writes),7)
    def test_worst_case_ids_fit64_byte_native_packet(self):
        wire,_=arq.command('P',65535,65535,160,177,b'X'*16);self.assertEqual(len(wire),64)


if __name__=='__main__':unittest.main()
