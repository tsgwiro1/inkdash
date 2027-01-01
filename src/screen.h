/*
 * Das ePaper im Betrieb: Dashboard in 4 Graustufen (GxEPD2_4G_4G) zeichnen,
 * nur geänderte Bereiche. Sie bekommen gemeinsam einen Grau-Durchlauf.
 */

#pragma once

#include "dashboard.h"
#include "view.h"

// Display übernehmen. coldStart: Controller ganz zurücksetzen.
void screenBegin(bool coldStart);

// Dashboard zeichnen. full: ganzes Bild; sonst nur Bereiche, deren
// Prüfsumme sich gegenüber lastHash geändert hat. mask (Bit je DashRegion)
// beschränkt das auf einzelne Bereiche, z.B. nur die Kopfzeile, wenn keine
// Nachricht kam. lastHash wird nachgeführt. Liefert die Zahl der neu
// gezeichneten Bereiche (alle im gemeinsamen Teilbild).
uint8_t screenDraw(const DashData &d, bool full, uint32_t lastHash[REG_COUNT],
                   uint8_t mask = 0xFF);

// Eine beliebige Seite (View), sonst wie screenDraw. lastHash hat
// VIEW_MAX_REGIONS Einträge.
uint8_t screenDrawView(const View &v, bool full, uint32_t lastHash[VIEW_MAX_REGIONS],
                       uint8_t mask = 0xFF);

// Ganze Seite mit einer Meldung, z.B. für das Einrichtungsportal
void screenMessage(const char *title, const char *line1, const char *line2, const char *line3);

// Display in den Tiefschlaf
void screenEnd();
