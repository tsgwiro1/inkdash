#include "screen.h"

#include <GxEPD2_4G_4G.h>
#include <GxEPD2_4G_BW.h>

#include "pins.h"
#include "text.h"

namespace {

// Puffer für ein halbes Bild (Graustufen, 12.5 KB) bzw. ein Viertel
// (schwarz/weiss, 3 KB): Mit vollem Puffer bliebe zu wenig RAM für WLAN und
// MQTT. Gezeichnet wird in mehreren Seiten.
GxEPD2_4G_4G<GxEPD2_371, GxEPD2_371::HEIGHT / 2> grey4(
    GxEPD2_371(PIN_EP_CS, PIN_EP_DC, PIN_EP_RST, PIN_EP_BUSY));
GxEPD2_4G_BW_R<GxEPD2_371, GxEPD2_371::HEIGHT / 4> bw(grey4.epd2);

template <typename D>
void paint(D &disp, const DashData &d, bool full, int16_t y, int16_t h) {
  disp.setRotation(0);
  if (full) {
    disp.setFullWindow();
  } else {
    disp.setPartialWindow(0, y, disp.width(), h);
  }
  disp.firstPage();
  do {
    drawDashboard(disp, d);
  } while (disp.nextPage());
}

template <typename D>
void paintMessage(D &disp, const char *title, const char *l1, const char *l2, const char *l3) {
  disp.setRotation(0);
  disp.setFullWindow();
  disp.firstPage();
  do {
    disp.fillScreen(INK_WHITE);
    const int16_t cx = disp.width() / 2;
    drawText(disp, &InterBold22, title, cx, 160, CENTER);
    if (l1) drawText(disp, &Inter12, l1, cx, 200, CENTER);
    if (l2) drawText(disp, &InterBold12, l2, cx, 224, CENTER);
    if (l3) drawText(disp, &Inter12, l3, cx, 248, CENTER);
    drawText(disp, &Inter10, "inkdash " FW_VERSION, cx, 400, CENTER);
  } while (disp.nextPage());
}

}  // namespace

void screenBegin(bool coldStart) {
  grey4.init(0, coldStart, 10, false);
}

uint8_t screenDraw(const DashData &d, bool grey, bool full, uint32_t lastHash[REG_COUNT],
                   uint8_t mask) {
  inkSetGrey(grey);
  uint32_t hash[REG_COUNT];
  dashRegionHashes(d, hash);
  if (!full) {
    // ausgeblendete Bereiche gelten als unverändert
    for (uint8_t r = 0; r < REG_COUNT; r++) {
      if (!(mask & (1 << r))) hash[r] = lastHash[r];
    }
  }
  uint8_t drawn = 0;
  if (full) {
    if (grey) {
      paint(grey4, d, true, 0, 0);
    } else {
      paint(bw, d, true, 0, 0);
    }
    drawn = REG_COUNT;
  } else {
    // Ein Teilbild vom ersten bis zum letzten geänderten Bereich. Jeder
    // Refresh dauert gleich lang (~2.5 s), egal wie gross das Fenster ist:
    // Getrennte Teilbilder kosten mehr Wachzeit als ein gemeinsames.
    int8_t first = -1, last = -1;
    for (uint8_t r = 0; r < REG_COUNT; r++) {
      if (hash[r] == lastHash[r]) continue;
      if (first < 0) first = r;
      last = r;
    }
    if (first >= 0) {
      const DashRect a = dashRegionRect(first);
      const DashRect b = dashRegionRect(last);
      const int16_t h = b.y + b.h - a.y;
      if (grey) {
        paint(grey4, d, false, a.y, h);
      } else {
        paint(bw, d, false, a.y, h);
      }
      drawn = last - first + 1;
    }
  }
  memcpy(lastHash, hash, sizeof(hash));
  return drawn;
}

void screenMessage(const char *title, const char *line1, const char *line2, const char *line3) {
  inkSetGrey(true);
  paintMessage(grey4, title, line1, line2, line3);
}

void screenEnd() {
  grey4.hibernate();
}
