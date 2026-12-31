# Werkzeuge

Symbole und Schriften liegen als erzeugte Header in `src/`. Wer etwas daran
ändert, ändert die Quelle und erzeugt sie neu.

## Einrichten

```bash
python3 -m venv tools/.venv
tools/.venv/bin/pip install -r tools/requirements.txt
```

`cairosvg` braucht die Cairo-Bibliothek (`brew install cairo` auf macOS).

## Wettersymbole

```bash
tools/.venv/bin/python tools/weather_icons.py      # SVG nach assets/weather/
tools/.venv/bin/python tools/icons_to_header.py    # Bitmaps nach src/weather_icons.h
tools/.venv/bin/python tools/icons_to_header.py --preview symbole.png
```

Die Symbole entstehen aus wenigen Formen in `weather_icons.py` (Wolke, Sonne,
Mond, Tropfen, Flocke, Blitz). Wer eine Form ändert, ändert sie für alle
Symbole. Ein Symbol je Zustand der weather-Entität von Home Assistant, dazu
`partlycloudy-night`. Die Reihenfolge in `icons_to_header.py` ist der Index
in der Firmware: Neue Zustände nur hinten anfügen.

## Schriften

```bash
tools/.venv/bin/python tools/make_fonts.py         # nach src/fonts_aa.h
```

Grössen und Gewichte stehen in der Liste `FONTS`. FreeType rendert die
Glyphen in 256 Stufen, gerundet auf 2 Bit je Pixel für die 4 Graustufen
(`fonts_aa.h`, eigenes Format `InkFont`, gezeichnet von `src/text.cpp`). Zeichensatz Latin-1, dazu → … – ↑ ↓ auf
0x80–0x84; dieselbe Zuordnung steht in `src/text.cpp`.

## Vorschau

```bash
pio run                    # einmal, holt Adafruit GFX und ArduinoJson
tools/preview.sh vorschau.png
```

Übersetzt `src/dashboard.cpp` und Adafruit GFX für den Rechner und zeichnet
die Beispielwerte aus `src/demo.h` in einen `GFXcanvas8`. Das Bild ist
pixelgleich mit dem Display.

## Icon der Integration

```bash
tools/.venv/bin/python tools/make_icon.py
```

Zeichnet `assets/icon.svg` und daraus `icon.png`, `dark_icon.png` (je mit
`@2x`) in `custom_components/inkdash/brand/`. Home Assistant zeigt sie ab
Version 2026.3 für die Integration an.

