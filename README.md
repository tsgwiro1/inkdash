# inkdash 🖼️🏠

![Version](https://img.shields.io/badge/version-v0.1.0-blue.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)
![Platform](https://img.shields.io/badge/platform-ESP8266-lightgrey.svg)

> Ein ePaper auf dem Schreibtisch, das auf einen Blick zeigt, was im Haus
> gerade gilt – Wetter, Energie, Räume, offene Fenster – und dabei monatelang
> aus einer Li-Ion-Zelle läuft.

> 🚧 **Im Aufbau.** Die Firmware holt die Nachricht von Home Assistant,
> zeichnet nur geänderte Bereiche und schläft dazwischen. Strommessung und
> erste Version stehen noch aus.

![Vorschau mit Beispielwerten](docs/vorschau.png)

---

## 📖 Inhalt

- [Die Idee](#-die-idee)
- [Was es leisten soll – und was nicht](#-was-es-leisten-soll--und-was-nicht)
- [Aufbau](#-aufbau)
- [Schnellstart](#-schnellstart)
- [Hardware](#-hardware)
- [Dokumentation](#-dokumentation)
- [Herkunft](#-herkunft)
- [Lizenz](#-lizenz)

---

## 💡 Die Idee

Home Assistant weiss alles über das Haus, aber man muss das Handy oder den
Rechner aufmachen, um es zu sehen. Ein ePaper zeigt die wichtigsten Werte
dauerhaft, ohne zu leuchten und ohne Kabel.

| | |
|---|---|
| ⛅ **Wetter** | Symbol, Aussentemperatur, Verlauf der nächsten 24 h mit Niederschlag, Prognose für vier Tage |
| ⚡ **Energie** | PV, Hausakku, Netzbezug oder Einspeisung, Wärmepumpe mit COP, Speichertemperatur |
| 🏠 **Haus** | drei Raumtemperaturen |
| 🚗 **Auto** | Ladestand, Ziel, Reichweite und Ladeplan – nur wenn eingesteckt |
| 🪟 **Fenster und Türen** | was offen ist – oder ein Haken, wenn alles zu ist |

## ⚖️ Was es leisten soll – und was nicht

**Soll leisten:** Eine Seite, die ohne Bedienung aktuell bleibt und mit einer
Ladung deutlich über ein halbes Jahr läuft.

**Leistet nicht:** Steuern. Das Display zeigt an, es schaltet nichts. Und es
rechnet nichts aus, was Home Assistant schon weiss.

## 🧱 Aufbau

```
 Home Assistant                          inkdash
 ┌────────────────────────────┐          ┌──────────────────────────┐
 │ Automation baut ein        │  MQTT    │ wacht auf, holt die       │
 │ kompaktes JSON mit allen   │ retained │ letzte Nachricht, zeichnet│
 │ Werten der Seite           │ ───────▶ │ nur bei Änderung, meldet  │
 └────────────────────────────┘          │ seinen Akku, schläft      │
              ▲                          └──────────────────────────┘
              └──────────── Akku, Discovery ─────────┘
```

Home Assistant entscheidet, *was* angezeigt wird, die Firmware nur, *wie*.
Neue Werte heissen: Automation ändern, nicht neu flashen. Warum es so gebaut
ist, steht in [docs/entscheidungen.md](docs/entscheidungen.md).

## 🚀 Schnellstart

Voraussetzung: [PlatformIO](https://platformio.org/) und ein
USB-Seriell-Adapter mit 3.3-V-Pegel.

```bash
git clone https://github.com/tsgwiro1/inkdash.git
cd inkdash
pio run -t upload                    # Firmware flashen
```

Wie der Adapter angeschlossen wird und wie das Gerät in den Flash-Modus
kommt, steht in [docs/installation.md](docs/installation.md).

Das Bild lässt sich auch ohne Gerät auf dem Rechner erzeugen:

```bash
tools/preview.sh vorschau.png
```

## 🔌 Hardware

Platine «Room Meter Plus» Rev 1.0 mit ESP-12F, zwei Haltern für
18650-Zellen und einem ePaper GooDisplay GDEW0371W7 (3.7", 240 × 416,
4 Graustufen). Beschreibung in [hardware/README.md](hardware/README.md).

**inkdash 2:** dieselbe Platine, umgebaut auf einen Seeed XIAO nRF52840.
Home Assistant schreibt die Nachricht über Bluetooth (auch über
ESPHome-Proxys), mit der Integration in `custom_components/inkdash`. Siehe
[docs/ble.md](docs/ble.md) und [docs/installation.md](docs/installation.md#inkdash-2).

## 📚 Dokumentation

| Datei | Inhalt |
|---|---|
| [docs/installation.md](docs/installation.md) | Bauen, Adapter anschliessen, flashen |
| [docs/datenformat.md](docs/datenformat.md) | Die Nachricht von Home Assistant ans Display, und der Blueprint dazu |
| [docs/ble.md](docs/ble.md) | inkdash 2: Bluetooth-Protokoll, wann Home Assistant sendet |
| [docs/entscheidungen.md](docs/entscheidungen.md) | Warum es so gebaut ist – Datenweg, eine Seite, Symbole, Schrift, Strom |
| [docs/werkzeuge.md](docs/werkzeuge.md) | Wettersymbole, Schriften und Vorschau neu erzeugen |
| [hardware/README.md](hardware/README.md) | Platine, Belegung, Umbau |
| [CHANGELOG.md](CHANGELOG.md) | Was sich je Version geändert hat |

## 🧬 Herkunft

Die Platine entstand 2021 als Raumsensor «Room Meter Plus» von Roger Widmer
und Michael Tanner; mit angeschlossenem ePaper zeigte sie die Werte des
Sensors an. inkdash verwendet dieselbe Hardware mit neuer Firmware.

Wettersymbole sind eigene Zeichnungen. Schrift:
[Inter](https://github.com/rsms/inter) von The Inter Project Authors, SIL
Open Font License 1.1 ([assets/fonts/OFL.txt](assets/fonts/OFL.txt)).

## 📄 Lizenz

MIT – siehe [LICENSE](LICENSE). Die Schrift Inter steht unter der SIL Open
Font License 1.1.
