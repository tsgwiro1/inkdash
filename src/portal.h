/*
 * Einrichtungsportal (WiFiManager), übernommen aus FilaHygro.
 *
 * Das Gerät öffnet einen eigenen Zugangspunkt mit seinem Namen. Im Portal
 * werden WLAN, MQTT, Gerätename und die Kalibrierung der Akkuspannung
 * gesetzt. Takt und Anzeige kommen dagegen von Home Assistant (cfg).
 */

#pragma once

// Portal offen, bis gespeichert oder die Zeit abgelaufen ist. Liefert true,
// wenn gespeichert wurde; die Einstellungen liegen dann im Flash.
bool portalRun();
