#!/usr/bin/env python3
"""Offline importer tests. No printer, network, mounted SD or flash operations."""
import base64
import binascii
import importlib.util
import io
from pathlib import Path
import struct
import unittest
import zipfile
import zlib

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('prepare_print',ROOT/'tools/prepare_print.py')
tool=importlib.util.module_from_spec(spec);spec.loader.exec_module(tool)
def png():
    def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',binascii.crc32(kind+data)&0xffffffff)
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',2,2,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b'\0'+b'\0\0\0\xff\xff\xff'+b'\0'+b'\xff\xff\xff\0\0\0'))+chunk(b'IEND',b'')
def archive(entries):
    out=io.BytesIO()
    with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED) as file:
        for name,data in entries:file.writestr(name,data)
    return out.getvalue()
class Importer(unittest.TestCase):
    def test_plain_orca_thumbnail(self):
        image=base64.b64encode(png()).decode()
        code=f'; estimated printing time (normal mode) = 1h 2m 3s\n; filament_type = PETG\n; thumbnail begin 2x2 {len(image)}\n; {image}\n; thumbnail end\nG28\nG1 X10\n'
        out,report=tool.prepare(code.encode(),'part.gcode')
        self.assertIn(b'; UI1_TIME 3723\n',out);self.assertTrue(report['preview_32x32']);self.assertFalse(report['hardware_accessed']);self.assertFalse(report['printer_settings_injected'])
        self.assertEqual(out.count(b'; UI1_PREVIEW32 '),4);self.assertIn(b'G28\nG1 X10\n',out);self.assertNotIn(b'M203',out)
        bits=tool.png_bits(png());self.assertEqual(len(bits),128);self.assertEqual(bits[0],255);self.assertEqual(bits[2],0);self.assertEqual(bits[-1],255)
    def test_sliced_3mf(self):
        data=archive([('Metadata/plate_1.gcode',b'; TIME:600\nG28\n'),('Metadata/plate_1.png',png())])
        out,report=tool.prepare(data,'part.gcode.3mf');self.assertIn(b'; UI1_TIME 600',out);self.assertTrue(report['preview_32x32']);self.assertFalse(report['slicing_performed'])
    def test_multi_plate_explicit(self):
        data=archive([('plate_1.gcode',b'G28\n'),('plate_2.gcode',b'G1 X20\n')])
        with self.assertRaises(ValueError):tool.prepare(data,'part.gcode.3mf')
        out,_=tool.prepare(data,'part.gcode.3mf',2);self.assertIn(b'G1 X20',out);self.assertNotIn(b'G28',out)
    def test_projects_and_unsafe_archives(self):
        for entries in [[('3D/model.model',b'<model/>')],[('../plate_1.gcode',b'G28')],[('C:/plate_1.gcode',b'G28')]]:
            with self.assertRaises(ValueError):tool.prepare(archive(entries),'part.3mf')
    def test_binary_and_bambu(self):
        for code in [b'',b'G28\0',b'; comment only',b'M620 S0\nG28',b'N1 M1002 A1\nG28']:
            with self.assertRaises(ValueError):tool.prepare(code,'part.gcode')
    def test_bad_thumbnail_no_fake_preview(self):
        data=bytearray(png());data[-1]^=1
        with self.assertRaises(ValueError):tool.png_bits(data)
        out,report=tool.prepare(archive([('plate_1.gcode',b'G28\n'),('plate_1.png',data)]),'part.gcode.3mf')
        self.assertFalse(report['preview_32x32']);self.assertNotIn(b'UI1_PREVIEW32',out);self.assertTrue(report['warnings'])
    def test_replaces_only_own_comments(self):
        out,_=tool.prepare(b'; UI1_TIME 999\n; TIME:120\nM221 S95\nG28\n','part.gcode')
        self.assertEqual(out.count(b'UI1_TIME'),1);self.assertIn(b'UI1_TIME 120',out);self.assertIn(b'M221 S95\nG28',out)
    def test_duration_bounds(self):
        self.assertEqual(tool.duration('1.5h'),5400);self.assertIsNone(tool.duration('nan'));self.assertIsNone(tool.duration('1h broken'));self.assertIsNone(tool.duration('9999999999'))
if __name__=='__main__':unittest.main()
