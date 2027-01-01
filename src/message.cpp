#include "message.h"

#include <ArduinoJson.h>
#include <math.h>
#include <string.h>

#include "weather_icons.h"

namespace {

float num(JsonVariantConst v) {
  return v.is<float>() ? v.as<float>() : NAN;
}

uint8_t pct(JsonVariantConst v) {
  if (!v.is<float>()) return DASH_UNKNOWN;
  const float f = v.as<float>();
  if (f < 0) return 0;
  if (f > 100) return 100;
  return static_cast<uint8_t>(lroundf(f));
}

void copy(char *dst, size_t size, JsonVariantConst v) {
  const char *s = v.is<const char *>() ? v.as<const char *>() : "";
  strncpy(dst, s, size - 1);
  dst[size - 1] = '\0';
}

uint8_t icon(JsonVariantConst v) {
  const char *s = v.is<const char *>() ? v.as<const char *>() : "";
  for (uint8_t i = 0; i < WX_COUNT; i++) {
    if (strcmp(s, WEATHER_STATES[i]) == 0) return i;
  }
  return WX_COUNT;  // unbekannt: kein Symbol
}

}  // namespace

bool messageParse(const char *json, size_t len, DashData &d, MsgCfg &cfg, uint32_t &ts) {
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return false;
  // Doppelt verpackt (JSON-Text als String): einmal auspacken
  if (doc.is<const char *>()) {
    JsonDocument inner;
    if (deserializeJson(inner, doc.as<const char *>())) return false;
    doc = inner;
  }
  if (doc["v"] != MSG_VERSION) return false;

  memset(&d, 0, sizeof(d));
  d.deviceSoc = DASH_UNKNOWN;
  ts = doc["ts"] | 0u;
  copy(d.date, sizeof(d.date), doc["date"]);
  copy(d.stamp, sizeof(d.stamp), doc["hm"]);

  JsonObjectConst w = doc["w"];
  d.icon = icon(w["i"]);
  copy(d.condition, sizeof(d.condition), w["c"]);
  d.tOut = num(w["t"]);
  d.tHi = num(w["hi"]);
  d.tLo = num(w["lo"]);
  JsonArrayConst h = w["h"];
  JsonArrayConst r = w["r"];
  d.curveCount = 0;
  for (JsonVariantConst v : h) {
    if (d.curveCount >= DASH_CURVE_POINTS) break;
    d.curve[d.curveCount] = num(v);
    d.rain[d.curveCount] = num(r[d.curveCount]);
    d.curveCount++;
  }

  uint8_t i = 0;
  for (JsonArrayConst f : doc["f"].as<JsonArrayConst>()) {
    if (i >= DASH_FORECAST_DAYS) break;
    copy(d.forecast[i].day, sizeof(d.forecast[i].day), f[0]);
    d.forecast[i].icon = icon(f[1]);
    d.forecast[i].hi = num(f[2]);
    d.forecast[i].lo = num(f[3]);
    i++;
  }
  for (; i < DASH_FORECAST_DAYS; i++) {
    d.forecast[i].icon = WX_COUNT;
    d.forecast[i].hi = d.forecast[i].lo = NAN;
  }

  JsonObjectConst e = doc["e"];
  d.pvW = num(e["pv"]);
  d.gridW = num(e["grid"]);
  d.batSoc = num(e["bat"]);
  d.wpW = num(e["wp"]);
  d.cop = num(e["cop"]);
  d.tankT = num(e["tank"]);

  i = 0;
  for (JsonArrayConst rm : doc["rm"].as<JsonArrayConst>()) {
    if (i >= DASH_ROOMS) break;
    copy(d.rooms[i].name, sizeof(d.rooms[i].name), rm[0]);
    d.rooms[i].t = num(rm[1]);
    i++;
  }
  for (; i < DASH_ROOMS; i++) d.rooms[i].t = NAN;

  JsonObjectConst car = doc["car"];
  d.carPlugged = !car.isNull();
  if (d.carPlugged) {
    copy(d.carName, sizeof(d.carName), car["n"]);
    copy(d.carState, sizeof(d.carState), car["s"]);
    d.carSoc = pct(car["soc"]);
    d.carTarget = pct(car["tg"]);
    d.carRangeKm = car["km"].is<float>() ? static_cast<uint16_t>(lroundf(car["km"].as<float>())) : 0;
  }

  // Offene Fenster und Türen, mit « · » verbunden
  d.openCount = 0;
  size_t n = 0;
  for (JsonVariantConst o : doc["o"].as<JsonArrayConst>()) {
    const char *name = o.is<const char *>() ? o.as<const char *>() : "?";
    const char *sep = d.openCount ? " · " : "";
    const size_t need = strlen(sep) + strlen(name);
    if (n + need < sizeof(d.openNames)) {
      strcpy(d.openNames + n, sep);
      strcat(d.openNames + n, name);
      n += need;
    }
    if (d.openCount < 255) d.openCount++;
  }

  JsonObjectConst c = doc["cfg"];
  cfg.sleepS = c["sl"].is<int32_t>() ? c["sl"].as<int32_t>() : -1;
  cfg.fullDay = c["full"].is<int32_t>() ? c["full"].as<int32_t>() : -1;
  cfg.staleS = c["stale"].is<int32_t>() ? c["stale"].as<int32_t>() : -1;
  return true;
}

