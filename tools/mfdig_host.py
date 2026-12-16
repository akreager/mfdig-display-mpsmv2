"""Workstation simulated JOB bridge, native checks and PNG previews. No device I/O."""
import binascii
from pathlib import Path
import subprocess
from PIL import Image

root = Path(__file__).resolve().parents[1]
out = root / "build/mfdig"
out.mkdir(exist_ok=True, parents=True)
exe = out / "host"
subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1",
                "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                "-Iapp", "-Idrivers/include", "app/mfdig/demo.cpp", "app/mfdig/render.cpp",
                "tests/mfdig_host.cpp", "-o", exe], cwd=root, check=True)


def frame(body):
    crc = binascii.crc_hqx(body, 0xffff)
    return body + f" *{crc:04X}\n".encode("ascii")


sample = b'JOB 814 state=capturing fiche="MF-0042" done=37 total=351 elapsed=1234 pause=-'
update = sample.replace(b"814", b"815").replace(b"done=37", b"done=99")
exact = update.ljust(193, b"x")
stream = [
    frame(sample), frame(sample).replace(b"37", b"38", 1), frame(exact+b"x"),
    frame(update.replace(b"351", b"0")), frame(update.replace(b"351", b"10")),
    frame(update.replace(b"815", b"65536")), frame(update+b" done=1"),
    frame(update.replace(b"99", b"4294967296")), frame(exact),
]
subprocess.run([exe], cwd=out, input=b"".join(stream), check=True)
for ppm in out.glob("*.ppm"):
    with Image.open(ppm) as image:
        assert image.size == (854, 480)
        image.save(ppm.with_suffix(".png"))
