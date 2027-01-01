# Datenformat

Home Assistant schickt dem Display eine einzige MQTT-Nachricht mit allem,
was die Seite zeigt. Das Gerät rechnet nichts aus, es zeichnet nur.

## Topic

```
inkdash/<gerätename>/screen
```

- **retained:** Der Broker hält die letzte Nachricht. Das Gerät bekommt sie
  sofort nach dem Abonnieren und muss nicht warten, bis Home Assistant
  etwas schickt.
- `<gerätename>` ist derselbe Name, unter dem sich das Gerät später in Home
  Assistant anmeldet.

## Nachricht

JSON, UTF-8, ohne Leerzeichen gut 1 KB. Kurze Schlüssel, weil das Gerät die
Nachricht im RAM hält.

```json
{
  "v": 1,
  "ts": 1765121880,
  "date": "Mo 7. Dez",
  "hm": "16:38",
  "w": {
    "i": "cloudy",
    "c": "bedeckt",
    "t": -0.2,
    "hi": 0.1,
    "lo": -0.8,
    "h": [0.1, 0.0, 0.0, -0.1, -0.2, "…24 Werte"],
    "r": [0, 0, 0, 0, 0, "…24 Werte"]
  },
  "f": [["Di", "cloudy", 0.9, -2.2], ["Mi", "snowy-rainy", 3.8, -0.8],
        ["Do", "rainy", 7.5, 3.6], ["Fr", "rainy", 6.9, 1.5]],
  "e": {"pv": 0, "grid": 990, "bat": 5, "wp": 520, "cop": 5.2, "tank": 29.4},
  "rm": [["Wohnen", 21.6], ["Dach", 19.8], ["Technik", 19.7]],
  "car": {"n": "Auto", "soc": 40, "tg": 80, "km": 182, "s": "Plan 06:00 → 80 %"},
  "o": ["Küche", "Kellertür"],
  "cfg": {"sl": 300, "full": 340, "stale": 1800}
}
```

| Schlüssel | Inhalt |
|---|---|
| `v` | Version des Formats, jetzt 1. Ein Gerät, das die Version nicht kennt, zeichnet nicht. |
| `ts` | Zeitpunkt der Nachricht, Unix-Sekunden. Lebenszeichen: Bleibt er zu lange gleich, sind die Daten veraltet. |
| `date` | Datum für die Kopfzeile, fertig formatiert |
| `hm` | Uhrzeit der Daten, fertig formatiert. Das Display zeigt sie nur, wenn die Daten veraltet sind: Sonst änderte sich die Kopfzeile mit jeder Nachricht und flackerte. |
| `w.i` | Wettersymbol: Zustand der weather-Entität, dazu `partlycloudy-night` |
| `w.c` | Wetter als Text |
| `w.t`, `w.hi`, `w.lo` | Aussentemperatur jetzt, Höchst- und Tiefstwert heute, °C |
| `w.h`, `w.r` | Temperatur (°C) und Niederschlag (mm/h) der nächsten 24 Stunden |
| `f` | Prognose der nächsten vier Tage: Tag, Symbol, Höchst-, Tiefstwert |
| `e.pv` | PV-Leistung, W |
| `e.grid` | Netz, W: positiv Bezug, negativ Einspeisung |
| `e.bat` | Hausakku, % |
| `e.wp`, `e.cop` | Wärmepumpe elektrisch (W) und COP |
| `e.tank` | Speichertemperatur, °C |
| `rm` | drei Räume: Name, °C |
| `car` | nur wenn das Auto eingesteckt ist: Name, Ladestand, Ziel (%), Reichweite (km), Status als Text |
| `o` | Namen der offenen Fenster und Türen; leer, wenn alles zu ist |
| `cfg.sl` | Sekunden bis zum nächsten Aufwachen. Home Assistant rechnet Tag und Nacht aus und lässt das Gerät zum Ende der Nacht aufwachen. |
| `cfg.full` | Zähler, der einmal am Tag weiterspringt. Ändert er sich, zeichnet das Display das ganze Bild neu (gegen Geisterbilder). |
| `cfg.stale` | Sekunden ohne neue Nachricht (`ts` unverändert), nach denen die Daten als veraltet gelten |

## Weitere Seiten (inkdash 2)

