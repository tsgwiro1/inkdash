#include "pages.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dashboard.h"
#include "text.h"

namespace {

constexpr uint16_t BLACK = INK_BLACK;
constexpr uint16_t WHITE = INK_WHITE;
constexpr uint16_t LIGHT = INK_LIGHTGREY;
constexpr uint16_t DARK = INK_DARKGREY;
constexpr int16_t W = 240;

// ---- Seite 2: Räume --------------------------------------------------------

constexpr int16_t P2_ROOMS_Y = 20, P2_OPEN_Y = 254;
constexpr int16_t P2_ROW_H = 26, P2_CELL_H = 20;

constexpr DashRect P2_REGIONS[] = {
    {0, 20},                      // Kopfzeile
    {P2_ROOMS_Y, P2_OPEN_Y - 20},  // Räume
    {P2_OPEN_Y, 416 - P2_OPEN_Y},  // Fenster und Türen
};

void p2Rooms(Adafruit_GFX &g, const Page2Data &d) {
  dashBand(g, P2_ROOMS_Y + 2, "RÄUME", "Temperatur · Feuchte");
  int16_t y = P2_ROOMS_Y + 20;
  for (uint8_t i = 0; i < d.roomCount; i++, y += P2_ROW_H) {
    const PageRoom &r = d.rooms[i];
    if (i > 0) g.drawFastHLine(4, y, W - 8, LIGHT);
    const int16_t base = y + 19;
    drawText(g, &Inter12, r.name, 4, base, LEFT, BLACK, 100);
    char buf[12];
    dashFmtTemp(buf, sizeof(buf), r.t);
    drawText(g, &InterBold18, buf, 170, base, RIGHT);
    if (isnan(r.h)) {
      snprintf(buf, sizeof(buf), "–");
    } else {
      snprintf(buf, sizeof(buf), "%d %%", static_cast<int>(lroundf(r.h)));
    }
    drawText(g, &Inter12, buf, W - 4, base, RIGHT);
  }
}

void p2Openings(Adafruit_GFX &g, const Page2Data &d) {
  uint8_t open = 0;
  for (uint8_t i = 0; i < d.openingCount; i++) open += d.openings[i].open == 1;
  char right[16];
  if (open == 0) {
    snprintf(right, sizeof(right), "alle zu");
  } else {
    snprintf(right, sizeof(right), "%u offen", open);
  }
  dashBand(g, P2_OPEN_Y + 2, "FENSTER UND TÜREN", right);
  const int16_t top = P2_OPEN_Y + 22, cw = (W - 12) / 2;
  for (uint8_t i = 0; i < d.openingCount; i++) {
    const PageOpening &o = d.openings[i];
    const int16_t x = 4 + (i % 2) * (cw + 4);
    const int16_t y = top + (i / 2) * P2_CELL_H;
    if (o.open == 1) {
      g.fillRect(x, y, cw, P2_CELL_H - 2, BLACK);
      drawText(g, &InterBold12, o.name, x + 5, y + 14, LEFT, WHITE, cw - 10);
    } else {
      // zu: kleines leeres Kästchen, unbekannt: grau mit Fragezeichen
      g.drawRect(x + 2, y + 5, 8, 8, o.open == 0 ? BLACK : DARK);
      drawText(g, &Inter12, o.name, x + 15, y + 14, LEFT, BLACK, cw - (o.open == 0 ? 17 : 29));
      if (o.open < 0) drawText(g, &Inter12, "?", x + cw - 4, y + 14, RIGHT, BLACK);
    }
  }
}

void drawP2(Adafruit_GFX &g, const void *p) {
  const Page2Data &d = *static_cast<const Page2Data *>(p);
  g.fillScreen(WHITE);
  dashHeader(g, "Räume", d.head.stale, d.head.stamp, d.head.deviceSoc, d.head.page,
             d.head.pageCount);
  p2Rooms(g, d);
  p2Openings(g, d);
}

// ---- Seite 3: Auto und Heizung ---------------------------------------------

constexpr int16_t P3_CAR_Y = 20, P3_HEAT_Y = 146, P3_NOTE_Y = 362;

constexpr DashRect P3_REGIONS[] = {
    {0, 20},                            // Kopfzeile
    {P3_CAR_Y, P3_HEAT_Y - P3_CAR_Y},   // Auto
    {P3_HEAT_Y, P3_NOTE_Y - P3_HEAT_Y}, // Wärmepumpe, Temperaturen, Speicher
    {P3_NOTE_Y, 416 - P3_NOTE_Y},       // Meldungen
};

void p3Car(Adafruit_GFX &g, const Page3Data &d) {
  dashBand(g, P3_CAR_Y + 2, "AUTO", d.carKnown ? d.carName : "");
  if (!d.carKnown) {
    drawText(g, &Inter12, "kein Auto eingerichtet", W / 2, P3_CAR_Y + 70, CENTER);
    return;
  }
  char buf[32];
  if (d.carSoc == 0xFF) {
    snprintf(buf, sizeof(buf), "– %%");
  } else {
    snprintf(buf, sizeof(buf), "%u %%", d.carSoc);
  }
  drawText(g, &InterBold44, buf, 4, P3_CAR_Y + 66);
  if (isnan(d.carRangeKm)) {
    snprintf(buf, sizeof(buf), "– km");
  } else {
    snprintf(buf, sizeof(buf), "%d km", static_cast<int>(lroundf(d.carRangeKm)));
  }
  drawText(g, &InterBold18, buf, W - 4, P3_CAR_Y + 44, RIGHT);
  if (d.carTarget != 0xFF) {
    snprintf(buf, sizeof(buf), "Ziel %u %%", d.carTarget);
    drawText(g, &Inter12, buf, W - 4, P3_CAR_Y + 64, RIGHT);
  }

  // Balken mit Marke beim Ziel
  const int16_t bx = 4, by = P3_CAR_Y + 76, bw = W - 8, bh = 14;
  g.drawRect(bx, by, bw, bh, BLACK);
  if (d.carSoc != 0xFF) {
    g.fillRect(bx + 2, by + 2, (bw - 4) * (d.carSoc > 100 ? 100 : d.carSoc) / 100, bh - 4, BLACK);
  }
  if (d.carTarget != 0xFF && d.carTarget <= 100) {
    const int16_t tx = bx + (bw - 1) * d.carTarget / 100;
    g.fillRect(tx - 1, by - 4, 3, bh + 8, BLACK);
  }

  // Zustand links, Plan rechts
  const int16_t base = P3_CAR_Y + 114;
  if (d.carCharging) {
    if (isnan(d.carKw)) {
      snprintf(buf, sizeof(buf), "lädt");
    } else {
      snprintf(buf, sizeof(buf), "lädt %.1f kW", d.carKw);
    }
    drawText(g, &InterBold12, buf, 4, base);
  } else {
    drawText(g, &Inter12, d.carPlugged ? "eingesteckt" : "nicht eingesteckt", 4, base);
  }
  if (d.carPlan[0]) drawText(g, &Inter12, d.carPlan, W - 4, base, RIGHT, BLACK, 140);
}

// Wert links unter der Linie: Name klein, Temperatur gross
void tempTile(Adafruit_GFX &g, int16_t top, const char *label, float t) {
  char buf[12];
  drawText(g, &Inter10, label, 4, top + 12);
  dashFmtTemp(buf, sizeof(buf), t);
  drawText(g, &InterBold22, buf, 4, top + 38);
}

void p3Heat(Adafruit_GFX &g, const Page3Data &d) {
  // «Wärmepumpe steht (Keine Anforderung)»: Klammerteil rechts ins Band
  char state[sizeof(d.hpState)], detail[sizeof(d.hpState)] = "";
  strncpy(state, d.hpState, sizeof(state) - 1);
  state[sizeof(state) - 1] = '\0';
  char *open = strstr(state, " (");
  const size_t len = strlen(state);
  if (open && len > 0 && state[len - 1] == ')') {
    state[len - 1] = '\0';
    strncpy(detail, open + 2, sizeof(detail) - 1);
    *open = '\0';
  }
  dashBand(g, P3_HEAT_Y + 2, "HEIZUNG", detail);
  drawText(g, &InterBold12, state, 4, P3_HEAT_Y + 34, LEFT, BLACK, W - 8);

  // drei Kacheln: elektrisch, Wärme, COP
  char buf[16];
  const int16_t yl = P3_HEAT_Y + 50, yv = P3_HEAT_Y + 72;
  drawText(g, &Inter10, "Elektrisch", 4, yl);
  dashFmtPower(buf, sizeof(buf), d.hpElW);
  drawText(g, &InterBold18, buf, 4, yv);
  drawText(g, &Inter10, "Wärme", 84, yl);
  dashFmtPower(buf, sizeof(buf), d.hpHeatW);
  drawText(g, &InterBold18, buf, 84, yv);
  drawText(g, &Inter10, "COP", 176, yl);
  if (isnan(d.hpCop) || d.hpCop <= 0) {
    snprintf(buf, sizeof(buf), "–");
  } else {
    snprintf(buf, sizeof(buf), "%.1f", d.hpCop);
  }
  drawText(g, &InterBold18, buf, 176, yv);
  g.drawFastHLine(0, P3_HEAT_Y + 80, W, BLACK);

  // links Warmwasser, aussen, Mittel; rechts der Speicher
  const int16_t top = P3_HEAT_Y + 84;
  tempTile(g, top, "Warmwasser", d.dhw);
  tempTile(g, top + 44, "Aussen", d.tOut);
  tempTile(g, top + 88, "Mittel", d.tMean);

  // Speicher als Säule, oben zuerst: S1 … S4
  const int16_t sx = 112, sw = W - 4 - sx;
  drawText(g, &Inter10, "Speicher", sx, top + 12);
  if (d.storageCount > 0) {
    const int16_t sy = top + 18, cell = (P3_NOTE_Y - 6 - sy) / d.storageCount;
    g.drawRect(sx, sy, sw, cell * d.storageCount, BLACK);
    for (uint8_t i = 0; i < d.storageCount; i++) {
      const int16_t cy = sy + i * cell;
      if (i > 0) g.drawFastHLine(sx, cy, sw, LIGHT);
      char name[4];
      snprintf(name, sizeof(name), "S%u", i + 1);
      drawText(g, &Inter10, name, sx + 6, cy + cell / 2 + 4);
      dashFmtTemp(buf, sizeof(buf), d.storage[i]);
      drawText(g, &InterBold18, buf, sx + sw - 6, cy + cell / 2 + 7, RIGHT);
    }
  }
}

void p3Notes(Adafruit_GFX &g, const Page3Data &d) {
  g.drawFastHLine(0, P3_NOTE_Y, W, BLACK);
  if (d.noteCount == 0) {
    const char *msg = "keine Meldungen";
    const int16_t w = textWidth(&Inter12, msg) + 18, yy = P3_NOTE_Y + 32;
    dashCheck(g, W / 2 - w / 2, yy - 10);
    drawText(g, &Inter12, msg, W / 2 - w / 2 + 18, yy);
    return;
  }
  // Meldungen als schwarze Schilder, umbrechen wenn nötig
  int16_t x = 4, y = P3_NOTE_Y + 8;
  for (uint8_t i = 0; i < d.noteCount; i++) {
    const int16_t w = textWidth(&InterBold12, d.notes[i]) + 12;
    if (x + w > W - 4 && x > 4) {
      x = 4;
      y += 24;
    }
    if (y + 20 > 416) break;
    g.fillRect(x, y, w, 20, BLACK);
    drawText(g, &InterBold12, d.notes[i], x + 6, y + 15, LEFT, WHITE);
    x += w + 6;
  }
}

void drawP3(Adafruit_GFX &g, const void *p) {
  const Page3Data &d = *static_cast<const Page3Data *>(p);
  g.fillScreen(WHITE);
  dashHeader(g, "Auto und Heizung", d.head.stale, d.head.stamp, d.head.deviceSoc, d.head.page,
             d.head.pageCount);
  p3Car(g, d);
  p3Heat(g, d);
  p3Notes(g, d);
}

}  // namespace

View page2View(const Page2Data &d) { return View{drawP2, &d, P2_REGIONS, 3}; }
View page3View(const Page3Data &d) { return View{drawP3, &d, P3_REGIONS, 4}; }

void drawPage2(Adafruit_GFX &g, const Page2Data &d) { drawP2(g, &d); }
void drawPage3(Adafruit_GFX &g, const Page3Data &d) { drawP3(g, &d); }
