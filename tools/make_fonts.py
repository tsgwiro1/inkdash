#!/usr/bin/env python3
"""
Erzeugt die Schriften aus Inter (assets/fonts, SIL OFL 1.1):

  src/fonts_aa.h   2 Bit je Pixel, kantengeglättet, für 4 Graustufen
                   (InkFont), <Name>_aa
  src/font_list.h  Liste der Namen, daraus baut src/text.h die Schriften

Sie decken Latin-1 ab (0x20-0xFF): Umlaute, ß, °, ·. Dazu einige Zeichen
auf den in Latin-1 unbelegten Plätzen 0x80-0x84 (EXTRA). Die Firmware wandelt
UTF-8 vor der Ausgabe um (src/text.cpp).

FreeType rendert mit leichtem Hinting in 256 Stufen, die auf 4 Stufen
gerundet werden (0 = Papier, 3 = volle Tinte).

    tools/.venv/bin/python tools/make_fonts.py
"""

from pathlib import Path

import freetype

ROOT = Path(__file__).resolve().parent.parent
TTF = ROOT / "assets" / "fonts" / "Inter[opsz,wght].ttf"
OUT_AA = ROOT / "src" / "fonts_aa.h"
OUT_LIST = ROOT / "src" / "font_list.h"

# Zusätzliche Zeichen auf den in Latin-1 unbelegten Plätzen 0x80-0x9F.
# Gleiche Zuordnung in src/text.cpp (utf8ToLatin1).
EXTRA = {0x80: "→", 0x81: "…", 0x82: "–", 0x83: "↑", 0x84: "↓"}

LATIN1 = "".join(chr(c) for c in range(0x20, 0x7F)) + "".join(chr(c) for c in range(0xA0, 0x100))
LATIN1 += "".join(EXTRA.values())
DIGITS = " +-.,:%°0123456789–"

# Name, Pixelgrösse (em), Gewicht, Zeichen. Kantengeglättet wirkt ein Schnitt
# kräftiger, die Gewichte liegen deshalb etwas tiefer als üblich.
FONTS = [
    ("Inter10", 13, 450, LATIN1),       # Beschriftungen
    ("Inter12", 15, 450, LATIN1),       # Text
    ("InterBold12", 15, 650, LATIN1),   # Überschriften, Kopfzeile
    ("InterBold18", 22, 650, LATIN1),   # Raumtemperaturen
    ("InterBold22", 28, 650, LATIN1),   # Kachelwerte
    ("InterBold44", 56, 650, DIGITS),   # Aussentemperatur
]


def code_of(ch):
    for k, v in EXTRA.items():
        if v == ch:
            return k
    return ord(ch)


def render(name, px, weight, chars):
    face = freetype.Face(str(TTF))
    opsz = max(14.0, min(32.0, px * 0.75))
    face.set_var_design_coords((opsz, float(weight)))
    face.set_pixel_sizes(0, px)
    codes = {code_of(c): c for c in chars}
    first, last = 0x20, max(codes)
    flags = freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_LIGHT

    bitmap = bytearray()
    glyphs = []
    for code in range(first, last + 1):
        if code not in codes:
            glyphs.append((len(bitmap), 0, 0, 0, 0, 0))
            continue
        face.load_char(codes[code], flags)
        g = face.glyph
        bm = g.bitmap
        w, h = bm.width, bm.rows
        offset = len(bitmap)
        # Pixel fortlaufend packen, höchstwertige Bits zuerst (wie fontconvert)
        acc, nbits = 0, 0
        for y in range(h):
            for x in range(w):
                v = (bm.buffer[y * bm.pitch + x] * 3 + 127) // 255
                acc = (acc << 2) | v
                nbits += 2
                if nbits == 8:
                    bitmap.append(acc)
                    acc, nbits = 0, 0
        if nbits:
            bitmap.append(acc << (8 - nbits))
        glyphs.append((offset, w, h, g.advance.x >> 6, g.bitmap_left, -g.bitmap_top))
    if len(bitmap) > 0xFFFF:
        raise SystemExit(f"{name}: Bitmap zu gross ({len(bitmap)} Byte)")
    return bitmap, glyphs, first, last, face.size.height >> 6


def emit(name, px, weight, bitmap, glyphs, first, last, y_adv):
    name = f"{name}_aa"
    out = [f"// {name}: Inter, {px} px, Gewicht {weight}, 0x{first:02X}-0x{last:02X}"]
    out.append(f"static const uint8_t {name}Bitmaps[] PROGMEM = {{")
    for i in range(0, len(bitmap), 16):
        out.append("    " + ", ".join(f"0x{b:02x}" for b in bitmap[i:i + 16]) + ",")
    out.append("};")
    out.append(f"static const InkGlyph {name}Glyphs[] PROGMEM = {{")
    for code, gl in zip(range(first, last + 1), glyphs):
        label = chr(code) if 0x20 < code < 0x7F and chr(code) != "\\" else f"0x{code:02X}"
        out.append(f"    {{{gl[0]}, {gl[1]}, {gl[2]}, {gl[3]}, {gl[4]}, {gl[5]}}},  // {label}")
    out.append("};")
    out.append(f"static const InkFont {name} = {{{name}Bitmaps, {name}Glyphs, "
               f"0x{first:02X}, 0x{last:02X}, {y_adv}}};")
    return "\n".join(out)


HEAD = [
    " * Erzeugt von tools/make_fonts.py aus Inter (Copyright 2020 The Inter",
    " * Project Authors, SIL Open Font License 1.1, siehe assets/fonts/OFL.txt)",
    " * - nicht von Hand ändern. Zeichensatz Latin-1, Text vor der Ausgabe von",
    " * UTF-8 umwandeln (src/text.cpp).",
    " */",
    "",
    "#pragma once",
    "",
]


def main():
    aa = ["/*", " * Schriften mit 2 Bit je Pixel (0 = Papier, 3 = Tinte) für 4 Graustufen."] + HEAD + [
        "#include <Arduino.h>",
        "",
        "#ifndef INK_FONT_TYPES",
        "#define INK_FONT_TYPES",
        "// Wie GFXglyph, Pixel aber mit 2 Bit, fortlaufend gepackt",
        "struct InkGlyph {",
        "  uint16_t bitmapOffset;",
        "  uint8_t width, height, xAdvance;",
        "  int8_t xOffset, yOffset;",
        "};",
        "struct InkFont {",
        "  const uint8_t *bitmap;",
        "  const InkGlyph *glyph;",
        "  uint16_t first, last;",
        "  uint8_t yAdvance;",
        "};",
        "#endif",
        "",
    ]
    sizes = []
    for name, px, weight, chars in FONTS:
        b = render(name, px, weight, chars)
        aa += [emit(name, px, weight, *b), ""]
        sizes.append((name, len(b[0])))
    OUT_LIST.write_text("\n".join([
        "/* Erzeugt von tools/make_fonts.py - nicht von Hand ändern. */",
        "",
        "#pragma once",
        "",
        "#define INK_FONT_LIST(X) \\",
    ] + [f"  X({n}){' \\' if i < len(FONTS) - 1 else ''}" for i, (n, *_) in enumerate(FONTS)] + [""]))
    OUT_AA.write_text("\n".join(aa))
    for name, size in sizes:
        print(f"{name:12s} {size:6d} Byte")
    print(f"nach {OUT_AA.relative_to(ROOT)}, {OUT_LIST.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
