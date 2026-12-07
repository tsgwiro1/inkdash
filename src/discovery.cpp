#include "discovery.h"

#include "config.h"
#include "log.h"

namespace {

// Ohne Nachricht so lange zeigt HA die Werte als nicht verfügbar: länger als
// der längste Schlaf (SLEEP_MAX_S) plus Reserve
constexpr unsigned EXPIRE_AFTER_S = 4 * 3600;

constexpr char DEVICE_MODEL[] = "inkdash";

struct Entity {
  const char *key;        // Feld im JSON des Zustands, zugleich Teil der unique_id
  const char *name;
  const char *devClass;   // nullptr: keine
  const char *unit;       // nullptr: keine
  uint8_t precision;
  bool diagnostic;
  bool measurement;       // state_class measurement: HA führt Statistik
};

constexpr Entity ENTITIES[] = {
    {"battery", "Akku", "battery", "%", 0, false, true},
    {"battery_voltage", "Akkuspannung", "voltage", "V", 2, true, true},
    {"rssi", "WLAN-Signal", "signal_strength", "dBm", 0, true, true},
    {"interval", "Abholintervall", "duration", "s", 0, true, false},
    {"data_age", "Alter der Daten", "duration", "s", 0, true, false},
    {"cal", "Kalibrierfaktor", nullptr, nullptr, 6, true, false},
};

// Unter «Hardware» in den Geräteinfos von HA; die Sensoren stehen in der Diagnose
constexpr char HARDWARE[] = "ESP8266 (ESP-12F)";

// Wie HA Namen zu Entitäts-IDs macht: Kleinbuchstaben und Ziffern, alles
// andere wird zu einem '_', keine doppelten und keine am Ende. separate setzt
// ein '_' vor den angehängten Text.
size_t appendSlug(char *out, size_t len, size_t size, const char *text, bool separate) {
  bool gap = separate;
  for (const char *p = text; *p && len + 2 < size; p++) {
    const char c = tolower(*p);
    if (isalnum(c)) {
      if (gap) {
        out[len++] = '_';
      }
      out[len++] = c;
      gap = false;
    } else {
      gap = gap || out[len - 1] != '.';
    }
  }
  out[len] = '\0';
  return len;
}

void deviceId(char *out, size_t size) {
  snprintf(out, size, "inkdash_%06x", ESP.getChipId());
}

}  // namespace

uint32_t discoveryHash() {
  // Mit Datum und Zeit des Builds: Jede neu geflashte Firmware meldet neu an,
  // auch ohne neue Versionsnummer
  char key[96];
  snprintf(key, sizeof(key), "%s %s %s|%s", FW_VERSION, __DATE__, __TIME__, config.name);
  uint32_t h = 2166136261u;  // FNV-1a
  for (const char *p = key; *p; p++) {
    h = (h ^ (uint8_t)*p) * 16777619u;
  }
  return h;
}

bool discoveryPublish(PubSubClient &mqtt, const char *stateTopic) {
  char id[24];
  deviceId(id, sizeof(id));

  static char payload[DISCOVERY_BUFFER - 128];
  const size_t size = sizeof(payload);
  int len = snprintf(payload, size,
                     "{\"dev\":{\"ids\":[\"%s\"],\"name\":\"%s\",\"mdl\":\"%s\","
                     "\"sw\":\"%s\",\"hw\":\"%s\"},"
                     "\"o\":{\"name\":\"inkdash\",\"sw\":\"%s\","
                     "\"url\":\"https://github.com/tsgwiro1/inkdash\"},"
                     "\"stat_t\":\"%s\",\"cmps\":{",
                     id, config.name, DEVICE_MODEL, FW_VERSION, HARDWARE, FW_VERSION, stateTopic);

  bool first = true;
  for (const Entity &e : ENTITIES) {
    len += snprintf(payload + len, size - len,
                    "%s\"%s\":{\"p\":\"sensor\",\"name\":\"%s\",\"uniq_id\":\"%s_%s\","
                    "\"val_tpl\":\"{{ value_json.%s | default(none) }}\",\"exp_aft\":%u",
                    first ? "" : ",", e.key, e.name, id, e.key, e.key, EXPIRE_AFTER_S);
    first = false;
    // Vorgabe für die Entitäts-ID, sonst setzt HA den Bereich des Geräts davor.
    // Mit «inkdash» davor, falls der Name es nicht schon enthält.
    char entityId[80] = "sensor.inkdash";
    size_t idLen = strlen(entityId);
    if (strncmp(config.name, "inkdash", 7) != 0) {
      idLen = appendSlug(entityId, idLen, sizeof(entityId), config.name, true);
    } else {
      idLen = appendSlug(entityId, strlen("sensor."), sizeof(entityId), config.name, false);
    }
    appendSlug(entityId, idLen, sizeof(entityId), e.name, true);
    len += snprintf(payload + len, size - len, ",\"default_entity_id\":\"%s\"", entityId);
    if (e.devClass) {
      len += snprintf(payload + len, size - len, ",\"dev_cla\":\"%s\"", e.devClass);
    }
    if (e.unit) {
      len += snprintf(payload + len, size - len, ",\"unit_of_meas\":\"%s\"", e.unit);
    }
    if (e.measurement) {
      len += snprintf(payload + len, size - len, ",\"stat_cla\":\"measurement\"");
    }
    if (e.unit || e.precision) {
      len += snprintf(payload + len, size - len, ",\"sug_dsp_prc\":%u", e.precision);
    }
    if (e.diagnostic) {
      len += snprintf(payload + len, size - len, ",\"ent_cat\":\"diagnostic\"");
    }
    len += snprintf(payload + len, size - len, "}");
  }
  len += snprintf(payload + len, size - len, "}}");

  if (len >= (int)size) {
    LOGLN("Discovery: Nachricht zu lang");
    return false;
  }

  char topic[64];
  snprintf(topic, sizeof(topic), "homeassistant/device/%s/config", id);
  const bool ok = mqtt.publish(topic, payload, true);
  LOGF("Discovery %s, %d Byte: %s\n", topic, len, ok ? "gesendet" : "fehlgeschlagen");
  return ok;
}
