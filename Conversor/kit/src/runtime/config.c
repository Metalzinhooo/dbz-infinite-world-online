/* thor/config.h */
#include "config.h"
#include "lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"

#if defined(__ANDROID__) || defined(__SWITCH__)
enum { TEX_DEF = 0 };
#else
enum { TEX_DEF = 1 };                                    /* (a computer's card does it without noticing) */
#endif
/* env: the variable the game reads when it starts; word: what it is given for each value */
static const struct { const char *key; int def, max; const char *env; const char *word[6]; } k_cf[CF_N] = {
    [CF_LANG] = {"language", 0, LANG_N - 1, NULL, {0}}, [CF_FULL] = {"fullscreen", 0, 1, NULL, {0}}, [CF_SIZE] = {"window", 0, 5, NULL, {0}},
    [CF_VSYNC] = {"vsync", 1, 1, NULL, {0}}, [CF_FPS] = {"show_fps", 0, 1, NULL, {0}},
    [CF_WIDE] = {"wide", 1, 1, "IW_WIDE", {"0", "1"}}, [CF_RES] = {"resolution", 4, 5, "IW_RES", {"1", "", "", "", "", "4"}},
    [CF_MIP] = {"texture_filter", 2, 2, "IW_MIP", {"0", "1", "2"}}, [CF_SHARP] = {"sharp_2d", 1, 1, "IW_SHARP", {"0", "1"}},
    [CF_DEFLICK] = {"deflicker", 0, 1, "IW_DEFLICKER", {"0", "1"}},
    [CF_GRADE] = {"colours", 1, 1, "IW_GRADE", {"0", "1"}}, [CF_BRIGHT] = {"brightness", 10, 20, NULL, {0}}, [CF_CONTRAST] = {"contrast", 10, 20, NULL, {0}},
    [CF_COLOUR] = {"saturation", 10, 20, NULL, {0}}, [CF_MASTER] = {"volume", 20, 20, NULL, {0}}, [CF_MUSIC] = {"volume_music", 20, 20, NULL, {0}},
    [CF_FX] = {"volume_effects", 20, 20, NULL, {0}}, [CF_BACKMUTE] = {"mute_in_background", 0, 1, NULL, {0}}, [CF_DEAD] = {"dead_zone", 5, 10, NULL, {0}},
    [CF_RUMBLE] = {"vibration", 10, 10, NULL, {0}}, [CF_OTHERPADS] = {"other_controllers", 1, 1, NULL, {0}}, [CF_MOUSE] = {"mouse", 1, 1, NULL, {0}}, [CF_BURST] = {"aura_burst", 1, 2, NULL, {0}},
    [CF_SMOOTH] = {"smooth_motion", 0, 2, "IW_SMOOTH", {"0", "1", "2"}}, [CF_LIGHT] = {"lighting", 0, 6, NULL, {0}}, [CF_SOFTSHADOW] = {"soft_shadows", 0, 1, NULL, {0}},
    [CF_ICONS] = {"button_icons", 0, IK_N, NULL, {0}}, [CF_METER] = {"frame_meter", 1, 1, NULL, {0}}, [CF_INPUTS] = {"input_history", 2, 2, NULL, {0}},
    [CF_TEX] = {"texture_quality", TEX_DEF, 2, NULL, {0}}, [CF_SKINFX] = {"skin_effects", 1, 1, NULL, {0}}};   /* (on the screen only) */
static const char *const k_pct[6] = {NULL, "70", "80", "90", "100", NULL};
const short k_sizes[][2] = {{0, 0}, {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}};
volatile int g_cfg[CF_N];
volatile uint32_t g_cfg_serial = 1;
static int s_began[CF_N], s_dirty;

const uint16_t k_in_bit[IN_N] = {0x1000, 0x2000, 0x4000, 0x8000, 0x10, 0x20, 0x40, 0x80, 4, 8, 1, 2, 0x800, 0x100};
static const char *const k_in_name[IN_N] = {"up", "right", "down", "left", "triangle", "circle", "cross", "square", "l1", "r1", "l2", "r2", "start", "select",
                                            "stick_up", "stick_right", "stick_down", "stick_left"};
