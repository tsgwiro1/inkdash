/*
 * Belegung inkdash 2: Seeed XIAO nRF52840 auf der umgebauten Platine
 * (hardware/inkdash2-umbau.svg). Das Displaykabel hängt direkt am XIAO, in
 * der Reihenfolge der Adern.
 */

#pragma once

#include <Arduino.h>

constexpr uint8_t PIN_EP_DIN = D0;
constexpr uint8_t PIN_EP_SCK = D1;
constexpr int8_t PIN_EP_CS = D2;
constexpr int8_t PIN_EP_DC = D3;
constexpr int8_t PIN_EP_RST = D4;
constexpr int8_t PIN_EP_BUSY = D5;
constexpr uint8_t PIN_EP_UNUSED_MISO = D9;  // SPI braucht einen, nicht verdrahtet

// Taster gegen GND, interner Pull-up, weckt über SENSE: blättert durch die Seiten
constexpr uint8_t PIN_BUTTON = D8;
