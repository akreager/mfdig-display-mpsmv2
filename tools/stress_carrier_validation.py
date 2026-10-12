#!/usr/bin/env python3
"""Bounded no-image native USB transport qualification using read-only M995 V.

Never enters the relay, forwards UART, arms ESP maintenance, writes flash,
resets, actuates, or retries a fragment. Requires actual native capability/gates.
"""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import time
from datetime import datetime,timezone
import motion_relay_update as relay
import uart_update
import usb_rx_evidence
import carrier_arq_faults


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port',required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--frames',type=int,default=2048)
    parser.add_argument('--seconds',type=int,default=180)
    parser.add_argument('--operator')
    parser.add_argument('--execute',action='store_true')
    parser.add_argument('--usb-evidence',action='store_true',help='require actual Q3 counters/hashes before/after, including one explicit newline resynchronization on synthetic-only failure')
    parser.add_argument('--carrier-arq',action='store_true',help='ordered CRC-protected packets, ACK/NACK/cursor recovery and bounded duplicate-safe retransmission; requires actual capability')
    parser.add_argument('--inject-faults',action='store_true',help='synthetic Z-only qualification: drop/truncate/gap/bad CRC/missing ACK; cannot be used for firmware transfer')
    parser.add_argument('--inject-wrap-ack',action='store_true',help='also drop ACK65535 to qualify packet-ID wrap; requires full-sized injected synthetic workload')
    args=parser.parse_args()
    if args.inject_faults and not(args.carrier_arq and args.usb_evidence):parser.error('fault injection requires read-only ARQ and actual USB evidence')
    if args.inject_wrap_ack and not(args.inject_faults and args.frames>=12000):parser.error('wrap ACK injection requires at least12000 synthetic frames and fault injection')
    if not args.port.startswith('/dev/serial/by-id/') or not 1<=args.frames<=16384 or not 1<=args.seconds<=600:parser.error('explicit port and bounded test required')
    if not args.execute:print('Offline: native validation only, no relay/UART/flash/actuators.');return
    if not args.operator:parser.error('explicit operator required')
    if args.output.exists():parser.error('preserve existing report')
    import serial
    port=serial.Serial(port=None,baudrate=115200,timeout=.1,write_timeout=2,exclusive=True);port.dtr=True;port.rts=False;port.port=args.port
    report={'operation':'bounded read-only native carrier validation stress','operator':args.operator,'port':args.port,'started_utc':datetime.now(timezone.utc).isoformat(),'requested_frames':args.frames,'validated_frames':0,'completed':False,'relay_uart_flash_reset_or_actuators_requested':False}
    window=None;transport=None
    def save():
        temporary=args.output.with_name(args.output.name+'.tmp')
        with os.fdopen(os.open(temporary,os.O_WRONLY|os.O_CREAT|os.O_TRUNC,0o600),'w') as out:json.dump(report,out,indent=2);out.flush();os.fsync(out.fileno())
        os.replace(temporary,args.output)
    try:
        save();port.open();port.reset_input_buffer();report['guard_before']=relay.native_guard_status(port);report['capability']=relay.native_carrier_status(port);save()
        if report['guard_before']['mask']:raise RuntimeError('guard not clear; no override')
        if not report['capability']['validation_carrier_supported']:raise RuntimeError('native read-only validation capability absent')
        if args.carrier_arq and not report['capability']['carrier_arq_supported']:raise RuntimeError('actual fault-tolerant carrier capability absent')
        if args.usb_evidence:
            if not report['capability']['rx_evidence_supported']:raise RuntimeError('actual Q3 trace capability absent')
            report['usb_before']=usb_rx_evidence.snapshot(port,report['capability']['hal_receive_ownership_supported']);window=usb_rx_evidence.Window(report['usb_before']);save()
        report['carrier_arq_requested']=args.carrier_arq
        faults=carrier_arq_faults.QualificationFaults(report,args.inject_wrap_ack) if args.inject_faults else None
        transport=relay.RelayTransport(port,report,fragment_carrier=True,validate_only=True,write_observer=window.sent if window else None,arq=args.carrier_arq,validation_faults=faults);start=time.monotonic()
        for index in range(args.frames):
            if time.monotonic()-start>=args.seconds:report['stopped_reason']='bounded deadline';break
            sample=hashlib.sha256(str(index).encode()).digest()+b'0123456789ABCDEF'
            payload=f'{index*48},'+base64.b64encode(sample).decode()
            # Mix long maximum-size metadata-like packets and actual DATA sizes.
            if index%16==0:payload='X'*140
            frame=uart_update.frame(1+index%65535,'UPDATE_DATA',payload)
            transport.write(frame);report['validated_frames']=index+1
            if (index+1)%256==0:save()
        report['elapsed_seconds']=round(time.monotonic()-start,3)
        if window:
            window.sent(b'M995 Q3\n');report['usb_after']=usb_rx_evidence.snapshot(port,report['capability']['hal_receive_ownership_supported'])
            report['usb_window']=window.compare(report['usb_after'])
            if not report['usb_window']['internal_stages_consistent'] or (not args.carrier_arq and not report['usb_window']['consistent']):raise RuntimeError('USB receive/dequeue/parser trace differs; qualification failed')
            report['wire_loss_tolerated_by_arq']=bool(args.carrier_arq and not report['usb_window']['consistent'])
        report['guard_after']=relay.native_guard_status(port);report['carrier_after']=relay.native_carrier_status(port);report['completed']=report['validated_frames']==args.frames
        if faults:
            if faults.applied!=faults.planned:
                report['completed']=False
                raise RuntimeError('not all planned qualification faults were exercised')
            report['all_injected_faults_recovered']=report['completed']
    except Exception as error:
        report['error_type']=type(error).__name__;report['error']=str(error);save()
        if window and port.is_open and 'usb_after' not in report:
            try:
                # Only V synthetic commands were sent: terminate any incomplete
                # native line once, never replay it or forward UART/image data.
                report['newline_resynchronization_requested']=True;save()
                if port.write(b'\n')!=1:raise IOError('short newline; no retry')
                window.sent(b'\n');port.flush()
                size=0;deadline=time.monotonic()+1
                while time.monotonic()<deadline:
                    size+=len(port.read_until(b'\n',512))
                    if size>4096:raise RuntimeError('bounded resync stream exceeded')
                report['resynchronization_response_bytes']=size
                window.sent(b'M995 Q3\n');report['usb_after_failure']=usb_rx_evidence.snapshot(port,report['capability']['hal_receive_ownership_supported'])
                report['usb_window']=window.compare(report['usb_after_failure'])
                report['guard_after_failure']=relay.native_guard_status(port)
                report['carrier_after_failure']=relay.native_carrier_status(port)
            except Exception as evidence_error:report['evidence_capture_error']=str(evidence_error)
        raise
    finally:
        if port.is_open:port.close()
        report['finished_utc']=datetime.now(timezone.utc).isoformat()
        save()
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
