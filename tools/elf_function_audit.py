"""Bound Xtensa instruction audits by ELF symbol size, never adjacent literal data."""
import re

def bounded_function(disassembly,label,address,size):
    if size<=0:raise ValueError('Missing/nonpositive function symbol size')
    marker='<'+label+'>:'
    start=disassembly.find(marker)
    if start<0:raise ValueError('Function label absent from disassembly')
    newline=disassembly.find('\n',start)
    lines=[disassembly[start:newline]];instructions=0;end=address+size
    for row in disassembly[newline+1:].splitlines():
        match=re.match(r'^([0-9a-f]+):\s+([0-9a-f]+)\s+',row)
        if not match:break
        at=int(match[1],16)
        if at>=end:break
        if at<address:raise ValueError('Disassembly predates function symbol')
        if at+len(match[2])//2<=end:lines.append(row);instructions+=1
    if not instructions:raise ValueError('No complete instructions in symbol bounds')
    return '\n'.join(lines)

def require_no_calls(body):
    if re.search(r'\b(?:call(?:0|4|8|12)|callx(?:0|4|8|12))\s',body):
        raise ValueError('ISR unexpectedly calls another routine')
