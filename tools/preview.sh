#!/bin/sh
# Zeichnet das Dashboard mit den Beispielwerten auf dem Rechner und schreibt
# vorschau.png (Winter links, Sommer rechts, 2-fach vergrössert).
#
#   tools/preview.sh [ausgabe.png]          schwarz/weiss
#   tools/preview.sh --grey [ausgabe.png]   4 Graustufen (INK_GREY)
#   tools/preview.sh --json nachricht.json [ausgabe.png]
#                                           eine Nachricht von HA, Graustufen
#
# Braucht einen C++-Compiler, Adafruit GFX aus .pio/libdeps (einmal
# «pio run» vorher; für --json «pio run -e inkdash») und tools/.venv mit Pillow.
set -e
cd "$(dirname "$0")/.."
DEFS=""
JSON=""
EXTRA=""
if [ "$1" = "--grey" ]; then
  DEFS="-DINK_GREY"
  shift
elif [ "$1" = "--json" ]; then
  JSON="$2"
  DEFS="-DINK_GREY -DINK_MESSAGE"
  EXTRA="src/message.cpp -I .pio/libdeps/inkdash/ArduinoJson/src -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0"
  shift 2
fi
OUT="${1:-vorschau.png}"
GFX=".pio/libdeps/displaytest/Adafruit GFX Library/src"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
c++ -std=c++17 -O1 -DARDUINO=100 $DEFS -w \
  -I tools/preview/shim -I "$GFX" -I src \
  tools/preview/main.cpp src/dashboard.cpp src/text.cpp src/fonts.cpp "$GFX/Adafruit_GFX.cpp" \
  $EXTRA -o "$TMP/preview"
if [ -n "$JSON" ]; then
  "$TMP/preview" --json "$JSON" "$TMP/winter.pgm"
  cp "$TMP/winter.pgm" "$TMP/summer.pgm"
else
  "$TMP/preview" "$TMP/winter.pgm" "$TMP/summer.pgm"
fi
tools/.venv/bin/python - "$TMP" "$OUT" <<'PY'
import sys
from PIL import Image
tmp, out = sys.argv[1], sys.argv[2]
a = Image.open(f"{tmp}/winter.pgm").convert("L")
b = Image.open(f"{tmp}/summer.pgm").convert("L")
pad = 16
sheet = Image.new("L", (a.width + b.width + 3 * pad, a.height + 2 * pad), 200)
sheet.paste(a, (pad, pad))
sheet.paste(b, (a.width + 2 * pad, pad))
sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST)
sheet.save(out)
print(f"Vorschau nach {out}")
PY
