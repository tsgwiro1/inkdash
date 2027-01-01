#include "dashboard.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "text.h"
#include "weather_icons.h"

namespace {

// Farben wie GxEPD2: 0 = schwarz, 0xFFFF = weiss
constexpr uint16_t BLACK = INK_BLACK;
constexpr uint16_t WHITE = INK_WHITE;
constexpr int16_t W = 240;

// Zeilen (Grundlinien bzw. Oberkanten), von oben nach unten
constexpr int16_t Y_HEAD = 14, Y_HEAD_LINE = 19;
constexpr int16_t Y_ICON = 24;                         // Oberkante Symbol 64
constexpr int16_t Y_TEMP = 68, Y_COND = 86;
constexpr int16_t Y_CURVE_TOP = 94, Y_CURVE_AXIS = 120, Y_CURVE_LABEL = 132;
constexpr int16_t Y_FC_DAY = 149, Y_FC_ICON = 152, Y_FC_TEMP = 199;
constexpr int16_t Y_ENERGY = 205;                      // Band 16 hoch
constexpr int16_t Y_ROW1_LABEL = 234, Y_ROW1_VALUE = 257, Y_ROW_SPLIT = 263;
constexpr int16_t Y_ROW2_LABEL = 277, Y_ROW2_VALUE = 300;
constexpr int16_t Y_HOUSE = 306;                       // Linie über den Räumen
constexpr int16_t Y_ROOM_LABEL = 320, Y_ROOM_VALUE = 341;
constexpr int16_t Y_DYN = 348, Y_BOTTOM = 415;

// Bereiche (Oberkante, Höhe), lückenlos von 0 bis 416
constexpr DashRect REGIONS[REG_COUNT] = {
    {0, 20},          // Kopfzeile mit Linie
    {20, 117},        // Wetter jetzt und Verlauf, bis unter die Beschriftung
    {137, 68},        // Prognose
    {Y_ENERGY, 101},  // Energie bis vor die Linie über den Räumen
    {Y_HOUSE, 42},    // Räume
    {Y_DYN, 68},      // unten
};

}  // namespace

void dashFmtTemp(char *buf, size_t n, float t, bool decimals) {
  if (isnan(t)) {
    snprintf(buf, n, "–");
  } else if (decimals) {
    snprintf(buf, n, "%.1f°", t);
  } else {
    snprintf(buf, n, "%d°", static_cast<int>(lroundf(t)));
  }
  // «-0.0» vermeiden
  if (strncmp(buf, "-0.0", 4) == 0) memmove(buf, buf + 1, strlen(buf));
}

void dashFmtPower(char *buf, size_t n, float w, uint8_t kwDecimals) {
  if (isnan(w)) {
    snprintf(buf, n, "–");
  } else if (fabsf(w) < 1000) {
    snprintf(buf, n, "%d W", static_cast<int>(lroundf(fabsf(w))));
  } else {
    snprintf(buf, n, "%.*f kW", kwDecimals, fabsf(w) / 1000);
  }
}

void dashBand(Adafruit_GFX &g, int16_t y, const char *left, const char *right) {
  g.fillRect(0, y, W, 16, BLACK);
  drawText(g, &InterBold12, left, 4, y + 12, LEFT, WHITE);
  if (right && *right) drawText(g, &Inter10, right, W - 4, y + 12, RIGHT, WHITE);
}

void dashCheck(Adafruit_GFX &g, int16_t x, int16_t y) {
  for (int8_t k = 0; k < 2; k++) {
    g.drawLine(x, y + 5 + k, x + 4, y + 9 + k, BLACK);
    g.drawLine(x + 4, y + 9 + k, x + 12, y + k, BLACK);
  }
}

namespace {

void battery(Adafruit_GFX &g, int16_t x, int16_t y, uint8_t soc) {
  g.drawRect(x, y, 22, 11, BLACK);
  g.fillRect(x + 22, y + 3, 2, 5, BLACK);
  if (soc == DASH_UNKNOWN) {
    g.drawLine(x + 6, y + 5, x + 15, y + 5, BLACK);
    return;
  }
  int16_t w = (18 * (soc > 100 ? 100 : soc) + 50) / 100;
  g.fillRect(x + 2, y + 2, w, 7, BLACK);
}

}  // namespace

