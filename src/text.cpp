#include "text.h"

#include "weather_icons.h"

#ifndef pgm_read_pointer  // ESP8266 kennt nur pgm_read_ptr
#define pgm_read_pointer(addr) pgm_read_ptr(addr)
#endif

#include <string.h>

void utf8ToLatin1(const char *in, char *out, size_t size) {
  size_t n = 0;
  auto put = [&](const char *s) {
    while (*s && n + 1 < size) {
      out[n++] = *s++;
    }
  };
  const uint8_t *p = reinterpret_cast<const uint8_t *>(in);
  while (*p && n + 1 < size) {
    uint32_t cp;
    if (p[0] < 0x80) {
      cp = *p++;
    } else if ((p[0] & 0xE0) == 0xC0 && p[1]) {
      cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
      p += 2;
    } else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
      cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
      p += 3;
    } else {
      // vierbytige Folgen (Emoji) und kaputte Bytes überspringen
      p++;
      while ((*p & 0xC0) == 0x80) p++;
      put("?");
      continue;
    }
    // Zusatzzeichen auf 0x80-0x84, wie EXTRA in tools/make_fonts.py
    if (cp < 0x80 || (cp >= 0xA0 && cp < 0x100)) {
      out[n++] = static_cast<char>(cp);
    } else if (cp == 0x2192) {
      out[n++] = '\x80';  // →
    } else if (cp == 0x2026) {
      out[n++] = '\x81';  // …
    } else if (cp == 0x2013 || cp == 0x2014 || cp == 0x2212) {
      out[n++] = '\x82';  // – — −
    } else if (cp == 0x2191) {
      out[n++] = '\x83';  // ↑
    } else if (cp == 0x2193) {
      out[n++] = '\x84';  // ↓
    } else {
      put("?");
    }
  }
  out[n] = '\0';
}

namespace {

bool greyMode = false;

uint8_t advanceBw(const GFXfont *f, uint8_t c) {
  uint16_t first = pgm_read_word(&f->first), last = pgm_read_word(&f->last);
  if (c < first || c > last) return 0;
  GFXglyph *glyphs = reinterpret_cast<GFXglyph *>(pgm_read_pointer(&f->glyph));
  return pgm_read_byte(&glyphs[c - first].xAdvance);
}

#ifdef INK_GREY
const InkGlyph *glyphOf(const InkFont *f, uint8_t c) {
  if (c < f->first || c > f->last) return nullptr;
  return &f->glyph[c - f->first];
}

uint8_t advanceAa(const InkFont *f, uint8_t c) {
  const InkGlyph *g = glyphOf(f, c);
  return g ? pgm_read_byte(&g->xAdvance) : 0;
}

// Deckung 1..3 als Farbe; auf schwarzem Grund (weisse Schrift) umgekehrt
uint16_t shade(uint8_t v, bool onBlack) {
  static const uint16_t dark[4] = {INK_WHITE, INK_LIGHTGREY, INK_DARKGREY, INK_BLACK};
  return onBlack ? dark[3 - v] : dark[v];
}

void drawAa(Adafruit_GFX &g, const InkFont *f, const char *latin1, int16_t x, int16_t y,
            uint16_t color) {
  const bool onBlack = color != INK_BLACK;
  for (const uint8_t *p = reinterpret_cast<const uint8_t *>(latin1); *p; p++) {
    const InkGlyph *gl = glyphOf(f, *p);
    if (!gl) continue;
    const uint16_t off = pgm_read_word(&gl->bitmapOffset);
    const uint8_t w = pgm_read_byte(&gl->width), h = pgm_read_byte(&gl->height);
    const int8_t xo = pgm_read_byte(&gl->xOffset), yo = pgm_read_byte(&gl->yOffset);
    uint32_t bit = 0;
    for (uint8_t yy = 0; yy < h; yy++) {
      for (uint8_t xx = 0; xx < w; xx++, bit += 2) {
        uint8_t b = pgm_read_byte(&f->bitmap[off + (bit >> 3)]);
        uint8_t v = (b >> (6 - (bit & 7))) & 3;
        if (v) g.drawPixel(x + xo + xx, y + yo + yy, shade(v, onBlack));
      }
    }
    x += pgm_read_byte(&gl->xAdvance);
  }
}
#endif

uint8_t advanceOf(const Font *f, uint8_t c) {
#ifdef INK_GREY
  if (greyMode) return advanceAa(f->aa, c);
#endif
  return advanceBw(f->bw, c);
}

int16_t widthLatin1(const Font *f, const char *latin1) {
  int16_t w = 0;
  for (const uint8_t *p = reinterpret_cast<const uint8_t *>(latin1); *p; p++) {
    w += advanceOf(f, *p);
  }
  return w;
}

}  // namespace

void inkSetGrey(bool grey) {
#ifdef INK_GREY
  greyMode = grey;
#else
  (void)grey;
#endif
}

bool inkGrey() { return greyMode; }

int16_t textWidth(const Font *font, const char *utf8) {
  char buf[128];
  utf8ToLatin1(utf8, buf, sizeof(buf));
  return widthLatin1(font, buf);
}

void drawText(Adafruit_GFX &g, const Font *font, const char *utf8, int16_t x, int16_t y,
              Align align, uint16_t color, int16_t maxWidth) {
  char buf[128];
  utf8ToLatin1(utf8, buf, sizeof(buf));
  int16_t w = widthLatin1(font, buf);
  if (maxWidth > 0 && w > maxWidth) {
    // kürzen, bis Text und «…» passen
    const int16_t ell = advanceOf(font, 0x81);
    size_t len = strlen(buf);
    while (len > 0 && w + ell > maxWidth) {
      w -= advanceOf(font, static_cast<uint8_t>(buf[--len]));
      buf[len] = '\0';
    }
    buf[len] = '\x81';
    buf[len + 1] = '\0';
    w += ell;
  }
  if (align == CENTER) {
    x -= w / 2;
  } else if (align == RIGHT) {
    x -= w;
  }
#ifdef INK_GREY
  if (greyMode) {
    drawAa(g, font->aa, buf, x, y, color);
    return;
  }
#endif
  g.setFont(font->bw);
  g.setTextWrap(false);
  g.setTextColor(color);
  g.setCursor(x, y);
  g.print(buf);
}

void drawWeatherIcon(Adafruit_GFX &g, uint8_t icon, uint8_t size, int16_t x, int16_t y) {
  if (icon >= WX_COUNT) return;
  const uint8_t s = size >= 64 ? 64 : 32;
#ifdef INK_GREY
  if (greyMode) {
    const uint8_t *bmp = s == 64 ? WEATHER_ICONS_64_AA[icon] : WEATHER_ICONS_32_AA[icon];
    static const uint16_t shades[4] = {INK_WHITE, INK_LIGHTGREY, INK_DARKGREY, INK_BLACK};
    uint32_t i = 0;
    for (uint8_t yy = 0; yy < s; yy++) {
      for (uint8_t xx = 0; xx < s; xx++, i++) {
        uint8_t v = (pgm_read_byte(&bmp[i >> 2]) >> (6 - 2 * (i & 3))) & 3;
        if (v) g.drawPixel(x + xx, y + yy, shades[v]);
      }
    }
    return;
  }
#endif
  const uint8_t *bmp = s == 64 ? WEATHER_ICONS_64[icon] : WEATHER_ICONS_32[icon];
  g.drawBitmap(x, y, bmp, s, s, INK_BLACK);
}
