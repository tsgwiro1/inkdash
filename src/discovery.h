/*
 * Anmeldung in Home Assistant über MQTT Device Discovery.
 *
 * Eine Nachricht, retained, auf homeassistant/device/<id>/config meldet das
 * Gerät mit allen Entitäten an. Die ID kommt aus der Chip-ID, nicht aus dem
 * Gerätenamen: Ein neuer Name im Portal ändert nur die Anzeige, HA legt kein
 * zweites Gerät an.
 *
 * Gesendet wird nur, wenn sich Firmware oder Name geändert haben, nicht in
 * jeder Wachphase. Übernommen aus FilaHygro.
 */

#pragma once

#include <PubSubClient.h>

// Kennwert von Firmware-Build und Name; ändert er sich, wird neu gemeldet
uint32_t discoveryHash();

// Discovery-Nachricht senden; mqtt muss verbunden sein
bool discoveryPublish(PubSubClient &mqtt, const char *stateTopic);

// Grösse der Nachricht; passt in den Puffer von PubSubClient (net.cpp)
constexpr uint16_t DISCOVERY_BUFFER = 2560;
