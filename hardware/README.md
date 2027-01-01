# Hardware

Platine «Room Meter Plus» Rev 1.0 (2021), gezeichnet in EasyEDA. Gebaut als
Raumsensor mit Steckplätzen für I2C-Sensoren und einen Feinstaubsensor; für
inkdash ist nur das ePaper angeschlossen.

## Aufbau in Kürze

| Teil | Bauteil | Aufgabe |
|---|---|---|
| U1 | ESP-12F | Mikrocontroller mit WLAN; GPIO16 über R5 an RESET weckt aus dem Deep Sleep |
| U3 | NCP718ASN-3.3V | Spannungsregler 3.3 V |
| U4, U5 | TP4056-Modul | je eine Zelle laden, Schutz vor Tiefentladung |
| B1, B2 | Halter 18650 | Li-Ion-Zellen, parallel |
| J6 | Isens | Steckbrücke im Akkupfad, zum Messen des Stroms |
| Q3, R13, R14 | SI2302DS, 330 k / 100 k | Spannungsteiler für die Akkuspannung an ADC, über GPIO15 (M_BAT) zugeschaltet |
| U2, Q1, Q2 | LTC3525, SI2301, SI2302 | 5-V-Wandler für den Feinstaubsensor, freigegeben über EN5V |
| SW1, SW2 | Taster | RESET und PROG (GPIO0) |
| SW3 | Umschalter | PROG: TX/RX an J3; RUN: TX an EN5V, RX an J5 |
| J1 | 8-polig | SPI / ePaper |
| J2 | 4-polig | I2C, unbenutzt |
| J3 | 3-polig | FTDI: TX, RX, GND zum Flashen |
| J5 | 4-polig | Feinstaubsensor, unbenutzt |

## ePaper

GooDisplay GDEW0371W7, 3.7", 240 × 416 Pixel, schwarz/weiss, an einem
GooDisplay-Adapter (DESPI-C02), Flachkabel zu J1.

| Signal | GPIO | Bemerkung |
|---|---|---|
| DIN | 13 | Hardware-SPI MOSI |
| CLK | 14 | Hardware-SPI SCK |
| CS | 2 | |
| DC | 4 | **Umbau**, siehe unten |
| RST | 0 | zugleich PROG-Taste |
| BUSY | 10 | SD3, frei nur mit Flash im DIO-Modus |

## Umbau für das Display

Laut Schema führt die Platine DC des Displays auf GPIO9. GPIO9 ist bei der
ESP-12F mit dem Flash verbunden und auch im DIO-Modus nicht sicher frei. Auf
der Unterseite führt ein Draht vom ESP-12F zum Display-Stecker; die frühere
Firmware verwendete GPIO4 für DC, den Pin, den sonst SDA des I2C-Steckers
belegt. Die Firmware verwendet ebenfalls GPIO4.

Der Displaytest zeichnet mit DC an GPIO4 korrekt; die Belegung stimmt damit
im Betrieb (2026-12-07).

## Worauf achten

- **EN5V an TX:** In Stellung RUN von SW3 schaltet TX den 5-V-Wandler ein.
  Die Firmware hält TX tief und gibt nichts seriell aus.
- **Ruhestrom:** Vor dem Einsatz messen, über die Steckbrücke J6. Ein
  defektes TP4056-Modul kann den Ruhestrom verzehnfachen.
- **Zellen:** Beide Halter nur mit gleichen Zellen bestücken.

## inkdash 2: Umbau auf Seeed XIAO nRF52840

Schema: [inkdash2-umbau.svg](inkdash2-umbau.svg). Die Platine dient nur noch
als Akkuträger mit Ladeteil; alles andere ist ausgelötet.

- **Bleibt:** Akkuhalter, J6 (Strommessung), TP4056-Modul. Es lädt mit 1 A
  über seinen eigenen USB-Anschluss, sein DW01 schützt die Zelle vor
  Tiefentladung. Der Minuspol der Zelle hängt nur am Modul (B−), dessen P−
  ist die Masse der Schaltung.
- **XIAO:** an Stelle des ESP-12F aufgeklebt, USB-C zum Flashen. BAT+ an VBAT
  (J6 Pin 1), BAT− an GND (Pad 7 des TP4056). Die beiden Pads liegen auf der
  Unterseite des XIAO: Drähte vor dem Aufkleben anlöten.
- **Display:** Kabel direkt am XIAO, in der Reihenfolge der Adern.

| XIAO | Display (DESPI-C02) |
|---|---|
| 3V3 | 3.3V |
| GND | GND |
| D0 | SDI (DIN) |
| D1 | SCK |
| D2 | CS |
| D3 | D/C |
| D4 | RES |
| D5 | BUSY |

- **Taster:** zwischen **D8** und GND, ohne weitere Bauteile. Die Firmware
  nimmt den internen Pull-up und lässt sich über die Pin-Erkennung (SENSE,
  PORT-Ereignis) wecken, das kostet im Ruhezustand nichts. Ein kurzer Druck
  blättert zur nächsten Seite. Der verbaute Taster prellt (gemessen rund
  fünf Flanken je Druck); die Firmware zählt einen Druck erst, wenn der Pin
  nach 30 ms noch tief ist, und nicht während das Display auffrischt.

Die Display-Versorgung gehört an **3V3**, nicht an den 5V-Pin: Ohne USB
startet das Display dort nicht, BUSY wird nie fertig, und die Schaltung
zieht rund 19 mA.

Die Firmware legt SPI auf D0/D1 und hält CS und RST im Schlaf aktiv hoch;
Pull-up-Widerstände braucht es nicht. Die Akkuspannung misst der XIAO intern
über BAT+ (Teiler 1 MΩ / 510 kΩ, P0.14 dauernd tief, 40 µs Erfassungszeit).

Ruhestrom über J6, gemessen 2026-12-31 mit dem QSPI-Flash im Tiefschlaf:
6.4 µA ganz abgeschaltet (System OFF), 9 µA zwischen den Sendungen im
Betrieb. Ohne Tiefschlaf des Flash waren es 18 µA bzw. rund 65 µA.
