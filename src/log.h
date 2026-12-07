/*
 * Serielle Ausgabe nur mit -D INK_DEBUG.
 *
 * In Stellung RUN von SW3 hängt TX am Freigabeeingang des 5-V-Wandlers:
 * Jede Ausgabe schaltet ihn ein. Zum Mitlesen SW3 auf PROG und mit
 *   PLATFORMIO_BUILD_FLAGS=-DINK_DEBUG pio run -t upload
 * flashen.
 */

#pragma once

#include <Arduino.h>

#ifdef INK_DEBUG
#define LOGBEGIN() Serial.begin(115200)
#define LOGLN(s) Serial.println(s)
#define LOGF(...) Serial.printf(__VA_ARGS__)
#define LOGFLUSH() Serial.flush()
#else
#define LOGBEGIN() \
  do {             \
  } while (0)
#define LOGLN(s) \
  do {           \
  } while (0)
#define LOGF(...) \
  do {            \
  } while (0)
#define LOGFLUSH() \
  do {             \
  } while (0)
#endif
