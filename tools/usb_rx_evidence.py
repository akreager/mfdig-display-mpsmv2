"""Versioned read-only native Q3 counters; no credentials or packet bytes logged."""
import re
import time
import uart_update


def fnv(data, seed=2166136261):
    for byte in data:seed=((seed^byte)*16777619)&0xffffffff
    return seed


def decode(verb, payload):
    layouts={
        'USB_RX':('initializations','packets','received_bytes','dequeued_bytes','violations','received_hash','dequeued_hash'),
        'USB_RX_LAST':('last_size','last_offset','before_read','before_write','before_length','queue_read','queue_write','queue_length','pending','last_hash'),
        'USB_PARSE':('bytes','hash','lines','current_size','input_state'),
        'USB_HAL_RX':('packets','bytes','zero_packets','retirement_mismatches','first_before','first_after','last_before','last_after','last_ep_register','last_used')}
    names=layouts[verb];fields=payload.split(',')
    if fields[0:1]!=['1'] or len(fields)!=len(names)+1:raise ValueError('unsupported USB evidence schema')
    result={}
    for name,value in zip(names,fields[1:]):
        hashed=name.endswith('hash')
        if not re.fullmatch('[0-9A-F]{8}' if hashed else '[0-9]{1,10}',value):raise ValueError('invalid bounded USB evidence field')
        number=int(value,16 if hashed else 10)
        if number>0xffffffff:raise ValueError('USB evidence outside counter bounds')
        result[name]=number
    return result


def snapshot(port,require_hal=False):
    command=b'M995 Q3\n'
    if port.write(command)!=len(command):raise IOError('short Q3 query; no retry')
    port.flush();deadline=time.monotonic()+4;received=0;parts={};buffer=bytearray()
    while time.monotonic()<deadline:
        fragment=port.read_until(b'\n',512);received+=len(fragment);buffer.extend(fragment)
        if received>4096:raise RuntimeError('bounded Q3 response exceeded')
        if b'\n' not in buffer:continue
        end=buffer.index(b'\n')+1;line=bytes(buffer[:end]);del buffer[:end]
        if line.startswith(b'UI1|'):
            seq,verb,payload=uart_update.unframe(line)
            if seq!=0 or verb not in ('USB_RX','USB_RX_LAST','USB_PARSE','USB_HAL_RX'):raise RuntimeError('unexpected Q3 evidence reply')
            if verb in parts:raise RuntimeError('duplicate Q3 evidence section')
            parts[verb]=decode(verb,payload)
        elif line.strip()==b'ok':
            if not all(name in parts for name in ('USB_RX','USB_RX_LAST','USB_PARSE')) or (require_hal and 'USB_HAL_RX' not in parts):raise RuntimeError('required actual USB evidence absent')
            result={'rx':parts['USB_RX'],'last':parts['USB_RX_LAST'],'parser':parts['USB_PARSE']}
            if 'USB_HAL_RX' in parts:result['hal']=parts['USB_HAL_RX']
            return result
        elif line.startswith(b'Error:'):raise RuntimeError('native Q3 refused')
    raise TimeoutError('Q3 unacknowledged; no retry or reset')


class Window:
    def __init__(self, before):
        self.before=before;self.bytes=0
        self.hashes=[before['rx']['received_hash'],before['rx']['dequeued_hash'],before['parser']['hash']]
    def sent(self, command):
        self.bytes+=len(command);self.hashes=[fnv(command,seed) for seed in self.hashes]
    def compare(self, after):
        old=self.before;rx=after['rx'];parser=after['parser']
        result={'host_expected_bytes':self.bytes,
            'rx_bytes':(rx['received_bytes']-old['rx']['received_bytes'])&0xffffffff,
            'dequeued_bytes':(rx['dequeued_bytes']-old['rx']['dequeued_bytes'])&0xffffffff,
            'parser_bytes':(parser['bytes']-old['parser']['bytes'])&0xffffffff,
            'rx_hash_matches':rx['received_hash']==self.hashes[0],
            'dequeued_hash_matches':rx['dequeued_hash']==self.hashes[1],
            'parser_hash_matches':parser['hash']==self.hashes[2],
            'initializations_unchanged':rx['initializations']==old['rx']['initializations'],
            'new_violations':(rx['violations']-old['rx']['violations'])&0xffffffff}
        result['consistent']=(all(result[name]==self.bytes for name in ('rx_bytes','dequeued_bytes','parser_bytes'))
            and all(result[name] for name in ('rx_hash_matches','dequeued_hash_matches','parser_hash_matches','initializations_unchanged'))
            and result['new_violations']==0)
        result['internal_stages_consistent']=(result['rx_bytes']==result['dequeued_bytes']==result['parser_bytes']
            and rx['received_hash']==rx['dequeued_hash']==parser['hash']
            and old['rx']['received_hash']==old['rx']['dequeued_hash']==old['parser']['hash']
            and result['initializations_unchanged'] and result['new_violations']==0)
        if 'hal' in old:
            result['hal_bytes']=(after['hal']['bytes']-old['hal']['bytes'])&0xffffffff
            result['hal_zero_packets']=(after['hal']['zero_packets']-old['hal']['zero_packets'])&0xffffffff
            result['hal_retirement_changes']=(after['hal']['retirement_mismatches']-old['hal']['retirement_mismatches'])&0xffffffff
            result['consistent']=result['consistent'] and result['hal_bytes']==self.bytes
        return result
