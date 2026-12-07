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
