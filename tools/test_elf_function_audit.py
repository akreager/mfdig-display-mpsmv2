"""Host-only regression: literal-pool call opcodes are not ISR instructions."""
import unittest
from elf_function_audit import bounded_function,require_no_calls

class FunctionBounds(unittest.TestCase):
    def test_adjacent_literal_pool_not_scanned_as_code(self):
        text='40100000 <irq>:\n40100000: 0020c0 memw\n40100003: f00d ret.n\n40100005: 402245 call0 401404e4\n\n'
        body=bounded_function(text,'irq',0x40100000,5)
        self.assertNotIn('call0',body);require_no_calls(body)
    def test_real_direct_or_indirect_call_is_rejected(self):
        for opcode in ('call0','call4','call8','call12','callx0','callx4','callx8','callx12'):
            text=f'40100000 <irq>:\n40100000: 000045 {opcode} a0\n40100003: f00d ret.n\n'
            with self.assertRaises(ValueError):require_no_calls(bounded_function(text,'irq',0x40100000,5))
    def test_partial_trailing_decoding_outside_symbol_is_excluded(self):
        text='40100000 <irq>:\n40100000: 0020c0 memw\n40100003: 0000f0 callx0 a0\n'
        self.assertNotIn('callx0',bounded_function(text,'irq',0x40100000,4))
    def test_absent_empty_or_mismatched_symbol_refuses(self):
        for text,label,address,size in [('', 'irq',0x40100000,5),('40100000 <irq>:\n','irq',0x40100000,5),('40100000 <irq>:\n40100000: 0020c0 memw\n','irq',0x40100001,5),('40100000 <irq>:\n40100000: 0020c0 memw\n','irq',0x40100000,0)]:
            with self.assertRaises(ValueError):bounded_function(text,label,address,size)

if __name__=='__main__':unittest.main()
