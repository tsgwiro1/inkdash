/*
 * WLAN und MQTT für eine Wachphase.
 *
 * Eine Sitzung: verbinden, die Nachricht von Home Assistant abholen
 * (retained, inkdash/<name>/screen), den eigenen Zustand senden
 * (inkdash/<name>/state, davor die Discovery, wenn sie fällig ist), trennen.
 */

#pragma once

#include <Arduino.h>

// Platz für die Nachricht von Home Assistant
constexpr size_t MSG_BUFFER = 2048;

// Mit Kanal und BSSID der letzten Verbindung, sonst volle Suche
bool connectWifi();

// Nachricht abholen und Zustand senden. msg bekommt die Nachricht (mit
// abschliessendem '\0'), msgLen ihre Länge, 0 wenn keine kam. Liefert true,
// wenn die MQTT-Verbindung stand.
bool mqttSession(char *msg, size_t &msgLen, const char *statePayload);

// Funk aus, bevor gezeichnet wird
void radioOff();
