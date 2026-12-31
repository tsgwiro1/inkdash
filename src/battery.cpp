#include "battery.h"

#ifndef ARDUINO_ARCH_NRF52
#include "pins.h"
#endif

namespace {

// Ruhespannung einer Li-Ion-Zelle und Ladezustand, absteigend
struct CurvePoint {
  float volt;
  uint8_t percent;
};

constexpr CurvePoint LI_ION_CURVE[] = {
    {4.20f, 100}, {4.10f, 90}, {4.00f, 80}, {3.92f, 70}, {3.87f, 60}, {3.82f, 50},
    {3.79f, 40},  {3.77f, 30}, {3.74f, 20}, {3.68f, 10}, {3.45f, 5},  {3.00f, 0},
};

}  // namespace

#ifndef ARDUINO_ARCH_NRF52
void batteryBegin() {
  pinMode(PIN_M_BAT, OUTPUT);
  digitalWrite(PIN_M_BAT, HIGH);
}

uint16_t batteryRaw() {
  constexpr int SAMPLES = 8;
  uint32_t sum = 0;
  for (int i = 0; i < SAMPLES; i++) {
    sum += analogRead(A0);
  }
  return sum / SAMPLES;
}

void batteryEnd() {
  digitalWrite(PIN_M_BAT, LOW);
}
#else
float batteryReadXiao(float factor) {
  // Teiler des XIAO: BAT+ – 1 MΩ – P0.31 – 510 kΩ – P0.14. P0.14 dauernd
  // tief: liegt es hoch, sieht P0.31 bei vollem Akku mehr als 3.3 V. Der
  // Teiler ist hochohmig, der SAADC braucht 40 µs Erfassungszeit.
  pinMode(VBAT_ENABLE, OUTPUT);
  digitalWrite(VBAT_ENABLE, LOW);
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  analogSampleTime(40);
  constexpr int SAMPLES = 8;
  uint32_t sum = 0;
  for (int i = 0; i < SAMPLES; i++) sum += analogRead(PIN_VBAT);
  const float mv = (sum / float(SAMPLES)) * 3000.0f / 4096.0f;
  return mv * (1510.0f / 510.0f) / 1000.0f * factor;
}
#endif

uint8_t batteryPercent(float volt) {
  if (volt >= LI_ION_CURVE[0].volt) {
    return 100;
  }
  for (size_t i = 1; i < sizeof(LI_ION_CURVE) / sizeof(LI_ION_CURVE[0]); i++) {
    const CurvePoint &hi = LI_ION_CURVE[i - 1];
    const CurvePoint &lo = LI_ION_CURVE[i];
    if (volt >= lo.volt) {
      return lo.percent + (volt - lo.volt) / (hi.volt - lo.volt) * (hi.percent - lo.percent) + 0.5f;
    }
  }
  return 0;
}
