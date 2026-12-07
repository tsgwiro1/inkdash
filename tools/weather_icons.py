#!/usr/bin/env python3
"""
Erzeugt die Wettersymbole als SVG (64 x 64, schwarz auf weiss) nach
assets/weather/. Ein Symbol je Zustand der weather-Entität von Home Assistant.

Stil: flach und gefüllt wie die Symbole von MeteoSwiss, aber eigene Formen.
Gebaut für ein Schwarz-Weiss-ePaper: keine Verläufe, keine feinen Linien,
Wolken vor Sonne oder Mond mit weissem Rand, damit sich die Formen trennen.

    python3 tools/weather_icons.py
"""

import math
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "assets" / "weather"
K = "#000"
W = "#fff"

# Wolke in eigenen Koordinaten, Breite ~50, Höhe ~30, Unterkante flach bei y=30
CLOUD = [("c", 11, 20, 10), ("c", 26, 14, 13), ("c", 41, 21, 9), ("r", 11, 16, 30, 14)]


def _shapes(parts, x, y, s, **attr):
    a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in attr.items())
    out = []
    for p in parts:
        if p[0] == "c":
            _, cx, cy, r = p
            out.append(f'<circle cx="{x + cx * s:.2f}" cy="{y + cy * s:.2f}" r="{r * s:.2f}" {a}/>')
        else:
            _, rx, ry, w, h = p
            out.append(f'<rect x="{x + rx * s:.2f}" y="{y + ry * s:.2f}" width="{w * s:.2f}" height="{h * s:.2f}" {a}/>')
    return out


def cloud(x, y, s=1.0, solid=True, halo=4):
    """Gefüllte Wolke; mit weissem Rand, damit sie sich von dem dahinter abhebt."""
    out = _shapes(CLOUD, x, y, s, fill=W, stroke=W, stroke_width=halo * 2)
    if solid:
        out += _shapes(CLOUD, x, y, s, fill=K)
    else:
        # Umriss: schwarz mit Rand, innen weiss
        out += _shapes(CLOUD, x, y, s, fill=K, stroke=K, stroke_width=0)
        inner = [(p[0], *p[1:3], p[3] - 3 / s) if p[0] == "c" else ("r", p[1], p[2] + 3 / s, p[3], p[4] - 6 / s) for p in CLOUD]
        out += _shapes(inner, x, y, s, fill=W)
    return out


