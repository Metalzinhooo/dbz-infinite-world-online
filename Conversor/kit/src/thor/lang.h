/* The languages of the port's own words (the settings, the ONLINE menus, the shop, the profile). The key is the English
   text; what comes back is Latin-1. A text without a translation stays in English. */
#ifndef LANG_H
#define LANG_H
enum { LANG_EN, LANG_PT, LANG_ES, LANG_FR, LANG_DE, LANG_IT, LANG_N };
extern volatile int g_lang;
extern const char *const k_lang_name[LANG_N];      /* each in itself, Latin-1 */
extern const char *const k_lang_code[LANG_N];
const char *tr(const char *en);
int lang_of(const char *code);                      /* "pt-BR" -> LANG_PT; unknown: English */
#endif
