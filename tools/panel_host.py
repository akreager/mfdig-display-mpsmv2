#!/usr/bin/env python3
"""HW1.5 panel host checks and native previews from scripted supervisor frames.

Builds the protocol, input-policy and renderer checks with sanitizers, runs the
deterministic simulator, converts its 854 x 480 frames to PNG and writes a
contact sheet, the byte fixtures each preview was drawn from and SHA256SUMS.
Never opens a device, serial port or network connection.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ["app/mfdig/panel/wire.cpp", "app/mfdig/panel/model.cpp", "app/mfdig/panel/link.cpp",
           "app/mfdig/panel/ui.cpp"]
FLAGS = ["g++", "-std=c++17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wshadow", "-O1", "-g",
         "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-Iapp", "-Itests"]


def build(output, sources, executable):
    subprocess.run(FLAGS + sources + ["-o", str(executable)], cwd=ROOT, check=True)


def contact_sheet(pngs, path):
    font = None
    for candidate in ("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",):
        if Path(candidate).exists():
            font = ImageFont.truetype(candidate, 16)
    columns, scale, label = 4, 2, 24
    width, height = 854 // scale, 480 // scale
    rows = (len(pngs) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * (width + 8) + 8, rows * (height + label + 8) + 8), (12, 14, 20))
    draw = ImageDraw.Draw(sheet)
    for index, png in enumerate(pngs):
        x = 8 + (index % columns) * (width + 8)
        y = 8 + (index // columns) * (height + label + 8)
        draw.text((x, y), png.stem, fill=(225, 228, 240), font=font)
        with Image.open(png) as image:
            sheet.paste(image.resize((width, height), Image.LANCZOS), (x, y + label))
    sheet.save(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "build/panel/out")
    args = parser.parse_args()
    work = ROOT / "build/panel"
    work.mkdir(parents=True, exist_ok=True)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    for stale in list(out.glob("previews/*")) + list(out.glob("fixtures/*")):
        stale.unlink()

    build(work, SOURCES + ["tests/panel_tests.cpp", "tests/panel_ui_tests.cpp"], work / "tests")
    build(work, SOURCES + ["app/mfdig/panel/render.cpp", "tests/panel_host.cpp"], work / "host")
    subprocess.run([str(work / "tests")], cwd=ROOT, check=True)
    subprocess.run([str(work / "host"), str(out)], cwd=ROOT, check=True)

    pngs = []
    for ppm in sorted((out / "previews").glob("*.ppm")):
        with Image.open(ppm) as image:
            assert image.size == (854, 480)
            png = ppm.with_suffix(".png")
            image.save(png, optimize=False)
        ppm.unlink()
        pngs.append(png)
    contact_sheet(pngs, out / "contact-sheet.png")

    summary = json.loads((out / "previews.json").read_text())
    assert summary["failures"] == 0 and not summary["hardware_accessed"]
    files = sorted(p for p in out.rglob("*") if p.is_file() and p.name != "SHA256SUMS")
    lines = [f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(out)}" for p in files]
    (out / "SHA256SUMS").write_text("\n".join(lines) + "\n")
    print(f"Panel previews: {len(pngs)} in {out}; {summary['checks']} raster checks; no hardware accessed.")


if __name__ == "__main__":
    main()
