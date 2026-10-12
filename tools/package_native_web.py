#!/usr/bin/env python3
"""Generate offline deterministic gzip assets in ESP flash, no credentials."""
import gzip
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
raw=(ROOT/'web/native.html').read_bytes()
packed=gzip.compress(raw,compresslevel=9,mtime=0)
header='// Generated from web/native.html; no private credentials.\n#pragma once\n#include <cstdint>\n#ifdef ARDUINO\n#include <pgmspace.h>\n#else\n#define PROGMEM\n#endif\nnamespace mpsm_ui {\nconst std::uint8_t NativeWebGzip[] PROGMEM={\n'
header+=''.join('  '+','.join(str(b) for b in packed[i:i+24])+',\n' for i in range(0,len(packed),24))+'};\n}\n'
(ROOT/'app/web_assets.hpp').write_text(header)
manifest={'raw_bytes':len(raw),'gzip_bytes':len(packed),'sha256':hashlib.sha256(raw).hexdigest(),'no_cdn':True,'no_framework':True,'credentials_embedded_in_asset':False,'hardware_accessed':False}
(ROOT/'artifacts').mkdir(exist_ok=True)
(ROOT/'artifacts/native_web_assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest))
