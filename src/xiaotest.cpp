/*
 * inkdash 2 – Testfirmware für den Seeed XIAO nRF52840 auf der umgebauten
 * Platine (hardware/inkdash2-umbau.svg).
 *
 * Prüft drei Dinge:
 *   1. Display: zeichnet das Beispielbild (gleicher Zeichencode wie das
 *      ESP-Gerät), in der Zeile der offenen Fenster stehen Testangaben.
 *   2. Funk: sendet als «inkdash-test» etwa einmal pro Sekunde. Die
 *      Signalstärke zeigt HA am BTHome-Gerät und unter Bluetooth →
 *      Advertisement-Monitor, je Proxy.
 *   3. Update über BLE: der DFU-Dienst ist eingebaut, ein Update geht mit
 *      der App nRF Connect bzw. nRF Device Firmware Update vom Handy.
 *
 * Akkustand und Spannung gehen alle 30 s als BTHome-Werte ins Advertising
 * (HA erkennt das Gerät von selbst) und in den Batterie-Dienst. Über USB
 * gibt die Firmware ihre BLE-Adresse und die Akkuspannung aus.
 */

#include <Arduino.h>
#include <SPI.h>
#include <bluefruit.h>
#include <GxEPD2_4G_4G.h>
#include <stdio.h>

#include "dashboard.h"
#include "demo.h"

namespace {

// Displaykabel direkt am XIAO, Reihenfolge wie im Kabel
constexpr uint8_t PIN_EP_DIN = D0;
constexpr uint8_t PIN_EP_SCK = D1;
constexpr int8_t PIN_EP_CS = D2;
constexpr int8_t PIN_EP_DC = D3;
constexpr int8_t PIN_EP_RST = D4;
constexpr int8_t PIN_EP_BUSY = D5;
constexpr uint8_t PIN_SPI_UNUSED_MISO = D9;  // nicht verdrahtet

// Eigene SPI-Instanz auf D0/D1 statt der Vorgabe D8/D10
SPIClass epdSpi(NRF_SPIM2, PIN_SPI_UNUSED_MISO, PIN_EP_SCK, PIN_EP_DIN);

GxEPD2_4G_4G<GxEPD2_371, GxEPD2_371::HEIGHT> display(
    GxEPD2_371(PIN_EP_CS, PIN_EP_DC, PIN_EP_RST, PIN_EP_BUSY));

BLEDfu bledfu;
BLEDis bledis;
BLEBas blebas;

// Abgleich mit Labornetzteil 30.12., ohne USB: 3.596 V → 3.535 V gelesen,
// 4.166 V → 4.093 V, also ein Faktor (Toleranz Referenz und Teiler).
// Mit USB am XIAO liest er rund 12 mV höher.
constexpr float VBAT_FACTOR = 1.0176f;

// Akkumessung des XIAO: BAT+ – 1 MΩ – P0.31 – 510 kΩ – P0.14.
// P0.14 dauernd tief halten: liegt es hoch, sieht P0.31 bei vollem Akku
// mehr als 3.3 V. Kostet rund 3 µA durch den Teiler.
float readBattery() {
  pinMode(VBAT_ENABLE, OUTPUT);
  digitalWrite(VBAT_ENABLE, LOW);
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  // Der Teiler ist hochohmig (Quelle rund 340 kΩ): 40 µs Erfassungszeit,
  // mit der Vorgabe 3 µs misst der SAADC deutlich zu tief.
  analogSampleTime(40);
  delay(1);
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(PIN_VBAT);
  const float mv = (sum / 8.0f) * 3000.0f / 4096.0f;
  return mv * (1510.0f / 510.0f) / 1000.0f * VBAT_FACTOR;
}

// Der QSPI-Flash des XIAO (P25Q16H, unbenutzt) zieht im Standby gut 10 µA.
// Befehl 0xB9 schickt ihn in den Tiefschlaf (Deep Power-Down, < 1 µA); er
// bleibt dort bis zum Befehl 0xAB oder bis die Spannung weg ist.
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

  NRF_QSPI->EVENTS_READY = 0;
  NRF_QSPI->CINSTRCONF = (0xB9UL << QSPI_CINSTRCONF_OPCODE_Pos) |
                         (QSPI_CINSTRCONF_LENGTH_1B << QSPI_CINSTRCONF_LENGTH_Pos) |
                         (1UL << QSPI_CINSTRCONF_LIO2_Pos) | (1UL << QSPI_CINSTRCONF_LIO3_Pos);
  t = millis();
  while (!NRF_QSPI->EVENTS_READY && millis() - t < 50) {}

  NRF_QSPI->TASKS_DEACTIVATE = 1;
  *(volatile uint32_t *)0x40029054UL = 1;  // Errata 122: Strom nach Deaktivieren
  NRF_QSPI->ENABLE = 0;

