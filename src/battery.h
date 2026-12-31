/*
 * Akkuspannung. ESP-12F: über den zuschaltbaren Teiler an ADC (M_BAT, Q3,
 * 330k/100k), übernommen aus FilaHygro. inkdash 2: über den Teiler des XIAO.
 *
 * Der Teiler wird zu Beginn der Wachphase eingeschaltet und erst nach dem
 * WLAN-Aufbau gelesen, damit sich der ADC-Eingang eingestellt hat.
 */

#pragma once

#include <Arduino.h>

// ESP-12F: Teiler einschalten
void batteryBegin();

// Mittel über mehrere ADC-Werte
uint16_t batteryRaw();

// Teiler ausschalten
void batteryEnd();

// inkdash 2 (XIAO nRF52840): Akkuspannung über den Teiler des XIAO, V
float batteryReadXiao(float factor);

// Ladezustand in Prozent aus der Spannung einer Li-Ion-Zelle
uint8_t batteryPercent(float volt);
