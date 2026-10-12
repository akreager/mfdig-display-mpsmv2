#!/usr/bin/env python3
"""Translate the approved demo's existing PackBits masks to flash-only C++ data."""
import base64
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]

def main():
    text = (ROOT / 'assets/icons-32.mjs').read_text()
    manifest = json.loads(re.search(r'ICON_MANIFEST = (\{.*\});', text).group(1))
    data = base64.b64decode(re.search(r'atob\("([A-Za-z0-9+/=]+)"\)', text).group(1))
    entries = manifest['icons']
    names = [entry['name'].replace('-', '_').title().replace('_', '') for entry in entries]
    header = '''// Generated from the approved one-bit demo assets. Do not hand-edit.
#pragma once
#include <cstdint>
namespace mpsm_ui {
enum class Icon : std::uint8_t { ''' + ', '.join(names) + ''', None };
bool decodeIcon(Icon icon, std::uint8_t (&mask)[128]);
}
'''
    source = '''// Generated masks; one shared 3003-byte flash payload for both themes.
#include "approved_icons.hpp"
#include <cstring>
#ifdef ARDUINO
#include <pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#define memcpy_P std::memcpy
#endif
namespace mpsm_ui {
namespace {
struct Entry { std::uint16_t offset, length; };
const Entry entries[] PROGMEM = {
'''
    source += ''.join(f"  {{{e['packedOffset']}, {e['packedLength']}}},\n" for e in entries)
    source += '};\nconst std::uint8_t packed[] PROGMEM = {\n'
    source += ''.join('  ' + ','.join(str(b) for b in data[i:i+24]) + ',\n' for i in range(0, len(data), 24))
    source += '''};
}
bool decodeIcon(Icon icon, std::uint8_t (&mask)[128]) {
  std::memset(mask, 0, sizeof(mask));
  const auto index = unsigned(icon);
  if (index >= sizeof(entries)/sizeof(entries[0])) return icon == Icon::None;
  Entry entry;
  memcpy_P(&entry, entries + index, sizeof(entry));
  unsigned src = entry.offset, end = src + entry.length, dest = 0;
  if (end > sizeof(packed)) return false;
  while (src < end) {
    const auto control = pgm_read_byte(packed + src++);
    if (control == 128) continue;
    const unsigned count = control <= 127 ? control + 1 : 257 - control;
    if (dest + count > sizeof(mask)) return false;
    if (control <= 127) {
      if (src + count > end) return false;
      for (unsigned i = 0; i < count; ++i) mask[dest++] = pgm_read_byte(packed + src++);
    } else {
      if (src >= end) return false;
      const auto value = pgm_read_byte(packed + src++);
      for (unsigned i = 0; i < count; ++i) mask[dest++] = value;
    }
  }
  return dest == sizeof(mask);
}
}
'''
    (ROOT / 'app/approved_icons.hpp').write_text(header)
    (ROOT / 'app/approved_icons.cpp').write_text(source)
    print(f'Generated {len(entries)} icons / {len(data)} flash payload bytes')

if __name__ == '__main__':
    main()