void dashHeader(Adafruit_GFX &g, const char *title, bool stale, const char *stamp, uint8_t soc,
                uint8_t page, uint8_t pageCount) {
  drawText(g, &InterBold12, title, 4, Y_HEAD);
  if (pageCount >= 2) {
    int16_t x = 4 + textWidth(&InterBold12, title) + 12;
    for (uint8_t i = 0; i < pageCount; i++, x += 10) {
      if (i == page) {
        g.fillCircle(x, Y_HEAD - 4, 3, BLACK);
      } else {
        g.drawCircle(x, Y_HEAD - 4, 3, BLACK);
      }
    }
  }
  // Stand nur bei veralteten Daten, invertiert, damit es auffällt. Sonst
  // bliebe die Kopfzeile nie gleich und flackerte bei jeder Nachricht.
  if (stale) {
    char buf[24];
    snprintf(buf, sizeof(buf), "Stand %s", stamp);
    const int16_t xr = W - 34;  // rechts, vor dem Akku
    int16_t w = textWidth(&Inter10, buf);
    g.fillRect(xr - w - 4, 3, w + 8, 14, BLACK);
    drawText(g, &Inter10, buf, xr, Y_HEAD - 1, RIGHT, WHITE);
  }
  battery(g, W - 28, 4, soc);
  g.drawFastHLine(0, Y_HEAD_LINE, W, BLACK);
}

