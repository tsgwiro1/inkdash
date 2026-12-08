# Entscheidungen

Warum inkdash so gebaut ist. Die Schritte zum Bauen und Flashen stehen in
[installation.md](installation.md).

---

## Inhalt

- [Energie nur fürs Holen und Zeichnen](#energie-nur-fürs-holen-und-zeichnen)
- [Home Assistant schickt fertige Werte](#home-assistant-schickt-fertige-werte)
- [Takt und Anzeige aus Home Assistant](#takt-und-anzeige-aus-home-assistant)
- [Eine Seite statt zwei](#eine-seite-statt-zwei)
- [Eigene Wettersymbole](#eigene-wettersymbole)
- [Graustufen, neu gezeichnet je Bereich](#graustufen-neu-gezeichnet-je-bereich)
- [Schrift Inter](#schrift-inter)
- [Vorschau auf dem Rechner](#vorschau-auf-dem-rechner)

---

## Energie nur fürs Holen und Zeichnen

Das Gerät läuft aus einer Li-Ion-Zelle. Jede Wachphase kostet: WLAN rund
70 mA, das Zeichnen einige Sekunden. Im Schlaf braucht eine sorgfältig
aufgebaute ESP-12F-Platine dagegen nur einige zehn µA. Die Laufzeit
bestimmt also, wie oft und wie lange das Gerät wach ist.

Daraus folgt: Das Gerät rechnet nichts aus, was Home Assistant schon weiss,
wartet auf nichts und zeichnet nur, wenn sich etwas geändert hat.

## Home Assistant schickt fertige Werte

Erwogen wurden drei Wege:

| Weg | Für | Gegen |
|---|---|---|
| **HA publiziert ein kompaktes JSON per MQTT, retained** | kurze Funkzeit, kein Warten, kein Token auf dem Gerät | Layout steckt in der Firmware |
| HA rendert ein fertiges Bild | Layout frei änderbar | weitere App in HA, 12–25 KB je Abruf, Schrift hängt am Renderer |
| Gerät fragt die REST-API von HA ab | keine Automation nötig | Token auf dem Gerät, viele Abfragen, grosse Antworten |

Gewählt ist der erste Weg. Die Nachricht ist retained: Der Broker liefert sie
sofort nach dem Abonnieren, das Gerät muss nicht warten, bis HA etwas
schickt. Home Assistant entscheidet, welche Entität in welches Feld kommt;
die Firmware kennt nur die Felder. Ein anderer Wert heisst: Automation
ändern, nicht neu flashen.

## Takt und Anzeige aus Home Assistant

Bei FilaHygro kommen Einstellungen nur aus dem Einrichtungsportal: Sie aus
Home Assistant zu holen, hiesse in jeder Wachphase zusätzlich abonnieren und
warten. Bei inkdash liest das Gerät die Nachricht von Home Assistant ohnehin
bei jedem Aufwachen. Ein paar Einstellungen mehr darin kosten nichts.

Deshalb kommen Takt und Anzeige mit der Nachricht (`cfg`): wie lange das
Gerät schlafen soll, wann es das Bild ganz neu zeichnet, ab wann Daten
veraltet sind. Das Gerät hat keine Uhr;
Home Assistant rechnet Tag und Nacht aus und schickt nur die Sekunden bis
zum nächsten Aufwachen. Die Zeiten stehen im Blueprint und lassen sich ohne
neue Firmware ändern.

Das Gerät übernimmt die Werte nur innerhalb fester Grenzen und hat eigene
Vorgaben für den Fall, dass keine Nachricht kommt. Ein Tippfehler in Home
Assistant kann es so nicht für Tage schlafen legen.

Im Portal bleibt, was das Gerät braucht, bevor es überhaupt eine Nachricht
empfangen kann: WLAN, MQTT-Zugang, Gerätename und die Kalibrierung der
Akkuspannung.

## Eine Seite statt zwei

Das Display steht auf dem Schreibtisch und wird im Vorbeigehen gelesen. Eine
zweite Seite bräuchte eine Taste oder einen Wechsel im Takt; beides passt
nicht zu einem Blick. Die PROG-Taste der Platine liegt zudem am Reset des
Displays und taugt nicht als Bedienelement.

Deshalb eine Seite mit festem oberen Teil – Wetter, Energie, Räume – und
einem unteren Teil, der sich nach der Lage richtet: Das Auto erscheint nur,
wenn es eingesteckt ist, offene Fenster und Türen nur, wenn welche offen
sind. Sonst steht dort ein Haken.

## Eigene Wettersymbole

Die Symbole sollen an die von MeteoSwiss erinnern: flach, gefüllt, eindeutig.
Die Originale sind urheberrechtlich geschützt und gehören nicht in ein
öffentliches Repository. Freie Sets wie Meteocons (MIT) sind für farbige
Bildschirme gezeichnet, mit Verläufen und feinen Linien; auf einem
Schwarz-Weiss-Display verlieren sie die Unterscheidung zwischen Sonne und
Wolke.

Gezeichnet ist deshalb ein eigener Satz aus wenigen Formen. Wolken vor Sonne
oder Mond bekommen einen weissen Rand, damit sich zwei schwarze Flächen
trennen. Keine Linie ist dünner als zwei Pixel in der kleinen Grösse.

## Graustufen, neu gezeichnet je Bereich

Das Display (GDEW0371W7) kann neben Schwarz und Weiss zwei Grautöne. Damit
lassen sich Schrift und Symbole kantenglätten; in reinem Schwarz-Weiss wirkt
die Schrift mager oder, kräftiger geschnitten, kantig.

Grau entsteht aber nur in einem eigenen Durchlauf, der jedes Pixel mehrmals
zwischen Schwarz und Weiss treibt: Das Bild flackert einige Sekunden.
Ausprobiert auf dem Gerät:

| Verfahren | Ergebnis |
|---|---|
| Graustufen, ganzes Bild bei jeder Änderung | schön, aber flackert jedes Mal ganz |
| **Graustufen nur in geänderten Bereichen** | **gewählt**: Flackern nur dort, wo sich etwas tut |
| geänderte Werte als Schwarz-Weiss-Teilbild auf grauem Bild | hinterlässt Geisterbilder, unbrauchbar |
| 1 Bit mit kräftigerem Schnitt, Teilbild | ruhig, aber kantig, und kaum sparsamer (siehe unten) |

Das Bild ist dafür in sechs waagrechte Bereiche geteilt (Kopfzeile, Wetter,
Prognose, Energie, Räume, unten). Vor dem Zeichnen bildet die Firmware je
Bereich eine Prüfsumme über alle Pixel, die sie zeichnen würde, und
vergleicht sie mit der vom letzten Mal. Neu gezeichnet werden nur Bereiche
mit anderer Prüfsumme. Weil die Prüfsumme über die Pixel geht und nicht über
die Werte, zählt nur, was man sieht: 532.1 W und 532.4 W ergeben dasselbe
Bild und lösen nichts aus.

Geänderte Bereiche werden in einem einzigen Teilbild gezeichnet, vom ersten
bis zum letzten geänderten Bereich. Ein Refresh dauert etwa 2.5 s, gleich
wie gross das Fenster ist; zwei getrennte Teilbilder (etwa Kopfzeile und
Energie) hielten das Gerät rund 7 s wach statt 4.4 s, länger als das ganze
Bild. Dafür flackern unveränderte Bereiche dazwischen mit.

Eine Schwarz-Weiss-Fassung gab es anfangs als Rückfallebene, umschaltbar
über die Nachricht. Gemessen auf dem Gerät war ein Teilbild in 1 Bit nur
etwa 0.5 s schneller als in Graustufen, das ganze Bild sogar langsamer (7 s
statt 4.4 s): Der Schwarz-Weiss-Vollrefresh flackert mehrmals. Das WLAN ist
während des Zeichnens schon aus; die halbe Sekunde fällt beim Strom kaum ins
Gewicht. Die Fassung ist deshalb wieder entfernt, samt ihren Schriften und
Symbolen.

## Schrift Inter

Die Schriften, die Adafruit GFX mitbringt, kennen nur ASCII: keine Umlaute,
kein Gradzeichen. Inter ist frei (SIL OFL), für Bildschirme gezeichnet und
hat klar unterscheidbare Ziffern.

FreeType rendert die Glyphen in 256 Stufen, gerundet auf die vier des
Displays.

## Vorschau auf dem Rechner

Die Zeichenroutine kennt nur die Schnittstelle von Adafruit GFX. Auf dem
Gerät zeichnet sie ins ePaper, auf dem Rechner in einen `GFXcanvas8`. Das Bild ist pixelgleich, und ein Layout lässt sich prüfen, ohne zu flashen und
ohne den Akku zu belasten.
