#include "portal.h"

#include <WiFiManager.h>

#include "battery.h"
#include "config.h"
#include "log.h"

namespace {

// Danach schliesst das Portal, damit ein vergessenes Gerät den Akku nicht leert
constexpr unsigned long PORTAL_TIMEOUT_S = 300;

// Gerätename: Kleinbuchstaben, Ziffern, '-' und '_', weil er im MQTT-Topic steht
void copyName(char *dst, size_t size, const char *src) {
  size_t i = 0;
  for (; src[i] != '\0' && i < size - 1; i++) {
    const char c = tolower(src[i]);
    dst[i] = isalnum(c) || c == '_' ? c : '-';
  }
  dst[i] = '\0';
}

void copyField(char *dst, size_t size, const char *src) {
  strncpy(dst, src, size - 1);
  dst[size - 1] = '\0';
}

}  // namespace

bool portalRun() {
  batteryBegin();
  delay(500);
  const uint16_t raw = batteryRaw();
  batteryEnd();
  const float volt = raw * config.vbatFactor;

  char info[200];
  snprintf(info, sizeof(info),
           "<p>inkdash %s<br>Akku: %.3f V (ADC %u)<br>"
           "Home Assistant schickt an inkdash/&lt;Gerätename&gt;/screen</p>",
           FW_VERSION, volt, raw);

  char port[6];
  snprintf(port, sizeof(port), "%u", config.mqttPort);

  WiFiManagerParameter pInfo(info);
  WiFiManagerParameter pHost("mqtt_host", "MQTT-Broker", config.mqttHost, sizeof(config.mqttHost) - 1);
  WiFiManagerParameter pPort("mqtt_port", "MQTT-Port", port, 5);
  WiFiManagerParameter pUser("mqtt_user", "MQTT-Benutzer", config.mqttUser, sizeof(config.mqttUser) - 1);
  // Passwort wird nie angezeigt; leer lassen behält das gespeicherte
  WiFiManagerParameter pPass("mqtt_pass", "MQTT-Passwort (leer = unverändert)", "",
                             sizeof(config.mqttPass) - 1, "type='password'");
  WiFiManagerParameter pName("name", "Gerätename (wie im Blueprint)", config.name,
                             sizeof(config.name) - 1);
  WiFiManagerParameter pVolt("vbat", "Akkuspannung laut Multimeter in V (leer = unverändert)", "", 6);

  WiFiManager wm;
  bool saved = false;
  wm.setSaveConfigCallback([&saved]() { saved = true; });
  wm.setBreakAfterConfig(true);  // Felder auch übernehmen, wenn das WLAN nicht verbindet
  wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
  std::vector<const char *> menu = {"wifi", "exit"};
  wm.setMenu(menu);
  wm.addParameter(&pInfo);
  wm.addParameter(&pHost);
  wm.addParameter(&pPort);
  wm.addParameter(&pUser);
  wm.addParameter(&pPass);
  wm.addParameter(&pName);
  wm.addParameter(&pVolt);
#ifndef INK_DEBUG
  wm.setDebugOutput(false);  // TX schaltet sonst den 5-V-Wandler
#endif

  LOGF("Portal offen: WLAN \"%s\", %lu s\n", config.name, PORTAL_TIMEOUT_S);
  wm.startConfigPortal(config.name);

  if (!saved) {
    LOGLN("Portal ohne Speichern geschlossen");
    return false;
  }

  if (WiFi.status() == WL_CONNECTED) {
    copyField(config.ssid, sizeof(config.ssid), WiFi.SSID().c_str());
    copyField(config.pass, sizeof(config.pass), WiFi.psk().c_str());
  }
  copyField(config.mqttHost, sizeof(config.mqttHost), pHost.getValue());
  config.mqttPort = atoi(pPort.getValue()) ?: 1883;
  copyField(config.mqttUser, sizeof(config.mqttUser), pUser.getValue());
  if (pPass.getValue()[0] != '\0') {
    copyField(config.mqttPass, sizeof(config.mqttPass), pPass.getValue());
  }
  if (pName.getValue()[0] != '\0') {
    copyName(config.name, sizeof(config.name), pName.getValue());
  }

  // Kalibrierung: ADC jetzt neu lesen, im selben Moment wie der eben
  // eingetragene Multimeterwert, nicht beim Öffnen des Portals
  const float measured = atof(pVolt.getValue());
  if (measured >= 2.5f && measured <= 4.5f) {
    batteryBegin();
    delay(500);
    const uint16_t rawNow = batteryRaw();
    batteryEnd();
    if (rawNow > 0) {
      config.vbatFactor = measured / rawNow;
      LOGF("Akku kalibriert: %.3f V bei ADC %u\n", measured, rawNow);
    }
  }

  configSaveFlash();
  LOGLN("Einstellungen gespeichert");
  return true;
}
