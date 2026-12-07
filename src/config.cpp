#include "config.h"

#include <EEPROM.h>

Config config;
RtcState rtcState;

namespace {

// Ändert sich das Layout, ändert sich die Kennung; ein altes Abbild gilt
// dann als ungültig und das Portal öffnet.
constexpr uint32_t MAGIC_FLASH = 0x494B0001;  // "IK" + Layout 1
constexpr uint32_t MAGIC_RTC = 0x494B5201;    // "IKR" + Layout 1

struct FlashImage {
  uint32_t magic;
  Config config;
  uint32_t crc;
};

struct RtcImage {
  uint32_t magic;
  RtcState state;
  uint32_t crc;
};

// Die ersten 128 Byte des RTC-Benutzerspeichers nutzt der Bootloader für OTA
constexpr uint32_t RTC_OFFSET = 32;  // in 4-Byte-Worten

static_assert(RTC_OFFSET * 4 + sizeof(RtcImage) <= 512, "RTC-Speicher hat 512 Byte");
static_assert(sizeof(RtcImage) % 4 == 0, "RTC-Speicher wird in 4-Byte-Worten geschrieben");

void stateDefaults() {
  memset(&rtcState, 0, sizeof(rtcState));
  rtcState.sleepS = SLEEP_DEFAULT_S;
  rtcState.staleS = STALE_DEFAULT_S;
  rtcState.grey = 1;
  rtcState.deviceSoc = DASH_UNKNOWN;
  rtcState.fullDay = -1;
}

}  // namespace

uint32_t checksum(const void *data, size_t len) {
  const uint8_t *p = static_cast<const uint8_t *>(data);
  uint32_t crc = 0xFFFFFFFF;
  while (len--) {
    crc ^= *p++;
    for (int i = 0; i < 8; i++) {
      crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
    }
  }
  return ~crc;
}

void configDefaults() {
  memset(&config, 0, sizeof(config));
  snprintf(config.name, sizeof(config.name), "inkdash-%06x", ESP.getChipId());
  config.mqttPort = 1883;
  config.vbatFactor = VBAT_FACTOR_DEFAULT;
}

bool configLoadFlash() {
  configDefaults();
  FlashImage img;
  EEPROM.begin(sizeof(img));
  EEPROM.get(0, img);
  EEPROM.end();
  if (img.magic != MAGIC_FLASH || img.crc != checksum(&img, offsetof(FlashImage, crc))) {
    return false;
  }
  config = img.config;
  return true;
}

void configSaveFlash() {
  FlashImage img;
  memset(&img, 0, sizeof(img));
  img.magic = MAGIC_FLASH;
  img.config = config;
  img.crc = checksum(&img, offsetof(FlashImage, crc));
  EEPROM.begin(sizeof(img));
  EEPROM.put(0, img);
  EEPROM.commit();
  EEPROM.end();
}

bool stateLoadRtc() {
  RtcImage img;
  if (ESP.rtcUserMemoryRead(RTC_OFFSET, reinterpret_cast<uint32_t *>(&img), sizeof(img)) &&
      img.magic == MAGIC_RTC && img.crc == checksum(&img, offsetof(RtcImage, crc))) {
    rtcState = img.state;
    return true;
  }
  stateDefaults();
  return false;
}

void stateSaveRtc() {
  RtcImage img;
  memset(&img, 0, sizeof(img));
  img.magic = MAGIC_RTC;
  img.state = rtcState;
  img.crc = checksum(&img, offsetof(RtcImage, crc));
  ESP.rtcUserMemoryWrite(RTC_OFFSET, reinterpret_cast<uint32_t *>(&img), sizeof(img));
}

bool configComplete() {
  return config.ssid[0] != '\0' && config.mqttHost[0] != '\0';
}