namespace {

void weatherNow(Adafruit_GFX &g, const DashData &d) {
  if (d.icon < WX_COUNT) {
    drawWeatherIcon(g, d.icon, 64, 4, Y_ICON);
  }
  char buf[16];
  dashFmtTemp(buf, sizeof(buf), d.tOut);
  drawText(g, &InterBold44, buf, W - 4, Y_TEMP, RIGHT);
  char lo[12], hi[12], line[64];
  dashFmtTemp(lo, sizeof(lo), d.tLo, false);
  dashFmtTemp(hi, sizeof(hi), d.tHi, false);
  snprintf(line, sizeof(line), "%s · %s bis %s", d.condition, lo, hi);
  drawText(g, &Inter10, line, W - 4, Y_COND, RIGHT, BLACK, W - 76);
}

void curve(Adafruit_GFX &g, const DashData &d) {
  const int16_t x0 = 6, x1 = W - 6;
  g.drawFastHLine(x0, Y_CURVE_AXIS, x1 - x0, BLACK);
  if (d.curveCount < 2) return;
  float mn = 1e9f, mx = -1e9f;
  for (uint8_t i = 0; i < d.curveCount; i++) {
    if (isnan(d.curve[i])) continue;
    mn = fminf(mn, d.curve[i]);
    mx = fmaxf(mx, d.curve[i]);
  }
  if (mx < mn) return;
  if (mx - mn < 4) {  // flache Kurven nicht aufblasen
    float m = (mx + mn) / 2;
    mn = m - 2;
    mx = m + 2;
  }
  const int16_t top = Y_CURVE_TOP, bottom = Y_CURVE_AXIS - 6;
  auto px = [&](uint8_t i) { return x0 + (x1 - x0) * i / (d.curveCount - 1); };
  auto py = [&](float t) { return bottom - static_cast<int16_t>((t - mn) / (mx - mn) * (bottom - top)); };

  // Nullgradlinie gepunktet, wenn sie im Bereich liegt
  if (mn < 0 && mx > 0) {
    int16_t y0 = py(0);
    for (int16_t x = x0; x < x1; x += 4) g.drawPixel(x, y0, BLACK);
  }
  // Niederschlag als Balken auf der Achse, 1 mm/h = 8 px, höchstens 12
  for (uint8_t i = 0; i < d.curveCount; i++) {
    if (isnan(d.rain[i]) || d.rain[i] < 0.05f) continue;
    int16_t h = static_cast<int16_t>(fminf(12, fmaxf(2, d.rain[i] * 8)));
    g.fillRect(px(i) - 2, Y_CURVE_AXIS - h, 5, h, BLACK);
  }
  // Temperatur zwei Pixel dick
  for (uint8_t i = 1; i < d.curveCount; i++) {
    if (isnan(d.curve[i - 1]) || isnan(d.curve[i])) continue;
    int16_t xa = px(i - 1), ya = py(d.curve[i - 1]), xb = px(i), yb = py(d.curve[i]);
    g.drawLine(xa, ya, xb, yb, BLACK);
    g.drawLine(xa, ya - 1, xb, yb - 1, BLACK);
  }
  drawText(g, &Inter10, "jetzt", x0, Y_CURVE_LABEL);
  drawText(g, &Inter10, "+12 h", W / 2, Y_CURVE_LABEL, CENTER);
  drawText(g, &Inter10, "+24 h", x1, Y_CURVE_LABEL, RIGHT);
}

void forecast(Adafruit_GFX &g, const DashData &d) {
  for (uint8_t i = 0; i < DASH_FORECAST_DAYS; i++) {
    const DashForecast &f = d.forecast[i];
    int16_t cx = 30 + i * 60;
    drawText(g, &InterBold12, f.day, cx, Y_FC_DAY, CENTER);
    if (f.icon < WX_COUNT) {
      drawWeatherIcon(g, f.icon, 32, cx - 16, Y_FC_ICON);
    }
    // Höchstwert fett, Tiefstwert normal daneben
    char hi[8], lo[8];
    dashFmtTemp(hi, sizeof(hi), f.hi, false);
    dashFmtTemp(lo, sizeof(lo), f.lo, false);
    int16_t w1 = textWidth(&InterBold12, hi);
    int16_t w2 = textWidth(&Inter12, lo);
    int16_t x = cx - (w1 + 5 + w2) / 2;
    drawText(g, &InterBold12, hi, x, Y_FC_TEMP);
    drawText(g, &Inter12, lo, x + w1 + 5, Y_FC_TEMP);
  }
}

void tile(Adafruit_GFX &g, int16_t x, int16_t yLabel, int16_t yValue, const char *label,
          const char *value, const char *note) {
  drawText(g, &Inter10, label, x, yLabel);
  drawText(g, &InterBold22, value, x, yValue);
  if (note && *note) drawText(g, &Inter10, note, x + 112, yLabel, RIGHT);
}

void energy(Adafruit_GFX &g, const DashData &d) {
  char grid[32] = "";
  if (!isnan(d.gridW)) {
    char p[16];
    dashFmtPower(p, sizeof(p), d.gridW, 2);
    snprintf(grid, sizeof(grid), "%s %s", d.gridW >= 0 ? "Bezug" : "Einspeisung", p);
  }
  dashBand(g, Y_ENERGY, "ENERGIE", grid);
  char v[16], note[16];
  dashFmtPower(v, sizeof(v), d.pvW);
  tile(g, 4, Y_ROW1_LABEL, Y_ROW1_VALUE, "PV", v, nullptr);
  if (isnan(d.batSoc)) {
    snprintf(v, sizeof(v), "–");
  } else {
    snprintf(v, sizeof(v), "%d %%", static_cast<int>(lroundf(d.batSoc)));
  }
  tile(g, 124, Y_ROW1_LABEL, Y_ROW1_VALUE, "Hausakku", v, nullptr);
  dashFmtPower(v, sizeof(v), d.wpW);
  note[0] = '\0';
  if (!isnan(d.cop) && d.wpW > 50) snprintf(note, sizeof(note), "COP %.1f", d.cop);
  tile(g, 4, Y_ROW2_LABEL, Y_ROW2_VALUE, note[0] ? "WP" : "Wärmepumpe", v, note);
  dashFmtTemp(v, sizeof(v), d.tankT);
  tile(g, 124, Y_ROW2_LABEL, Y_ROW2_VALUE, "Speicher", v, nullptr);
  g.drawFastVLine(W / 2, Y_ENERGY + 16, Y_ROW2_VALUE + 5 - Y_ENERGY - 16, BLACK);
  g.drawFastHLine(0, Y_ROW_SPLIT, W, BLACK);
}

void house(Adafruit_GFX &g, const DashData &d) {
  g.drawFastHLine(0, Y_HOUSE, W, BLACK);
  for (uint8_t i = 0; i < DASH_ROOMS; i++) {
    int16_t cx = 40 + i * 80;
    drawText(g, &Inter10, d.rooms[i].name, cx, Y_ROOM_LABEL, CENTER);
    char buf[12];
    dashFmtTemp(buf, sizeof(buf), d.rooms[i].t);
    drawText(g, &InterBold18, buf, cx, Y_ROOM_VALUE, CENTER);
  }
}

void bottom(Adafruit_GFX &g, const DashData &d) {
  int16_t y = Y_DYN;
  g.drawFastHLine(0, y, W, BLACK);
  if (d.carPlugged) {
    drawText(g, &InterBold12, d.carName, 4, y + 16, LEFT, BLACK, 90);
    drawText(g, &Inter10, d.carState, W - 4, y + 16, RIGHT, BLACK, W - 70);
    const int16_t bx = 4, by = y + 22, bw = 116, bh = 12;
    g.drawRect(bx, by, bw, bh, BLACK);
    if (d.carSoc != DASH_UNKNOWN) {
      g.fillRect(bx + 2, by + 2, (bw - 4) * (d.carSoc > 100 ? 100 : d.carSoc) / 100, bh - 4, BLACK);
    }
    if (d.carTarget != DASH_UNKNOWN && d.carTarget <= 100) {
      int16_t tx = bx + (bw - 1) * d.carTarget / 100;
      g.drawFastVLine(tx, by - 3, bh + 6, BLACK);
      g.drawFastVLine(tx + 1, by - 3, bh + 6, BLACK);
    }
    char buf[24];
    if (d.carSoc == DASH_UNKNOWN) {
      snprintf(buf, sizeof(buf), "– · %u km", d.carRangeKm);
    } else {
      snprintf(buf, sizeof(buf), "%u %% · %u km", d.carSoc, d.carRangeKm);
    }
    drawText(g, &InterBold12, buf, W - 4, by + bh - 1, RIGHT);
    y += 40;
  }
  if (d.openCount > 0) {
    int16_t h = Y_BOTTOM - y - 3;
    g.drawRect(2, y + 3, W - 4, h, BLACK);
    g.drawRect(3, y + 4, W - 6, h - 2, BLACK);
    char head[24];
    snprintf(head, sizeof(head), "%u offen", d.openCount);
    if (h >= 34) {
      drawText(g, &InterBold12, head, 9, y + 19);
      drawText(g, &Inter10, d.openNames, 9, y + 34, LEFT, BLACK, W - 18);
    } else {
      // eine Zeile, senkrecht mittig im Rahmen
      const int16_t base = y + 3 + h / 2 + 5;
      drawText(g, &InterBold12, head, 9, base);
      int16_t hx = 9 + textWidth(&InterBold12, head) + 8;
      drawText(g, &Inter10, d.openNames, hx, base, LEFT, BLACK, W - 9 - hx);
    }
  } else {
    const char *msg = "Fenster und Türen zu";
    int16_t w = textWidth(&Inter12, msg) + 18;
    int16_t yy = d.carPlugged ? y + 16 : (Y_DYN + Y_BOTTOM) / 2 + 5;
    dashCheck(g, W / 2 - w / 2, yy - 10);
    drawText(g, &Inter12, msg, W / 2 - w / 2 + 18, yy);
  }
}

}  // namespace

DashRect dashRegionRect(uint8_t region) {
  return region < REG_COUNT ? REGIONS[region] : DashRect{0, 0};
}

namespace {
void drawView(Adafruit_GFX &g, const void *d) { drawDashboard(g, *static_cast<const DashData *>(d)); }
}  // namespace

View dashboardView(const DashData &d) { return View{drawView, &d, REGIONS, REG_COUNT}; }

void dashRegionHashes(const DashData &d, uint32_t out[REG_COUNT]) {
  uint32_t h[VIEW_MAX_REGIONS];
  viewHashes(dashboardView(d), h);
  for (uint8_t r = 0; r < REG_COUNT; r++) out[r] = h[r];
}

void drawDashboard(Adafruit_GFX &g, const DashData &d) {
  g.fillScreen(WHITE);
  dashHeader(g, d.date, d.stale, d.stamp, d.deviceSoc, 0, d.pageCount);
  weatherNow(g, d);
  curve(g, d);
  forecast(g, d);
  energy(g, d);
  house(g, d);
  bottom(g, d);
}
