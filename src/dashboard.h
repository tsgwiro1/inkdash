/*
 * Das Dashboard: eine Seite, 240 x 416 hochkant.
 *
 *   Kopfzeile   Datum, Akku des Geräts, Stand nur bei veralteten Daten
 *   Wetter      Symbol, Aussentemperatur, Verlauf 24 h, Prognose 4 Tage
 *   Energie     PV, Hausakku, Wärmepumpe, Speicher, Netz
 *   Haus        drei Raumtemperaturen
 *   unten       Auto nur eingesteckt, offene Fenster/Türen nur wenn offen
 *
 * Zeichnet auf jede Adafruit_GFX-Fläche: das ePaper auf dem Gerät, einen
 * GFXcanvas1 für die Vorschau auf dem Rechner (tools/preview.sh).
 */

#pragma once

#include <Adafruit_GFX.h>
#include <stddef.h>
#include <stdint.h>

#include "view.h"

constexpr uint8_t DASH_UNKNOWN = 0xFF;   // Ladestand o.ä. unbekannt
constexpr uint8_t DASH_FORECAST_DAYS = 4;
constexpr uint8_t DASH_CURVE_POINTS = 24;
constexpr uint8_t DASH_ROOMS = 3;

struct DashForecast {
  char day[4];    // «Di»
  uint8_t icon;   // WeatherIcon
  float hi, lo;   // °C
};

struct DashRoom {
  char name[12];
  float t;        // °C, NAN = unbekannt
};

// Fliesskommawerte: NAN heisst unbekannt und wird als «–» gezeigt.
// Texte in UTF-8.
struct DashData {
  char date[16];        // «Mo 7. Dez»
  char stamp[6];        // Stand der Daten «15:38»
  uint8_t deviceSoc;    // Ladestand des Geräts in %, DASH_UNKNOWN
  bool stale;           // Daten veraltet: nur dann steht der Stand da
  uint8_t pageCount;    // Seiten im Gerät; ab 2 Punkte in der Kopfzeile

  uint8_t icon;         // WeatherIcon
  float tOut, tHi, tLo;
  char condition[24];   // «Nebel»
  uint8_t curveCount;   // 0: kein Verlauf
  float curve[DASH_CURVE_POINTS]; // Temperatur stündlich ab jetzt
  float rain[DASH_CURVE_POINTS];  // Niederschlag mm/h
  DashForecast forecast[DASH_FORECAST_DAYS];

  float pvW;            // PV-Leistung
  float gridW;          // > 0 Bezug, < 0 Einspeisung
  float batSoc;         // Hausakku %
  float wpW;            // Wärmepumpe elektrisch
  float cop;
  float tankT;          // Speicher °C

  DashRoom rooms[DASH_ROOMS];

  bool carPlugged;
  char carName[16];     // Name des Fahrzeugs
  uint8_t carSoc, carTarget;   // %, DASH_UNKNOWN
  uint16_t carRangeKm;
  char carState[28];    // «Plan 06:00 → 80 %», «lädt 7.2 kW»

  uint8_t openCount;
  char openNames[96];   // «Küche · Bad · Kellertür»
};

// Das Bild ist in waagrechte Bereiche geteilt. Neu gezeichnet werden nur die
// Bereiche, deren Pixel sich geändert haben: Mit Graustufen flackert dann nur
// dort, wo sich etwas tut.
enum DashRegion : uint8_t {
  REG_HEADER,    // Datum, Stand, Akku
  REG_WEATHER,   // Symbol, Aussentemperatur, Verlauf 24 h
  REG_FORECAST,  // Prognose 4 Tage
  REG_ENERGY,    // Band und vier Kacheln
  REG_HOUSE,     // drei Räume
  REG_BOTTOM,    // Auto, Fenster und Türen
  REG_COUNT
};

DashRect dashRegionRect(uint8_t region);

// Seite 1 als View (für screenDrawView)
View dashboardView(const DashData &d);

void drawDashboard(Adafruit_GFX &g, const DashData &d);

// Prüfsumme je Bereich über alles, was drawDashboard dort zeichnen würde.
// Gleiche Prüfsumme = gleiche Pixel (bis auf Zufallstreffer).
void dashRegionHashes(const DashData &d, uint32_t out[REG_COUNT]);

// Bausteine, die auch die weiteren Seiten (pages.h) brauchen

// Temperatur «21.6°», ohne Nachkomma «22°», NAN «–»
void dashFmtTemp(char *buf, size_t n, float t, bool decimals = true);
// Leistung ohne Vorzeichen: unter 1 kW in W, darüber in kW
void dashFmtPower(char *buf, size_t n, float w, uint8_t kwDecimals = 1);
// Schwarzes Band, 16 hoch, Titel links, Zusatz rechts
void dashBand(Adafruit_GFX &g, int16_t y, const char *left, const char *right);
// Kopfzeile 0..19: Titel links, Seitenpunkte, Stand bei veralteten Daten,
// Akku des Geräts
void dashHeader(Adafruit_GFX &g, const char *title, bool stale, const char *stamp, uint8_t soc,
                uint8_t page, uint8_t pageCount);
// Haken 13 x 11, linke obere Ecke
void dashCheck(Adafruit_GFX &g, int16_t x, int16_t y);
