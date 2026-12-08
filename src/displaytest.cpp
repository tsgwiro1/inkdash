/*
 * Displaytest: zeichnet das Dashboard mit Beispielwerten und schläft dann
 * ohne Wecker. Jeder Druck auf RESET geht einen Schritt weiter:
 *
 *   1. Winter                       (beim ersten Mal ganzes Bild)
 *   2. Winter, andere Energiewerte  nur der Bereich Energie neu
 *   3. dazu Auto weg, alles zu      nur der untere Bereich neu
 *   4. Sommer                       alle Bereiche neu
 *
 * Neu gezeichnet werden nur Bereiche, deren Pixel sich geändert haben
 * (dashRegionHashes, Prüfsummen im RTC-Speicher).
 *
 *   displaytest4g   4 Graustufen, je geändertem Bereich ein Grau-Durchlauf
 *   displaytest     schwarz/weiss, je geändertem Bereich ein Teilbild
 *
 * Keine serielle Ausgabe: TX schaltet in Stellung RUN den 5-V-Wandler.
 */

#include <Arduino.h>
#ifdef INK_GREY
#include <GxEPD2_4G_4G.h>
#else
#include <GxEPD2_BW.h>
#endif

#include "dashboard.h"
#include "demo.h"
#include "pins.h"
#include "text.h"

namespace {

#ifdef INK_GREY
GxEPD2_4G_4G<GxEPD2_371, GxEPD2_371::HEIGHT> display(
    GxEPD2_371(PIN_EP_CS, PIN_EP_DC, PIN_EP_RST, PIN_EP_BUSY));
#else
GxEPD2_BW<GxEPD2_371, GxEPD2_371::HEIGHT> display(
    GxEPD2_371(PIN_EP_CS, PIN_EP_DC, PIN_EP_RST, PIN_EP_BUSY));
#endif

constexpr uint32_t RTC_MAGIC = 0x1D0A5403;
struct RtcState {
  uint32_t magic;
  uint32_t count;
  uint32_t hash[REG_COUNT];  // was zuletzt auf dem Display steht
};

void paint(const DashData &d) {
  display.firstPage();
  do {
    drawDashboard(display, d);
  } while (display.nextPage());
}

void demoStep(DashData &d, uint8_t step) {
  if (step == 3) {
    demoSummer(d);
    return;
  }
  demoWinter(d);
  if (step >= 1) demoEnergy(d, 1);
  if (step >= 2) demoAllClosed(d);
}

}  // namespace

void setup() {
  pinMode(PIN_EN5V, OUTPUT);
  digitalWrite(PIN_EN5V, LOW);

  RtcState rtc;
  ESP.rtcUserMemoryRead(0, reinterpret_cast<uint32_t *>(&rtc), sizeof(rtc));
  const bool first = rtc.magic != RTC_MAGIC;
  if (first) {
    rtc.magic = RTC_MAGIC;
    rtc.count = 0;
  } else {
    rtc.count++;
  }

#ifdef INK_GREY
  inkSetGrey(true);
#endif
  DashData d;
  demoStep(d, rtc.count % 4);
  uint32_t hash[REG_COUNT];
  dashRegionHashes(d, hash);

  // Beim ersten Mal Controller ganz zurücksetzen und alles zeichnen
  display.init(0, first, 10, false);
  display.setRotation(0);
  if (first) {
    display.setFullWindow();
    paint(d);
  } else {
    // ein Teilbild vom ersten bis zum letzten geänderten Bereich
    int8_t first = -1, last = -1;
    for (uint8_t r = 0; r < REG_COUNT; r++) {
      if (hash[r] == rtc.hash[r]) continue;
      if (first < 0) first = r;
      last = r;
    }
    if (first >= 0) {
      const DashRect a = dashRegionRect(first);
      const DashRect b = dashRegionRect(last);
      display.setPartialWindow(0, a.y, display.width(), b.y + b.h - a.y);
      paint(d);
    }
  }
  memcpy(rtc.hash, hash, sizeof(hash));
  ESP.rtcUserMemoryWrite(0, reinterpret_cast<uint32_t *>(&rtc), sizeof(rtc));

  display.hibernate();
  ESP.deepSleep(0);
}

void loop() {}
