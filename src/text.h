/*
 * Textausgabe und Wettersymbole in 4 Graustufen: kantengeglättete Schriften
 * aus fonts_aa.h und Symbole aus weather_icons.h, Pixel einzeln in Grau
 * gesetzt.
 *
 * Die Zeichenroutine des Dashboards sieht nur Font und diese Funktionen.
 */

#pragma once

#include <Adafruit_GFX.h>
#include <stddef.h>

#include "font_list.h"

#ifndef INK_FONT_TYPES
#define INK_FONT_TYPES
// Wie GFXglyph/GFXfont, Pixel aber mit 2 Bit, fortlaufend gepackt
// (gleiche Definition in fonts_aa.h)
struct InkGlyph {
  uint16_t bitmapOffset;
  uint8_t width, height, xAdvance;
  int8_t xOffset, yOffset;
};
struct InkFont {
  const uint8_t *bitmap;
  const InkGlyph *glyph;
  uint16_t first, last;
  uint8_t yAdvance;
};
#endif

// Eine Schrift. Definiert in fonts.cpp, damit die Daten nur einmal im Flash
// liegen.
struct Font {
  const InkFont *aa;
};

#define INK_FONT_DECL(name) extern const Font name;
INK_FONT_LIST(INK_FONT_DECL)
#undef INK_FONT_DECL

// Farben wie GxEPD2
constexpr uint16_t INK_BLACK = 0x0000;
constexpr uint16_t INK_DARKGREY = 0x7BEF;
constexpr uint16_t INK_LIGHTGREY = 0xC618;
constexpr uint16_t INK_WHITE = 0xFFFF;

enum Align : uint8_t { LEFT, CENTER, RIGHT };

// UTF-8 nach Latin-1; dazu → … – ↑ ↓ auf 0x80-0x84 (siehe tools/make_fonts.py).
// Andere Zeichen werden zu '?'.
void utf8ToLatin1(const char *in, char *out, size_t size);

// Breite eines UTF-8-Texts: Summe der Vorschübe
int16_t textWidth(const Font *font, const char *utf8);

// UTF-8-Text mit Grundlinie y ausgeben. color INK_BLACK, oder INK_WHITE auf
// schwarzem Grund. maxWidth > 0 kürzt mit «…».
void drawText(Adafruit_GFX &g, const Font *font, const char *utf8, int16_t x, int16_t y,
              Align align = LEFT, uint16_t color = INK_BLACK, int16_t maxWidth = 0);

// Wettersymbol (WeatherIcon) in 64 oder 32 px, linke obere Ecke x, y
void drawWeatherIcon(Adafruit_GFX &g, uint8_t icon, uint8_t size, int16_t x, int16_t y);
