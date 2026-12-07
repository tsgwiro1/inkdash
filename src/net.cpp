#include "net.h"

#include <ESP8266WiFi.h>
#include <PubSubClient.h>

#include "config.h"
#include "discovery.h"
#include "log.h"

namespace {

// Zeitlimits; danach wird ohne Nachricht geschlafen
constexpr unsigned long WIFI_TIMEOUT_MS = 10000;
constexpr uint16_t MQTT_TIMEOUT_S = 5;

// So lange auf die retained Nachricht warten. Der Broker schickt sie direkt
// nach dem Abonnieren, üblich sind wenige Millisekunden.
constexpr unsigned long MSG_WAIT_MS = 2000;

// Pause nach der Discovery, bis HA den Zustands-Topic abonniert hat
constexpr unsigned long DISCOVERY_SETTLE_MS = 1000;

char *rxBuf = nullptr;
size_t rxLen = 0;
bool rxDone = false;

void onMessage(char *, uint8_t *payload, unsigned int len) {
  if (rxDone || !rxBuf) return;
  const size_t n = len < MSG_BUFFER - 1 ? len : MSG_BUFFER - 1;
  memcpy(rxBuf, payload, n);
  rxBuf[n] = '\0';
  rxLen = n;
  rxDone = true;
}

}  // namespace

// Mit Kanal und BSSID der letzten Verbindung entfällt die Suche nach dem
// Netz. Klappt das nicht, gilt beim nächsten Mal wieder die volle Suche.
bool connectWifi() {
  WiFi.mode(WIFI_STA);
  const bool cached = rtcState.wifiChannel != 0;
  if (cached) {
    WiFi.begin(config.ssid, config.pass, rtcState.wifiChannel, rtcState.wifiBssid, true);
  } else {
    WiFi.begin(config.ssid, config.pass);
  }
  const unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > WIFI_TIMEOUT_MS) {
      LOGLN("WLAN: keine Verbindung");
      rtcState.wifiChannel = 0;
      return false;
    }
    delay(10);
  }
  rtcState.wifiChannel = WiFi.channel();
  memcpy(rtcState.wifiBssid, WiFi.BSSID(), sizeof(rtcState.wifiBssid));
  LOGF("WLAN nach %lu ms%s\n", millis() - start, cached ? " (Kanal gemerkt)" : "");
  return true;
}

bool mqttSession(char *msg, size_t &msgLen, const char *statePayload) {
  msgLen = 0;
  rxBuf = msg;
  rxLen = 0;
  rxDone = false;

  WiFiClient net;
  PubSubClient mqtt(net);
  mqtt.setServer(config.mqttHost, config.mqttPort);
  mqtt.setSocketTimeout(MQTT_TIMEOUT_S);
  // Nachricht von HA und Discovery passen hinein
  mqtt.setBufferSize((MSG_BUFFER > DISCOVERY_BUFFER ? MSG_BUFFER : DISCOVERY_BUFFER) + 128);
  mqtt.setCallback(onMessage);
  const char *user = config.mqttUser[0] ? config.mqttUser : nullptr;
  const char *pass = config.mqttUser[0] ? config.mqttPass : nullptr;
  if (!mqtt.connect(config.name, user, pass)) {
    LOGF("MQTT: keine Verbindung (%d)\n", mqtt.state());
    return false;
  }

  char topic[64];
  snprintf(topic, sizeof(topic), "inkdash/%s/screen", config.name);
  mqtt.subscribe(topic);
  const unsigned long start = millis();
  while (!rxDone && millis() - start < MSG_WAIT_MS && mqtt.connected()) {
    mqtt.loop();
    delay(5);
  }
  msgLen = rxLen;
  LOGF("%s: %u Byte nach %lu ms\n", topic, (unsigned)msgLen, millis() - start);

  snprintf(topic, sizeof(topic), "inkdash/%s/state", config.name);
  // Anmeldung in HA nur nach Wechsel von Firmware oder Name. Im
  // RTC-Speicher: Nach dem Einschalten wird einmal neu gemeldet.
  const uint32_t hash = discoveryHash();
  if (rtcState.discoveryHash != hash && discoveryPublish(mqtt, topic)) {
    rtcState.discoveryHash = hash;
    delay(DISCOVERY_SETTLE_MS);
  }
  mqtt.publish(topic, statePayload);
  LOGF("%s %s\n", topic, statePayload);

  mqtt.disconnect();
  net.stop();
  rxBuf = nullptr;
  return true;
}

void radioOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();
  delay(1);
}
