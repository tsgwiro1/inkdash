#include "screen.h"

#include <GxEPD2_4G_4G.h>

#ifdef ARDUINO_ARCH_NRF52
#include <SPI.h>

#include "pins_xiao.h"
#else
#include "pins.h"
#endif
#include "text.h"
#include "view.h"

namespace {

// Puffer für ein halbes Bild (12.5 KB): Mit vollem Puffer bliebe zu wenig
// RAM für WLAN und MQTT. Gezeichnet wird in zwei Seiten.
GxEPD2_4G_4G<GxEPD2_371, GxEPD2_371::HEIGHT / 2> grey4(
    GxEPD2_371(PIN_EP_CS, PIN_EP_DC, PIN_EP_RST, PIN_EP_BUSY));

#ifdef ARDUINO_ARCH_NRF52
// inkdash 2: SPI auf D0/D1 statt der Vorgabe D8/D10
SPIClass epdSpi(NRF_SPIM2, PIN_EP_UNUSED_MISO, PIN_EP_SCK, PIN_EP_DIN);
#endif

template <typename D>
void paint(D &disp, const View &v, bool full, int16_t y, int16_t h) {
  disp.setRotation(0);
  if (full) {
    disp.setFullWindow();
  } else {
    disp.setPartialWindow(0, y, disp.width(), h);
  }
  disp.firstPage();
  do {
    v.draw(disp, v.data);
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
#ifdef ARDUINO_ARCH_NRF52
  grey4.init(0, coldStart, 10, false, epdSpi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
#else
  grey4.init(0, coldStart, 10, false);
#endif
}

uint8_t screenDrawView(const View &v, bool full, uint32_t lastHash[VIEW_MAX_REGIONS],
                       uint8_t mask) {
  uint32_t hash[VIEW_MAX_REGIONS];
  viewHashes(v, hash);
  if (!full) {
    // ausgeblendete Bereiche gelten als unverändert
    for (uint8_t r = 0; r < v.regionCount; r++) {
      if (!(mask & (1 << r))) hash[r] = lastHash[r];
    }
  }
  uint8_t drawn = 0;
  if (full) {
    paint(grey4, v, true, 0, 0);
    drawn = v.regionCount;
  } else {
    // Ein Teilbild vom ersten bis zum letzten geänderten Bereich. Jeder
    // Refresh dauert gleich lang (~2.5 s), egal wie gross das Fenster ist:
    // Getrennte Teilbilder kosten mehr Wachzeit als ein gemeinsames.
    int8_t first = -1, last = -1;
    for (uint8_t r = 0; r < v.regionCount; r++) {
      if (hash[r] == lastHash[r]) continue;
      if (first < 0) first = r;
      last = r;
    }
    if (first >= 0) {
      const DashRect a = v.regions[first];
      const DashRect b = v.regions[last];
      paint(grey4, v, false, a.y, b.y + b.h - a.y);
      drawn = last - first + 1;
    }
  }
  memcpy(lastHash, hash, sizeof(hash));
  return drawn;
}

uint8_t screenDraw(const DashData &d, bool full, uint32_t lastHash[REG_COUNT], uint8_t mask) {
  uint32_t h[VIEW_MAX_REGIONS];
  memcpy(h, lastHash, sizeof(uint32_t) * REG_COUNT);
  const uint8_t n = screenDrawView(dashboardView(d), full, h, mask);
  memcpy(lastHash, h, sizeof(uint32_t) * REG_COUNT);
  return n;
}

void screenMessage(const char *title, const char *line1, const char *line2, const char *line3) {
  paintMessage(grey4, title, line1, line2, line3);
}

void screenEnd() {
  grey4.hibernate();
#ifdef ARDUINO_ARCH_NRF52
  // CS und RST im Schlaf aktiv hoch, es gibt keine Pull-ups auf der Platine
  pinMode(PIN_EP_CS, OUTPUT);
  digitalWrite(PIN_EP_CS, HIGH);
  pinMode(PIN_EP_RST, OUTPUT);
  digitalWrite(PIN_EP_RST, HIGH);
#endif
}
