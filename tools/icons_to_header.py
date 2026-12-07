#!/usr/bin/env python3
"""
Wandelt die Wettersymbole aus assets/weather/*.svg in 1-Bit-Bitmaps für die
Firmware um und schreibt src/weather_icons.h.

Zwei Fassungen, je in 64 px (Hauptsymbol) und 32 px (Prognose):

  1 Bit   wie Adafruit_GFX::drawBitmap(): Zeile für Zeile, 8 Pixel je Byte,
          höchstes Bit links, 1 = schwarz
  2 Bit   für 4 Graustufen (-D INK_GREY): 4 Pixel je Byte, höchstwertige
          zuerst, 0 = Papier, 3 = volle Tinte

    python3 -m venv tools/.venv
    tools/.venv/bin/pip install -r tools/requirements.txt
    tools/.venv/bin/python tools/weather_icons.py      # SVG neu erzeugen
    tools/.venv/bin/python tools/icons_to_header.py    # Header schreiben
    tools/.venv/bin/python tools/icons_to_header.py --preview vorschau.png
"""

import argparse
import io
from pathlib import Path

import cairosvg
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "assets" / "weather"
OUT = ROOT / "src" / "weather_icons.h"
SIZES = (64, 32)
THRESHOLD = 128  # Grauwert, ab dem ein Pixel schwarz wird (0 = schwarz)

# Reihenfolge = Index in der Firmware. Neue Zustände nur hinten anfügen.
ORDER = [
    "exceptional", "sunny", "clear-night", "partlycloudy", "partlycloudy-night",
    "cloudy", "fog", "rainy", "pouring", "snowy", "snowy-rainy", "hail",
    "lightning", "lightning-rainy", "windy", "windy-variant",
]


def render_gray(svg: Path, size: int) -> Image.Image:
    png = cairosvg.svg2png(url=str(svg), output_width=size, output_height=size)
    img = Image.open(io.BytesIO(png)).convert("RGBA")
    bg = Image.new("RGBA", img.size, "white")
    return Image.alpha_composite(bg, img).convert("L")


def render(svg: Path, size: int) -> Image.Image:
    return render_gray(svg, size).point(lambda v: 0 if v < THRESHOLD else 255, mode="1")


def to_bytes2(img: Image.Image) -> list[int]:
    """Graubild in 2 Bit je Pixel, 0 = weiss, 3 = schwarz."""
    w, h = img.size
    px = img.load()
    out = []
    for y in range(h):
        for x0 in range(0, w, 4):
            b = 0
            for k in range(4):
                x = x0 + k
                v = ((255 - px[x, y]) * 3 + 127) // 255 if x < w else 0
                b |= v << (6 - 2 * k)
            out.append(b)
    return out


def to_bytes(img: Image.Image) -> list[int]:
    w, h = img.size
    px = img.load()
    out = []
    for y in range(h):
        for x0 in range(0, w, 8):
            b = 0
            for bit in range(8):
                x = x0 + bit
                if x < w and px[x, y] == 0:
                    b |= 0x80 >> bit
            out.append(b)
    return out


def c_name(name: str) -> str:
    return name.replace("-", "_")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", help="Vorschau als PNG schreiben (4-fach vergrössert)")
    args = ap.parse_args()

    missing = [n for n in ORDER if not (SRC / f"{n}.svg").exists()]
    if missing:
        raise SystemExit(f"fehlt in {SRC}: {', '.join(missing)}")

    images = {(n, s): render(SRC / f"{n}.svg", s) for n in ORDER for s in SIZES}
    grays = {(n, s): render_gray(SRC / f"{n}.svg", s) for n in ORDER for s in SIZES}

    lines = [
        "/*",
        " * Wettersymbole als 1-Bit-Bitmaps. Erzeugt von tools/icons_to_header.py",
        " * aus den SVG in assets/weather - nicht von Hand ändern.",
        " *",
        " * WEATHER_ICONS_*: 1 Bit wie Adafruit_GFX::drawBitmap(), 1 = schwarz.",
        " * WEATHER_ICONS_*_AA (nur mit INK_GREY): 2 Bit je Pixel, 0 = Papier,",
        " * 3 = volle Tinte.",
        " */",
        "",
        "#pragma once",
        "",
        "#include <Arduino.h>",
        "",
        "enum WeatherIcon : uint8_t {",
    ]
    lines += [f"  WX_{c_name(n).upper()} = {i}," for i, n in enumerate(ORDER)]
    lines += [f"  WX_COUNT = {len(ORDER)}", "};", ""]
    lines.append("// Zustand der weather-Entität von Home Assistant, gleiche Reihenfolge")
    lines.append("static const char *const WEATHER_STATES[WX_COUNT] = {")
    lines += [f'    "{n}",' for n in ORDER]
    lines += ["};", ""]

    for s in SIZES:
        for n in ORDER:
            data = to_bytes(images[(n, s)])
            lines.append(f"static const uint8_t WX{s}_{c_name(n)}[] PROGMEM = {{")
            for i in range(0, len(data), 16):
                lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
            lines += ["};", ""]
        lines.append(f"static const uint8_t *const WEATHER_ICONS_{s}[WX_COUNT] = {{")
        lines += [f"    WX{s}_{c_name(n)}," for n in ORDER]
        lines += ["};", ""]

    lines += ["#ifdef INK_GREY", ""]
    for s in SIZES:
        for n in ORDER:
            data = to_bytes2(grays[(n, s)])
            lines.append(f"static const uint8_t WX{s}AA_{c_name(n)}[] PROGMEM = {{")
            for i in range(0, len(data), 16):
                lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
            lines += ["};", ""]
        lines.append(f"static const uint8_t *const WEATHER_ICONS_{s}_AA[WX_COUNT] = {{")
        lines += [f"    WX{s}AA_{c_name(n)}," for n in ORDER]
        lines += ["};", ""]
    lines += ["#endif  // INK_GREY", ""]
    OUT.write_text("\n".join(lines))
    print(f"{len(ORDER)} Symbole in {len(SIZES)} Grössen nach {OUT.relative_to(ROOT)}")

    if args.preview:
        scale, pad = 4, 8
        cols = 4
        cell_w = (64 + 32 + 3 * pad)
        cell_h = 64 + 2 * pad
        rows = (len(ORDER) + cols - 1) // cols
        sheet = Image.new("L", (cols * cell_w, rows * cell_h), 255)
        for i, n in enumerate(ORDER):
            x = (i % cols) * cell_w + pad
            y = (i // cols) * cell_h + pad
            sheet.paste(images[(n, 64)].convert("L"), (x, y))
            sheet.paste(images[(n, 32)].convert("L"), (x + 64 + pad, y + 16))
        sheet = sheet.resize((sheet.width * scale, sheet.height * scale), Image.NEAREST)
        sheet.save(args.preview)
        print(f"Vorschau nach {args.preview}")


if __name__ == "__main__":
    main()
