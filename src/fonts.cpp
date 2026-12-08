/*
 * Die Schriften: Daten aus den erzeugten Headern, je einmal im Flash.
 */

#include "fonts_aa.h"

#include "text.h"

#define INK_FONT_DEF(name) const Font name = {&name##_aa};

INK_FONT_LIST(INK_FONT_DEF)