  // CS hoch halten, die übrigen Leitungen nicht treiben
  pinMode(PIN_QSPI_CS, OUTPUT);
  digitalWrite(PIN_QSPI_CS, HIGH);
}

uint8_t socFromVoltage(float v) {
  // grob linear 3.3 V → 0 %, 4.15 V → 100 %, reicht für den Test
  float p = (v - 3.3f) / (4.15f - 3.3f) * 100.0f;
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return static_cast<uint8_t>(p + 0.5f);
}

void drawTestScreen(float vbat) {
  DashData d;
  demoWinter(d);
  snprintf(d.openNames, sizeof(d.openNames), "inkdash 2 Test %s · Akku %.2f V · BLE",
           FW_VERSION, vbat);

  display.init(0, true, 10, false, epdSpi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  display.setRotation(0);
  display.setFullWindow();
  display.firstPage();
  do {
    drawDashboard(display, d);
  } while (display.nextPage());
  display.hibernate();

  // CS und RST im Schlaf aktiv hoch, damit das Display nichts sieht
  pinMode(PIN_EP_CS, OUTPUT);
  digitalWrite(PIN_EP_CS, HIGH);
  pinMode(PIN_EP_RST, OUTPUT);
  digitalWrite(PIN_EP_RST, HIGH);
}

// BTHome v2 (Dienstdaten 0xFCD2): HA erkennt das Gerät von selbst und legt
// Sensoren an, auch einen für die Signalstärke. Der Name steht im
// Advertising selbst, nicht in der Scan-Antwort: die Proxys hören passiv.
void startAdvertising(float vbat) {
  const uint16_t mv = static_cast<uint16_t>(vbat * 1000.0f + 0.5f);
  const uint8_t bthome[] = {
      0xD2, 0xFC,                  // UUID 0xFCD2, little endian
      0x40,                        // BTHome v2, unverschlüsselt
      0x01, socFromVoltage(vbat),  // Akku %
      0x0C, static_cast<uint8_t>(mv & 0xFF), static_cast<uint8_t>(mv >> 8),  // Spannung mV
  };
  Bluefruit.Advertising.stop();
  Bluefruit.Advertising.clearData();
  Bluefruit.ScanResponse.clearData();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addData(BLE_GAP_AD_TYPE_SERVICE_DATA, bthome, sizeof(bthome));
  Bluefruit.Advertising.addName();
  Bluefruit.ScanResponse.addTxPower();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(1600, 1600);  // 0.625 ms Einheiten = 1 s
  Bluefruit.Advertising.setFastTimeout(0);
  Bluefruit.Advertising.start(0);
}

void printAddress() {
  uint8_t mac[6];
  Bluefruit.getAddr(mac);
  Serial.printf("inkdash-test %s  BLE %02X:%02X:%02X:%02X:%02X:%02X\n", FW_VERSION,
                mac[5], mac[4], mac[3], mac[2], mac[1], mac[0]);
}

}  // namespace

void setup() {
  // Rote LED kurz an: Firmware läuft
  pinMode(LED_RED, OUTPUT);
  digitalWrite(LED_RED, LOW);

  flashDeepPowerDown();
  Serial.begin(115200);
  // Nullpunkt des SAADC einmal abgleichen (empfohlen nach dem Start)
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  analogSampleTime(40);
  analogCalibrateOffset();
  const float vbat = readBattery();

  Bluefruit.begin();
  Bluefruit.setTxPower(8);  // Höchstwert des nRF52840, zum Vergleich mit 0 dBm
  Bluefruit.setName("inkdash-test");
  Bluefruit.autoConnLed(false);

  bledfu.begin();
  bledis.setManufacturer("inkdash");
  bledis.setModel("inkdash 2 Test");
  bledis.setFirmwareRev(FW_VERSION);
  bledis.begin();
  blebas.begin();
  blebas.write(socFromVoltage(vbat));

  startAdvertising(vbat);

  printAddress();
  drawTestScreen(vbat);
  digitalWrite(LED_RED, HIGH);

#ifdef XIAOTEST_SYSTEM_OFF
  // Strommessung: nach dem Bild ganz abschalten (System OFF, ~2 µA).
  // Was das Netzteil danach noch zeigt, zieht der Rest der Schaltung.
  // Aufwecken nur mit RESET.
  delay(2000);
  Bluefruit.Advertising.stop();
  sd_power_system_off();
#endif
}

void loop() {
  // delay() legt den nRF52 schlafen (FreeRTOS tickless), BLE läuft weiter
  delay(30000);
  const float vbat = readBattery();
  blebas.write(socFromVoltage(vbat));
  startAdvertising(vbat);
  printAddress();
  Serial.printf("Akku %.3f V\n", vbat);
}
