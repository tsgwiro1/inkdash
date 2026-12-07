// Minimaler Ersatz für Arduino.h, damit Adafruit GFX und die Zeichenroutine
// auf dem Rechner laufen (nur für tools/preview.sh).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#define pgm_read_pointer(a) (*(void *const *)(a))
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(s))

typedef bool boolean;
#define radians(d) ((d) * M_PI / 180.0)
#define degrees(r) ((r) * 180.0 / M_PI)
class __FlashStringHelper;

class String {
 public:
  String(const char *s = "") : s_(s) {}
  const char *c_str() const { return s_.c_str(); }
  unsigned int length() const { return s_.size(); }
  char operator[](unsigned int i) const { return s_[i]; }

 private:
  std::string s_;
};

#include "Print.h"