def sun(cx, cy, r, ray_in, ray_out, w=4):
    out = [f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{K}"/>']
    for i in range(8):
        a = i * math.pi / 4
        out.append(
            f'<line x1="{cx + math.cos(a) * ray_in:.2f}" y1="{cy + math.sin(a) * ray_in:.2f}" '
            f'x2="{cx + math.cos(a) * ray_out:.2f}" y2="{cy + math.sin(a) * ray_out:.2f}" '
            f'stroke="{K}" stroke-width="{w}" stroke-linecap="round"/>'
        )
    return out


def moon(cx, cy, r, dx, dy):
    """Sichel: Kreis, aus dem ein gleich grosser, versetzter Kreis
    ausgeschnitten ist. Als Pfad aus zwei Bögen, ohne Maske, weil nicht jeder
    Rasterizer Masken kann."""
    d = math.hypot(dx, dy)
    h = math.sqrt(r * r - (d / 2) ** 2)
    mx, my = cx + dx / 2, cy + dy / 2
    nx, ny = -dy / d, dx / d
    p1 = (mx + h * nx, my + h * ny)
    p2 = (mx - h * nx, my - h * ny)
    path = (f"M{p1[0]:.2f} {p1[1]:.2f} A{r} {r} 0 1 1 {p2[0]:.2f} {p2[1]:.2f} "
            f"A{r} {r} 0 0 0 {p1[0]:.2f} {p1[1]:.2f} Z")
    return [f'<path d="{path}" fill="{K}"/>']


def drops(points, length=9, w=4):
    """Schräge Regenstriche, unten links nach oben rechts geneigt."""
    out = []
    for x, y in points:
        out.append(
            f'<line x1="{x}" y1="{y}" x2="{x - length * 0.4:.2f}" y2="{y + length}" '
            f'stroke="{K}" stroke-width="{w}" stroke-linecap="round"/>'
        )
    return out


def flakes(points, r=6, w=3.2):
    out = []
    for x, y in points:
        for i in range(3):
            a = math.pi / 2 + i * math.pi / 3
            out.append(
                f'<line x1="{x - math.cos(a) * r:.2f}" y1="{y - math.sin(a) * r:.2f}" '
                f'x2="{x + math.cos(a) * r:.2f}" y2="{y + math.sin(a) * r:.2f}" '
                f'stroke="{K}" stroke-width="{w}" stroke-linecap="round"/>'
            )
    return out


def bolt(x, y, s=1.0):
    pts = [(8, 0), (0, 13), (6, 13), (2, 24), (14, 9), (8, 9), (12, 0)]
    p = " ".join(f"{x + px * s:.2f},{y + py * s:.2f}" for px, py in pts)
    return [f'<polygon points="{p}" fill="{W}" stroke="{W}" stroke-width="5" stroke-linejoin="round"/>',
            f'<polygon points="{p}" fill="{K}"/>']


def bars(rows, w=4):
    return [f'<line x1="{x1}" y1="{y}" x2="{x2}" y2="{y}" stroke="{K}" stroke-width="{w}" stroke-linecap="round"/>'
            for x1, x2, y in rows]


def dots(points, r=2.8):
    return [f'<circle cx="{x}" cy="{y}" r="{r}" fill="{K}"/>' for x, y in points]


def wind():
    paths = [
        "M6 22 H38 a7 7 0 1 0 -7 -7",
        "M6 34 H50 a7 7 0 1 1 -7 7",
        "M12 46 H30 a5 5 0 1 1 -5 5",
    ]
    return [f'<path d="{d}" fill="none" stroke="{K}" stroke-width="4.5" stroke-linecap="round"/>' for d in paths]


def exceptional():
    return [
        f'<path d="M32 8 L58 54 H6 Z" fill="{K}" stroke="{K}" stroke-width="5" stroke-linejoin="round"/>',
        f'<rect x="29.5" y="24" width="5" height="16" rx="2" fill="{W}"/>',
        f'<circle cx="32" cy="46" r="3" fill="{W}"/>',
    ]


# Wolke unten mit Niederschlag: Wolke oben, Platz für eine Reihe darunter
def precip_cloud():
    return cloud(6, 6, 1.04)


ICONS = {
    "sunny": sun(32, 32, 12, 18, 26),
    "clear-night": moon(30, 32, 20, 11, -8),
    "partlycloudy": sun(22, 22, 10, 15, 21, w=3.5) + cloud(12, 28, 0.98),
    "partlycloudy-night": moon(24, 22, 15, 8, -6) + cloud(12, 28, 0.98),
    "cloudy": cloud(18, 8, 0.82) + cloud(4, 26, 1.0),
    "fog": cloud(7, 6, 1.0) + bars([(10, 54, 46), (16, 48, 55)]),
    "rainy": precip_cloud() + drops([(22, 44), (34, 44), (46, 44)]),
    "pouring": precip_cloud() + drops([(16, 43), (26, 43), (36, 43), (46, 43), (56, 43)], length=12),
    "snowy": precip_cloud() + flakes([(15, 50), (32, 53), (49, 50)]),
    "snowy-rainy": precip_cloud() + drops([(22, 44)]) + flakes([(33, 51)]) + drops([(48, 44)]),
    "hail": precip_cloud() + dots([(18, 46), (30, 50), (42, 46), (24, 56), (36, 57)]),
    "lightning": precip_cloud() + bolt(26, 30, 1.25),
    "lightning-rainy": precip_cloud() + drops([(16, 45), (50, 45)]) + bolt(26, 30, 1.25),
    "windy": wind(),
    "windy-variant": cloud(14, 2, 0.75) + [
        f'<path d="M6 38 H44 a6 6 0 1 0 -6 -6" fill="none" stroke="{K}" stroke-width="4.5" stroke-linecap="round"/>',
        f'<path d="M12 49 H48 a5 5 0 1 1 -5 5" fill="none" stroke="{K}" stroke-width="4.5" stroke-linecap="round"/>',
    ],
    "exceptional": exceptional(),
}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, parts in ICONS.items():
        svg = (
            '<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">\n'
            f'<rect width="64" height="64" fill="{W}"/>\n' + "\n".join(parts) + "\n</svg>\n"
        )
        (OUT / f"{name}.svg").write_text(svg)
    print(f"{len(ICONS)} Symbole nach {OUT}")


if __name__ == "__main__":
    main()
