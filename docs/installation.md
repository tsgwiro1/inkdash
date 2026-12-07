# Installation

## Bauen

```bash
pio run                     # Firmware
pio run -e displaytest4g    # Beispielbild, 4 Graustufen
pio run -e displaytest      # Beispielbild, schwarz/weiss
```

Die Umgebung setzt den Flash auf DIO: Das Display meldet BUSY an GPIO10, der
nur in diesem Modus frei ist.

## Adapter anschliessen

Die Platine wird über die dreipolige Stiftleiste **J3 «FTDI»** geflasht. Sie
führt TX, RX und GND, keine Versorgung: Das Gerät läuft während des Flashens
aus seiner Zelle.

| J3 | Adapter |
|---|---|
| 1 | TX |
| 2 | RX |
| 3 GND | GND |

Die Netznamen im Schema (FT_TX, FT_RX) bezeichnen die Seite des Adapters:
TX des Adapters kommt an Pin 1. Ausprobiert 2026-12-07 mit einem CP2102.

Der Adapter muss mit 3.3-V-Pegel arbeiten.

## Flash-Modus

1. Schalter **SW3** auf **PROG**. Nur in dieser Stellung sind TX und RX des
   ESP mit J3 verbunden.
2. **PROG** (SW2) drücken und halten, **RESET** (SW1) kurz drücken, PROG
   loslassen. Der ESP wartet jetzt auf die Firmware.
3. Flashen:

   ```bash
   pio run -t upload
   ```

4. Schalter **SW3** zurück auf **RUN** und RESET drücken.

**Warum RUN wichtig ist:** In Stellung RUN hängt TX am Freigabeeingang des
5-V-Wandlers auf der Platine (EN5V, für einen Feinstaubsensor gedacht). Die
Firmware hält TX deshalb tief und gibt nichts seriell aus. In Stellung PROG
ist der Wandler aus, TX geht auf J3.

## Einrichten

Ohne Einstellungen öffnet das Gerät das Einrichtungsportal, das Display
zeigt «Einrichtung» und den Namen des Zugangspunkts (`inkdash-xxxxxx`).

1. Mit dem Handy in dieses WLAN, die Seite öffnet sich selbst oder unter
   `192.168.4.1`.
2. WLAN wählen, MQTT-Broker, Port, Benutzer und Passwort eintragen.
3. **Gerätename** wie im Blueprint (`inkdash/<Gerätename>/screen`).
4. Optional die Akkuspannung laut Multimeter: Das Gerät kalibriert damit
   seine Messung.
5. Speichern. Das Gerät startet neu und holt die erste Nachricht.

Später öffnet das Portal so: ausschalten (Akku kurz heraus) und wieder ein,
dann innerhalb von drei Sekunden RESET drücken.

Kommt keine Nachricht, zeigt das Display «Warte auf Daten» mit dem Topic,
auf dem es wartet. Dann die Automation in Home Assistant prüfen
([datenformat.md](datenformat.md)).

## Mitlesen

```bash
PLATFORMIO_BUILD_FLAGS=-DINK_DEBUG pio run -t upload
pio device monitor
```

Nur mit SW3 auf **PROG**: In Stellung RUN schaltet TX den 5-V-Wandler. Die
Ausgabe zeigt je Wachphase WLAN-Zeit, Grösse der Nachricht, neu gezeichnete
Bereiche und Schlafdauer. Für den Betrieb ohne `INK_DEBUG` flashen und SW3
auf RUN.

## Displaytest

Nach dem Flashen zeichnet das Gerät das Dashboard mit Beispielwerten und
schläft ohne Wecker. Jeder Druck auf RESET geht einen Schritt weiter:

1. Winter – beim ersten Mal das ganze Bild
2. andere Energiewerte – nur der Bereich Energie
3. Auto weg, alles zu – nur der untere Bereich
4. Sommer – alle Bereiche

Mit Graustufen flackert dabei jeweils nur der neu gezeichnete Bereich. Bleibt das Display leer, ist meist
die Belegung falsch – siehe [hardware/README.md](../hardware/README.md).
