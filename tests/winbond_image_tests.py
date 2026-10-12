from pathlib import Path
import hashlib
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import compose_winbond_image
from update_tests import fixture

class WinbondImageTests(unittest.TestCase):
    def test_two_reads_required_and_no_touch_to_tail(self):
        base=bytes([0xa5])*0x400000;digest=hashlib.sha256(base).hexdigest()
        # Fixture deliberately lacks a production marker: refusal is required.
        with self.assertRaisesRegex(ValueError,'marker'):compose_winbond_image.compose(base,base,fixture(),digest)
        with self.assertRaisesRegex(ValueError,'differ'):compose_winbond_image.compose(base,b'X'+base[1:],fixture(),digest)
        with self.assertRaisesRegex(ValueError,'4 MiB'):compose_winbond_image.compose(base,base[:-1],fixture(),digest)
        with self.assertRaisesRegex(ValueError,'hash'):compose_winbond_image.compose(base,base,fixture(),'0'*64)
    def test_real_validated_ui_overlay(self):
        image=Path(__file__).resolve().parents[1]/'.pio/build/display_v2/firmware.bin'
        if not image.exists():self.skipTest('no display build present')
        app=image.read_bytes();base=bytes([0xa5])*0x400000
        result,report=compose_winbond_image.compose(base,base,app,hashlib.sha256(base).hexdigest())
        self.assertEqual(result[:len(app)],app)
        self.assertEqual(result[len(app):],base[len(app):])
        self.assertEqual(result[0x100000:],base[0x100000:])
        self.assertFalse(report['hardware_accessed']);self.assertFalse(report['programmed'])
if __name__=='__main__':unittest.main()
