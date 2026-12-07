/*
 * Akkuspannung über den zuschaltbaren Teiler an ADC (M_BAT, Q3,
 * 330k/100k). Übernommen aus FilaHygro.
 *
 * Der Teiler wird zu Beginn der Wachphase eingeschaltet und erst nach dem
 * WLAN-Aufbau gelesen, damit sich der ADC-Eingang eingestellt hat.
 */

#pragma once

#include <Arduino.h>

// Teiler einschalten
void batteryBegin();

// Mittel über mehrere ADC-Werte
uint16_t batteryRaw();

// Teiler ausschalten
void batteryEnd();

// Ladezustand in Prozent aus der Spannung einer Li-Ion-Zelle
uint8_t batteryPercent(float volt);
