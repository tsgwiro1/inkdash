# inkdash 2: Bluetooth

inkdash 2 (Seeed XIAO nRF52840) holt nichts ab. Home Assistant verbindet
sich über Bluetooth, wenn es etwas zu zeigen gibt, und schreibt die
Nachricht. Bluetooth-Proxys von ESPHome reichen die Verbindung weiter, das
Gerät muss also nicht in der Nähe des HA-Rechners stehen.

Die Nachricht ist dieselbe wie bei inkdash über MQTT:
[datenformat.md](datenformat.md).

## Advertising

Alle 2 s, verbindbar, Sendeleistung +8 dBm. Die Proxys hören passiv mit,
also steht alles Nötige im Advertising selbst, nicht in der Scan-Antwort:

| Feld | Inhalt |
|---|---|
| Flags | LE General Discoverable |
| Dienstdaten `0xFCD2` | BTHome v2, unverschlüsselt: Akku in % (`0x01`), Spannung in mV (`0x0C`), «wartet auf Daten» als generic boolean (`0x0F`, ab Firmware 0.3.0). Home Assistant legt dafür die Sensoren selbst an (Integration BTHome). |
| Name | `inkdash-XXXX`, die letzten vier Stellen der Bluetooth-Adresse. Daran erkennt die Integration inkdash das Gerät. |

«Wartet auf Daten» ist 1 vom Start bis zur ersten gezeichneten Nachricht,
etwa nach einem Reset oder Akkuwechsel. Sieht die Integration inkdash das,
schickt sie die zuletzt gesendete Nachricht noch einmal, höchstens einmal in
der Minute. Kennt sie noch keine (HA eben gestartet), sendet der Blueprint
beim nächsten Lauf, auch ohne Änderung.

## GATT

Ein Dienst mit drei Merkmalen. Basis-UUID
`e3d8xxxx-1252-4dae-9443-0ab78bccdddd`:

| UUID | Name | Eigenschaften | Inhalt |
|---|---|---|---|
| `e3d80001-…` | Dienst | | |
| `e3d80002-…` | DATA | Write | ein Stück der Nachricht: Offset (uint16, little endian), dann die Bytes |
| `e3d80003-…` | CTRL | Write | Befehl, siehe unten |
| `e3d80004-…` | STATUS | Read | Zustand des Geräts als JSON |

Dazu der DFU-Dienst des Bootloaders (Nordic Legacy DFU, Adafruit) für
Firmware-Updates über Bluetooth und Device Information mit der
Firmware-Version.

### Ablauf

1. Verbinden. MTU aushandeln (das Gerät erlaubt 247).
2. Die Nachricht in Stücken auf DATA schreiben, jedes mit seinem Offset.
   Höchstens 4096 Byte im Ganzen (bis Firmware 0.2.0: 2048).
3. CTRL `0x01` COMMIT schreiben: Länge (uint16) und CRC-32 (IEEE, uint32),
   beide little endian.
4. STATUS lesen: `res` 0 heisst angenommen. Trennen.

Das Gerät prüft Länge und CRC sofort und zeichnet nach dem Trennen. Was es
dabei gefunden hat, steht beim nächsten Lesen in `parse`.

### Befehle auf CTRL

| Befehl | Bytes | Wirkung |
|---|---|---|
| COMMIT | `01`, Länge (uint16), CRC-32 (uint32) | Nachricht prüfen und übernehmen |
| BOOTLOADER | `10` | in den Bootloader für ein Firmware-Update, siehe unten |

### STATUS

```json
{"fw":"0.3.0","mv":4123,"soc":91,"res":0,"parse":0,"age":42,"pg":1,"be":72,"bp":15}
```

| Schlüssel | Inhalt |
|---|---|
| `fw` | Firmware-Version |
| `mv`, `soc` | Akkuspannung (mV) und Ladestand (%) |
| `res` | letztes COMMIT: 0 angenommen, 1 Länge falsch, 2 CRC falsch, 3 noch nichts empfangen |
| `parse` | letzte angenommene Nachricht: 0 gezeichnet, 1 nicht lesbar (JSON kaputt oder falsche Version) |
| `age` | Sekunden seit der letzten Nachricht mit neuem `ts` |
| `pg` | angezeigte Seite, ab 1 (ab Firmware 0.3.0) |
| `be`, `bp` | Taster seit dem Start: alle Flanken am Pin und gezählte Drücke. Viel mehr als zwei Flanken je Druck heisst: der Taster prellt, die Firmware filtert es (ab 0.3.0) |

## Firmware-Update

Über die Proxys mit dem Legacy-DFU des Adafruit-Bootloaders:

1. CTRL `0x10`: Das Gerät startet in den Bootloader. Anders als über den
   DFU-Dienst merkt es sich kein Gegenüber, der Bootloader wirbt also
   ungerichtet (Name `AdaDFU`, eigene oder um eins höhere Adresse) und jeder
   Proxy sieht ihn. Vorher zeichnet es «Firmware-Update»: Der Bootloader
   kann nicht zeichnen, die Meldung bleibt stehen, bis die neue Firmware
   läuft. Den Fortschritt zeigt Home Assistant an der Update-Entität.
2. Mit dem Bootloader verbinden, Benachrichtigungen auf dem Control Point
   (`00001531-1212-efde-1523-785feabcd123`) einschalten.
3. START (`01 04`) und die Grössen (SoftDevice, Bootloader, Anwendung, je
   uint32) auf das Packet-Merkmal (`…1532…`); INIT (`02 00`), das
   Init-Paket aus `firmware.dat`, INIT fertig (`02 01`).
4. Quittung nach je N Paketen (`08` N), RECEIVE (`03`), dann die Firmware
   in Stücken zu 20 Byte ohne Antwort; nach je N Stücken meldet der
   Bootloader den Stand.
5. VALIDATE (`04`), ACTIVATE (`05`): Das Gerät startet die neue Firmware.

Der Bootloader hat nur einen Speicherbereich und löscht die alte Firmware
vor der Übertragung. Bricht sie ab, bleibt das Gerät im Bootloader, bis
ein neuer Versuch gelingt oder die Firmware über USB kommt.

## Wann Home Assistant sendet

Der Blueprint baut die Nachricht wie bisher und ruft den Dienst
`inkdash.send` auf. Die Integration schickt sie nur, wenn sich am Inhalt
etwas geändert hat (`ts` und `hm` zählen nicht), oder spätestens nach der
halben Zeit von `cfg.stale` als Lebenszeichen. So verbindet sie sich nicht
alle fünf Minuten für nichts.

## Stromsparen

Zwischen den Verbindungen schläft der nRF52840 (System ON, Zeitgeber
läuft). Der QSPI-Flash des XIAO ist im Tiefschlaf. Gemessen an der
umgebauten Platine: 9 µA zwischen den Sendungen, dazu das Advertising.

## Sicherheit

Die Verbindung ist nicht verschlüsselt und nicht gekoppelt. Wer in
Funkreichweite ist, könnte ein anderes Bild schreiben oder ein
Firmware-Update anstossen. Für ein Dashboard im Haus ist das hingenommen.
