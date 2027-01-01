/*
 * inkdash 2 – Home-Assistant-Dashboard auf ePaper, Seeed XIAO nRF52840.
 *
 * Das Gerät holt nichts ab. Es wirbt alle 2 s über Bluetooth und schläft
 * dazwischen. Home Assistant verbindet sich (auch über ESPHome-Proxys),
 * wenn es etwas zu zeigen gibt, und schreibt die Nachricht. Danach zeichnet
 * das Gerät die geänderten Bereiche. Protokoll: docs/ble.md, Nachricht:
 * docs/datenformat.md.
 *
 * Jede Minute misst es den Akku, schreibt Akkustand und Spannung ins
 * Advertising (BTHome) und prüft, ob die Daten veraltet sind. Unter 3.3 V
 * zeigt es «Akku laden» und schaltet ganz ab, bis RESET.
 *
 * Die Nachricht kann bis zu drei Seiten enthalten (pages.h). Der Taster an
 * D8 blättert; nach PAGE_RETURN_MS ohne Druck steht wieder Seite 1.
 */

#include <Arduino.h>
#include <bluefruit.h>
#include <stdio.h>
#include <string.h>

#include "battery.h"
#include "message.h"
#include "pages.h"
#include "pins_xiao.h"
#include "screen.h"
#include "xiao_power.h"

namespace {

// Abgleich mit Labornetzteil (2026-12-30), ohne USB gemessen
constexpr float VBAT_FACTOR = 1.0176f;
constexpr float BATTERY_EMPTY_V = 3.3f;

constexpr size_t MSG_MAX = 4096;
constexpr uint32_t STALE_DEFAULT_S = 1800;
constexpr uint32_t STALE_MIN_S = 600;
constexpr uint32_t STALE_MAX_S = 36000;
constexpr uint32_t TICK_MS = 60000;      // Akku und «veraltet» prüfen
constexpr uint16_t ADV_INTERVAL = 3200;  // 0.625 ms Einheiten = 2 s
constexpr int8_t TX_POWER_DBM = 8;
constexpr uint32_t PAGE_RETURN_MS = 5 * 60000;  // zurück auf Seite 1

// STATUS.res
constexpr uint8_t RES_OK = 0;
constexpr uint8_t RES_BAD_LENGTH = 1;
constexpr uint8_t RES_BAD_CRC = 2;
constexpr uint8_t RES_NOTHING = 3;
constexpr uint8_t RES_BUSY = 4;

// e3d8xxxx-1252-4dae-9443-0ab78bccdddd, für Bluefruit in umgekehrter Folge
#define INK_UUID(lo, hi) \
  {0xdd, 0xdd, 0xcc, 0x8b, 0xb7, 0x0a, 0x43, 0x94, 0xae, 0x4d, 0x52, 0x12, lo, hi, 0xd8, 0xe3}
const uint8_t UUID_SERVICE[16] = INK_UUID(0x01, 0x00);
const uint8_t UUID_DATA[16] = INK_UUID(0x02, 0x00);
const uint8_t UUID_CTRL[16] = INK_UUID(0x03, 0x00);
const uint8_t UUID_STATUS[16] = INK_UUID(0x04, 0x00);

BLEDfu bledfu;
BLEDis bledis;
BLEService inkService(UUID_SERVICE);
BLECharacteristic dataChr(UUID_DATA);
BLECharacteristic ctrlChr(UUID_CTRL);
BLECharacteristic statusChr(UUID_STATUS);

char deviceName[16];

// Empfang: Stücke landen in rx, COMMIT kopiert die geprüfte Nachricht nach
// msg und weckt die Hauptschleife. Solange sie msg noch nicht übernommen
// hat, wird ein weiteres COMMIT mit «busy» abgewiesen.
uint8_t rx[MSG_MAX];
char msg[MSG_MAX + 1];
char work[MSG_MAX + 1];
volatile size_t msgLen = 0;
volatile bool pending = false;
SemaphoreHandle_t wake;

volatile uint8_t lastRes = RES_NOTHING;
volatile uint8_t lastParse = 0;

// Was auf dem Display steht
bool everDrawn = false;      // seit dem Einschalten schon gezeichnet
bool showsDashboard = false; // eine Seite (nicht eine Meldung)
uint32_t regionHash[VIEW_MAX_REGIONS];
uint32_t lastTs = 0;
uint32_t lastNewMs = 0;      // millis() bei der letzten Nachricht mit neuem ts
uint32_t staleS = STALE_DEFAULT_S;
int32_t fullDay = -1;
bool shownStale = false;
uint8_t shownSoc = DASH_UNKNOWN;

// Die Seiten der letzten Nachricht. pageOrder: welche es gibt, in der
// Reihenfolge des Blätterns (0 = Dashboard, 1 = Räume, 2 = Auto/Heizung).
DashData page1;
Page2Data page2;
Page3Data page3;
uint8_t pageOrder[3] = {0};
uint8_t pageCount = 1;
uint8_t pageIndex = 0;       // Stelle in pageOrder
uint32_t pageSinceMs = 0;

// Taster: über das PORT-Ereignis des GPIO (SENSE), das den Chip ohne
// laufenden Takt weckt. Das attachInterrupt des Cores nähme einen GPIOTE-IN-
// Kanal, der dauernd Strom zieht; eine Abfrage alle 100 ms kostete 3.7 µA.
// Dafür steht unten ein eigener GPIOTE_IRQHandler (der Core hat sonst einen).
volatile bool buttonPressed = false;
volatile TickType_t buttonLastTick = 0;     // letzter gezählter Druck
volatile TickType_t buttonReleaseTick = 0;  // letzte Flanke nach oben
volatile bool drawing = false;              // Display frischt gerade auf
volatile TickType_t drawEndTick = 0;
volatile uint16_t buttonEdges = 0;          // alle Flanken (STATUS «be»)
volatile uint16_t buttonCount = 0;          // gezählte Drücke (STATUS «bp»)
TimerHandle_t buttonConfirm;
constexpr TickType_t BUTTON_DEBOUNCE = pdMS_TO_TICKS(150);
// Ein Druck zählt nur, wenn der Taster vorher so lange offen war. Sonst
// wird ein Prellen beim Loslassen zum zweiten Druck.
constexpr TickType_t BUTTON_RELEASED_MIN = pdMS_TO_TICKS(50);
// ... und wenn er nach so langer Zeit noch gedrückt ist: kurze Störungen,
// etwa vom Display beim Auffrischen, fallen so weg
constexpr uint32_t BUTTON_CONFIRM_MS = 30;
// Während und kurz nach dem Auffrischen zählt kein Druck
constexpr TickType_t BUTTON_AFTER_DRAW = pdMS_TO_TICKS(300);
uint32_t buttonPin = 0;  // nRF-Pinnummer von D8

float volt = 0;
uint8_t soc = DASH_UNKNOWN;

uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) {
    c ^= *p++;
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
  }
  return ~c;
}