static const char *const k_kind[PK_N] = {"xbox", "sony", "other"};
uint8_t g_key_map[512], g_pad_map[PK_N][PB_N];
/* (USB usages, as SDL numbers the keys) arrows, I L K J, Q E, U O, return, backspace, W D S A */
static const uint16_t k_keys[IN_N] = {82, 79, 81, 80, 12, 15, 14, 13, 20, 8, 24, 18, 40, 42, 26, 7, 22, 4};

void config_binds_default(int kind) {
    if (kind < 0) {
        memset(g_key_map, 0, sizeof g_key_map);
        for (int i = 0; i < IN_N; i++) g_key_map[k_keys[i]] = (uint8_t)(i + 1);
    } else {
        memset(g_pad_map[kind], 0, sizeof g_pad_map[kind]);
        static const uint8_t raw[12] = {IN_CROSS, IN_CIRCLE, IN_SQUARE, IN_TRIANGLE, IN_L1, IN_R1, IN_L2, IN_R2, IN_SELECT, IN_START, IN_R2, IN_L2};
        for (int i = 0; i <= (kind == PK_OTHER ? PB_LEFT : PB_BACK); i++) g_pad_map[kind][i] = (uint8_t)(i + 1);       /* (the same order) */
        if (kind == PK_OTHER) for (int i = 0; i < 12; i++) g_pad_map[kind][PB_RAW + i] = (uint8_t)(raw[i] + 1);
        else g_pad_map[kind][PB_LS] = IN_R2 + 1, g_pad_map[kind][PB_RS] = IN_L2 + 1;
    }
    s_dirty = 1, g_cfg_serial++;
}
static void set_bind(uint8_t *map, int n, int in, int to) {
    int was = map[to], old = -1;
    if (was == in + 1) return;
    for (int i = 0; i < n; i++) if (map[i] == in + 1) { if (old < 0) old = i; map[i] = 0; }
    if (old >= 0) map[old] = (uint8_t)was;                 /* (the two change places: nothing is left without a button) */
    map[to] = (uint8_t)(in + 1);
    s_dirty = 1, g_cfg_serial++;
}
void config_bind_key(int in, int sc) { if (sc > 0 && sc < 512) set_bind(g_key_map, 512, in, sc); }
void config_bind_pad(int kind, int in, int b) { if (b >= 0 && b < PB_N) set_bind(g_pad_map[kind], PB_N, in, b); }

int plat_pad_kind(void);
int plat_input_kind(void);
int input_kind(void) { return g_cfg[CF_ICONS] ? g_cfg[CF_ICONS] - 1 : plat_input_kind(); }
int input_button(int in) {
    static const uint8_t raw[12] = {PB_A, PB_B, PB_X, PB_Y, PB_LB, PB_RB, PB_LT, PB_RT, PB_BACK, PB_START, PB_LS, PB_RS};   /* (as config_binds_default numbers them) */
    const int k = plat_pad_kind();
    for (int b = 0; b < PB_N; b++)
        if (g_pad_map[k < 0 ? PK_XBOX : k][b] == in + 1 && b < PB_RAW + 12) return b < PB_RAW ? b : raw[b - PB_RAW];
    return -1;
}
int input_key(int in) {
    for (int i = 0; i < 512; i++) if (g_key_map[i] == in + 1) return i;
    return 0;
}

