/*
 * Vorschau: zeichnet die Seiten mit Beispielwerten in einen GFXcanvas8 und
 * schreibt je ein Graubild (PGM) mit den 4 Graustufen.
 *
 *   preview <ordner>                    Seite 1 Winter und Sommer, Seiten 2, 3
 *   preview --json <nachricht> <ordner> Nachricht von HA, alle Seiten darin
 *
 * Schreibt 1.pgm, 2.pgm, … in den Ordner, in der Reihenfolge des Bogens.
 */

#include <stdio.h>
#include <string.h>

#include "dashboard.h"
#include "demo.h"
#include "pages.h"
#include "text.h"
#ifdef INK_MESSAGE
#include "message.h"
#endif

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

static int sheetIndex = 0;

static bool writePgm(Canvas &c, const char *dir) {
  char path[512];
  snprintf(path, sizeof(path), "%s/%d.pgm", dir, ++sheetIndex);
  FILE *f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P5\n%d %d\n255\n", c.width(), c.height());
  for (int16_t y = 0; y < c.height(); y++) {
    for (int16_t x = 0; x < c.width(); x++) fputc(grey(c, x, y), f);
  }
  fclose(f);
  return true;
}

static void heads(Page2Data &a, Page3Data &b, uint8_t soc, uint8_t count) {
  a.head = PageHead{"", soc, false, 1, count};
  b.head = PageHead{"", soc, false, 2, count};
}

int main(int argc, char **argv) {
  Canvas c(240, 416);
  static Page2Data p2;
  static Page3Data p3;
#ifdef INK_MESSAGE
  if (argc == 4 && strcmp(argv[1], "--json") == 0) {
    FILE *f = fopen(argv[2], "rb");
    if (!f) return 1;
    static char buf[8192];
    size_t len = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    DashData d;
    MsgCfg cfg;
    uint32_t ts;
    bool has2 = false, has3 = false;
    if (!messageParse(buf, len, d, cfg, ts) || !messageParsePages(buf, len, p2, p3, has2, has3)) {
      fprintf(stderr, "Nachricht nicht lesbar\n");
      return 2;
    }
    fprintf(stderr, "%zu Byte, ts=%u stale=%d offen=%u auto=%d p2=%d p3=%d\n", len, ts,
            cfg.staleS, d.openCount, d.carPlugged, has2, has3);
    d.deviceSoc = 82;
    d.pageCount = 1 + has2 + has3;
    drawDashboard(c, d);
    if (!writePgm(c, argv[3])) return 1;
    heads(p2, p3, 82, d.pageCount);
    if (!has2) p3.head.page = 1;
    if (has2) {
      drawPage2(c, p2);
      if (!writePgm(c, argv[3])) return 1;
    }
    if (has3) {
      drawPage3(c, p3);
      if (!writePgm(c, argv[3])) return 1;
    }
    return 0;
  }
#endif
  if (argc < 2) {
    fprintf(stderr, "Aufruf: preview <ordner>\n");
    return 1;
  }
  DashData d;
  demoWinter(d);
  d.pageCount = 3;
  drawDashboard(c, d);
  if (!writePgm(c, argv[1])) return 1;
  demoSummer(d);
  d.pageCount = 3;
  drawDashboard(c, d);
  if (!writePgm(c, argv[1])) return 1;
  demoPages(p2, p3);
  heads(p2, p3, 82, 3);
  drawPage2(c, p2);
  if (!writePgm(c, argv[1])) return 1;
  drawPage3(c, p3);
  if (!writePgm(c, argv[1])) return 1;
  return 0;
}
