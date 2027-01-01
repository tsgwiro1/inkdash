/*
 * Die Nachricht von Home Assistant lesen (Format: docs/datenformat.md).
 *
 * Ohne Bezug zum ESP8266: läuft auch auf dem Rechner (tools/msgtest.sh).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "dashboard.h"
#include "pages.h"

constexpr uint8_t MSG_VERSION = 1;

// Takt und Anzeige aus «cfg»; -1 heisst: nicht in der Nachricht
struct MsgCfg {
  int32_t sleepS;
  int32_t fullDay;
  int32_t staleS;
};

// Liest json (UTF-8, len Byte) nach d und cfg. Der Ladestand des Geräts und
// «veraltet» gehören nicht zur Nachricht: deviceSoc = DASH_UNKNOWN, stale =
// false. Liefert false, wenn das JSON kaputt ist oder die Version nicht passt;
// d und cfg sind dann unbestimmt.
bool messageParse(const char *json, size_t len, DashData &d, MsgCfg &cfg, uint32_t &ts);

// Die weiteren Seiten «p2» und «p3» (nur inkdash 2). has2/has3 sagen, ob sie
// in der Nachricht stehen. Die Kopfzeile (head) füllt der Aufrufer. Liefert
// false, wenn das JSON kaputt ist.
bool messageParsePages(const char *json, size_t len, Page2Data &p2, Page3Data &p3, bool &has2,
                       bool &has3);