static void path_of(char *p, size_t n) { const char *d = getenv("IW_DATA"); snprintf(p, n, "%s/config.txt", d && *d ? d : "data"); }
static void read_binds(char *v, uint8_t *map, int n) {           /* "up=82 triangle=12 ..." */
    memset(map, 0, (size_t)n);
    for (char *t = strtok(v, " \r\n"); t; t = strtok(NULL, " \r\n")) {
        char *eq = strchr(t, ':');
        if (!eq) continue;
        *eq = 0;
        int at = atoi(eq + 1);
        for (int i = 0; i < IN_N && at >= 0 && at < n; i++) if (!strcmp(k_in_name[i], t)) map[at] = (uint8_t)(i + 1);
    }
}
static void env_put(const char *k, const char *v) {
#ifdef _WIN32
    static char keep[16][48];
    static int n;
    char *p = keep[n++ & 15];
    snprintf(p, sizeof keep[0], "%s=%s", k, v);
    _putenv(p);
#else
    if (*v) setenv(k, v, 1);
    else unsetenv(k);
#endif
}
void config_load(void) {
    char p[600], line[1200];
    int seen[CF_N] = {0};
    for (int i = 0; i < CF_N; i++) g_cfg[i] = k_cf[i].def;
    for (int i = -1; i < PK_N; i++) config_binds_default(i);
    path_of(p, sizeof p);
    FILE *f = fopen(p, "r");
    while (f && fgets(line, sizeof line, f)) {
        char *v = strchr(line, '=');
        if (!v || line[0] == '#') continue;
        *v++ = 0;
        if (!strcmp(line, "keyboard")) read_binds(v, g_key_map, 512);
        for (int i = 0; i < PK_N; i++) if (!strcmp(line, k_kind[i])) read_binds(v, g_pad_map[i], PB_N);
        for (int i = 0; i < CF_N; i++)
            if (!strcmp(line, k_cf[i].key) && *v > ' ') {      /* (language=: the system's) */
                int n = i == CF_LANG ? lang_of(v) : atoi(v);
                g_cfg[i] = n < 0 || n > k_cf[i].max ? k_cf[i].def : n, seen[i] = 1;
            }
    }
    if (f) fclose(f);
    for (int i = 0; i < CF_N; i++) {
        const char *e = k_cf[i].env ? getenv(k_cf[i].env) : NULL;
        if (!k_cf[i].env) continue;
        if (!seen[i] && e) {                              /* (never set here: as it was asked for from outside) */
            for (int k = 0; k <= k_cf[i].max; k++) if (k_cf[i].word[k] && k_cf[i].word[k][0] && !strcmp(e, k_cf[i].word[k])) g_cfg[i] = k;
        } else if (seen[i]) {
            env_put(k_cf[i].env, k_cf[i].word[g_cfg[i]]);
            if (i == CF_RES && k_pct[g_cfg[i]]) env_put("IW_RESOLUTION", k_pct[g_cfg[i]]);
        }
    }
    if (!seen[CF_RES] && !getenv("IW_RES")) {             /* (70 to 100% was in settings.txt) */
        snprintf(strrchr(p, '/'), 16, "/settings.txt");
        f = fopen(p, "r");
        while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "resolution=", 11)) { int n = atoi(line + 11) / 10 - 6; if (n >= 1 && n <= 4) g_cfg[CF_RES] = n; }
        if (f) fclose(f);
    }
    if (!seen[CF_LANG]) g_cfg[CF_LANG] = lang_of(getenv("IW_LANG"));
    g_lang = g_cfg[CF_LANG];
    for (int i = 0; i < CF_N; i++) s_began[i] = g_cfg[i];
    s_dirty = 0, g_cfg_serial++;
}
int config_max(int k) { return k_cf[k].max; }
void config_set(int k, int v) {
    if (v < 0) v = 0;
    if (v > k_cf[k].max) v = k_cf[k].max;
    if (g_cfg[k] == v) return;
    g_cfg[k] = v, s_dirty = 1, g_cfg_serial++;
    if (k == CF_LANG) g_lang = v;
}
void config_defaults(int from, int to) { for (int i = from; i <= to; i++) config_set(i, k_cf[i].def); }
int config_restart(void) {
    for (int i = 0; i < CF_N; i++) if (k_cf[i].env && i != CF_GRADE && i != CF_SMOOTH && g_cfg[i] != s_began[i]) return 1;
    return 0;
}
void config_flush(void) {
    if (!s_dirty) return;
    s_dirty = 0;
    char p[600], t[610];
    path_of(p, sizeof p);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "w");
    if (!f) return;
    for (int i = 0; i < CF_N; i++) {
        if (i == CF_LANG) fprintf(f, "%s=%s\n", k_cf[i].key, k_lang_code[g_cfg[i]]);
        else fprintf(f, "%s=%d\n", k_cf[i].key, g_cfg[i]);
    }
    for (int k = -1; k < PK_N; k++) {
        const uint8_t *map = k < 0 ? g_key_map : g_pad_map[k];
        fprintf(f, "%s=", k < 0 ? "keyboard" : k_kind[k]);
        for (int i = 0; i < (k < 0 ? 512 : PB_N); i++) if (map[i]) fprintf(f, "%s:%d ", k_in_name[map[i] - 1], i);
        fputc('\n', f);
    }
    fclose(f);
    remove(p);
    if (rename(t, p)) rt_log("settings: %s could not be written", p);
}
