/*
 * Einstellungen und Zustand des Geräts.
 *
 * Einstellungen (Config): gesetzt im Einrichtungsportal, gespeichert mit
 * Prüfsumme im Flash (EEPROM-Sektor), gelesen bei jedem Wecken. Für eine
 * Kopie im RTC-Speicher reicht der Platz nicht neben dem Zustand.
 *
 * Zustand (RtcState): übersteht den Deep Sleep im RTC-Speicher, nicht das
 * Ausschalten. Darin, was auf dem Display steht, und die Takt-Einstellungen
 * aus der letzten Nachricht von Home Assistant.
 *
 * Aufgebaut wie bei FilaHygro (config.cpp dort), ohne Sensor.
 */

#pragma once

#include <Arduino.h>

#include "dashboard.h"

struct Config {
  char ssid[33];
  char pass[65];
  char mqttHost[65];
  char mqttUser[33];
  char mqttPass[65];
  char name[33];       // Gerätename: MQTT-Client-ID und Teil der Topics
  uint16_t mqttPort;
  float vbatFactor;    // Volt je ADC-Schritt
};

// Takt und Anzeige: Vorgaben und Grenzen für «cfg» aus der Nachricht
constexpr uint32_t SLEEP_DEFAULT_S = 300;
constexpr uint32_t SLEEP_MIN_S = 60;
constexpr uint32_t SLEEP_MAX_S = 10800;   // ESP8266 schläft höchstens gut 3 h
constexpr uint32_t STALE_DEFAULT_S = 1800;
constexpr uint32_t STALE_MIN_S = 600;
constexpr uint32_t STALE_MAX_S = 36000;

struct RtcState {
  uint32_t discoveryHash;        // zuletzt an HA gemeldet, siehe discovery.h
  uint32_t regionHash[REG_COUNT]; // was in jedem Bereich auf dem Display steht
  uint32_t lastTs;               // ts der letzten gezeichneten Nachricht
  uint32_t sinceNewS;            // Sekunden seit einer Nachricht mit neuem ts
  uint32_t sleepS;               // aus cfg.sl, auf die Grenzen gesetzt
  uint32_t staleS;               // aus cfg.stale
  int32_t fullDay;               // cfg.full beim letzten Vollrefresh
  uint8_t grey;                  // cfg.grey; Wechsel heisst ganz neu zeichnen
  uint8_t drawn;                 // Display zeigt ein Dashboard (sonst Meldung)
  uint8_t resetArmed;            // Fenster nach dem Einschalten: RESET öffnet das Portal
  uint8_t failCount;             // Wachphasen in Folge ohne Nachricht
  uint8_t wifiChannel;           // Kanal und BSSID der letzten Verbindung, 0 = keine
  uint8_t wifiBssid[6];
  uint8_t deviceSoc;             // zuletzt gemessener Ladestand, DASH_UNKNOWN
  uint8_t pad;
  // Kopfzeile, um bei fehlender Nachricht «veraltet» zeigen zu können
  char date[16];
  char stamp[6];
};

// Teiler 330k/100k, ADC 1 V bei 1024: Vorgabe bis zur Kalibrierung
constexpr float VBAT_FACTOR_DEFAULT = 4.3f / 1024.0f;

extern Config config;
extern RtcState rtcState;

// Vorgabewerte; Gerätename aus der Chip-ID
void configDefaults();

// Einstellungen aus dem Flash. Liefert false ohne gültige Daten (dann Vorgaben).
bool configLoadFlash();

// Zustand aus dem RTC-Speicher. Liefert false, wenn er ungültig ist (nach
// dem Einschalten); dann gilt ein leerer Zustand.
bool stateLoadRtc();

// Einstellungen ins Flash
void configSaveFlash();

// Zustand in den RTC-Speicher
void stateSaveRtc();

// CRC32 für die Abbilder im Flash und RTC-Speicher
uint32_t checksum(const void *data, size_t len);

// WLAN und MQTT eingetragen
bool configComplete();
