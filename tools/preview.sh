#!/bin/sh
# Zeichnet die Seiten mit den Beispielwerten auf dem Rechner und schreibt
# vorschau.png (Seite 1 Winter und Sommer, dann Seiten 2 und 3, 2-fach
# vergrössert).
#
#   tools/preview.sh [ausgabe.png]
#   tools/preview.sh --json nachricht.json [ausgabe.png]   eine Nachricht von HA
#
# Braucht einen C++-Compiler, Adafruit GFX und ArduinoJson aus .pio/libdeps
# (einmal «pio run» vorher) und tools/.venv mit Pillow.
set -e
cd "$(dirname "$0")/.."
DEFS=""
JSON=""
EXTRA=""
if [ "$1" = "--json" ]; then
  JSON="$2"
  DEFS="-DINK_MESSAGE"
  EXTRA="src/message.cpp -I .pio/libdeps/inkdash/ArduinoJson/src -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0"
  shift 2
fi
OUT="${1:-vorschau.png}"
GFX=".pio/libdeps/inkdash/Adafruit GFX Library/src"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
c++ -std=c++17 -O1 -DARDUINO=100 $DEFS -w \
  -I tools/preview/shim -I "$GFX" -I src \
  tools/preview/main.cpp src/dashboard.cpp src/pages.cpp src/view.cpp src/text.cpp src/fonts.cpp "$GFX/Adafruit_GFX.cpp" \
  $EXTRA -o "$TMP/preview"
if [ -n "$JSON" ]; then
  "$TMP/preview" --json "$JSON" "$TMP"
else
  "$TMP/preview" "$TMP"
fi
tools/.venv/bin/python - "$TMP" "$OUT" <<'PY'
import glob, sys
from PIL import Image
tmp, out = sys.argv[1], sys.argv[2]
files = sorted(glob.glob(f"{tmp}/*.pgm"), key=lambda p: int(p.rsplit("/", 1)[1][:-4]))
pics = [Image.open(f).convert("L") for f in files]
pad = 16
w, h = pics[0].size
sheet = Image.new("L", (len(pics) * (w + pad) + pad, h + 2 * pad), 200)
for i, pic in enumerate(pics):
    sheet.paste(pic, (pad + i * (w + pad), pad))
sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST)
sheet.save(out)
print(f"Vorschau nach {out}")
PY