inkdash 2 hat einen Taster und blättert durch bis zu drei Seiten. Alle
stehen in derselben Nachricht, das Gerät blättert ohne Home Assistant. Nach
5 Minuten ohne Druck zeigt es wieder Seite 1. Fehlt ein Schlüssel, gibt es
die Seite nicht; inkdash über WLAN überliest beide.

```json
"p2": {
  "r": [["Wohnzimmer", 21.6, 41], ["Schlafen", 20.9, 45]],
  "o": [["Küche", 1], ["Büro", 0], ["Haustüre", null]]
},
"p3": {
  "car": {"n": "Auto", "pl": 1, "ch": 0, "soc": 40, "tg": 80, "km": 182,
          "kw": null, "pt": "Plan 06:00 → 80 %"},
  "h": {"s": "Wärmepumpe steht (Keine Anforderung)", "el": 40, "th": 0,
        "cop": 0, "ww": 55.2, "ta": 5.8, "tm": 4.3,
        "sp": [54.5, 23.5, 23.3, 23.1], "m": ["Abtauung"]}
}
```

| Schlüssel | Inhalt |
|---|---|
| `p2.r` | Räume, höchstens 8: Name, °C, Feuchte % |
| `p2.o` | Fenster und Türen, höchstens 14: Name, 1 offen, 0 zu, `null` unbekannt |
| `p3.car` | Auto: Name, eingesteckt (`pl`), lädt (`ch`), Ladestand, Ziel (%), Reichweite (km), Ladeleistung (kW), Ladeplan als Text (`pt`, leer = keiner). Fehlt es, steht «kein Auto eingerichtet». |
| `p3.h.s` | Zustand der Wärmepumpe als Text; ein Teil in Klammern am Ende steht rechts im Band |
| `p3.h.el`, `th`, `cop` | elektrisch (W), Wärme (W), COP (0 = «–») |
| `p3.h.ww`, `ta`, `tm` | Warmwasser, aussen, Mitteltemperatur, °C |
| `p3.h.sp` | Speicherfühler von oben nach unten (S1 …), höchstens 4, °C |
| `p3.h.m` | aktive Meldungen als Text, höchstens 4; leer = «keine Meldungen» |

Mit allen drei Seiten ist die Nachricht rund 1.3 KB gross, erlaubt sind
4 KB.

Eine Nachricht, die versehentlich als JSON-String verpackt ankommt
(`"{\"v\":1,…}"`), packt das Gerät einmal aus.

**Fehlende Werte** stehen als `null`. Das Display zeigt dann «–».

**Einstellungen in `cfg`** prüft das Gerät gegen feste Grenzen, bevor es sie
übernimmt: Schlaf 60 s bis 3 h (länger kann der ESP8266 nicht schlafen),
veraltet nach 10 min bis 10 h. Fehlt die Nachricht oder ein Wert, gelten die
Vorgaben der Firmware: 5 min Schlaf, 30 min bis veraltet. Unbekannte Schlüssel überliest es.

**Gerundet wird in Home Assistant**, nicht im Gerät: Leistungen unter 1 kW
auf 10 W, darüber auf 100 W, Temperaturen auf 0.1 °C. Das Gerät zeichnet
nur Bereiche neu, deren Bild sich ändert; feines Rauschen in den Werten
würde sonst bei jedem Aufwachen einen Bereich flackern lassen.

## Die Automation dazu

[`homeassistant/blueprints/inkdash_publish.yaml`](../homeassistant/blueprints/inkdash_publish.yaml)
ist ein Blueprint, der diese Nachricht baut und alle fünf Minuten retained
schickt, dazu sofort, wenn ein Fenster oder eine Türe auf- oder zugeht. Das
Gerät zeigt eine solche Änderung damit beim nächsten Aufwachen. Im Abschnitt «Takt und Anzeige» stehen Abholintervall tagsüber und
nachts, Beginn und Ende der Nacht, die Zeit für den täglichen Vollrefresh und
ab wann Daten veraltet sind. In Home Assistant importieren, eine Automation
daraus anlegen und die eigenen Entitäten wählen.

Fenster und Türen werden als Zuordnung von Entität zu Anzeigename
eingegeben, zum Beispiel:

```yaml
binary_sensor.fenster_kueche: Küche
binary_sensor.tuer_keller: Kellertür
```
