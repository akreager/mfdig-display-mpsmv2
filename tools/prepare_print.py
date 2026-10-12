#!/usr/bin/env python3
"""HOST ONLY: convert already-sliced G-code/Orca .gcode.3mf for bounded native preview.
No network, slicing, printer, mounted-SD provisioning, firmware activation or G-code
settings injection. Output is a NEW user-selected workspace file; never overwrite.
"""
import argparse
import base64
import binascii
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import re
import struct
import zipfile
import zlib

MAX_INPUT=32*1024*1024
MAX_EXPANDED=64*1024*1024
MAX_PREVIEW=512*1024

def duration(text):
    if not text:return None
    text=text.strip()
    if re.fullmatch(r'\d+(?:\.\d+)?',text):value=float(text)
    else:
        parts=list(re.finditer(r'(\d+(?:\.\d+)?)\s*([dhms])',text,re.I))
        if not parts or re.sub(r'(\d+(?:\.\d+)?)\s*[dhms]','',text,flags=re.I).strip():return None
        value=sum(float(m[1])*{'d':86400,'h':3600,'m':60,'s':1}[m[2].lower()] for m in parts)
    return int(value+.999999) if 0<value<=31536000 else None

def png_bits(data):
    """Bounded, CRC-checked noninterlaced 8-bit PNG -> 32x32 monochrome. Host RAM only."""
    if len(data)>MAX_PREVIEW or data[:8]!=b'\x89PNG\r\n\x1a\n':raise ValueError('Unsupported preview signature/size')
    at=8;header=None;packed=bytearray();palette=None;alpha=None;ended=False
    while at<len(data):
        if at+12>len(data):raise ValueError('Truncated PNG')
        size,kind=struct.unpack_from('>I4s',data,at);end=at+12+size
        if end>len(data):raise ValueError('Truncated PNG chunk')
        payload=data[at+8:at+8+size]
        if binascii.crc32(kind+payload)&0xffffffff!=struct.unpack_from('>I',data,end-4)[0]:raise ValueError('PNG CRC')
        if kind==b'IHDR':
            if header is not None or at!=8 or size!=13:raise ValueError('PNG IHDR')
            header=struct.unpack('>IIBBBBB',payload)
        elif kind==b'IDAT':packed.extend(payload)
        elif kind==b'PLTE':palette=payload
        elif kind==b'tRNS':alpha=payload
        elif kind==b'IEND':
            if size or end!=len(data):raise ValueError('PNG trailing data')
            ended=True;break
        elif 65<=kind[0]<=90:raise ValueError('Unsupported critical PNG chunk')
        at=end
    if not header or not ended:raise ValueError('Incomplete PNG')
    w,h,depth,kind,compression,filtering,interlace=header
    channels={0:1,2:3,3:1,4:2,6:4}.get(kind)
    if not channels or depth!=8 or not 0<w<=2048 or not 0<h<=2048 or compression or filtering or interlace:raise ValueError('Unsupported PNG format/dimensions')
    if kind==3 and (not palette or len(palette)%3 or len(palette)>768):raise ValueError('PNG palette')
    stride=w*channels;expected=(stride+1)*h
    decoder=zlib.decompressobj();raw=decoder.decompress(bytes(packed),expected+1)
    if len(raw)!=expected or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:raise ValueError('PNG deflate bounds')
    bits=bytearray(128);previous=bytearray(stride);output_row=0
    for y in range(h):
        mode=raw[y*(stride+1)];row=bytearray(raw[y*(stride+1)+1:(y+1)*(stride+1)])
        if mode>4:raise ValueError('PNG filter')
        for x in range(stride):
            a=row[x-channels] if x>=channels else 0;b=previous[x];c=previous[x-channels] if x>=channels else 0
            if mode==1:predict=a
            elif mode==2:predict=b
            elif mode==3:predict=(a+b)//2
            elif mode==4:
                p=a+b-c;da,db,dc=abs(p-a),abs(p-b),abs(p-c);predict=a if da<=db and da<=dc else b if db<=dc else c
            else:predict=0
            row[x]=(row[x]+predict)&255
        while output_row<32 and output_row*h//32==y:
            for xx in range(32):
                p=(xx*w//32)*channels;opacity=255
                if kind in (0,4):
                    r=g=b=row[p];opacity=row[p+1] if kind==4 else 255
                    if kind==0 and alpha and len(alpha)==2 and row[p]==int.from_bytes(alpha,'big'):opacity=0
                elif kind==3:
                    index=row[p]
                    if index*3+3>len(palette):raise ValueError('PNG palette index')
                    r,g,b=palette[index*3:index*3+3];opacity=alpha[index] if alpha and index<len(alpha) else 255
                else:
                    r,g,b=row[p:p+3];opacity=row[p+3] if kind==6 else 255
                    if kind==2 and alpha and len(alpha)==6 and (r,g,b)==struct.unpack('>HHH',alpha):opacity=0
                r=(r*opacity+255*(255-opacity))//255;g=(g*opacity+255*(255-opacity))//255;b=(b*opacity+255*(255-opacity))//255
                if 299*r+587*g+114*b<200000:
                    bit=output_row*32+xx;bits[bit//8]|=0x80>>(bit%8)
            output_row+=1
        previous=row
    return bytes(bits)

def select_input(data,name,plate=None):
    preview=None
    if not name.lower().endswith('.3mf'):return data,preview,name
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        entries=archive.infolist();names=set();expanded=0
        if len(entries)>256:raise ValueError('Archive entry bound')
        for entry in entries:
            path=PurePosixPath(entry.filename)
            if not entry.filename or '\0' in entry.filename or '\\' in entry.filename or path.is_absolute() or '..' in path.parts or ':' in entry.filename or entry.filename in names:raise ValueError('Unsafe/duplicate archive path')
            names.add(entry.filename);expanded+=entry.file_size
            if entry.flag_bits&1 or entry.compress_type not in (0,8) or entry.file_size>=0xffffffff or entry.compress_size>=0xffffffff or expanded>MAX_EXPANDED:raise ValueError('Archive compression/expansion bound')
        plates=[e for e in entries if re.search(r'\.(gcode|gco|gc|g)$',e.filename,re.I)]
        if not plates:raise ValueError('Unsliced 3MF: slice for Marlin/MPSM first')
        if plate is None and len(plates)!=1:raise ValueError('Choose --plate (1-based): '+', '.join(e.filename for e in plates))
        index=0 if plate is None else plate-1
        if not 0<=index<len(plates):raise ValueError('Plate index')
        selected=plates[index]
        if selected.file_size>MAX_INPUT:raise ValueError('G-code member bound')
        with archive.open(selected) as stream:code=stream.read(MAX_INPUT+1)
        if len(code)!=selected.file_size or len(code)>MAX_INPUT:raise ValueError('G-code size/CRC')
        base=selected.filename.rsplit('.',1)[0];picture=next((e for e in entries if e.filename==base+'.png'),None)
        if picture is None:
            number=re.search(r'plate[_-]?(\d+)',selected.filename,re.I)
            if number:picture=next((e for e in entries if re.search(r'plate[_-]?'+number[1]+r'(?:\D|$)',e.filename,re.I) and e.filename.lower().endswith('.png')),None)
        if picture and picture.file_size<=MAX_PREVIEW:
            with archive.open(picture) as stream:preview=stream.read(MAX_PREVIEW+1)
        return code,preview,PurePosixPath(selected.filename).name

def prepare(data,name,plate=None):
    if len(data)>MAX_INPUT:raise ValueError('Input size bound')
    code,picture,source=select_input(data,name,plate)
    text=code.decode('utf-8-sig')
    if '\0' in text or not re.search(r'^\s*(?:N\d+\s+)?[GMT]\d+',text,re.M):raise ValueError('No executable text G-code; slicing is not performed')
    if re.search(r'^\s*(?:N\d+\s+)?M(?:620|621|622|623|1002|1003)(?=[ \t;]|$)',text,re.M):raise ValueError('Bambu-specific commands; re-slice for MPSM/Marlin')
    time=re.search(r';\s*estimated printing time\s*\(normal mode\)\s*=\s*([^\r\n]+)',text,re.I) or re.search(r';\s*(?:estimated printing time.*?=|TIME:)\s*([^\r\n]+)',text,re.I)
    seconds=duration(time[1] if time else None)
    material=re.search(r';\s*filament_type\s*=\s*([^\r\n]+)',text,re.I)
    material=''.join(c for c in (material[1].split(';')[0].strip() if material else '') if 32<=ord(c)<=126)[:7]
    thumbnail=re.search(r';\s*thumbnail(?:_PNG)? begin\s+\d+x\d+\s+\d+\s*\r?\n(.*?);\s*thumbnail(?:_PNG)? end',text,re.I|re.S)
    warnings=[];bits=None
    if thumbnail:
        payload=re.sub(r'^\s*;\s?','',thumbnail[1],flags=re.M);payload=re.sub(r'\s','',payload)
        if len(payload)<=MAX_PREVIEW*4//3+4:
            try:picture=base64.b64decode(payload,validate=True)
            except (ValueError,binascii.Error):warnings.append('Invalid embedded thumbnail')
    if picture:
        try:bits=png_bits(picture)
        except (ValueError,zlib.error) as exc:warnings.append('Preview unavailable: '+str(exc))
    # Replace only our COMMENT namespace; executable commands/settings stay intact.
    text=re.sub(r'^\s*;\s*UI1_[^\r\n]*(?:\r?\n|$)','',text,flags=re.M)
    header=['; UI1_NATIVE_METADATA_V1']
    if seconds:header.append('; UI1_TIME '+str(seconds))
    if material:header.append('; UI1_MATERIAL '+material)
    if bits:
        header.extend('; UI1_PREVIEW32 '+str(i)+':'+bits[i*32:(i+1)*32].hex().upper() for i in range(4))
        header.append('; UI1_PREVIEW_CRC '+f'{binascii.crc32(bits)&0xffffffff:08X}')
    output=('\n'.join(header)+'\n'+text).encode('utf-8')
    return output,{'kind':'HOST ONLY already-sliced print preparation','source':source,'estimated_seconds':seconds,'material':material,'preview_32x32':bits is not None,'warnings':warnings,'bytes':len(output),'sha256':hashlib.sha256(output).hexdigest(),'hardware_accessed':False,'slicing_performed':False,'printer_settings_injected':False}

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('input',type=Path);parser.add_argument('--output',required=True,type=Path);parser.add_argument('--plate',type=int);args=parser.parse_args()
    if args.output.suffix.lower() not in ('.gcode','.gco','.gc','.g'):raise ValueError('Output must be a G-code file, never UPDATE.BIN or a boot-active name')
    if args.input.stat().st_size>MAX_INPUT:raise ValueError('Input size bound')
    with args.input.open('rb') as stream:data=stream.read(MAX_INPUT+1)
    output,report=prepare(data,args.input.name,args.plate)
    with args.output.open('xb') as target:target.write(output)
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
