"""Deterministic faults for read-only Z qualification only, never image traffic."""
import uart_update

class QualificationFaults:
    def __init__(self,report,include_wrap=False):
        self.report=report;self.applied=set();self.include_wrap=include_wrap
        self.planned={'drop','truncate','gap','crc','ack'}|({'ack_wrap'} if include_wrap else set())
    def record(self,name,packet):
        self.applied.add(name);self.report.setdefault('injected_faults',[]).append({'kind':name,'packet_id':packet})
    def transmit(self,wire):
        if not wire.startswith(b'M995 Z') or wire==b'M995 Z0\n':return wire
        packet=int(wire[6:].split(b',',1)[0])
        if packet==17 and 'drop' not in self.applied:self.record('drop',packet);return None
        if packet==193 and 'truncate' not in self.applied:self.record('truncate',packet);return wire[:10]
        if packet==224 and 'gap' not in self.applied:
            self.record('gap',packet);body=wire[5:].rsplit(b',',1)[0]
            body=b'Z225,'+body.split(b',',1)[1]
            return b'M995 '+body+f',{uart_update.crc16(body):04X}\n'.encode()
        if packet==513 and 'crc' not in self.applied:
            self.record('crc',packet);return wire[:-2]+(b'0' if wire[-2:]!=b'0\n' else b'1')+b'\n'
        return wire
    def discard_reply(self,packet,verb):
        if packet==257 and verb=='CARRIER_ACK' and 'ack' not in self.applied:self.record('ack',packet);return True
        if self.include_wrap and packet==65535 and verb=='CARRIER_ACK' and 'ack_wrap' not in self.applied:self.record('ack_wrap',packet);return True
        return False
