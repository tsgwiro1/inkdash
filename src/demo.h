/*
 * Beispielwerte für den Displaytest und die Vorschau auf dem Rechner.
 *
 *   demoWinter  Abend im Dezember: Nebel, Auto eingesteckt, drei offen
 *   demoSummer  Mittag: PV läuft, kein Auto, alles zu
 */

#pragma once

#include <math.h>
#include <string.h>

#include "dashboard.h"
#include "pages.h"
#include "weather_icons.h"

inline void demoDay(DashForecast &f, const char *day, uint8_t icon, float hi, float lo) {
  strncpy(f.day, day, sizeof(f.day) - 1);
  f.icon = icon;
  f.hi = hi;
  f.lo = lo;
}

inline void demoRoom(DashRoom &r, const char *name, float t) {
  strncpy(r.name, name, sizeof(r.name) - 1);
  r.t = t;
}

inline void demoWinter(DashData &d) {
  memset(&d, 0, sizeof(d));
  strcpy(d.date, "Mo 7. Dez");
  strcpy(d.stamp, "15:38");
  d.deviceSoc = 82;
  d.icon = WX_FOG;
  d.tOut = -0.2f;
  d.tHi = 0.2f;
  d.tLo = -1.4f;
  strcpy(d.condition, "Nebel");
  const float c[] = {0.2, 0.0, -0.4, -0.9, -1.4, -2.0, -2.4, -2.5, -2.3, -1.6, -0.7, 0.2,
                     0.7, 0.7, 0.5, 0.0, -0.4, -0.7, -0.8, -0.6, -0.1, 0.6, 1.6, 2.5};
  const float r[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.1, 0.4, 0.8};
  d.curveCount = 24;
  memcpy(d.curve, c, sizeof(c));
  memcpy(d.rain, r, sizeof(r));
  demoDay(d.forecast[0], "Di", WX_CLOUDY, 1, -2);
  demoDay(d.forecast[1], "Mi", WX_SNOWY_RAINY, 4, -1);
  demoDay(d.forecast[2], "Do", WX_RAINY, 8, 4);
  demoDay(d.forecast[3], "Fr", WX_RAINY, 7, 2);
  d.pvW = 0;
  d.gridW = 1081;
  d.batSoc = 5;
  d.wpW = 532;
  d.cop = 4.2f;
  d.tankT = 29.4f;
  demoRoom(d.rooms[0], "Wohnen", 21.6f);
  demoRoom(d.rooms[1], "Dach", 19.8f);
  demoRoom(d.rooms[2], "Technik", 19.7f);
  d.carPlugged = true;
  strcpy(d.carName, "Auto");
  d.carSoc = 40;
  d.carTarget = 80;
  d.carRangeKm = 182;
  strcpy(d.carState, "Plan 06:00 → 80 %");
  d.openCount = 3;
  strcpy(d.openNames, "Küche · Bad · Kellertür");
}

inline void demoSummer(DashData &d) {
  memset(&d, 0, sizeof(d));
  strcpy(d.date, "Sa 14. Jun");
  strcpy(d.stamp, "12:05");
  d.stale = true;  // zeigt, wie veraltete Daten aussehen
  d.deviceSoc = 64;
  d.icon = WX_PARTLYCLOUDY;
  d.tOut = 24.3f;
  d.tHi = 27.0f;
  d.tLo = 14.0f;
  strcpy(d.condition, "leicht bewölkt");
  d.curveCount = 24;
  for (int i = 0; i < 24; i++) {
    d.curve[i] = 20.5f + 6.5f * sinf((i + 2) * 3.14159f / 12);
    d.rain[i] = (i >= 6 && i <= 8) ? 1.2f : 0;
  }
  demoDay(d.forecast[0], "So", WX_SUNNY, 29, 15);
  demoDay(d.forecast[1], "Mo", WX_LIGHTNING_RAINY, 26, 17);
  demoDay(d.forecast[2], "Di", WX_PARTLYCLOUDY, 23, 13);
  demoDay(d.forecast[3], "Mi", WX_SUNNY, 25, 12);
  d.pvW = 6240;
  d.gridW = -2410;
  d.batSoc = 78;
  d.wpW = 0;
  d.cop = NAN;
  d.tankT = 51.2f;
  demoRoom(d.rooms[0], "Wohnen", 23.4f);
  demoRoom(d.rooms[1], "Dach", 26.9f);
  demoRoom(d.rooms[2], "Technik", 21.0f);
  d.carPlugged = false;
  d.openCount = 0;
}

// Nur die Energiewerte ändern, für den Test mit Teilbildern (step 1 oder 2)
inline void demoEnergy(DashData &d, uint8_t step) {
  if (step == 1) {
    d.pvW = 2450;
    d.gridW = -620;
    d.batSoc = 12;
    d.wpW = 1240;
    d.cop = 3.6f;
    d.tankT = 31.5f;
  } else {
    d.pvW = 4870;
    d.gridW = -2950;
    d.batSoc = 27;
    d.wpW = 0;
    d.cop = NAN;
    d.tankT = 33.0f;
  }
}

// Auto weg, alles zu: nur der untere Bereich ändert sich
inline void demoAllClosed(DashData &d) {
  d.carPlugged = false;
  d.openCount = 0;
  d.openNames[0] = '\0';
}

// Seiten 2 und 3 mit Werten von einem Winterabend
inline void demoPages(Page2Data &a, Page3Data &b) {
  memset(&a, 0, sizeof(a));
  const char *rooms[] = {"Wohnzimmer", "Schlafen", "Dachboden", "Heizraum", "Waschraum", "Hobbyraum",
                         "Vorratsraum"};
  const float t[] = {21.6f, 20.9f, 16.4f, 20.9f, 18.2f, 19.5f, 14.8f};
  const float h[] = {41, 45, 52, 31, 58, 47, 61};
  for (uint8_t i = 0; i < 7; i++) {
    strncpy(a.rooms[i].name, rooms[i], sizeof(a.rooms[i].name) - 1);
    a.rooms[i].t = t[i];
    a.rooms[i].h = h[i];
  }
  a.roomCount = 7;
  const char *open[] = {"Wohnen l", "Wohnen r", "Küche", "Büro", "Korridor l", "Korridor r",
                        "Balkon", "Schlafen", "DG ost", "DG west", "Haustüre", "Keller aussen"};
  for (uint8_t i = 0; i < 12; i++) {
    strncpy(a.openings[i].name, open[i], sizeof(a.openings[i].name) - 1);
    a.openings[i].open = (i == 2 || i == 7) ? 1 : 0;
  }
  a.openingCount = 12;

  memset(&b, 0, sizeof(b));
  b.carKnown = true;
  strcpy(b.carName, "Auto");
  b.carPlugged = true;
  b.carCharging = false;
  b.carSoc = 40;
  b.carTarget = 80;
  b.carRangeKm = 182;
  b.carKw = NAN;
  strcpy(b.carPlan, "Plan 06:00 → 80 %");
  strcpy(b.hpState, "Heizbetrieb");
  b.hpElW = 1240;
  b.hpHeatW = 4900;
  b.hpCop = 3.9f;
  b.dhw = 55.6f;
  b.tOut = 2.3f;
  b.tMean = 4.3f;
  const float sp[] = {54.8f, 38.5f, 27.7f, 23.5f};
  memcpy(b.storage, sp, sizeof(sp));
  b.storageCount = 4;
  strcpy(b.notes[0], "Abtauung");
  b.noteCount = 1;
}
