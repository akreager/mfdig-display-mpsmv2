"""Validate the FULL application and memory/preservation contract; no upload."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import subprocess
import struct
from elf_function_audit import bounded_function,require_no_calls

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--environment', choices=['display_v2', 'display_approved'], default='display_approved')
args = parser.parse_args()
build = ROOT / '.pio/build' / args.environment
binary = build / 'firmware.bin'
elf = build / 'firmware.elf'
module_path = ROOT / 'tools/uart_update.py'
spec = importlib.util.spec_from_file_location('uart_update', module_path)
validator = importlib.util.module_from_spec(spec)
spec.loader.exec_module(validator)
data = binary.read_bytes()
digest = validator.validate_image(data)
assert b'MPSM_UI1_FULL_APPLICATION_0.1.0' in data, 'compile probe/incorrect application refused'
assert data[2] == 2 and data[3] == 0x40, 'DIO, 4 MiB, 40 MHz required'
nm = Path.home() / '.platformio/packages/toolchain-xtensa/bin/xtensa-lx106-elf-nm'
objdump = nm.with_name('xtensa-lx106-elf-objdump')
symbols = subprocess.check_output([str(nm), '-C', str(elf)], text=True)
render_symbol = 'SceneRenderer::paint' if args.environment == 'display_approved' else 'UiController::paint'
for required in ('Application::submit', render_symbol, 'Esp8266Inputs::encoderIsr', 'EspUpdateService::feed'):
    assert required in symbols, 'missing full-app symbol ' + required
line = next(line for line in symbols.splitlines() if 'Esp8266Inputs::encoderIsr' in line)
address = int(line.split()[0],16)
assert 0x40100000 <= address < 0x40110000, 'encoder ISR not loaded IRAM'
for name,expected in [('_FS_start',0x40300000),('_FS_end',0x405fa000)]:
    matches = [l for l in symbols.splitlines() if l.split()[-1] == name]
    assert matches and int(matches[0].split()[0],16)==expected, 'unexpected linker resource boundary '+name
disassembly = subprocess.check_output([str(objdump),'-d','-C',str(elf)],text=True)
sizes = subprocess.check_output([str(nm), '-C', '-S', str(elf)],text=True)
sized = next(line for line in sizes.splitlines() if 'Esp8266Inputs::encoderIsr' in line).split()
isr_size=int(sized[1],16)
assert address+isr_size<=0x40110000,'encoder ISR extends beyond IRAM'
# Xtensa literal pools need not have a blank separator after the function.
# Bound by the ELF symbol, not the next blank line (pool data can decode as call0).
isr=bounded_function(disassembly,'mpsm::Esp8266Inputs::encoderIsr(void*)',address,isr_size)
# The handler is intentionally inline-only raw GPIO arithmetic, no flash calls.
require_no_calls(isr)
capture=ROOT/'acquisition/live_motion_settings_hostready.json'
live_ok=False
if capture.is_file():
    record=json.loads(capture.read_text())
    live_ok=all(item['ok_seen'] for item in record['responses'])
report = {'kind':'full display test application; not hardware-qualified',
          'environment':args.environment,
          'bytes':len(data),'sha256':digest,'header_hex':data[:8].hex(),
          'encoder_isr':hex(address),'flash_update_boundary':0x100000,
          'physical_flash_bytes':0x400000,'spi_flash_mode':'DIO','spi_flash_hz':40000000,
          'crystal_hz':26000000,'cpu_hz':80000000,
          'full_app_marker':True,'iram_isr_no_calls':True,
          'live_calibration_pending':not live_ok,'hardware_flashed':False,
          'preserve_ranges':[[0x100000,0x400000]]}
if args.environment == 'display_approved':
    assert len(data) <= 480*1024, 'conservative repeatable OTA image budget exceeded'
    packed = next(line for line in symbols.splitlines() if 'mpsm_ui::' in line and '::packed' in line)
    packed_address = int(packed.split()[0],16)
    assert 0x40200000 <= packed_address < 0x40300000, 'native icon payload must be in flash, not heap/DRAM'
    assert b'MPSM-UI1-0.2.17-net40' in data, 'native UI revision missing'
    report['display_spi_hz']=40000000
    report['display_spi_physical_qualification_pending']=True
    report['usb_uart_entry_source_contract']=True
    report['native_ui_milestone'] = 11
    report['icon_payload_flash_address'] = hex(packed_address)
    report['native_framebuffer'] = False
    font_addresses={}
    for name in ['NativeFontBits','NativeGlyphs']:
        symbol=next(line for line in symbols.splitlines() if 'mpsm_ui::'+name in line)
        location=int(symbol.split()[0],16)
        assert 0x40200000<=location<0x40300000,'glyph data/metrics must be flash-resident'
        font_addresses[name]=hex(location)
    report['native_font_flash_addresses']=font_addresses
    report['native_font_coverage_bits']=2
    report['repeatable_image_budget_bytes']=480*1024
    report['safe_rectangle'] = [26,15,802,450]
    report['profile_journal_range'] = [0x3f8000,0x3fa000]
    report['profile_startup_read_only'] = True
    assert 'mpsm_ui::FilamentJournal::recoverPrepared(' in symbols, 'scoped commit recovery missing'
    report['profile_recovery_marker_only_source_contract'] = True
    web=next(line for line in symbols.splitlines() if 'mpsm_ui::NativeWebGzip' in line)
    web_address=int(web.split()[0],16)
    assert 0x40200000<=web_address<0x40300000,'web asset must be flash-resident'
    report['native_web_flash_address']=hex(web_address)
    report['normal_radio_boot_off']=True
artifacts = ROOT / 'artifacts'
artifacts.mkdir(exist_ok=True)
destination = artifacts / ('display_validation_'+digest[:12]+'.json')
if destination.exists():
    previous=json.loads(destination.read_text())
    assert previous['sha256']==digest and previous['encoder_isr']==hex(address)
else:
    with destination.open('x') as file: json.dump(report,file,indent=2)
isr_path=artifacts / ('encoder_isr_'+digest[:12]+'.asm')
if isr_path.exists():assert isr_path.read_text()==isr+'\n'
else:
    with isr_path.open('x') as file:file.write(isr+'\n')
print(json.dumps(report,indent=2))
