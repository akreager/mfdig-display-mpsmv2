#!/usr/bin/env python3
"""Generate the MFDIG panel glyph and icon header. Offline, deterministic.

Writes app/mfdig/panel/font.hpp: five DejaVu Sans faces at the Layout B
sizes plus one icon face, as 2-bit coverage bitmaps in flash. The upstream
native_font.hpp is not changed. DejaVu notices remain in
docs/NATIVE_FONT_LICENSE.md.

Each text face covers printable ASCII and five extra glyphs. In panel
strings the extras use single CP1252/Latin-1 bytes: 0xB0 degree, 0xB7
middle dot, 0x96 en dash, 0x97 em dash and 0x85 ellipsis.
"""
from pathlib import Path
import argparse
import hashlib
import json
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "app/mfdig/panel/font.hpp"
EXTRAS = [("°", 0xB0), ("·", 0xB7), ("–", 0x96), ("—", 0x97), ("…", 0x85)]
CHARS = [chr(n) for n in range(32, 127)] + [c for c, _ in EXTRAS]
FACES = [("R18", 18, False), ("R22", 22, False), ("B21", 21, True), ("B28", 28, True), ("B40", 40, True)]
ICON_BOX = 28  # icons are drawn on a 28 px box whose bottom sits on the baseline
SUPER = 8      # supersampling for icon edges