uint32_t ageS() {
  return everDrawn ? (millis() - lastNewMs) / 1000 : 0;
}

void updateStatus() {
  char s[160];
  snprintf(s, sizeof(s),
           "{\"fw\":\"%s\",\"mv\":%u,\"soc\":%u,\"res\":%u,\"parse\":%u,\"age\":%lu,\"pg\":%u,\"be\":%u,\"bp\":%u}",
           FW_VERSION, (unsigned)(volt * 1000.0f + 0.5f), soc == DASH_UNKNOWN ? 0 : soc,
           lastRes, lastParse, (unsigned long)ageS(), pageIndex + 1, buttonEdges, buttonCount);
  statusChr.write(s);
}

void onData(uint16_t, BLECharacteristic *, uint8_t *data, uint16_t len) {
  if (len < 2) return;
  const uint16_t off = data[0] | (data[1] << 8);
  const uint16_t n = len - 2;
  if (off + n > MSG_MAX) return;  // COMMIT meldet dann die falsche Länge
  memcpy(rx + off, data + 2, n);
}

// CTRL 0x10: in den Bootloader für ein Update über Bluetooth. Anders als
// der DFU-Dienst merkt sich das Gerät dabei kein Gegenüber: Der Bootloader
// wirbt ungerichtet, so sieht ihn jeder Proxy, nicht nur der, der gerade
// verbunden war.
void enterBootloader() {
  volatile uint8_t *peer = reinterpret_cast<volatile uint8_t *>(0x20007F80UL);
  for (int i = 0; i < 64; i++) peer[i] = 0;  // keine Gegenüber-Daten
  sd_power_gpregret_clr(0, 0xFF);
  // 0xA8 = OTA nach einem Reset. 0xB1 gilt nur für den Sprung ohne Reset:
  // Damit nimmt der Bootloader an, der SoftDevice laufe schon, und wirbt nie.
  sd_power_gpregret_set(0, 0xA8);
  NVIC_SystemReset();
}

volatile bool bootloaderRequested = false;