namespace {

// [ist, soll] oder eine Zahl
void pair(JsonVariantConst v, float &is, float &set) {
  if (v.is<JsonArrayConst>()) {
    is = num(v[0]);
    set = num(v[1]);
  } else {
    is = num(v);
    set = NAN;
  }
}

bool flag(JsonVariantConst v) {
  return v.is<bool>() ? v.as<bool>() : (v.is<float>() && v.as<float>() != 0);
}

}  // namespace

bool messageParsePages(const char *json, size_t len, Page2Data &p2, Page3Data &p3, bool &has2,
                       bool &has3) {
  JsonDocument doc;
  if (deserializeJson(doc, json, len)) return false;
  if (doc.is<const char *>()) {
    JsonDocument inner;
    if (deserializeJson(inner, doc.as<const char *>())) return false;
    doc = inner;
  }

  memset(&p2, 0, sizeof(p2));
  JsonObjectConst a = doc["p2"];
  has2 = !a.isNull();
  for (JsonArrayConst r : a["r"].as<JsonArrayConst>()) {
    if (p2.roomCount >= PAGE_ROOMS) break;
    PageRoom &x = p2.rooms[p2.roomCount++];
    copy(x.name, sizeof(x.name), r[0]);
    x.t = num(r[1]);
    x.h = num(r[2]);
  }
  for (JsonArrayConst o : a["o"].as<JsonArrayConst>()) {
    if (p2.openingCount >= PAGE_OPENINGS) break;
    PageOpening &x = p2.openings[p2.openingCount++];
    copy(x.name, sizeof(x.name), o[0]);
    x.open = o[1].is<float>() || o[1].is<bool>() ? (flag(o[1]) ? 1 : 0) : -1;
  }

  memset(&p3, 0, sizeof(p3));
  JsonObjectConst b = doc["p3"];
  has3 = !b.isNull();
  JsonObjectConst car = b["car"];
  p3.carKnown = !car.isNull();
  copy(p3.carName, sizeof(p3.carName), car["n"]);
  p3.carPlugged = flag(car["pl"]);
  p3.carCharging = flag(car["ch"]);
  p3.carSoc = pct(car["soc"]);
  p3.carTarget = pct(car["tg"]);
  p3.carRangeKm = num(car["km"]);
  p3.carKw = num(car["kw"]);
  copy(p3.carPlan, sizeof(p3.carPlan), car["pt"]);

  JsonObjectConst h = b["h"];
  copy(p3.hpState, sizeof(p3.hpState), h["s"]);
  p3.hpElW = num(h["el"]);
  p3.hpHeatW = num(h["th"]);
  p3.hpCop = num(h["cop"]);
  float set;  // «ww» darf auch [ist, soll] sein, gezeigt wird nur ist
  pair(h["ww"], p3.dhw, set);
  p3.tOut = num(h["ta"]);
  p3.tMean = num(h["tm"]);
  for (JsonVariantConst v : h["sp"].as<JsonArrayConst>()) {
    if (p3.storageCount >= PAGE_STORAGE) break;
    p3.storage[p3.storageCount++] = num(v);
  }
  for (JsonVariantConst v : h["m"].as<JsonArrayConst>()) {
    if (p3.noteCount >= PAGE_NOTES) break;
    copy(p3.notes[p3.noteCount++], sizeof(p3.notes[0]), v);
  }
  return true;
}