def quantize(image):
    """Return (rows of 2-bit coverage, width, height)."""
    w, h = image.size
    return [[(image.getpixel((x, y)) + 42) // 85 for x in range(w)] for y in range(h)], w, h


def pack(rows, w):
    out = bytearray()
    for row in rows:
        for x in range(0, w, 4):
            byte = 0
            for bit in range(4):
                if x + bit < w:
                    byte |= row[x + bit] << (6 - 2 * bit)
            out.append(byte)
    return out


def text_glyph(font, c):
    left, top, right, bottom = font.getbbox(c, anchor="ls")
    w, h = right - left, bottom - top
    advance = int(round(font.getlength(c)))
    if not w or not h:
        return [], 0, 0, 0, 0, advance
    image = Image.new("L", (w, h))
    ImageDraw.Draw(image).text((-left, -top), c, font=font, fill=255, anchor="ls")
    rows, w, h = quantize(image)
    return rows, w, h, left, top, advance


def icon(draw_fn, box=ICON_BOX):
    big = Image.new("L", (box * SUPER, box * SUPER))
    draw_fn(ImageDraw.Draw(big), SUPER)
    small = big.resize((box, box), Image.Resampling.BOX)
    bbox = small.getbbox()
    if bbox is None:
        raise ValueError("empty icon")
    left, top, right, bottom = bbox
    rows, w, h = quantize(small.crop(bbox))
    # Baseline at the bottom of the box: top offset is negative.
    return rows, w, h, left, top - box, box + 4


def poly(d, s, points):
    d.polygon([(x * s, y * s) for x, y in points], fill=255)


def rect(d, s, x0, y0, x1, y1, fill=255):
    d.rectangle([x0 * s, y0 * s, x1 * s - 1, y1 * s - 1], fill=fill)


def monitor(d, s, mark=None):
    # Screen outline 3 px, stand and foot.
    rect(d, s, 1, 3, 27, 21)
    rect(d, s, 4, 6, 24, 18, fill=0)
    rect(d, s, 12, 21, 16, 25)
    rect(d, s, 7, 25, 21, 27)
    if mark == "x":
        for a, b in (((9, 8), (19, 16)), ((19, 8), (9, 16))):
            d.line([(a[0] * s, a[1] * s), (b[0] * s, b[1] * s)], fill=255, width=int(2.6 * s))
    elif mark == "!":
        rect(d, s, 13, 7, 15, 14)
        rect(d, s, 13, 15.5, 15, 17.5)
    elif mark == "?":
        d.arc([10 * s, 6.5 * s, 18 * s, 13 * s], 180, 90, fill=255, width=int(2 * s))
        rect(d, s, 13, 12, 15, 14.5)
        rect(d, s, 13, 15.5, 15, 17.5)


def icons():
    # Characters in the icon face. Each draws on a 28 x 28 box.
    def play(d, s): poly(d, s, [(6, 3), (24, 14), (6, 25)])
    def pause(d, s): rect(d, s, 5, 4, 11, 24); rect(d, s, 17, 4, 23, 24)
    def stop(d, s): rect(d, s, 4, 4, 24, 24)
    def menu(d, s):
        for y in (5, 12, 19):
            rect(d, s, 2, y, 26, y + 4)
    def bolt(d, s): poly(d, s, [(17, 1), (5, 16), (13, 16), (10, 27), (23, 11), (15, 11), (19, 1)])
    def lock(d, s):
        d.arc([7 * s, 2 * s, 21 * s, 16 * s], 180, 360, fill=255, width=int(3 * s))
        rect(d, s, 7, 9, 10, 13); rect(d, s, 18, 9, 21, 13)
        rect(d, s, 4, 12, 24, 26)
    def warn(d, s):
        poly(d, s, [(14, 2), (27, 25), (1, 25)])
        rect(d, s, 12.5, 9, 15.5, 18, fill=0); rect(d, s, 12.5, 19.5, 15.5, 22.5, fill=0)
    def fault(d, s):
        d.ellipse([1 * s, 1 * s, 27 * s, 27 * s], fill=255)
        rect(d, s, 12.5, 6, 15.5, 17, fill=0); rect(d, s, 12.5, 19, 15.5, 22, fill=0)
    def info(d, s):
        d.ellipse([1 * s, 1 * s, 27 * s, 27 * s], fill=255)
        rect(d, s, 12.5, 6, 15.5, 9, fill=0); rect(d, s, 12.5, 11, 15.5, 22, fill=0)
    def up(d, s): poly(d, s, [(14, 15), (21, 25), (7, 25)])
    def down(d, s): poly(d, s, [(7, 15), (21, 15), (14, 25)])
    def dot(d, s): d.ellipse([9 * s, 13 * s, 17 * s, 21 * s], fill=255)
    def power(d, s, off=False):
        # Main board power: an open ring with a bar through the gap; struck through when off.
        d.arc([4 * s, 5 * s, 24 * s, 25 * s], -55, 235, fill=255, width=int(3 * s))
        rect(d, s, 12.5, 1, 15.5, 14)
        if off:
            d.line([(3 * s, 3 * s), (25 * s, 26 * s)], fill=0, width=int(7 * s))
            d.line([(3 * s, 3 * s), (25 * s, 26 * s)], fill=255, width=int(3 * s))
    def chevron(d, s, right=True):
        a, b = (9, 19) if right else (19, 9)
        d.line([(a * s, 6 * s), (b * s, 14 * s), (a * s, 22 * s)], fill=255, width=int(3 * s), joint="curve")
    return {
        "r": lambda d, s: chevron(d, s, True), "k": lambda d, s: chevron(d, s, False),
        "p": play, "h": pause, "s": stop, "m": menu, "b": bolt, "l": lock,
        "a": warn, "f": fault, "i": info, "u": up, "d": down, "o": dot,
        "c": lambda d, s: monitor(d, s),
        "x": lambda d, s: monitor(d, s, "x"),
        "w": lambda d, s: monitor(d, s, "!"),
        "q": lambda d, s: monitor(d, s, "?"),
        "e": power, "g": lambda d, s: power(d, s, True),
    }


def build(fonts):
    data = bytearray()
    tables, metrics, unique = [], [], {}
    for name, size, bold in FACES:
        path = fonts / ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf")
        font = ImageFont.truetype(str(path), size)
        rows = []
        for c in CHARS:
            bitmap, w, h, x, y, adv = text_glyph(font, c)
            key = bytes(pack(bitmap, w)) if w else b""
            offset = unique.setdefault((key, w, h), len(data)) if w else 0
            if w and offset == len(data):
                data += key
            rows.append((offset, w, h, x, y, adv))
        ascent, descent = font.getmetrics()
        cap = -font.getbbox("H", anchor="ls")[1]
        metrics.append((name, ascent, descent, cap))
        tables.append(rows)
    rows = []
    drawn = icons()
    for c in CHARS:
        if c in drawn:
            bitmap, w, h, x, y, adv = icon(drawn[c])
            offset = len(data)
            data += pack(bitmap, w)
            rows.append((offset, w, h, x, y, adv))
        else:
            rows.append((0, 0, 0, 0, 0, 0))
    tables.append(rows)
    metrics.append(("Icon", ICON_BOX, 0, ICON_BOX))
    return data, tables, metrics


def emit(data, tables, metrics, sources):
    names = [m[0] for m in metrics]
    lines = [
        "// Generated by tools/build_panel_font.py. Do not edit.",
        "// DejaVu Sans and DejaVu Sans Bold, 2-bit coverage; notices in docs/NATIVE_FONT_LICENSE.md.",
        "// Source SHA-256: " + ", ".join(f"{k} {v}" for k, v in sorted(sources.items())),
        "#pragma once",
        "#include <cstdint>",
        "#ifdef ARDUINO",
        "#include <pgmspace.h>",
        "#include <cstring>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "",
        "namespace mfdig::panel {",
        "enum class Face : std::uint8_t {" + ", ".join(f"{n} = {i}" for i, n in enumerate(names)) + "};",
        "struct __attribute__((packed)) Glyph { std::uint32_t offset; std::uint8_t width, height; std::int8_t x, y; std::uint8_t advance; };",
        f"constexpr unsigned FaceCount = {len(tables)}, GlyphsPerFace = {len(CHARS)};",
        "// ascent, descent and cap height in pixels per face",
        "constexpr std::int8_t FaceAscent[] = {" + ", ".join(str(m[1]) for m in metrics) + "};",
        "constexpr std::int8_t FaceDescent[] = {" + ", ".join(str(m[2]) for m in metrics) + "};",
        "constexpr std::int8_t FaceCap[] = {" + ", ".join(str(m[3]) for m in metrics) + "};",
        "const Glyph Glyphs[FaceCount][GlyphsPerFace] PROGMEM = {",
    ]
    for rows in tables:
        lines.append("{" + ",".join("{%d,%d,%d,%d,%d,%d}" % r for r in rows) + "},")
    lines.append("};")
    lines.append(f"constexpr std::uint32_t BitmapBytes = {len(data)};")
    lines.append("const std::uint8_t Bitmap[BitmapBytes] PROGMEM = {")
    for i in range(0, len(data), 40):
        lines.append(",".join(str(b) for b in data[i:i + 40]) + ",")
    lines.append("};")
    lines.append("// Panel byte -> glyph index. Unknown bytes map to '?'.")
    lines.append("constexpr unsigned glyphIndex(unsigned char c) {")
    lines.append("  return c >= 32 && c <= 126 ? c - 32u : " +
                 " : ".join(f"c == 0x{code:02X} ? {95 + i}u" for i, (_, code) in enumerate(EXTRAS)) +
                 " : unsigned('?' - 32);")
    lines.append("}")
    lines.append("constexpr bool covered(unsigned char c) {")
    lines.append("  return (c >= 32 && c <= 126) || " + " || ".join(f"c == 0x{code:02X}" for _, code in EXTRAS) + ";")
    lines.append("}")
    lines.append("inline Glyph glyph(Face face, unsigned char c) {")
    lines.append("  Glyph out;")
    lines.append("#ifdef ARDUINO")
    lines.append("  memcpy_P(&out, &Glyphs[unsigned(face)][glyphIndex(c)], sizeof(out));")
    lines.append("#else")
    lines.append("  out = Glyphs[unsigned(face)][glyphIndex(c)];")
    lines.append("#endif")
    lines.append("  return out;")
    lines.append("}")
    lines.append("inline std::uint8_t bitmapByte(std::uint32_t offset) {")
    lines.append("#ifdef ARDUINO")
    lines.append("  return pgm_read_byte(Bitmap + offset);")
    lines.append("#else")
    lines.append("  return Bitmap[offset];")
    lines.append("#endif")
    lines.append("}")
    lines.append("} // namespace mfdig::panel")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font-directory", type=Path, default=Path("/usr/share/fonts/truetype/dejavu"))
    parser.add_argument("--check", action="store_true", help="fail if the committed header differs")
    args = parser.parse_args()
    sources = {p: hashlib.sha256((args.font_directory / p).read_bytes()).hexdigest()
               for p in ("DejaVuSans.ttf", "DejaVuSans-Bold.ttf")}
    data, tables, metrics = build(args.font_directory)
    header = emit(data, tables, metrics, sources)
    if args.check:
        if OUT.read_text() != header:
            raise SystemExit(f"{OUT} differs from the generator output")
    else:
        OUT.parent.mkdir(parents=True, exist_ok=True)
        OUT.write_text(header)
    print(json.dumps({"header": str(OUT.relative_to(ROOT)), "bitmap_bytes": len(data),
                      "faces": [m[0] for m in metrics], "glyphs_per_face": len(CHARS),
                      "header_sha256": hashlib.sha256(header.encode()).hexdigest(),
                      "sources": sources, "hardware_accessed": False}, indent=2))


if __name__ == "__main__":
    main()
