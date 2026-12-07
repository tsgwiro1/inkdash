/*
 * Die Schriften: Daten aus den erzeugten Headern, je einmal im Flash.
 */

#include "fonts.h"

#include "text.h"
#ifdef INK_GREY
#include "fonts_aa.h"
#define INK_FONT_DEF(name) const Font name = {&name##_bw, &name##_aa};
#else
#define INK_FONT_DEF(name) const Font name = {&name##_bw};
#endif

INK_FONT_LIST(INK_FONT_DEF)
