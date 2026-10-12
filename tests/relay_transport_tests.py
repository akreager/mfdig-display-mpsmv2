"""Host-only relay tests: no serial module/device imported."""
from pathlib import Path
import sys
import unittest
import tempfile
import os
import json
import stat
from unittest import mock
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import motion_relay_update
import uart_update

class SerialMock:
    def __init__(self):self.writes=[];self.lines=[];self.short=False
    def write(self,data):self.writes.append(data);return len(data)-(1 if self.short else 0)
    def flush(self):pass
    def read_until(self,*args):return self.lines.pop(0) if self.lines else b''

class RelayTests(unittest.TestCase):
    def test_acknowledged_fragments_bound_packets_and_do_not_claim_flash_progress(self):
        class Port(SerialMock):
            def __init__(self):super().__init__();self.raw=bytearray();self.complete=None;self.lines=[b'ok\n']
            def write(self,data):
                assert data.startswith(b'M995 F') and len(data)<=64
                seq,offset,total,hexpart=data[6:-1].decode().split(',');seq,offset,total=map(int,(seq,offset,total));part=bytes.fromhex(hexpart)
                assert offset==len(self.raw) and 1<=len(part)<=16;self.raw.extend(part)
                self.lines.extend([uart_update.frame(seq,'CARRIER_ACK',f'1,{len(self.raw)},{total}'),b'ok\n'])
                if len(self.raw)==total:
                    self.complete=bytes(self.raw)+b'\n';self.lines.append(uart_update.frame(seq,'UPDATE_ACK','UPDATE_DATA,48'))
                return super().write(data)
        port=Port();report={};relay=motion_relay_update.RelayTransport(port,report,fragment_carrier=True)
        wire=uart_update.frame(65535,'UPDATE_DATA','0,'+'X'*64)
        self.assertEqual(relay.write(wire),len(wire));self.assertEqual(port.complete,wire)
        self.assertTrue(all(len(command)<=64 for command in port.writes));self.assertNotIn('acknowledged_bytes',report)
        self.assertEqual(uart_update.unframe(relay.read_until())[1:],('UPDATE_ACK','UPDATE_DATA,48'))
    def test_fragment_capability_not_inferred_from_old_diagnostic(self):
        self.assertFalse(motion_relay_update.carrier_status('1,0,0,0')['fragmented_carrier_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,3')['fragmented_carrier_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,1')['fragmented_carrier_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,3')['validation_carrier_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,7')['validation_carrier_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,7')['rx_evidence_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,15')['rx_evidence_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,15')['pma_volatile_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,31')['pma_volatile_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,31')['carrier_arq_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,95')['carrier_arq_supported'])
        self.assertFalse(motion_relay_update.carrier_status('2,0,0,0,95')['usb_uart_entry_supported'])
        self.assertTrue(motion_relay_update.carrier_status('2,0,0,0,223')['usb_uart_entry_supported'])
    def test_computer_entry_requires_actual_esp_ack(self):
        port=SerialMock();body=b'UI1|65534|UPDATE_ENTER_ACK|1,MPSMV2,1,UART'
        port.lines=[body+f'|{uart_update.crc16(body):04X}\n'.encode(),b'ok\n'];report={}
        motion_relay_update.usb_entry_ack(port,report);self.assertTrue(report['esp_usb_entry_acknowledged'])
        with self.assertRaises(RuntimeError):motion_relay_update.usb_entry_ack(SerialMock(),{},'wrong')
    def test_computer_entry_reassembles_ack_and_never_sends_commands(self):
        wire=uart_update.frame(65534,'UPDATE_ENTER_ACK','1,MPSMV2,1,UART')
        port=SerialMock();port.lines=[b'ok\n',wire[:9],wire[9:]];report={}
        motion_relay_update.usb_entry_ack(port,report)
        self.assertTrue(report['esp_usb_entry_acknowledged']);self.assertEqual(port.writes,[])
    def test_computer_entry_missing_bad_crc_wrong_sequence_or_refusal_fail_closed(self):
        valid=uart_update.frame(65534,'UPDATE_ENTER_ACK','1,MPSMV2,1,UART')
        bad=bytearray(valid);bad[8]^=1
        for lines in ([b'ok\n'],[bytes(bad)],[uart_update.frame(12,'UPDATE_ENTER_ACK','1,MPSMV2,1,UART')],[uart_update.frame(65534,'UPDATE_ERROR','UNSAFE')]):
            port=SerialMock();port.lines=list(lines);report={};clock=iter(range(100))
            with mock.patch.object(motion_relay_update.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaises(RuntimeError):motion_relay_update.usb_entry_ack(port,report)
            self.assertNotIn('esp_usb_entry_acknowledged',report);self.assertEqual(port.writes,[])
    def test_relay_release_requires_actual_crc_ack_and_native_completion(self):
        body=b'UI1|0|ACK|RELAY_OFF';wire=body+f'|{uart_update.crc16(body):04X}\n'.encode()
        port=SerialMock();port.lines=[b'ok\n',uart_update.frame(3,'ERROR','RELAY_EXIT,USB relay rejected'),wire[:6],wire[6:],b'ok\n'];report={}
        motion_relay_update.relay_off_ack(port,report)
        self.assertTrue(report['relay_off_acknowledged']);self.assertEqual(port.writes,[b'M995 B0\n'])
        for lines in ([b'ok\n'],[wire],[wire.replace(b'RELAY_OFF',b'RELAY_ON'),b'ok\n']):
            port=SerialMock();port.lines=list(lines);report={};clock=iter(range(100))
            with mock.patch.object(motion_relay_update.time,'monotonic',side_effect=lambda:next(clock)):
                with self.assertRaises(RuntimeError):motion_relay_update.relay_off_ack(port,report)
            self.assertFalse(report['relay_off_acknowledged']);self.assertEqual(port.writes,[b'M995 B0\n'])
        port=SerialMock();port.short=True
        with self.assertRaises(IOError):motion_relay_update.relay_off_ack(port,{})
        self.assertEqual(port.writes,[b'M995 B0\n'])
    def test_validation_never_sends_forwarding_carrier(self):
        class Port(SerialMock):
            def write(self,data):
                assert data.startswith(b'M995 V')
                seq,offset,total,hexpart=data[6:-1].decode().split(',');end=int(offset)+len(bytes.fromhex(hexpart))
                self.lines.extend([uart_update.frame(int(seq),'CARRIER_ACK',f'1,{end},{total}'),b'ok\n'])
                return super().write(data)
        port=Port();transport=motion_relay_update.RelayTransport(port,fragment_carrier=True,validate_only=True)
        transport.write(uart_update.frame(1,'UPDATE_DATA','0,AAAA'))
        self.assertTrue(all(command.startswith(b'M995 V') and len(command)<=64 for command in port.writes))
    def test_fragment_bad_receipt_never_replays(self):
        port=SerialMock();port.lines=[uart_update.frame(4,'CARRIER_ACK','1,999,999'),b'ok\n']
        relay=motion_relay_update.RelayTransport(port,fragment_carrier=True)
        with self.assertRaises(RuntimeError):relay.write(uart_update.frame(4,'UPDATE_HELLO','1'))
        self.assertEqual(len(port.writes),1)
    def test_fragment_timeout_keeps_bounded_metadata_not_native_contents(self):
        port=SerialMock();port.lines=[b'echo:Unknown command: private carrier bytes\n',b'UI1']
        report={};relay=motion_relay_update.RelayTransport(port,report,fragment_carrier=True,validate_only=True)
        clock=iter(range(100))
        with mock.patch.object(motion_relay_update.time,'monotonic',side_effect=lambda:next(clock)):
            with self.assertRaises(TimeoutError):relay.write(uart_update.frame(1,'UPDATE_HELLO','1'))
        self.assertEqual(len(port.writes),1)
        evidence=report['failed_fragment_response']
        self.assertEqual(evidence['incomplete_line_bytes'],3)
        self.assertEqual(evidence['other_native_lines'],1)
        self.assertFalse(evidence['ram_receipt_seen'] or evidence['native_ok_seen'])
        self.assertNotIn('private',repr(report))
    def test_carrier_diagnostic_is_readonly_and_bounded(self):
        wire=uart_update.frame(1,'CARRIER_FAULT','1,2,132,3').replace(b'|1|',b'|0|',1)
        body=wire.rsplit(b'|',1)[0];wire=body+f'|{uart_update.crc16(body):04X}\n'.encode()
        port=SerialMock();port.lines=[wire,b'ok\n'];result=motion_relay_update.native_carrier_status(port)
        self.assertEqual(port.writes,[b'M995 Q2\n']);self.assertEqual(result['first_failure'],'envelope');self.assertEqual(result['first_hex_characters'],132)
        self.assertEqual(motion_relay_update.carrier_status('1,0,0,0')['rejections'],0)
        for payload in ('','2,1,20,1','1,65536,20,1','1,1,385,1','1,0,20,1','1,1,20,9'):
            with self.assertRaises(ValueError):motion_relay_update.carrier_status(payload)
    def test_faultservice_ignores_exactly_one_transport_bit(self):
        self.assertTrue(motion_relay_update.guard_admission(0));self.assertFalse(motion_relay_update.guard_admission(8192));self.assertTrue(motion_relay_update.guard_admission(8192,True))
        for bit in [1,2,4,8,16,32,64,128,256,512,1024,2048,4096,16384]:
            self.assertFalse(motion_relay_update.guard_admission(bit,True));self.assertFalse(motion_relay_update.guard_admission(bit|8192,True))
    def test_guard_diagnostic_is_read_only_and_never_infers_safe(self):
        body=b'UI1|0|GUARD|1,8192,1,0,123,17,4.000,1';line=body+f'|{uart_update.crc16(body):04X}\n'.encode()
        port=SerialMock();port.lines=[line,b'ok\n'];row=motion_relay_update.native_guard_status(port)
        self.assertEqual(port.writes,[b'M995 Q0\n']);self.assertEqual(row['mask'],8192);self.assertEqual(row['first_fault']['celsius'],4)
        port=SerialMock();port.lines=[b'ok\n']
        with self.assertRaises(RuntimeError):motion_relay_update.native_guard_status(port)
    def test_cold_preflight_never_drains_active_hot_or_unknown_jobs(self):
        class Report(dict):
            def save(self):pass
        class Port(SerialMock):
            def __init__(self,sd='Not SD printing\nok\n',temp='ok T:20 /0 B:21 /0 @:0 B@:0\n',drain='ok\n'):super().__init__();self.sd=sd;self.temp=temp;self.drain=drain
            def reset_input_buffer(self):pass
            def write(self,data):
                self.lines.extend({'M27':self.sd,'M105':self.temp,'M400':self.drain}[data.decode().strip()].encode().splitlines(keepends=True));return super().write(data)
        for port in [Port(sd='SD printing byte1/100\nok\n'),Port(temp='ok T:20 /200 B:21 /0 @:0 B@:0\n'),Port(temp='ok temperature unavailable\n')]:
            with self.assertRaises(RuntimeError):motion_relay_update.cold_preflight(port,Report())
            self.assertNotIn(b'M400\n',port.writes)
        port=Port();report=Report();motion_relay_update.cold_preflight(port,report)
        self.assertEqual(port.writes,[b'M27\n',b'M105\n',b'M400\n',b'M27\n',b'M105\n']);self.assertIn('M105_after',report['cold_preflight'])
        with self.assertRaises(RuntimeError):motion_relay_update.cold_preflight(Port(drain='UI1 extrusion owner; command refused\nok\n'),Report())
    def test_explicit_gap_keeps32byte_carriers_and_never_batches_frames(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port,carrier_gap_ms=2)
        packet=uart_update.frame(10000,'UPDATE_DATA','X'*140)
        with mock.patch.object(motion_relay_update.time,'sleep') as sleep:
            relay.write(packet)
            self.assertTrue(all(call.args==(.002,) for call in sleep.call_args_list))
        self.assertTrue(all(len(part)<=32 for part in port.writes));self.assertEqual(b''.join(port.writes),b'M995 D'+packet[:-1].hex().upper().encode()+b'\n')
        with self.assertRaises(ValueError):motion_relay_update.RelayTransport(port,carrier_gap_ms=0)
    def test_progress_report_survives_without_finally_and_refuses_overwrite(self):
        with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR','/tmp/opencode')) as folder:
            path=Path(folder)/'progress.json';report=motion_relay_update.DurableReport(path,{'image_bytes':100000,'commit_acknowledged':False})
            report['acknowledged_bytes']=16416;report.save()
            self.assertEqual(json.loads(path.read_text())['acknowledged_bytes'],16416)
            self.assertFalse(json.loads(path.read_text())['commit_acknowledged'])
            self.assertEqual(stat.S_IMODE(path.stat().st_mode),0o600)
            report['last_carrier']={'seq':10,'verb':'UPDATE_DATA','bytes':220};report['error_type']='TimeoutError'
            self.assertEqual(json.loads(path.read_text())['error_type'],'TimeoutError')
            original=path.read_bytes()
            with self.assertRaises(FileExistsError):motion_relay_update.DurableReport(path,{})
            self.assertEqual(path.read_bytes(),original)
    def test_exact_hex_forwarding(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port)
        packet=uart_update.frame(5,'UPDATE_HELLO','1')
        self.assertEqual(relay.write(packet),len(packet))
        encoded=port.writes[0]
        self.assertTrue(encoded.startswith(b'M995 D'))
        self.assertEqual(bytes.fromhex(encoded[6:-1].decode())+b'\n',packet)
    def test_normal_motion_and_bad_crc_refused(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port)
        with self.assertRaises(ValueError):relay.write(uart_update.frame(1,'HOME','A'))
        bad=bytearray(uart_update.frame(1,'UPDATE_HELLO','1'));bad[5]^=1
        with self.assertRaises(ValueError):relay.write(bytes(bad))
        self.assertEqual(port.writes,[])
    def test_short_write_not_hidden(self):
        port=SerialMock();port.short=True;relay=motion_relay_update.RelayTransport(port)
        with self.assertRaises(IOError):relay.write(uart_update.frame(1,'UPDATE_HELLO','1'))
    def test_long_carrier_paced_without_changing_packet(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port)
        packet=uart_update.frame(2,'UPDATE_BEGIN','a'*125)
        with mock.patch.object(motion_relay_update.time,'sleep') as sleep:
            self.assertEqual(relay.write(packet),len(packet))
        self.assertTrue(all(len(part)<=32 for part in port.writes))
        self.assertEqual(b''.join(port.writes),b'M995 D'+packet[:-1].hex().upper().encode()+b'\n')
        self.assertEqual(sleep.call_count,len(port.writes)-1)
        sleep.assert_called_with(.005)
    def test_paced_short_write_stops_without_retry(self):
        port=SerialMock();port.short=True;relay=motion_relay_update.RelayTransport(port)
        with mock.patch.object(motion_relay_update.time,'sleep') as sleep:
            with self.assertRaises(IOError):relay.write(uart_update.frame(2,'UPDATE_BEGIN','a'*125))
        self.assertEqual(len(port.writes),1);sleep.assert_not_called()
    def test_ordinary_ok_not_an_esp_ack(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port)
        packet=uart_update.frame(1,'UPDATE_ACK','UPDATE_BEGIN,0')
        port.lines=[b'ok\n',b'echo:busy\n',packet]
        self.assertEqual(relay.read_until(),packet)
    def test_partial_usb_response_is_reassembled(self):
        port=SerialMock();report={};relay=motion_relay_update.RelayTransport(port,report)
        packet=uart_update.frame(1,'UPDATE_ACK','UPDATE_BEGIN,0')
        port.lines=[b'ok\n',packet[:7],packet[7:]]
        self.assertEqual(relay.read_until(),packet)
        self.assertEqual(report['transport_counts']['partial_reads'],1)
        self.assertEqual(report['recent_response_metadata'],[{'seq':1,'verb':'UPDATE_ACK'}])
    def test_native_error_not_discarded_or_echoed(self):
        port=SerialMock();relay=motion_relay_update.RelayTransport(port)
        port.lines=[b'Error: secret carrier text\n']
        with self.assertRaisesRegex(RuntimeError,'native USB command error') as error:relay.read_until()
        self.assertNotIn('secret',str(error.exception))
    def test_wait_for_local_entry_sends_only_hello(self):
        class Transport:
            def __init__(self):
                self.writes=[]
                self.lines=[uart_update.frame(1,'UPDATE_ERROR','LOCAL_REQUIRED'),
                            uart_update.frame(1,'UPDATE_HELLO','1,MPSMV2,1,'+'a'*32+',48')]
            def write(self,p):self.writes.append(p);return len(p)
            def flush(self):pass
            def read_until(self,*args):return self.lines.pop(0)
        port=Transport();report={}
        uploader=motion_relay_update.ObservedUploader(port,report,wait_local=5)
        reply=uploader.exchange('UPDATE_HELLO','1','UPDATE_HELLO')
        self.assertTrue(reply.startswith('1,MPSMV2,1,'))
        self.assertEqual(report['local_entry_not_ready_count'],1)
        self.assertTrue(report['esp_hello_verified'])
        self.assertEqual(port.writes,[uart_update.frame(1,'UPDATE_HELLO','1')])
if __name__=='__main__':unittest.main()