void onCtrl(uint16_t, BLECharacteristic *, uint8_t *data, uint16_t len) {
  if (len >= 1 && data[0] == 0x10) {
    bootloaderRequested = true;  // nach dem Trennen, in der Hauptschleife
    xSemaphoreGive(wake);
    return;
  }
  if (len < 7 || data[0] != 0x01) return;
  const uint16_t n = data[1] | (data[2] << 8);
  const uint32_t crc = data[3] | (data[4] << 8) | (data[5] << 16) | ((uint32_t)data[6] << 24);
  if (n == 0 || n > MSG_MAX) {
    lastRes = RES_BAD_LENGTH;
  } else if (crc32(rx, n) != crc) {
    lastRes = RES_BAD_CRC;
  } else if (pending) {
    lastRes = RES_BUSY;
  } else {
    memcpy(msg, rx, n);
    msg[n] = '\0';
    msgLen = n;
    pending = true;
    lastRes = RES_OK;
    xSemaphoreGive(wake);
  }
  updateStatus();
}

bool advWaiting = true;  // was zuletzt im Advertising stand

// BTHome v2 im Advertising: HA legt Akku und Spannung als Sensoren an.
// Der Name steht im Advertising selbst, die Proxys hören passiv.
void startAdvertising() {
  const uint16_t mv = static_cast<uint16_t>(volt * 1000.0f + 0.5f);
  advWaiting = !showsDashboard;
  const uint8_t bthome[] = {
      0xD2, 0xFC,  // UUID 0xFCD2
      0x40,        // BTHome v2, unverschlüsselt
      0x01, static_cast<uint8_t>(soc == DASH_UNKNOWN ? 0 : soc),
      0x0C, static_cast<uint8_t>(mv & 0xFF), static_cast<uint8_t>(mv >> 8),
      // «wartet auf Daten» (generic boolean): 1, bis die erste Nachricht
      // gezeichnet ist. Die Integration schickt dann die letzte Nachricht.
      0x0F, static_cast<uint8_t>(advWaiting ? 1 : 0),
  };
  Bluefruit.Advertising.stop();
  Bluefruit.Advertising.clearData();
  Bluefruit.ScanResponse.clearData();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addData(BLE_GAP_AD_TYPE_SERVICE_DATA, bthome, sizeof(bthome));
  Bluefruit.Advertising.addName();
  Bluefruit.ScanResponse.addService(inkService);
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(ADV_INTERVAL, ADV_INTERVAL);
  Bluefruit.Advertising.setFastTimeout(0);
  Bluefruit.Advertising.start(0);
}

// Nach dem Trennen das Advertising nachführen (z.B. «wartet» aus)
void onDisconnect(uint16_t, uint8_t) { xSemaphoreGive(wake); }

void measureBattery() {
  volt = batteryReadXiao(VBAT_FACTOR);
  soc = batteryPercent(volt);
}

void batteryEmpty() {
  Bluefruit.Advertising.stop();
  screenBegin(!everDrawn);
  screenMessage("Akku laden", nullptr, nullptr, nullptr);
  screenEnd();
  delay(100);
  sd_power_system_off();  // weckt nur RESET
}

void drawWaiting() {
  screenBegin(true);
  screenMessage("Warte auf Daten", "Bluetooth:", deviceName, "in HA: Integration inkdash");
  screenEnd();
  showsDashboard = false;
}

uint32_t clampU(int32_t v, uint32_t lo, uint32_t hi) {
  if (v < (int32_t)lo) return lo;
  if ((uint32_t)v > hi) return hi;
  return v;
}

// Kopfzeile aller Seiten: Stand, Akku, veraltet, Seitenpunkte
void applyHead(bool stale) {
  page1.deviceSoc = soc;
  page1.stale = stale;
  page1.pageCount = pageCount;
  const PageHead head{"", soc, stale, 0, pageCount};
  page2.head = head;
  page3.head = head;
  strncpy(page2.head.stamp, page1.stamp, sizeof(page2.head.stamp) - 1);
  strncpy(page3.head.stamp, page1.stamp, sizeof(page3.head.stamp) - 1);
  for (uint8_t i = 0; i < pageCount; i++) {
    if (pageOrder[i] == 1) page2.head.page = i;
    if (pageOrder[i] == 2) page3.head.page = i;
  }
}

View currentView() {
  switch (pageOrder[pageIndex]) {
    case 1: return page2View(page2);
    case 2: return page3View(page3);
    default: return dashboardView(page1);
  }
}

