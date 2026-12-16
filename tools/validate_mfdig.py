"""Validate only the offline MFDIG application. No device or update operations."""
import json
from pathlib import Path

from platformio.fs import match_src_files
from platformio.project.config import ProjectConfig
from uart_update import validate_image

LIMIT = 491520
MARKER = b"MFDIG_MPSMV2_OFFLINE_DEMO_V1"


def validate(data):
    if len(data) > LIMIT:
        raise ValueError("491520-byte demo limit exceeded")
    digest = validate_image(data)  # E9 segments, load ranges, eboot XOR, size and CRC
    if any(data[offset+2:offset+4] != b"\x02\x40" for offset in (0, 4096)):
        raise ValueError("both headers must specify DIO, 4 MiB, 40 MHz")
    if data[4096:].count(MARKER) != 1 or b"MPSM_UI1_FULL_APPLICATION" in data:
        raise ValueError("expected only the MFDIG demo application")
    return dict(bytes=len(data), headroom=LIMIT-len(data), sha256=digest,
                eboot=data[:8].hex(), app=data[4096:4104].hex(),
                marker=MARKER.decode(), flash="DIO 4 MiB 40 MHz")


def check_sources():
    config = ProjectConfig.get_instance()
    if config.get("platformio", "default_envs") != ["display_approved"]:
        raise ValueError("upstream default changed")
    for name in ("display_v2", "display_approved", "maintenance", "mfdig_poc"):
        filters = config.get("env:"+name, "build_src_filter")
        sources = match_src_files("app", filters, ["cpp", "c", "ino"])
        if name == "mfdig_poc":
            if sources != ["mfdig/demo.cpp", "mfdig/main.cpp", "mfdig/render.cpp"]:
                raise ValueError(sources)
        elif any(s.startswith("mfdig/") for s in sources):
            raise ValueError("demo included in "+name)


if __name__ == "__main__":
    check_sources()
    print(json.dumps(validate(Path(".pio/build/mfdig_poc/firmware.bin").read_bytes()), indent=2))
