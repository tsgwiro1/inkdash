#include "xiao_power.h"

#include <Arduino.h>

void flashDeepPowerDown() {
  NRF_QSPI->PSEL.SCK = g_ADigitalPinMap[PIN_QSPI_SCK];
  NRF_QSPI->PSEL.CSN = g_ADigitalPinMap[PIN_QSPI_CS];
  NRF_QSPI->PSEL.IO0 = g_ADigitalPinMap[PIN_QSPI_IO0];
  NRF_QSPI->PSEL.IO1 = g_ADigitalPinMap[PIN_QSPI_IO1];
  NRF_QSPI->PSEL.IO2 = g_ADigitalPinMap[PIN_QSPI_IO2];
  NRF_QSPI->PSEL.IO3 = g_ADigitalPinMap[PIN_QSPI_IO3];
  NRF_QSPI->IFCONFIG0 = 0;
  NRF_QSPI->IFCONFIG1 = (15UL << QSPI_IFCONFIG1_SCKFREQ_Pos) | 1;  // langsam, 2 MHz
  NRF_QSPI->ENABLE = 1;

  NRF_QSPI->EVENTS_READY = 0;
  NRF_QSPI->TASKS_ACTIVATE = 1;
  uint32_t t = millis();
  while (!NRF_QSPI->EVENTS_READY && millis() - t < 50) {}

  // 0xB9 Deep Power-Down, nur der Befehl, IO2/IO3 hoch (WP, HOLD)
  NRF_QSPI->EVENTS_READY = 0;
  NRF_QSPI->CINSTRCONF = (0xB9UL << QSPI_CINSTRCONF_OPCODE_Pos) |
                         (QSPI_CINSTRCONF_LENGTH_1B << QSPI_CINSTRCONF_LENGTH_Pos) |
                         (1UL << QSPI_CINSTRCONF_LIO2_Pos) | (1UL << QSPI_CINSTRCONF_LIO3_Pos);
  t = millis();
  while (!NRF_QSPI->EVENTS_READY && millis() - t < 50) {}

  NRF_QSPI->TASKS_DEACTIVATE = 1;
  *(volatile uint32_t *)0x40029054UL = 1;  // Errata 122: Strom nach Deaktivieren
  NRF_QSPI->ENABLE = 0;

  pinMode(PIN_QSPI_CS, OUTPUT);
  digitalWrite(PIN_QSPI_CS, HIGH);
}
