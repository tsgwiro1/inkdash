# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.3.0] - 2027-01-01

### Added

- inkdash 2: Taster an D8 blättert durch drei Seiten. Seite 2 «Räume» mit
  Temperatur und Feuchte und allen Fenstern und Türen, Seite 3 «Auto und
  Heizung» mit Ladestand, Ladeplan, Wärmepumpe, Warmwasser, Aussen- und
  Mitteltemperatur und den Speicherfühlern S1–S4. Nach 5 Minuten ohne Druck
  wieder Seite 1. Punkte in der Kopfzeile zeigen die Seite. Die Nachricht
  trägt die Seiten als `p2` und `p3`, der Blueprint hat dafür den Abschnitt
  «Weitere Seiten».
- Der Taster weckt das Gerät über die Pin-Erkennung und kostet im
  Ruhezustand keinen Strom (weiter 9 µA). Er ist entprellt: Ein Druck zählt,
  wenn er nach 30 ms noch anliegt und das Display nicht gerade auffrischt.
- STATUS meldet die angezeigte Seite (`pg`) und zählt Flanken und Drücke des
  Tasters (`be`, `bp`).
- Nach einem Neustart des Geräts kommen die Daten sofort statt erst nach bis
  zu 15 Minuten: Das Gerät meldet im Advertising «wartet auf Daten», die
  Integration schickt dann die letzte Nachricht noch einmal.

### Changed

- Nachrichten bis 4 KB statt 2 KB (Firmware und Integration).
- Die Vorschau (`tools/preview.sh`) zeichnet alle Seiten nebeneinander.

## [0.2.0] - 2027-01-01

### Added

- Firmware für inkdash 2 auf dem Seeed XIAO nRF52840 (`pio run -e
  inkdash2`): wirbt alle 2 s über Bluetooth, nimmt die Nachricht von Home
  Assistant über eine eigene GATT-Schnittstelle an, zeichnet die geänderten
  Bereiche und schläft dazwischen. Akku und Spannung als BTHome im
  Advertising, Updates über Bluetooth (DFU). Protokoll: `docs/ble.md`.
- Integration `inkdash` für Home Assistant (`custom_components/inkdash`,
  installierbar über HACS): findet das Gerät über Bluetooth und schreibt
  mit dem Dienst `inkdash.send`, auch über ESPHome-Proxys. Sendet nur, wenn
  sich der Inhalt geändert hat, sonst nach der halben Zeit von `cfg.stale`.
- Firmware-Update über Bluetooth, auch über ESPHome-Proxys: Dienst
  `inkdash.update_firmware` (Gerät, URL einer `firmware.zip`) und eine
  Update-Entität, die neue GitHub-Releases mit `inkdash2-<Version>.zip`
  anbietet. Die Firmware startet dafür mit CTRL `0x10` den Bootloader so,
  dass er für jeden Proxy sichtbar wirbt.
- Icon der Integration (`custom_components/inkdash/brand/`, ab Home
  Assistant 2026.3), gezeichnet von `tools/make_icon.py`.
- Blueprint: Feld «inkdash 2 (Bluetooth)». Ist ein Gerät gewählt, geht die
  Nachricht über `inkdash.send` statt per MQTT.
- Testfirmware für inkdash 2 auf dem Seeed XIAO nRF52840
  (`pio run -e xiaotest`): zeichnet das Beispielbild, sendet Akkustand und
  Spannung als BTHome über BLE und nimmt Firmware-Updates über BLE an.
  Schickt den unbenutzten QSPI-Flash in den Tiefschlaf. Die Variante
  `xiaotest_off` schaltet nach dem Bild ganz ab, zum Messen des Ruhestroms.
- Umbauschema `hardware/inkdash2-umbau.svg`: Room Meter Plus als Akkuträger,
  XIAO an Stelle des ESP-12F, Displaykabel direkt am XIAO.

### Changed

- Blueprint schickt die Nachricht sofort, wenn ein Fenster oder eine Türe
  auf- oder zugeht, nicht erst zur nächsten Fünf-Minuten-Marke. Eine
  Änderung erscheint damit nach höchstens einem Abholintervall statt nach
  bis zu zweien. Jede einzelne Änderung löst aus, auch mehrere kurz
  nacheinander (Modus `queued`).

## [0.1.0] - 2026-12-10

### Added

- Firmware (`pio run`): holt bei jedem Aufwachen die retained Nachricht von
  Home Assistant, zeichnet nur geänderte Bereiche, übernimmt Takt und
  Anzeige aus `cfg` innerhalb fester Grenzen und schläft. Ohne Nachricht
  bleibt das Bild stehen, die Kopfzeile zeigt nach der Schwelle den Stand.
  Einrichtungsportal, Akkumessung, WLAN mit gemerktem Kanal und Anmeldung in
  Home Assistant (Akku, Spannung, WLAN-Signal, Intervall, Alter der Daten)
  übernommen aus FilaHygro. Serielle Ausgabe nur mit `-D INK_DEBUG`.

- Displaytest: zeichnet das Dashboard mit Beispielwerten in vier Schritten,
  RESET geht weiter. Prüft Belegung, Display, Schriften, Layout und das
  Neuzeichnen je Bereich, bevor Home Assistant angebunden ist.
  `pio run -e displaytest`.
- Neuzeichnen je Bereich: Das Bild ist in sechs Bereiche geteilt; neu
  gezeichnet werden nur die, deren Pixel sich geändert haben, in einem
  Teilbild vom ersten bis zum letzten geänderten Bereich. Mit Graustufen
  flackert so nur, wo sich etwas tut. Der Stand der Daten
  steht deshalb nur bei veralteten Daten in der Kopfzeile, hervorgehoben.
- Dashboard auf einer Seite: Wetter mit Symbol, 24-h-Verlauf und Prognose
  für vier Tage, Energie, drei Räume, unten Auto nur eingesteckt und offene
  Fenster/Türen nur wenn offen.
- Eigene Wettersymbole für alle Zustände der weather-Entität von Home
  Assistant, als SVG (`assets/weather/`) und als Bitmaps mit 4 Graustufen
  in 64 und 32 px (`tools/weather_icons.py`, `tools/icons_to_header.py`).
- Schrift Inter in sechs Grössen mit Latin-1, also mit Umlauten und °,
  dazu → … – ↑ ↓ (`tools/make_fonts.py`), kantengeglättet.
- 4 Graustufen über GxEPD2_4G: Schrift und Wettersymbole kantengeglättet.
- Datenformat der Nachricht von Home Assistant ans Display
  (`docs/datenformat.md`) und Blueprint, der sie baut und alle fünf
  Minuten retained an `inkdash/<Gerätename>/screen` schickt
  (`homeassistant/blueprints/inkdash_publish.yaml`). Takt und Anzeige
  kommen mit der Nachricht (`cfg`): Schlaf bis zum nächsten Aufwachen nach
  Tag- und Nachtzeiten aus dem Blueprint, täglicher Vollrefresh, Schwelle
  für veraltete Daten.
- Vorschau auf dem Rechner (`tools/preview.sh`): dieselbe Zeichenroutine
  wie auf dem Gerät, Ausgabe als PNG.

[Unreleased]: https://github.com/tsgwiro1/inkdash/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/tsgwiro1/inkdash/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/tsgwiro1/inkdash/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/tsgwiro1/inkdash/releases/tag/v0.1.0
