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
  cfg.grey = c["grey"].is<bool>() ? (c["grey"].as<bool>() ? 1 : 0) : -1;
  return true;
}
