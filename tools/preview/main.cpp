/*
 * Vorschau: zeichnet das Dashboard mit den Beispielwerten und schreibt je
 * ein Graubild (PGM).
 *
 *   ohne INK_GREY   GFXcanvas1, schwarz/weiss
 *   mit INK_GREY    GFXcanvas8, 4 Graustufen
 *
 *   preview <winter.pgm> <summer.pgm>
 *   preview --json <nachricht.json> <bild.pgm>   Nachricht von HA zeichnen
 */

#include <stdio.h>

#include "dashboard.h"
#include "demo.h"
#include "text.h"
#ifdef INK_MESSAGE
#include "message.h"
#endif

#ifdef INK_GREY
using Canvas = GFXcanvas8;
// GFXcanvas8 speichert das untere Byte der Farbe: 0x00, 0xEF, 0x18, 0xFF
static uint8_t grey(Canvas &c, int16_t x, int16_t y) {
  switch (c.getBuffer()[y * c.width() + x]) {
    case 0x00: return 0;
    case 0xEF: return 100;  // GxEPD_DARKGREY
    case 0x18: return 180;  // GxEPD_LIGHTGREY
    default: return 255;
  }
}
#else
using Canvas = GFXcanvas1;
static uint8_t grey(Canvas &c, int16_t x, int16_t y) { return c.getPixel(x, y) ? 255 : 0; }
#endif

static bool writePgm(Canvas &c, const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P5\n%d %d\n255\n", c.width(), c.height());
  for (int16_t y = 0; y < c.height(); y++) {
    for (int16_t x = 0; x < c.width(); x++) fputc(grey(c, x, y), f);
  }
  fclose(f);
  return true;
}

int main(int argc, char **argv) {
#ifdef INK_GREY
  inkSetGrey(true);
#endif
#ifdef INK_MESSAGE
  if (argc == 4 && strcmp(argv[1], "--json") == 0) {
    FILE *f = fopen(argv[2], "rb");
    if (!f) return 1;
    static char buf[4096];
    size_t len = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    DashData d;
    MsgCfg cfg;
    uint32_t ts;
    if (!messageParse(buf, len, d, cfg, ts)) {
      fprintf(stderr, "Nachricht nicht lesbar\n");
      return 2;
    }
    fprintf(stderr, "ts=%u sl=%d full=%d stale=%d grey=%d offen=%u auto=%d\n", ts, cfg.sleepS,
            cfg.fullDay, cfg.staleS, cfg.grey, d.openCount, d.carPlugged);
    d.deviceSoc = 82;
    Canvas c(240, 416);
    drawDashboard(c, d);
    return writePgm(c, argv[3]) ? 0 : 1;
  }
#endif
  if (argc < 3) {
    fprintf(stderr, "Aufruf: preview <winter.pgm> <summer.pgm>\n");
    return 1;
  }
  DashData d;
  Canvas c(240, 416);
  demoWinter(d);
  drawDashboard(c, d);
  if (!writePgm(c, argv[1])) return 1;
  demoSummer(d);
  drawDashboard(c, d);
  if (!writePgm(c, argv[2])) return 1;
  return 0;
}
