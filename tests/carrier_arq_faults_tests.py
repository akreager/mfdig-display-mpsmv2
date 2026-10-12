from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import carrier_arq
import carrier_arq_faults
import motion_relay_update
import uart_update

class Tests(unittest.TestCase):
    def wire(self,id):return carrier_arq.command('Z',id,1,0,32,b'A'*16)[0]
    def test_each_fault_once_and_gap_has_valid_packet_crc(self):
        report={};faults=carrier_arq_faults.QualificationFaults(report)
        wire=self.wire(17);self.assertIsNone(faults.transmit(wire));self.assertEqual(faults.transmit(wire),wire)
        wire=self.wire(193);self.assertEqual(faults.transmit(wire),wire[:10]);self.assertEqual(faults.transmit(wire),wire)
        wire=self.wire(224);ahead=faults.transmit(wire);self.assertTrue(ahead.startswith(b'M995 Z225,'))
        body,checksum=ahead[5:-1].rsplit(b',',1);self.assertEqual(int(checksum,16),uart_update.crc16(body))
        wire=self.wire(513);bad=faults.transmit(wire);body,checksum=bad[5:-1].rsplit(b',',1)
        self.assertNotEqual(int(checksum,16),uart_update.crc16(body))
        self.assertTrue(faults.discard_reply(257,'CARRIER_ACK'));self.assertFalse(faults.discard_reply(257,'CARRIER_ACK'))
        self.assertEqual(faults.applied,{'drop','truncate','gap','crc','ack'})
    def test_no_real_forwarding_packet_can_be_injected(self):
        faults=carrier_arq_faults.QualificationFaults({})
        wire,_=carrier_arq.command('P',17,1,0,32,b'A'*16);self.assertEqual(faults.transmit(wire),wire)
        with self.assertRaises(ValueError):motion_relay_update.RelayTransport(object(),fragment_carrier=True,arq=True,validation_faults=faults)
    def test_lost_ack_at_packet_id_wrap_once(self):
        faults=carrier_arq_faults.QualificationFaults({},True)
        self.assertTrue(faults.discard_reply(65535,'CARRIER_ACK'))
        self.assertFalse(faults.discard_reply(65535,'CARRIER_ACK'))
        self.assertIn('ack_wrap',faults.planned)

if __name__=='__main__':unittest.main()