void drawCurrent(bool full, uint8_t mask = 0xFF) {
  drawing = true;
  screenBegin(!everDrawn);
  screenDrawView(currentView(), full, regionHash, mask);
  screenEnd();
  drawEndTick = xTaskGetTickCount();
  drawing = false;
  everDrawn = true;
  showsDashboard = true;
  shownStale = page1.stale;
  shownSoc = soc;
}

void handleMessage() {
  const size_t n = msgLen;
  memcpy(work, msg, n + 1);
  pending = false;

  MsgCfg cfg;
  uint32_t ts = 0;
  bool has2 = false, has3 = false;
  if (!messageParse(work, n, page1, cfg, ts) ||
      !messageParsePages(work, n, page2, page3, has2, has3)) {
    lastParse = 1;
    updateStatus();
    return;
  }
  lastParse = 0;

  if (!everDrawn || ts != lastTs) {
    lastTs = ts;
    lastNewMs = millis();
  }
  if (cfg.staleS >= 0) staleS = clampU(cfg.staleS, STALE_MIN_S, STALE_MAX_S);

  // Welche Seiten es jetzt gibt; die angezeigte bleibt, wenn es sie noch gibt
  const uint8_t shown = pageOrder[pageIndex];
  pageCount = 0;
  pageOrder[pageCount++] = 0;
  if (has2) pageOrder[pageCount++] = 1;
  if (has3) pageOrder[pageCount++] = 2;
  uint8_t idx = 0;
  for (uint8_t i = 0; i < pageCount; i++) {
    if (pageOrder[i] == shown) idx = i;
  }
  bool full = !showsDashboard || idx != pageIndex;
  pageIndex = idx;

  if (cfg.fullDay >= 0 && cfg.fullDay != fullDay) {
    fullDay = cfg.fullDay;
    full = true;  // einmal am Tag, gegen Geisterbilder
  }
  applyHead(false);
  drawCurrent(full);
  updateStatus();
}

// Ohne neue Nachricht nur die Kopfzeile nachführen: veraltet, Akku
void refreshHeader() {
  if (!showsDashboard) return;
  const bool stale = ageS() >= staleS;
  if (stale == shownStale && soc == shownSoc) return;
  applyHead(stale);
  drawCurrent(false, 1);  // Bereich 0 ist auf jeder Seite die Kopfzeile
}

// Taster gedrückt: nächste Seite, ganz neu gezeichnet
void nextPage() {
  if (!showsDashboard || pageCount < 2) return;
  pageIndex = (pageIndex + 1) % pageCount;
  pageSinceMs = millis();
  applyHead(ageS() >= staleS);
  drawCurrent(true);
  updateStatus();
}

// Nach einer Weile ohne Druck wieder das Dashboard
void pageReturn() {
  if (pageIndex == 0 || millis() - pageSinceMs < PAGE_RETURN_MS) return;
  pageIndex = 0;
  applyHead(ageS() >= staleS);
  drawCurrent(true);
  updateStatus();
}

// Auf die nächste Flanke warten: gedrückt (tief), dann losgelassen (hoch)
void buttonArm() {
  const bool down = nrf_gpio_pin_read(buttonPin) == 0;
  nrf_gpio_cfg_sense_set(buttonPin, down ? NRF_GPIO_PIN_SENSE_HIGH : NRF_GPIO_PIN_SENSE_LOW);
}

// 30 ms nach der Flanke: noch gedrückt? Dann zählt der Druck.
void onButtonConfirm(TimerHandle_t) {
  if (nrf_gpio_pin_read(buttonPin) != 0 || drawing) return;
  buttonLastTick = xTaskGetTickCount();
  buttonCount++;
  buttonPressed = true;
  xSemaphoreGive(wake);
}

void buttonBegin() {
  buttonConfirm = xTimerCreate("btn", pdMS_TO_TICKS(BUTTON_CONFIRM_MS), pdFALSE, nullptr,
                               onButtonConfirm);
  buttonPin = g_ADigitalPinMap[PIN_BUTTON];
  nrf_gpio_cfg_input(buttonPin, NRF_GPIO_PIN_PULLUP);
  buttonArm();
  NRF_GPIOTE->EVENTS_PORT = 0;
  NRF_GPIOTE->INTENSET = GPIOTE_INTENSET_PORT_Msk;
  NVIC_ClearPendingIRQ(GPIOTE_IRQn);
  NVIC_SetPriority(GPIOTE_IRQn, 3);
  NVIC_EnableIRQ(GPIOTE_IRQn);
}

}  // namespace

