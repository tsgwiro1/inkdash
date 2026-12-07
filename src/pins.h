/*
 * Belegung der Platine «Room Meter Plus» Rev 1.0 im Einsatz als Display.
 *
 * Abweichend vom Schema liegt DC des Displays an GPIO4 (Draht auf der
 * Unterseite, sonst SDA). Mit dem Displaytest bestätigt.
 */

#pragma once

#include <Arduino.h>

// ePaper an J1 (SPI, Hardware-SPI: MOSI GPIO13, SCK GPIO14)
constexpr int8_t PIN_EP_CS = 2;
constexpr int8_t PIN_EP_DC = 4;
constexpr int8_t PIN_EP_RST = 0;   // zugleich PROG-Taste SW2
constexpr int8_t PIN_EP_BUSY = 10; // SD3, frei im Flash-Modus DIO

// Schaltet über Q3 den Spannungsteiler der Akkumessung ein (aktiv HIGH)
constexpr uint8_t PIN_M_BAT = 15;

// TX: In Stellung RUN von SW3 schaltet dieser Pin den 5-V-Wandler (EN5V).
// Im Betrieb tief halten, keine serielle Ausgabe.
constexpr uint8_t PIN_EN5V = 1;
