"""Validate the HW1.5 operator panel image and every env's source selection.

Offline only: reads the build output and platformio.ini. No device, port or
network access. The demo validator (validate_mfdig.py) is left unchanged.
"""
import json
from pathlib import Path

from platformio.fs import match_src_files
from platformio.project.config import ProjectConfig
from uart_update import validate_image

LIMIT = 491520  # application guard; never raise it
MARKER = b"MFDIG_MPSMV2_PANEL_P2_V1"
FOREIGN = (b"MFDIG_MPSMV2_OFFLINE_DEMO_V1", b"MPSM_UI1_FULL_APPLICATION")
PANEL = ["mfdig/panel/link.cpp", "mfdig/panel/model.cpp", "mfdig/panel/render.cpp",
         "mfdig/panel/ui.cpp", "mfdig/panel/wire.cpp", "mfdig/panel_main.cpp", "mfdig/panel_rom_loader.cpp"]
DEMO = ["mfdig/demo.cpp", "mfdig/main.cpp", "mfdig/render.cpp"]


def validate(data):
    if len(data) > LIMIT:
        raise ValueError("491520-byte application guard exceeded")
    digest = validate_image(data)  # E9 segments, load ranges, eboot XOR, size and CRC
    if data[:1] != b"\xe9" or data[4096:4097] != b"\xe9":
        raise ValueError("expected eboot at 0 and the application at 4096")
    if any(data[offset+2:offset+4] != b"\x02\x40" for offset in (0, 4096)):
        raise ValueError("both headers must specify DIO, 4 MiB, 40 MHz")
    if data[4096:].count(MARKER) != 1 or any(f in data for f in FOREIGN):
        raise ValueError("expected only the panel application")
    return dict(bytes=len(data), headroom=LIMIT-len(data), sha256=digest,
                eboot=data[:8].hex(), app=data[4096:4104].hex(),
                marker=MARKER.decode(), flash="DIO 4 MiB 40 MHz", write_offset="0x0")


def check_sources():
    config = ProjectConfig.get_instance()
    if config.get("platformio", "default_envs") != ["display_approved"]:
        raise ValueError("upstream default changed")
    selected = {}
    for name in ("display_v2", "display_approved", "maintenance", "mfdig_poc", "mfdig_panel"):
        filters = config.get("env:"+name, "build_src_filter")
        sources = sorted(match_src_files("app", filters, ["cpp", "c", "ino"]))
        selected[name] = len(sources)
        if name == "mfdig_poc":
            if sources != DEMO:
                raise ValueError(sources)
        elif name == "mfdig_panel":
            if sources != PANEL:
                raise ValueError(sources)
        elif any(s.startswith("mfdig/") or s.startswith("mfdig_") for s in sources):
            raise ValueError("MFDIG sources included in "+name)
    return selected


if __name__ == "__main__":
    sources = check_sources()
    result = validate(Path(".pio/build/mfdig_panel/firmware.bin").read_bytes())
    result["sources"] = sources
    print(json.dumps(result, indent=2))