extern "C" void GPIOTE_IRQHandler() {
  if (NRF_GPIOTE->EVENTS_PORT) {
    NRF_GPIOTE->EVENTS_PORT = 0;
    (void)NRF_GPIOTE->EVENTS_PORT;  // Schreiben abwarten, sonst kommt der IRQ gleich wieder
    const bool down = nrf_gpio_pin_read(buttonPin) == 0;
    nrf_gpio_cfg_sense_set(buttonPin, down ? NRF_GPIO_PIN_SENSE_HIGH : NRF_GPIO_PIN_SENSE_LOW);
    NRF_P1->LATCH = NRF_P1->LATCH;  // DETECT zurücksetzen
    NRF_P0->LATCH = NRF_P0->LATCH;
    const TickType_t now = xTaskGetTickCountFromISR();
    buttonEdges++;
    if (!down) {
      buttonReleaseTick = now;
    } else if (!drawing && now - drawEndTick > BUTTON_AFTER_DRAW &&
               now - buttonLastTick > BUTTON_DEBOUNCE &&
               now - buttonReleaseTick > BUTTON_RELEASED_MIN) {
      BaseType_t woken = pdFALSE;
      xTimerStartFromISR(buttonConfirm, &woken);  // Druck erst nachprüfen
      portYIELD_FROM_ISR(woken);
    }
  }
}

void setup() {
  flashDeepPowerDown();
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  analogSampleTime(40);
  analogCalibrateOffset();
  measureBattery();
  if (volt > 0.5f && volt < BATTERY_EMPTY_V) batteryEmpty();

  wake = xSemaphoreCreateBinary();
  buttonBegin();

  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);  // MTU 247
  Bluefruit.begin();
  Bluefruit.setTxPower(TX_POWER_DBM);
  Bluefruit.autoConnLed(false);
  uint8_t mac[6];
  Bluefruit.getAddr(mac);
  snprintf(deviceName, sizeof(deviceName), "inkdash-%02X%02X", mac[1], mac[0]);
  Bluefruit.setName(deviceName);
  Bluefruit.Periph.setDisconnectCallback(onDisconnect);

  bledfu.begin();
  bledis.setManufacturer("inkdash");
  bledis.setModel("inkdash 2");
  bledis.setFirmwareRev(FW_VERSION);
  bledis.begin();

  inkService.begin();
  dataChr.setProperties(CHR_PROPS_WRITE);
  dataChr.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);
  dataChr.setMaxLen(244);
  dataChr.setWriteCallback(onData);
  dataChr.begin();
  ctrlChr.setProperties(CHR_PROPS_WRITE);
  ctrlChr.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);
  ctrlChr.setMaxLen(16);
  ctrlChr.setWriteCallback(onCtrl);
  ctrlChr.begin();
  statusChr.setProperties(CHR_PROPS_READ);
  statusChr.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
  statusChr.setMaxLen(160);
  statusChr.begin();
  updateStatus();

  startAdvertising();
  drawWaiting();
}

void loop() {
  // Schläft, bis eine Nachricht kommt oder die Minute um ist
  xSemaphoreTake(wake, ms2tick(TICK_MS));
  if (bootloaderRequested) {
    delay(300);  // die Antwort auf den Schreibbefehl geht noch hinaus
    // Der Bootloader kann nicht zeichnen: Die Meldung bleibt stehen, bis
    // die neue Firmware läuft. Bleibt sie stehen, ist das Update nicht fertig.
    screenBegin(!everDrawn);
    screenMessage("Firmware-Update", "läuft über Bluetooth", "Fortschritt in Home Assistant",
                  "bleibt das stehen: neu starten");
    screenEnd();
    enterBootloader();
  }
  if (pending) handleMessage();
  if (buttonPressed) {
    buttonPressed = false;
    nextPage();
  }
  pageReturn();

  const uint8_t oldSoc = soc;
  const uint16_t oldMv = static_cast<uint16_t>(volt * 1000.0f + 0.5f);
  measureBattery();
  if (volt > 0.5f && volt < BATTERY_EMPTY_V) batteryEmpty();
  const uint16_t mv = static_cast<uint16_t>(volt * 1000.0f + 0.5f);
  const bool advStale = soc != oldSoc || (mv > oldMv ? mv - oldMv : oldMv - mv) >= 10 ||
                        advWaiting == showsDashboard;
  if (advStale && Bluefruit.connected() == 0) startAdvertising();
  refreshHeader();
  updateStatus();
}
