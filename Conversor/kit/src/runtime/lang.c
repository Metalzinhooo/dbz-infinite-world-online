/* thor/lang.h. The table (lang_table.h) is UTF-8, one line a text; it is made Latin-1 and indexed the first time. */
#include "lang.h"
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

volatile int g_lang;
const char *const k_lang_name[LANG_N] = {"English", "Portugu\xEAs", "Espa\xF1ol", "Fran\xE7" "ais", "Deutsch", "Italiano"};
const char *const k_lang_code[LANG_N] = {"en", "pt", "es", "fr", "de", "it"};

static const char *const k_text[][LANG_N] = {
#include "lang_table.h"
};
enum { N_TEXT = sizeof k_text / sizeof *k_text, HASH = 2048 };
static char *s_text[N_TEXT][LANG_N];
static int16_t s_at[HASH];
static pthread_once_t s_once = PTHREAD_ONCE_INIT;

static unsigned hash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return (h ^ h >> 15) % HASH; }
static char *latin1(const char *s) {
    char *o = malloc(2 * strlen(s) + 1), *p = o;
    if (!o) return NULL;
    for (const uint8_t *q = (const uint8_t *)s; *q; q++) {
        if (*q < 128) *p++ = (char)*q;
        else if ((*q == 0xc2 || *q == 0xc3) && q[1]) {
            uint8_t c = (uint8_t)((*q & 3) << 6 | (q[1] & 63));
            q++;
            if (c == 0xdf) *p++ = 's', *p++ = 's';       /* (sharp s: neither of the fonts has it) */
            else *p++ = (char)c;
        } else if (*q == 0xc5 && q[1]) { *p++ = q[1] == 0x93 ? 'o' : 'O'; *p++ = q[1] == 0x93 ? 'e' : 'E'; q++; }     /* oe */
        else while (q[1] >= 0x80 && q[1] < 0xc0) q++;
    }
    *p = 0;
    return o;
}
static void open_table(void) {
    memset(s_at, -1, sizeof s_at);
    for (int i = 0; i < N_TEXT; i++) {
        unsigned h = hash(k_text[i][0]);
        while (s_at[h] >= 0) h = (h + 1) % HASH;
        s_at[h] = (int16_t)i;
        for (int l = 1; l < LANG_N; l++) s_text[i][l] = k_text[i][l] ? latin1(k_text[i][l]) : NULL;
    }
}
const char *tr(const char *en) {
    int l = g_lang;
    if (!en || !*en || l <= 0 || l >= LANG_N) return en;
    pthread_once(&s_once, open_table);
    for (unsigned h = hash(en); s_at[h] >= 0; h = (h + 1) % HASH)
        if (!strcmp(k_text[s_at[h]][0], en)) return s_text[s_at[h]][l] ? s_text[s_at[h]][l] : en;
    return en;
}
int lang_of(const char *c) {
    for (int i = 0; c && i < LANG_N; i++) if ((c[0] | 32) == k_lang_code[i][0] && (c[1] | 32) == k_lang_code[i][1]) return i;
    return LANG_EN;
}
