/*
 * inkdash – Home-Assistant-Dashboard auf ePaper, ESP-12F.
 *
 * Jede Wachphase: WLAN, die Nachricht von Home Assistant abholen (retained),
 * den eigenen Zustand senden, Funk aus, die geänderten Bereiche zeichnen,
 * schlafen. Wie lange, sagt Home Assistant (cfg.sl), innerhalb fester
 * Grenzen.
 *
 * Kommt keine Nachricht, bleibt das Bild stehen. Nach cfg.stale Sekunden
 * ohne neue Nachricht zeigt die Kopfzeile den Stand der Daten.
 *
 * Portal öffnet ohne Einstellungen und wenn nach dem Einschalten innerhalb
 * von PORTAL_WINDOW_MS RESET gedrückt wird (wie FilaHygro).
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>

#include "battery.h"
#include "config.h"
#include "log.h"
#include "message.h"
#include "net.h"
#include "pins.h"
#include "portal.h"
#include "screen.h"

namespace {

// So lange wartet das Gerät nach dem Einschalten auf RESET
constexpr unsigned long PORTAL_WINDOW_MS = 3000;

// Unter dieser Spannung zeichnet das Gerät «Akku laden» und schläft ohne
// Wecker; erst RESET weckt es wieder
constexpr float BATTERY_EMPTY_V = 3.3f;

// rtcState.drawn
constexpr uint8_t DRAWN_NOTHING = 0;
constexpr uint8_t DRAWN_DASHBOARD = 1;
constexpr uint8_t DRAWN_WAITING = 2;  // Meldung «Warte auf Daten»

char msg[MSG_BUFFER];

void sleepNow(uint32_t seconds) {
  // Alter der Daten bei der nächsten Wachphase
  rtcState.sinceNewS += seconds;
  stateSaveRtc();
  batteryEnd();
  LOGF("Schlafen %u s nach %lu ms\n", (unsigned)seconds, millis());
  LOGFLUSH();
  ESP.deepSleep(seconds * 1000000ULL, WAKE_RF_DEFAULT);
}

void sleepForever() {
  stateSaveRtc();
  LOGLN("Schlafen bis RESET");
  LOGFLUSH();
  ESP.deepSleep(0);
}

void openPortal(bool coldStart) {
  screenBegin(coldStart);
  char ap[48];
  snprintf(ap, sizeof(ap), "«%s»", config.name);
  screenMessage("Einrichtung", "Mit dem WLAN verbinden:", ap, "dann 192.168.4.1 öffnen");
  screenEnd();
  rtcState.drawn = DRAWN_NOTHING;
  rtcState.failCount = 0;
  stateSaveRtc();
  if (portalRun()) {
    ESP.restart();
  }
  screenBegin(false);
  screenMessage("Nicht eingerichtet", "Ausschalten und wieder ein,", "dann innert 3 s RESET",
                "öffnet die Einrichtung");
  screenEnd();
  sleepForever();
}

uint32_t clamp(int32_t v, uint32_t lo, uint32_t hi) {
  if (v < (int32_t)lo) return lo;
  if ((uint32_t)v > hi) return hi;
  return v;
}

void cycle(bool coldStart) {
  batteryBegin();  // der ADC-Eingang stellt sich ein, während das WLAN verbindet
  const bool online = connectWifi();
  const uint16_t raw = batteryRaw();
  batteryEnd();
  const float volt = raw * config.vbatFactor;
  rtcState.deviceSoc = batteryPercent(volt);

  size_t len = 0;
  if (online) {
    char state[192];
    snprintf(state, sizeof(state),
             "{\"battery_voltage\":%.3f,\"battery\":%u,\"rssi\":%d,\"interval\":%u,"
             "\"data_age\":%u,\"cal\":%.6f}",
             volt, rtcState.deviceSoc, WiFi.RSSI(), (unsigned)rtcState.sleepS,
             (unsigned)rtcState.sinceNewS, config.vbatFactor);
    mqttSession(msg, len, state);
  }
  radioOff();

  if (volt > 0.5f && volt < BATTERY_EMPTY_V) {
    screenBegin(coldStart);
    screenMessage("Akku laden", nullptr, nullptr, nullptr);
    screenEnd();
    rtcState.drawn = DRAWN_NOTHING;
    sleepForever();
  }

  DashData d;
  MsgCfg cfg;
  uint32_t ts = 0;
  const bool parsed = len > 0 && messageParse(msg, len, d, cfg, ts);
  if (len > 0 && !parsed) {
    LOGF("Nachricht nicht lesbar (Heap %u): %.300s\n", ESP.getFreeHeap(), msg);
  }

  bool full = coldStart || rtcState.drawn != DRAWN_DASHBOARD;
  if (parsed) {
    rtcState.failCount = 0;
    if (ts != rtcState.lastTs) {
      rtcState.lastTs = ts;
      rtcState.sinceNewS = 0;
    }
    if (cfg.sleepS >= 0) rtcState.sleepS = clamp(cfg.sleepS, SLEEP_MIN_S, SLEEP_MAX_S);
    if (cfg.staleS >= 0) rtcState.staleS = clamp(cfg.staleS, STALE_MIN_S, STALE_MAX_S);
    if (cfg.grey >= 0 && cfg.grey != rtcState.grey) {
      rtcState.grey = cfg.grey;
      full = true;  // Wechsel der Darstellung: ganzes Bild neu
    }
    if (cfg.fullDay >= 0 && cfg.fullDay != rtcState.fullDay) {
      rtcState.fullDay = cfg.fullDay;
      full = true;  // einmal am Tag, gegen Geisterbilder
    }
    strncpy(rtcState.date, d.date, sizeof(rtcState.date) - 1);
    strncpy(rtcState.stamp, d.stamp, sizeof(rtcState.stamp) - 1);
  } else if (rtcState.failCount < 255) {
    rtcState.failCount++;
  }

  if (parsed) {
    d.deviceSoc = rtcState.deviceSoc;
    d.stale = rtcState.sinceNewS >= rtcState.staleS;
    screenBegin(coldStart);
    const uint8_t n = screenDraw(d, rtcState.grey, full, rtcState.regionHash);
    LOGF("%u Bereiche neu%s\n", n, full ? " (ganzes Bild)" : "");
    (void)n;
    screenEnd();
    rtcState.drawn = DRAWN_DASHBOARD;
  } else if (rtcState.drawn == DRAWN_DASHBOARD) {
    // Keine Nachricht: nur die Kopfzeile nachführen (veraltet, Akku)
    memset(&d, 0, sizeof(d));
    strncpy(d.date, rtcState.date, sizeof(d.date) - 1);
    strncpy(d.stamp, rtcState.stamp, sizeof(d.stamp) - 1);
    d.deviceSoc = rtcState.deviceSoc;
    d.stale = rtcState.sinceNewS >= rtcState.staleS;
    screenBegin(coldStart);
    screenDraw(d, rtcState.grey, false, rtcState.regionHash, 1 << REG_HEADER);
    screenEnd();
  } else if (rtcState.drawn != DRAWN_WAITING) {
    char topic[64];
    snprintf(topic, sizeof(topic), "inkdash/%s/screen", config.name);
    screenBegin(coldStart);
    screenMessage("Warte auf Daten", online ? "Keine Nachricht auf" : "Keine Verbindung zum WLAN",
                  online ? topic : nullptr, online ? "Automation in HA prüfen" : nullptr);
    screenEnd();
    rtcState.drawn = DRAWN_WAITING;
  }

  sleepNow(rtcState.sleepS);
}

}  // namespace

void setup() {
#ifndef INK_DEBUG
  // TX schaltet in Stellung RUN den 5-V-Wandler: tief halten
  pinMode(PIN_EN5V, OUTPUT);
  digitalWrite(PIN_EN5V, LOW);
#endif
  LOGBEGIN();
  LOGF("\ninkdash %s, Start: %s\n", FW_VERSION, ESP.getResetReason().c_str());

  // Zugangsdaten stehen in der eigenen Konfiguration, nicht im SDK-Speicher
  WiFi.persistent(false);

  const uint32_t reason = ESP.getResetInfoPtr()->reason;
  const bool rtcValid = stateLoadRtc();
  const bool configOk = configLoadFlash();
  const bool coldStart = reason != REASON_DEEP_SLEEP_AWAKE || !rtcValid;

  // RESET während des Fensters nach dem Einschalten öffnet das Portal. Ein
  // RESET im Schlaf ist davon nicht zu unterscheiden, dass GPIO16 das Gerät
  // weckt: Beide ziehen RST, ROM und SDK melden denselben Grund.
  if (rtcState.resetArmed) {
    rtcState.resetArmed = 0;
    openPortal(coldStart);
  }
  if (reason == REASON_DEFAULT_RST) {
    rtcState.resetArmed = 1;
    stateSaveRtc();
    LOGLN("RESET innerhalb von 3 s öffnet das Portal");
    delay(PORTAL_WINDOW_MS);
    rtcState.resetArmed = 0;
    stateSaveRtc();
  }

  if (!configOk || !configComplete()) {
    openPortal(coldStart);
  }

  cycle(coldStart);
}

void loop() {}
