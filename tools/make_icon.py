"""Icon der Integration inkdash zeichnen: assets/icon.svg und die PNG in
custom_components/inkdash/brand/ (Home Assistant ab 2026.3).

    tools/.venv/bin/python tools/make_icon.py
"""

from pathlib import Path

import cairosvg

ROOT = Path(__file__).resolve().parent.parent
BRAND = ROOT / "custom_components" / "inkdash" / "brand"

PAPER = "#ecebe4"
BLUE = "#03a9f4"


def svg(bezel: str, ink: str) -> str:
    rays = "".join(
        f'<line x1="{92 + 23 * dx:.1f}" y1="{94 + 23 * dy:.1f}" '
        f'x2="{92 + 30 * dx:.1f}" y2="{94 + 30 * dy:.1f}"/>'
        for dx, dy in [(1, 0), (0.707, 0.707), (0, 1), (-0.707, 0.707),
                       (-1, 0), (-0.707, -0.707), (0, -1), (0.707, -0.707)]
    )
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
  <!-- Gerät mit ePaper -->
  <rect x="34" y="14" width="176" height="222" rx="24" fill="{bezel}"/>
  <rect x="48" y="30" width="148" height="172" rx="9" fill="{PAPER}"/>
  <!-- Kopfzeile: Datum und Akku -->
  <rect x="60" y="42" width="62" height="8" rx="4" fill="#5c5f66"/>
  <rect x="156" y="42" width="28" height="8" rx="4" fill="#9a9ca0"/>
  <!-- Sonne -->
  <circle cx="92" cy="94" r="15" fill="#8a8c90"/>
  <g stroke="#8a8c90" stroke-width="5" stroke-linecap="round">{rays}</g>
  <!-- Haus -->
  <path d="M124 122 L156 94 L188 122 Z" fill="{ink}"/>
  <rect x="132" y="118" width="48" height="42" fill="{ink}"/>
  <rect x="149" y="134" width="14" height="26" rx="2" fill="{PAPER}"/>
  <!-- vier Graustufen -->
  <rect x="60" y="172" width="22" height="18" rx="3" fill="{ink}"/>
  <rect x="86" y="172" width="22" height="18" rx="3" fill="#6b6e74"/>
  <rect x="112" y="172" width="22" height="18" rx="3" fill="#b3b4b6"/>
  <rect x="139" y="173" width="20" height="16" rx="3" fill="#ffffff" stroke="{ink}" stroke-width="2"/>
  <!-- Bluetooth -->
  <circle cx="200" cy="206" r="34" fill="{BLUE}" stroke="{bezel}" stroke-width="6"/>
  <polyline points="188,192 212,214 200,225 200,187 212,198 188,220" fill="none"
            stroke="#ffffff" stroke-width="5.5" stroke-linecap="round" stroke-linejoin="round"/>
</svg>
"""


def render(text: str, name: str) -> None:
    for scale, suffix in [(1, ""), (2, "@2x")]:
        cairosvg.svg2png(
            bytestring=text.encode(), write_to=str(BRAND / f"{name}{suffix}.png"),
            output_width=256 * scale, output_height=256 * scale,
        )


def main() -> None:
    BRAND.mkdir(parents=True, exist_ok=True)
    light = svg(bezel="#2d3138", ink="#2d3138")
    dark = svg(bezel="#c9ccd1", ink="#2d3138")
    (ROOT / "assets" / "icon.svg").write_text(light, encoding="utf-8")
    render(light, "icon")
    render(dark, "dark_icon")


if __name__ == "__main__":
    main()
