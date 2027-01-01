# inkdash 🖼️🏠

![Version](https://img.shields.io/badge/version-v0.3.0-blue.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)
![Platform](https://img.shields.io/badge/platform-ESP8266%20%7C%20nRF52840-lightgrey.svg)
![HACS](https://img.shields.io/badge/HACS-Custom-orange.svg)

> Ein ePaper auf dem Schreibtisch, das auf einen Blick zeigt, was im Haus
> gerade gilt – Wetter, Energie, Räume, offene Fenster – und dabei lange
> aus einer Li-Ion-Zelle läuft.

Zwei Varianten auf derselben Platine:

| | inkdash | inkdash 2 |
|---|---|---|
| Rechner | ESP-12F (ESP8266) | Seeed XIAO nRF52840 |
| Weg von Home Assistant | WLAN, MQTT retained; das Gerät holt alle paar Minuten ab | Bluetooth, auch über ESPHome-Proxys; Home Assistant schreibt, wenn sich etwas ändert |
| Seiten | eine | drei, ein Taster blättert: Dashboard, Räume, Auto und Heizung |
| Strom | 44 µA im Schlaf, ~9 mAh am Tag (geschätzt) | 9 µA zwischen den Sendungen, unter 1 mAh am Tag (geschätzt) |
| Stand | Version 0.1.0 | Version 0.3.0 |

> 🚧 **inkdash 2 in Erprobung.** Firmware, Integration für Home Assistant
> und Firmware-Updates über die Bluetooth-Proxys laufen auf dem umgebauten
> Gerät. Offen sind Langzeitwerte: Akkukurve und Empfang im Gehäuse.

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
 Home Assistant
 ┌────────────────────────────┐   MQTT retained     ┌──────────────────────┐
 │ Blueprint baut ein         │ ──────────────────▶ │ inkdash: wacht auf,  │
 │ kompaktes JSON mit allen   │                     │ holt ab, zeichnet,   │
 │ Werten der Seite           │                     │ schläft              │
 │                            │   Bluetooth         ├──────────────────────┤
 │ Integration inkdash        │ ──────────────────▶ │ inkdash 2: wirbt,    │
 │ (Dienst inkdash.send)      │  über ESPHome-Proxy │ nimmt an, zeichnet,  │
 └────────────────────────────┘                     │ schläft              │
              ▲                                     └──────────────────────┘
              └─────── Akku (MQTT-Discovery bzw. BTHome) ──────┘
```

Dieselbe Nachricht, dieselbe Seite: Home Assistant entscheidet, *was*
angezeigt wird, die Firmware nur, *wie*.
Neue Werte heissen: Automation ändern, nicht neu flashen. Warum es so gebaut
ist, steht in [docs/entscheidungen.md](docs/entscheidungen.md).

## 🚀 Schnellstart

Voraussetzung: [PlatformIO](https://platformio.org/).

```bash
git clone https://github.com/tsgwiro1/inkdash.git
cd inkdash
pio run -t upload                    # inkdash (ESP-12F), über USB-Seriell-Adapter 3.3 V
pio run -e inkdash2 -t upload        # inkdash 2 (XIAO nRF52840), über USB-C
```

Für inkdash 2 kommt die Integration in Home Assistant dazu: dieses
Repository in HACS als benutzerdefiniertes Repository (Integration)
eintragen und inkdash installieren. Alles Weitere, auch Adapter und
Flash-Modus des ESP-12F, steht in [docs/installation.md](docs/installation.md).

Das Bild lässt sich auch ohne Gerät auf dem Rechner erzeugen:

```bash
tools/preview.sh vorschau.png
```

## 🔌 Hardware

Platine «Room Meter Plus» Rev 1.0 mit Haltern für 18650-Zellen,
TP4056-Lademodul und einem ePaper GooDisplay GDEW0371W7 (3.7", 240 × 416,
4 Graustufen).

- **inkdash:** mit ESP-12F, wie die Platine gebaut wurde.
- **inkdash 2:** ESP-12F und alles ausser Akkuhalter, Strommessung (J6) und
  TP4056 ausgelötet; ein Seeed XIAO nRF52840 sitzt an Stelle des ESP, das
  Displaykabel hängt direkt daran. Schema:
  [hardware/inkdash2-umbau.svg](hardware/inkdash2-umbau.svg).

Beschreibung, Belegung und Messwerte in [hardware/README.md](hardware/README.md).

## 📚 Dokumentation

| Datei | Inhalt |
|---|---|
| [docs/installation.md](docs/installation.md) | Bauen, flashen, Integration installieren |
| [docs/datenformat.md](docs/datenformat.md) | Die Nachricht von Home Assistant ans Display, und der Blueprint dazu |
| [docs/ble.md](docs/ble.md) | inkdash 2: Bluetooth-Protokoll, wann Home Assistant sendet |
| [docs/entscheidungen.md](docs/entscheidungen.md) | Warum es so gebaut ist – Datenweg, eine Seite, Symbole, Schrift, Strom |
| [docs/werkzeuge.md](docs/werkzeuge.md) | Wettersymbole, Schriften und Vorschau neu erzeugen |
| [hardware/README.md](hardware/README.md) | Platine, Belegung, Umbau auf inkdash 2, Ruhestrom |
| [CHANGELOG.md](CHANGELOG.md) | Was sich je Version geändert hat |

## 🧬 Herkunft

Die Platine entstand 2021 als Raumsensor «Room Meter Plus» von Roger Widmer
und Michael Tanner; mit angeschlossenem ePaper zeigte sie die Werte des
Sensors an. inkdash verwendet dieselbe Hardware mit neuer Firmware,
inkdash 2 dieselbe Platine mit einem anderen Rechner.

Wettersymbole sind eigene Zeichnungen. Schrift:
[Inter](https://github.com/rsms/inter) von The Inter Project Authors, SIL
Open Font License 1.1 ([assets/fonts/OFL.txt](assets/fonts/OFL.txt)).

## 📄 Lizenz

MIT – siehe [LICENSE](LICENSE). Die Schrift Inter steht unter der SIL Open
Font License 1.1.
