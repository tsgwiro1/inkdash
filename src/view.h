/*
 * Eine Seite des Displays: Zeichenroutine, Daten und die waagrechten
 * Bereiche, in die das Bild geteilt ist. Neu gezeichnet werden nur Bereiche,
 * deren Pixel sich geändert haben (Prüfsumme je Bereich).
 */

#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

constexpr uint8_t VIEW_MAX_REGIONS = 8;

struct DashRect {
  int16_t y, h;  // volle Breite
};

struct View {
  void (*draw)(Adafruit_GFX &g, const void *data);
  const void *data;
  const DashRect *regions;  // lückenlos von oben nach unten
  uint8_t regionCount;
};

// Prüfsumme je Bereich über alles, was die Seite dort zeichnen würde.
// Gleiche Prüfsumme = gleiche Pixel (bis auf Zufallstreffer).
void viewHashes(const View &v, uint32_t out[VIEW_MAX_REGIONS]);
