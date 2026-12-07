# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Displaytest: zeichnet das Dashboard mit Beispielwerten in vier Schritten,
  RESET geht weiter. Prüft Belegung, Display, Schriften, Layout und das
  Neuzeichnen je Bereich, bevor Home Assistant angebunden ist.
  `pio run -e displaytest4g` mit 4 Graustufen (Vorgabe), `pio run -e
  displaytest` schwarz/weiss.
- Neuzeichnen je Bereich: Das Bild ist in sechs Bereiche geteilt; neu
  gezeichnet werden nur die, deren Pixel sich geändert haben. Mit
  Graustufen flackert so nur, wo sich etwas tut. Der Stand der Daten
  steht deshalb nur bei veralteten Daten in der Kopfzeile, hervorgehoben.
- Dashboard auf einer Seite: Wetter mit Symbol, 24-h-Verlauf und Prognose
  für vier Tage, Energie, drei Räume, unten Auto nur eingesteckt und offene
  Fenster/Türen nur wenn offen.
- Eigene Wettersymbole für alle Zustände der weather-Entität von Home
  Assistant, als SVG (`assets/weather/`) und als 1-Bit-Bitmaps in 64 und
  32 px (`tools/weather_icons.py`, `tools/icons_to_header.py`).
- Schrift Inter in sechs Grössen mit Latin-1, also mit Umlauten und °,
  dazu → … – ↑ ↓ (`tools/make_fonts.py`); kantengeglättet für Graustufen,
  als 1 Bit eine Stufe kräftiger.
- 4 Graustufen über GxEPD2_4G: Schrift und Wettersymbole kantengeglättet.
- Datenformat der Nachricht von Home Assistant ans Display
  (`docs/datenformat.md`) und Blueprint, der sie baut und alle fünf
  Minuten retained an `inkdash/<Gerätename>/screen` schickt
  (`homeassistant/blueprints/inkdash_publish.yaml`). Takt und Anzeige
  kommen mit der Nachricht (`cfg`): Schlaf bis zum nächsten Aufwachen nach
  Tag- und Nachtzeiten aus dem Blueprint, täglicher Vollrefresh, Schwelle
  für veraltete Daten, Graustufen ein oder aus.
- Vorschau auf dem Rechner (`tools/preview.sh`): dieselbe Zeichenroutine
  wie auf dem Gerät, Ausgabe als PNG.
