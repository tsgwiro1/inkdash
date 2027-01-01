/*
 * Weitere Seiten für inkdash 2, umgeschaltet mit dem Taster. Seite 1 ist das
 * Dashboard (dashboard.h), dazu:
 *
 *   Seite 2  Räume: Temperatur und Feuchte, alle Fenster und Türen
 *   Seite 3  Auto und Heizung (Wärmepumpe, Speicher)
 *
 * Gleiche Fläche, gleiche Kopfzeile wie Seite 1. Format in der Nachricht:
 * «p2» und «p3», docs/datenformat.md.
 */

#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

#include "view.h"

constexpr uint8_t PAGE_ROOMS = 8;
constexpr uint8_t PAGE_OPENINGS = 14;
constexpr uint8_t PAGE_STORAGE = 4;
constexpr uint8_t PAGE_NOTES = 4;

// Was alle Seiten in der Kopfzeile zeigen; kommt von Seite 1
struct PageHead {
  char stamp[6];
  uint8_t deviceSoc;
  bool stale;
  uint8_t page, pageCount;
};

struct PageRoom {
  char name[14];
  float t, h;  // °C, % ; NAN = unbekannt
};

struct PageOpening {
  char name[14];
  int8_t open;  // 1 offen, 0 zu, -1 unbekannt
};

struct Page2Data {
  PageHead head;
  uint8_t roomCount;
  PageRoom rooms[PAGE_ROOMS];
  uint8_t openingCount;
  PageOpening openings[PAGE_OPENINGS];
};

struct Page3Data {
  PageHead head;

  bool carKnown;        // «car» in der Nachricht
  char carName[16];
  bool carPlugged, carCharging;
  uint8_t carSoc, carTarget;  // %, 0xFF = unbekannt
  float carRangeKm;
  float carKw;          // Ladeleistung
  char carPlan[28];     // «Plan 06:00 → 80 %», leer = kein Plan

  char hpState[48];     // Zustand der Wärmepumpe als Text
  float hpElW, hpHeatW, hpCop;
  float dhw;            // Warmwasser
  float tOut, tMean;    // aussen, Mittel
  uint8_t storageCount;
  float storage[PAGE_STORAGE];  // von oben nach unten
  uint8_t noteCount;
  char notes[PAGE_NOTES][24];   // aktive Meldungen, fertig formuliert
};

View page2View(const Page2Data &d);
View page3View(const Page3Data &d);

// Zum Testen in der Vorschau
void drawPage2(Adafruit_GFX &g, const Page2Data &d);
void drawPage3(Adafruit_GFX &g, const Page3Data &d);
