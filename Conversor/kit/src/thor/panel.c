/* The bottom screen: pause and a few cheats, both fighters' skills, player 1's combos. Drawn with the game's own pictures,
   read from the disc (art.c); without the disc, with plain boxes. */
#include "buttons.h"
#include "panel.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "art.h"
#include "netplay.h"

/* runtime/cheats.c */
int cheats_count(void);
const char *cheats_key(int i);
int *cheats_var(int i);
uint32_t kernel_main_gp(void);   /* runtime/kernel.c */
/* runtime/ux.c */
void ux_settings_save(void);
int ux_unlock_all(void);
int ux_unlocked(const uint8_t *m);
void ux_unlock_toggle(int on);

#define RGB(r, g, b) ((uint32_t)(0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r)))
#define C_NIGHT RGB(14, 20, 48)
#define C_WHITE RGB(255, 255, 255)
#define C_BLACK RGB(0, 0, 0)
#define C_GOLD RGB(255, 214, 40)
#define C_RED RGB(226, 30, 40)

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static PanelState s_state;
static char s_title[48] = "DRAGON BALL Z", s_text[160] = "";
enum { T_HOME, T_SKILLS, T_COMBOS };
static int s_tab, s_page, s_dirty, s_art;
static int s_fill;              /* health and ki to be filled, by the game's thread */
static volatile int s_no_clock;  /* the fight's clock is stopped */
static volatile uint32_t s_press;   /* until when, in ms, the pause button is held */

void panel_set(const PanelState *s) { pthread_mutex_lock(&s_mx); s_state = *s; pthread_mutex_unlock(&s_mx); }
void panel_message(const char *title, const char *text) {
    pthread_mutex_lock(&s_mx);
    snprintf(s_title, sizeof s_title, "%s", title);
    snprintf(s_text, sizeof s_text, "%s", text);
    pthread_mutex_unlock(&s_mx);
}
void panel_select_tab(int t) { s_tab = t; }
static uint32_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
uint32_t panel_buttons(void) { return s_press && (int32_t)(s_press - now_ms()) > 0 ? 0x0800u : 0; }

/* ------------------------------------------------------------------ the fighters in the game's memory (cheats.c) */
enum { RAM = 32 << 20 };
static float rdf(const uint8_t *m, uint32_t a) { float f; memcpy(&f, m + a, 4); return isfinite(f) ? f : 0.0f; }
static uint32_t rdw(const uint8_t *m, uint32_t a) { uint32_t v = 0; if (a <= RAM - 4) memcpy(&v, m + a, 4); return v; }
static int rdh(const uint8_t *m, uint32_t a) { int16_t v = 0; if (a <= RAM - 2) memcpy(&v, m + a, 2); return v; }

/* The capsules. The game's table at 0x473b40: 793 of 16 bytes, +0 its number in the shop, +2 its own, +4 its kind, +5 its
   level (a capsule's levels follow each other). Its name and help are pictures, a file of DATA_USA each. */
static uint32_t capsule(const uint8_t *m, int id) {
    for (uint32_t a = 0x473b40u; id > 0 && a < 0x473b40u + 793u * 16u; a += 16)
        if ((rdh(m, a + 2) & 0xFFFF) == id) return a;
    return 0;
}
static int icon(int dir, int btn);
static void add_skill(const uint8_t *m, PanelFighter *f, int id, int dir) {   /* dir: pressed with energy, 0 none */
    uint32_t a = capsule(m, id);
    if (!a) return;
    int n = rdh(m, a), t = n + (n < 600 ? 380 : 275), in = dir ? icon(dir, 8) : 0, i = 0;
    while (i < f->skills && f->skill[i].text != t) i++;
    if (i < f->skills) {   /* the same on two directions */
        if (in && f->skill[i].press[0]) f->skill[i].press[1] = (uint8_t)in;
        return;
    }
    if (i >= PANEL_SKILLS) return;
    f->skills++;
    f->skill[i].text = (short)t;
    f->skill[i].type = m[a + 4];
    f->skill[i].level = m[a + 5];
    f->skill[i].press[0] = (uint8_t)in;
}
static int has_item(const uint8_t *m, uint32_t w, int id) {   /* that capsule in the tray, at any level */
    uint32_t a = capsule(m, id);
    if (!a) return 0;
    int lo = id - (m[a + 5] - 1), hi = lo + 4;
    for (uint32_t i = 0; i < 6; i++) { int v = rdh(m, w + 0xb9cu + 2 * i); if (v >= lo && v <= hi) return 1; }
    return 0;
}

/* The combos: what the game's own list in its pause menu shows (0x27e870). A tree of steps: +0 the direction and +2 the
   buttons, +8 what it needs, +0xc where it may begin, +0xe how many steps may follow, +0x40 these. */
static int icon(int dir, int btn) {   /* (0x27ec30) the number of its picture, plus 1; 0: none */
    static const int8_t k[5][11] = {{-1, 2, 3, 4, 5, 6, 7, 8, 15, 16, 17}, {1, 11, 12, 4, 19, 6, 7, 8, 14, 16, 17}, {0, 9, 10, 4, 18, 6, 7, 8, 13, 16, 17},
                                    {-1, 2, 3, 4, 20, 6, 7, 8, 15, 16, 17}, {-1, 2, 3, 4, 21, 6, 7, 8, 15, 16, 17}};
    static const uint8_t b[11] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 3, 5, 0xc};
    int d = dir == 0x20 ? 4 : dir == 0x10 ? 3 : dir >= 0 && dir <= 2 ? dir : -1;
    for (int i = 0; d >= 0 && i < 11; i++)
        if (b[i] == btn) return k[d][i] + 1;
    return 0;
}
static int step_fits(const uint8_t *m, uint32_t w, uint32_t n) {   /* (0x228420) with the fighter's form and capsules */
    uint32_t f = rdw(m, n + 8);
    if (f & 0x800u) return 0;
    if ((f & 0x10u) && rdh(m, n + 0x14) != (int)rdw(m, w + 0xb8cu)) return 0;
    if ((f & 0x1000u) && !(rdh(m, n + 0x14) >> (rdw(m, w + 0xb94u) & 15) & 1)) return 0;
    if ((f & 2u) && !has_item(m, w, rdh(m, n + 0x16))) return 0;
    return 1;
}
static void walk(const uint8_t *m, uint32_t w, uint32_t n, PanelFighter *f, uint8_t *path, int len, int depth) {
    if (n < 0x100000u || n > RAM - 0x440 || depth > 16 || f->combos >= PANEL_COMBOS) return;
    int d = rdh(m, n), b = rdh(m, n + 2), kids = rdh(m, n + 0xe);
    uint8_t at[10];
    memcpy(at, path, 10);
    if (d || b) {
        int from = rdh(m, n + 0xc) & 0xFFFF;
        uint32_t need = rdw(m, n + 8);
        if (from == 0x2000 || (need & 0x38004u)) return;   /* (the capsules' moves: on the other page) */
        if (!step_fits(m, w, n)) { if (!len) return; goto end; }
        if (len < 7) {
            if (from & 0x40) { at[len++] = 2; at[len++] = 2; }   /* dashing: forward, forward */
            if (from & 0x100) at[len++] = 9;                      /* "D" */
            int k = icon(d, b);
            if (k) at[len++] = (uint8_t)k;
        }
    }
    if (kids > 0 && kids <= 256) {
        for (int i = 0; i < kids; i++) walk(m, w, rdw(m, n + 0x40 + 4 * (uint32_t)i), f, at, len, depth + 1);
        return;
    }
end:
    if (!len) return;
    memset(at + len, 0, (size_t)(10 - len));
    for (int i = 0; i < f->combos; i++)
        if (!memcmp(f->combo[i], at, 10)) return;
    memcpy(f->combo[f->combos++], at, 10);
}
static void moves(const uint8_t *m, uint32_t battle, int i, PanelFighter *f) {
    uint32_t w = battle + 0x800u + 0x20d0u * (uint32_t)i;
    f->skills = f->combos = 0;
    memset(f->skill, 0, sizeof f->skill);
    memset(f->combo, 0, sizeof f->combo);
    for (uint32_t k = 0; k < 3; k++) add_skill(m, f, rdh(m, w + (k == 0 ? 0xbaau : k == 1 ? 0xbacu : 0xba8u)), k == 0 ? 1 : k == 1 ? 2 : 0x10);   /* forward, back, up + energy */
    add_skill(m, f, rdh(m, w + 0x2050u), 0x20);   /* the transformation */
    for (uint32_t k = 0; k < 6; k++) add_skill(m, f, rdh(m, w + 0xb9cu + 2 * k), 0);
    uint8_t path[10] = {0};
    uint32_t list = rdw(m, w + 0x1584u);
    if (list >= 0x100000u && list < RAM - 16) walk(m, w, rdw(m, list + 8), f, path, 0, 0);
}
static int *cheat_by_key(const char *key) {
    for (int k = 0; k < cheats_count(); k++)
        if (!strcmp(cheats_key(k), key)) return cheats_var(k);
    return NULL;
}
static void wrf(uint8_t *m, uint32_t a, float v) { memcpy(m + a, &v, 4); }
void panel_step(uint8_t *m, int fight) {
    static PanelState s;   /* (the moves stay: read twice a second) */
    static unsigned count;
    static float clock = -1;
    const uint32_t h0 = 0x5306e0u;   /* player 1's gauges */
    s.running = 1;
    fight = fight && rdf(m, h0 + 4) > 0.0f;   /* (not while it loads) */
    s.fight = fight;
    uint32_t battle = rdw(m, kernel_main_gp() - 0x7380u);
    if (battle < 0x100000u || battle > RAM - 0x20000u) battle = 0;
    s.paused = fight && battle && m[battle + 0x8c15u] && rdw(m, battle + 0x8b7cu) == 1;
    if (fight && !netplay_active()) {
        if (battle) {   /* the time gone by */
            float t = rdf(m, battle + 0x8b9cu);
            if (!s_no_clock || clock < 0 || t < clock) clock = t;
            else wrf(m, battle + 0x8b9cu, clock);
        }
        if (__atomic_exchange_n(&s_fill, 0, __ATOMIC_ACQ_REL) && rdf(m, h0) > 0) {
            wrf(m, h0, rdf(m, h0 + 4));
            wrf(m, h0 + 0xc, rdf(m, h0 + 0x10));
        }
    } else clock = -1;
    float left = rdf(m, 0x538420u);   /* sixtieths of a second */
    s.timed = fight && left >= 0 && left < 60000;
    if (count % 30 == 0) s.unlocked = ux_unlocked(m);
    int again = fight && battle && count % 30 == 0;
    count++;
    static int was_fight;
    if (fight != was_fight) count = 0;
    was_fight = fight;
    for (int i = 0; i < 2; i++) {
        s.p[i].id = m[0x5d7f84u + 2u * (uint32_t)i];   /* who they are (Budokai 4 uses the next byte for something else) */
        if (again) moves(m, battle, i, &s.p[i]);
    }
    panel_set(&s);
}
void panel_settings_flush(void) {
    if (__atomic_exchange_n(&s_dirty, 0, __ATOMIC_ACQ_REL)) ux_settings_save();
}

/* ------------------------------------------------------------------ drawing */
static uint32_t *s_px;
static uint32_t mix(uint32_t d, uint32_t s, uint32_t a) {   /* a: 0 to 255 */
    uint32_t rb = ((s & 0xFF00FFu) * a + (d & 0xFF00FFu) * (255 - a) + 0x800080u) >> 8 & 0xFF00FFu;
    uint32_t g = ((s & 0xFF00u) * a + (d & 0xFF00u) * (255 - a) + 0x8000u) >> 8 & 0xFF00u;
    return 0xFF000000u | rb | g;
}
static void fill(int x, int y, int w, int h, uint32_t c, uint32_t a) {
    int x1 = x + w > PANEL_W ? PANEL_W : x + w, y1 = y + h > PANEL_H ? PANEL_H : y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    for (int j = y; j < y1; j++)
        for (int i = x; i < x1; i++) s_px[j * PANEL_W + i] = mix(s_px[j * PANEL_W + i], c, a);
}
static void blit_part(const Img *m, int x, int y, int x0, int x1, int slant) {   /* only its columns x0 to x1; slant: how much further right at its top */
    if (!m) return;
    for (int j = 0; j < m->h; j++) {
        if (y + j < 0 || y + j >= PANEL_H) continue;
        int k = slant * (m->h - 1 - j) / (m->h > 1 ? m->h - 1 : 1);
        for (int i = x0 + k < 0 ? 0 : x0 + k; i < m->w && i < x1 + k; i++) {
            if (x + i < 0 || x + i >= PANEL_W) continue;
            uint32_t s = m->px[j * m->w + i], *d = &s_px[(y + j) * PANEL_W + x + i];
            if (s >> 24) *d = mix(*d, s, s >> 24);
        }
    }
}
static void blit(const Img *m, int x, int y) { if (m) blit_part(m, x, y, 0, m->w, 0); }

/* a leaning box, its edges soft: xl to xr at its top, slid by `lean` at its bottom */
/* ---- letters (font.bin, make_font.py) */
extern const uint8_t k_thor_font[];
enum { FW = 48, FH = 60 };
static float text_w(const char *s, float k) {
    float w = 0;
    for (; *s; s++) w += *s > 31 && *s < 127 ? (float)k_thor_font[*s - 32] * k : 0;
    return w;
}
static float texel(const uint8_t *g, float x, float y, int sh) {
    int i = (int)floorf(x), j = (int)floorf(y);
    float v = 0;
    for (int q = 0; q < 4; q++) {
        int a = i + (q & 1), b = j + (q >> 1);
        if (a < 0 || b < 0 || a >= FW || b >= FH) continue;
        v += (float)(g[b * FW + a] >> sh & 15) / 15.0f * (q & 1 ? x - (float)i : 1 - x + (float)i) * (q & 2 ? y - (float)j : 1 - y + (float)j);
    }
    return v;
}
static void text(float x, float y, const char *s, float k, uint32_t c, uint32_t edge) {   /* y: the top of the capitals' line */
    for (int under = 1; under >= 0; under--) {
        float cx = x;
        for (const char *p = s; *p; p++) {
            if (*p < 32 || *p > 126) continue;
            const uint8_t *g = k_thor_font + 95 + (*p - 32) * FW * FH;
            float ox = cx - 5 * k, oy = y - 16 * k;
            for (int j = (int)oy; j < (int)(oy + FH * k) + 1; j++)
                for (int i = (int)ox; i < (int)(ox + FW * k) + 1; i++) {
                    if (i < 0 || j < 0 || i >= PANEL_W || j >= PANEL_H) continue;
                    float v = texel(g, ((float)i + 0.5f - ox) / k - 0.5f, ((float)j + 0.5f - oy) / k - 0.5f, under ? 0 : 4);
                    if (v > 0.01f) s_px[j * PANEL_W + i] = mix(s_px[j * PANEL_W + i], under ? edge : c, (uint32_t)(v * 255));
                }
            cx += (float)k_thor_font[*p - 32] * k;
        }
    }
}
static void text_c(int x, int w, float y, const char *s, float k, uint32_t c, uint32_t edge) {
    float tw = text_w(s, k);
    if (tw > (float)w) { k *= (float)w / tw; tw = (float)w; }
    text((float)x + ((float)w - tw) / 2, y, s, k, c, edge);
}

/* ---- the game's pictures */
static Img *load_scaled(int afs, int file, int sub, int k, float s, int flip) {
    Img *a = art_load(afs, file, sub, k), *b = a ? art_scale(a, (int)((float)a->w * s), (int)((float)a->h * s), flip) : NULL;
    art_free(a);
    return b;
}
static Img *s_button[22], *s_capsule[4];
static void buttons_open(void);
void panel_open_disc(const char *iso) {
    if (s_art || art_open(iso)) return;
    buttons_open();
    Img *b = art_load(ART_USA, 0, 3, 22);
    for (int i = 0; b && i < 4; i++) {   /* the capsules: red, green, yellow, grey */
        Img *c = art_crop(b, i == 3 ? 46 : 0, i == 3 ? 96 : i * 48, 44, 48);
        s_capsule[i] = c ? art_scale(c, 88, 96, 0) : NULL;
        art_free(c);
    }
    art_free(b);
    s_art = s_button[0] && s_capsule[0];
}

/* ---- shapes */
static float edge(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void box(int x, int y, int w, int h, float r, uint32_t top, uint32_t low, uint32_t a, uint32_t line, float lw) {   /* round corners, one colour to another, an edge */
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            float qx = fabsf((float)i + 0.5f - (float)w / 2) - (float)w / 2 + r, qy = fabsf((float)j + 0.5f - (float)h / 2) - (float)h / 2 + r;
            float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, d = sqrtf(ox * ox + oy * oy) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - r, k = edge(0.5f - d);
            if (k <= 0) continue;
            uint32_t *p = &s_px[(y + j) * PANEL_W + x + i], c = mix(*p, mix(top, low, (uint32_t)(255 * j / h)), a);
            if (lw > 0) c = mix(c, line, (uint32_t)(255 * edge(d + lw + 0.5f)));
            *p = mix(*p, c, (uint32_t)(255 * k));
        }
}
enum { I_HEART, I_BOLT, I_CLOCK, I_PAUSE, I_PLAY, I_FAST, I_LOCK };
static int inside(int kind, float x, float y) {   /* from -1 to 1 */
    static const float b[7][2] = {{0.3f, -1}, {-0.62f, 0.16f}, {-0.08f, 0.16f}, {-0.32f, 1}, {0.62f, -0.24f}, {0.1f, -0.24f}, {0.42f, -1}};
    if (kind == I_HEART) { x *= 1.22f; y = 0.18f - y * 1.22f; float q = x * x + y * y - 1; return q * q * q - x * x * y * y * y <= 0; }
    if (kind == I_PAUSE) return fabsf(x) > 0.2f && fabsf(x) < 0.65f && fabsf(y) < 0.8f;
    if (kind == I_PLAY) return x > -0.55f && fabsf(y) < (0.85f - x) * 0.6f;
    if (kind == I_FAST) { float q = x > 0 ? x : x + 0.95f; return fabsf(x) < 0.95f && fabsf(y) < (0.95f - q) * 0.8f; }
    if (kind == I_LOCK) { float r = x * x + (y + 0.3f) * (y + 0.3f); return (fabsf(x) < 0.68f && y > -0.1f && y < 0.85f && !(fabsf(x) < 0.1f && y > 0.2f && y < 0.55f)) || (y <= -0.1f && (y > -0.3f ? fabsf(x) < 0.5f && fabsf(x) > 0.29f : r < 0.25f && r > 0.084f)); }
    if (kind == I_CLOCK) { float r = x * x + y * y; return (r < 0.9f && r > 0.56f) || (fabsf(x) < 0.09f && y > -0.52f && y < 0.09f) || (fabsf(y) < 0.09f && x > -0.09f && x < 0.42f); }
    int in = 0;
    for (int i = 0, j = 6; i < 7; j = i++)
        if ((b[i][1] > y) != (b[j][1] > y) && x < (b[j][0] - b[i][0]) * (y - b[i][1]) / (b[j][1] - b[i][1]) + b[i][0]) in = !in;
    return in;
}
static void sign(int kind, int cx, int cy, int r, uint32_t c) {
    for (int j = -r; j < r; j++)
        for (int i = -r; i < r; i++) {
            int n = 0;
            for (int q = 0; q < 16; q++) n += inside(kind, ((float)i + (float)(q & 3) / 4 + 0.125f) / (float)r, ((float)j + (float)(q >> 2) / 4 + 0.125f) / (float)r);
            uint32_t *p = &s_px[(cy + j) * PANEL_W + cx + i];
            if (n) *p = mix(*p, c, (uint32_t)(n * 255 / 16));
        }
}

/* ---- what stays the same from one picture to the next: drawn once, kept */
static uint32_t s_back[PANEL_W * PANEL_H];
static uint64_t s_back_key;

/* ---- the buttons (buttons.c), in the order of the game's pictures (icon()) */
static const char *const k_button[22] = {"<", ">", "P", "K", "G", "E", "L1", "L2", "R1", "<P", "<K", ">P", ">K", "<P+K", ">P+K", "P+K", "P+G", "E+G", "<E", ">E", "^E", "vE"};
static void buttons_open(void) {
    uint32_t *px = s_px;
    s_px = s_back;
    for (int i = 0; i < 22; i++) {
        const char *t = k_button[i];
        int word = *t == 'L' || *t == 'R', n = (int)strlen(t), w = word ? 66 : 14;
        const int h = 54;
        for (const char *q = t; !word && *q; q++) w += *q == '+' ? 18 : 40;
        fill(0, 0, w, h, C_BLACK, 255);
        box(0, 0, w, h, (float)(word ? 16 : h / 2), RGB(72, 76, 92), RGB(22, 24, 34), 255, RGB(140, 146, 168), 2);
        if (word) text_c(0, w, 14, t, 0.85f, C_WHITE, C_BLACK);
        float cx = 7;
        for (int k = 0; k < n && !word; k++) {
            uint32_t c = 0xFF000000u | button_color(t[k]);
            float cw = t[k] == '+' ? 18 : 40;
            for (int y = 0; y < h; y++)
                for (int x = (int)cx; x < (int)(cx + cw); x++) {
                    int in = 0;
                    for (int q = 0; q < 16; q++) in += button_mark(t[k], (float)x + (float)(q & 3) / 4 + 0.125f - cx - cw / 2, (float)y + (float)(q >> 2) / 4 + 0.125f - (float)h / 2);
                    if (in) s_px[y * PANEL_W + x] = mix(s_px[y * PANEL_W + x], c, (uint32_t)(in * 255 / 16));
                }
            cx += cw;
        }
        const Img all = {.w = PANEL_W, .h = PANEL_H, .px = s_back};
        Img *o = s_button[i] = art_crop(&all, 0, 0, w, h);
        for (int y = 0; o && y < h; y++)   /* round */
            for (int x = 0; x < w; x++) {
                float r = word ? 16 : h / 2, qx = fabsf((float)x + 0.5f - (float)w / 2) - (float)w / 2 + r, qy = fabsf((float)y + 0.5f - (float)h / 2) - (float)h / 2 + r;
                float a = qx > 0 && qy > 0 ? edge(r + 0.5f - sqrtf(qx * qx + qy * qy)) : 1;
                o->px[y * w + x] = (o->px[y * w + x] & 0xFFFFFFu) | (uint32_t)(255 * a) << 24;
            }
    }
    s_px = px;
}
/* the big portraits are in the order of the studio's names: DATA_CMN's file of player 1's (player 2's follows), by the
   fighter's number (the order of the faces, DATA_CMN 1088); the names are in DATA_USA 125 */
static const struct { short portrait, name; } k_who[42] = {
    {1039, 26}, {1035, 66}, {1033, 29}, {1031, 28}, {1029, 39}, {1043, 30}, {1045, 31}, {1083, 41}, {1081, 65}, {1073, 38}, {1071, 37},
    {1049, 32}, {1057, 34}, {1075, 27}, {1085, 42}, {1069, 36}, {1077, 40}, {1041, 67}, {1055, 62}, {1061, 35}, {1051, 33}, {1037, 43},
    {1063, 58}, {1027, 57}, {1001, 56}, {1003, 55}, {1005, 54}, {1009, 53}, {1021, 60}, {1015, 52}, {1017, 51}, {1019, 50}, {1025, 49},
    {1023, 47}, {1011, 48}, {1013, 45}, {1007, 46}, {1067, 44}, {1079, 64}, {1065, 63}, {1047, 68}, {1059, 69}};
enum { TAB_Y = 956, TAB_H = 108 };

static void cover(Img *m, int x, int w, int h) {   /* fills a box at the top of the screen, cut to its shape */
    if (!m) return;
    int cw = m->w, ch = m->w * h / w;
    if (ch > m->h) { ch = m->h; cw = m->h * w / h; }
    Img *a = art_crop(m, (m->w - cw) / 2, (m->h - ch) / 2, cw, ch), *b = a ? art_scale(a, w, h, 0) : NULL;
    blit(b, x, 0);
    art_free(a); art_free(b); art_free(m);
}
static void shade(int y0, int y1, uint32_t a1) {
    for (int y = y0; y < y1; y++) fill(0, y, PANEL_W, 1, C_NIGHT, (uint32_t)(y - y0) * a1 / (uint32_t)(y1 - y0));
}
static void put(int file, int k, float s, int cx, int cy) {   /* a picture of the title's, by its middle */
    Img *m = load_scaled(ART_USA, file, -1, k, s, 0);
    if (m) blit(m, cx - m->w / 2, cy - m->h / 2);
    art_free(m);
}
/* The big portraits. The disc has each drawing in two, cut at its right (on blue, player 1's) and at its left (on red): the
   same drawing, 144 pixels apart. Put together here, their backgrounds see-through but for the glow.
   The background is what is reached from the edges through pixels of its colour, no darker than it. */
enum { HALF = 144 };
static const uint32_t k_back[2] = {RGB(56, 104, 128), RGB(130, 50, 65)};
static Img *half(int file, int right, int red) {   /* red: the glow asked for */
    Img *f = art_load(ART_CMN, file, -1, 0);
    Img *m = f ? art_crop(f, 1, 1, f->w - 2, f->h - 2) : NULL;   /* (a white line at its edge) */
    art_free(f);
    if (!m) return NULL;
    int top = 0;
    int *st = malloc((size_t)(m->w * m->h) * sizeof *st);
    uint8_t *seen = calloc((size_t)(m->w * m->h), 1);
#define PUSH(i) do { int q_ = (i); if (!seen[q_]) { seen[q_] = 1; st[top++] = q_; } } while (0)
    for (int x = 0; x < m->w; x++) PUSH(x);
    for (int y = 0; y < m->h; y++) { PUSH(y * m->w); PUSH(y * m->w + m->w - 1); }
    while (top) {
        int i = st[--top], x = i % m->w, y = i / m->w, k;
        uint32_t c = m->px[i];
        int cr = (int)(c & 255), cg = (int)(c >> 8 & 255), cb = (int)(c >> 16 & 255);
        if (right) {
            k = cr - 130;
            if (k < -14 || cr < cg + 24 || cr < cb + 14 || abs(cg - 50 - k * 8 / 10) > 30 || abs(cb - 65 - k * 8 / 10) > 30) continue;
        } else {   /* the glow runs from the background to a pale blue */
            k = cg - 104;
            if (k < -14 || k > 70 || cb < cg + 2 || cg < cr + 8 || abs(cr - 56 - k * 8 / 10) > 34 || abs(cb - 128 - k) > 30) continue;
        }
        int v[3] = {red ? 130 + k : 56 + k * 8 / 10, red ? 50 + k * 8 / 10 : 104 + k, red ? 65 + k * 8 / 10 : 128 + k}, al = k * 5;
        uint32_t o = (uint32_t)(al < 0 ? 0 : al > 254 ? 254 : al) << 24;   /* (255: the drawing) */
        for (int q = 0; q < 3; q++) o |= (uint32_t)(v[q] < 0 ? 0 : v[q] > 255 ? 255 : v[q]) << (8 * q);
        m->px[i] = o;
        if (x) PUSH(i - 1);
        if (x < m->w - 1) PUSH(i + 1);
        if (y) PUSH(i - m->w);
        if (y < m->h - 1) PUSH(i + m->w);
    }
#undef PUSH
    for (int i = 0; i < m->w * m->h; i++)
        if (!seen[i] || m->px[i] >> 24 == 255) m->px[i] |= 0xFF000000u;
    free(st); free(seen);
    return m;
}
static Img *portrait(int id, int red, int tall, int *cut, const int *win) {      /* win: only this of the drawing whole (its middle, w, h) */
      /* tall: how high on the screen; cut: at its inner edge */
    int file = id < 42 ? k_who[id].portrait : 1053;
    Img *a = half(file, 0, red), *b = half(file + 1, 1, red), *o = NULL;
    *cut = 0;
    if (a && b && a->w == b->w && a->h == b->h) {
        /* the halves' colours differ a little: the second's made the first's, from what both show */
        float g[3], d[3];
        for (int q = 0; q < 3; q++) {
            double n = 0, sx = 0, sy = 0, xx = 0, xy = 0;
            for (int y = 0; y < a->h; y++)
                for (int x = HALF; x < a->w; x++) {
                    uint32_t u = b->px[y * b->w + x - HALF], v = a->px[y * a->w + x];
                    if (u >> 24 < 255 || v >> 24 < 255) continue;
                    double s = u >> (8 * q) & 255, t = v >> (8 * q) & 255;
                    n++; sx += s; sy += t; xx += s * s; xy += s * t;
                }
            double w = n * xx - sx * sx;
            g[q] = w > 1 ? (float)((n * xy - sx * sy) / w) : 1;
            d[q] = n > 0 ? (float)((sy - g[q] * sx) / n) : 0;
        }
        Img t = {.w = HALF + b->w, .h = a->h};
        t.px = calloc((size_t)(t.w * t.h), 4);
        int x0 = t.w, x1 = 0, y0 = t.h;
        for (int y = 0; y < t.h; y++)
            for (int x = 0; x < t.w; x++) {
                uint32_t u = x >= HALF ? b->px[y * b->w + x - HALF] : 0, v = x < a->w ? a->px[y * a->w + x] : 0;
                if (u >> 24 == 255) {
                    uint32_t c = 0xFF000000u;
                    for (int q = 0; q < 3; q++) { float z = (float)(u >> (8 * q) & 255) * g[q] + d[q]; c |= (uint32_t)(z < 0 ? 0 : z > 255 ? 255 : z) << (8 * q); }
                    u = c;
                }
                float k = x < HALF ? 1 : u >> 24 == 255 && v >> 24 < 255 ? 0 : edge((float)(a->w - 4 - x) / 24);   /* the first, then the second */
                uint32_t al = (uint32_t)((float)(v >> 24) * k + (float)(u >> 24) * (1 - k));
                t.px[y * t.w + x] = (mix(u >> 24 ? u : v, v >> 24 ? v : u, (uint32_t)(k * 255)) & 0xFFFFFFu) | al << 24;
                if (al > 250) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; }
            }
        if (win) {
            Img *w = art_crop(&t, win[0] - win[2] / 2, win[1] - win[3] / 2, win[2], win[3]);
            o = w ? art_scale(w, win[2] * tall / win[3], tall, 0) : NULL;
            art_free(w), free(t.px), art_free(a), art_free(b);
            return o;
        }
        int c = 0;
        int xc = red ? x0 + 4 : x1 - 4;   /* the inner side */
        for (int y = 0; y < t.h && xc >= 0 && xc < t.w; y++) c += t.px[y * t.w + xc] >> 24 > 250;
        *cut = c > 8;
        if (!*cut) { if (red) x0 = x0 > 14 ? x0 - 14 : 0; else x1 = x1 + 14 < t.w ? x1 + 14 : t.w - 1; }   /* (its glow) */
        y0 = y0 > 16 ? y0 - 16 : 0;
        float z = (float)tall / (float)(t.h - y0);
        if (z > 3) z = 3;
        int far = (int)(270 / z);   /* the faces are all in the middle: no further than this from the screen's edge */
        if (!red && x0 < t.w / 2 - far) x0 = t.w / 2 - far;
        if (red && x1 > t.w / 2 + far) x1 = t.w / 2 + far;
        Img *m = x1 > x0 + 8 ? art_crop(&t, x0 + (red ? 0 : 3), y0, x1 - x0 - 3, t.h - y0) : NULL;
        if (m) o = art_scale(m, (int)((float)m->w * z), (int)((float)m->h * z), 0);
        art_free(m);
        free(t.px);
    }
    art_free(a); art_free(b);
    return o;
}
/* (ui.c) a fighter's big drawing and face, its name's picture; free them with art_free */
Img *panel_portrait(int id, int tall) { int cut; return s_art ? portrait(id, 0, tall, &cut, NULL) : NULL; }
/* (ui.c) his face from that drawing, nearer: w x h, in the same place of it for all; red: the glow round it */
Img *panel_bust(int id, int red, int w, int h) { int cut, win[4] = {204, 152, 188, 188 * h / w}; return s_art ? portrait(id, red, h, &cut, win) : NULL; }
Img *panel_face(int id, float k) { return id >= 0 && id < 42 ? load_scaled(ART_CMN, 1088, -1, id, k, 0) : NULL; }
static float soft(float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; return v * v * (3 - 2 * v); }
static void back_duel(int a, int b, int tall, uint32_t dark) {   /* player 1 at the left edge, player 2 at the right one */
    const int h = TAB_Y - 16;
    int cut[2];
    Img *m[2] = {portrait(a, 0, tall, &cut[0], NULL), portrait(b, 1, tall, &cut[1], NULL)};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < PANEL_W; x++) {
            float at = (float)x - 620 - 0.2f * (float)(h / 2 - y), far = fabsf(at);   /* from the line between them, leaning */
            int i = at > 0, v = y;
            uint32_t c = mix(k_back[i], C_NIGHT, (uint32_t)(130 * soft(1 - far / 520)));
            if (m[i] && v >= 0 && v < m[i]->h) {
                int u = i ? x - (PANEL_W - m[i]->w) : x, in = i ? u : m[i]->w - 1 - u;   /* in: from the inner edge */
                if (u >= 0 && u < m[i]->w) {
                    float k = soft((float)in / (cut[i] ? 64 : 30)) * soft((far - 4) / 70);
                    uint32_t q = m[i]->px[v * m[i]->w + u];
                    c = mix(c, q, (uint32_t)(k * (float)(q >> 24)));
                }
            }
            c = mix(c, C_WHITE, (uint32_t)(150 * edge(2.5f - far)));
            s_px[y * PANEL_W + x] = mix(c, C_NIGHT, dark);
        }
    art_free(m[0]);
    art_free(m[1]);
}
static void back_title(void) {
    cover(art_load(ART_USA, 358, -1, 8), 0, PANEL_W, PANEL_H);
    fill(0, 0, PANEL_W, TAB_Y - 16, C_NIGHT, 90);
    put(358, 6, 2.2f, 250, 600);       /* Goku */
    put(358, 0, 2.4f, 1000, 590);      /* Vegeta */
    put(358, 33, 2.2f, 620, 190);      /* the title */
}
static Img *white(Img *m) {   /* the help's letters are black */
    for (int i = 0; m && i < m->w * m->h; i++) m->px[i] |= 0xFFFFFFu;
    return m;
}
static void put_in(Img *m, int x, int cy, int w, int h, float most, float wide) {   /* as big as fits, to the left, by its middle line */
    if (!m || m->w < 9) { art_free(m); return; }
    float k = most;
    if ((float)m->w * k * wide > (float)w) k = (float)w / (float)m->w / wide;
    if ((float)m->h * k > (float)h) k = (float)h / (float)m->h;
    Img *o = art_scale(m, (int)((float)m->w * k * wide), (int)((float)m->h * k), 0);
    if (o) blit(o, x, cy - o->h / 2);
    art_free(o);
    art_free(m);
}
static void without_word(Img *m) {   /* a text's picture without its first word (the buttons, shown on their own) */
    int y0 = -1, y1 = m ? m->h : 0;
    for (int y = 0; m && y < m->h; y++) {
        int any = 0;
        for (int x = 0; x < m->w; x++) any |= m->px[y * m->w + x] >> 24 > 40;
        if (any && y0 < 0) y0 = y;
        else if (!any && y0 >= 0 && y - y0 > 8) { y1 = y; break; }
    }
    int seen = 0, gap = 0, at = 0;
    for (int x = 0; y0 >= 0 && x < m->w && !at; x++) {
        int any = 0;
        for (int y = y0; y < y1; y++) any |= m->px[y * m->w + x] >> 24 > 40;
        if (any && seen && gap >= 4) at = x;
        if (any) { seen = 1; gap = 0; } else gap++;
    }
    for (int y = y0; at && y < y1; y++)
        for (int x = 0; x < m->w; x++) m->px[y * m->w + x] = x + at < m->w ? m->px[y * m->w + x + at] : 0;
}
enum { LIST_Y = 148, LIST_H = 780, COMBO_ROWS = 11, COMBO_COLS = 2 };
static const uint32_t k_side[2][3] = {{RGB(44, 128, 232), RGB(16, 56, 140), RGB(130, 196, 255)}, {RGB(226, 56, 66), RGB(124, 16, 34), RGB(255, 150, 150)}};
static void name_of(int id, int x, int cy, int right, float k) {   /* x: its left, or its right end */
    Img *n = id < 42 ? load_scaled(ART_USA, 125, -1, k_who[id].name, k, 0) : NULL;
    if (n) blit(n, right ? x - n->w : x, cy - n->h / 2);
    art_free(n);
}
static void nameplate(int p, int id, int x, int w) {   /* the face outside, the name by it */
    box(x, 16, w, 116, 26, k_side[p][0], k_side[p][1], 235, k_side[p][2], 3);
    Img *f = id < 42 ? load_scaled(ART_CMN, 1088, -1, id, 2.0f, 0) : NULL;
    if (f) blit(f, p ? x + w - 24 - f->w : x + 24, 16 + (116 - f->h) / 2);
    int fw = f ? f->w + 44 : 30;
    art_free(f);
    name_of(id, p ? x + w - fw : x + fw, 74, p, 2.1f);
}
static Img *lines_after(Img *m) {   /* a text's picture without its first line */
    int y = 0, seen = 0;
    for (; m && y < m->h; y++) {
        int any = 0;
        for (int x = 0; x < m->w; x++) any |= m->px[y * m->w + x] >> 24 > 40;
        if (any) seen = 1;
        else if (seen) break;
    }
    Img *o = m && y < m->h - 6 ? art_crop(m, 0, y, m->w, m->h - y) : NULL;
    for (int i = 0, any = 0; o && i < o->w * o->h; i++) { any |= o->px[i] >> 24 > 40; if (i == o->w * o->h - 1 && !any) { art_free(o); o = NULL; break; } }
    if (o) art_free(m);
    return o ? o : m;
}
static Img *trimmed(Img *m) {   /* without what is empty round it */
    if (!m) return NULL;
    int x0 = m->w, x1 = 0, y0 = m->h, y1 = 0;
    for (int y = 0; y < m->h; y++)
        for (int x = 0; x < m->w; x++)
            if (m->px[y * m->w + x] >> 24 > 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    Img *o = x1 >= x0 && y1 >= y0 ? art_crop(m, x0, y0, x1 - x0 + 1, y1 - y0 + 1) : NULL;
    art_free(m);
    return o;
}
static void back_skills(const PanelState *s, const int id[2]) {   /* player 1's on the left, player 2's on the right */
    back_duel(id[0], id[1], 970, 120);
    for (int p = 0; p < 2; p++) {
        const PanelFighter *f = &s->p[p];
        const int x = p ? 628 : 16, w = 596, n = f->skills;
        nameplate(p, id[p], x, w);
        if (!n) { box(x, LIST_Y, w, 100, 22, C_NIGHT, C_NIGHT, 200, 0, 0); text_c(x, w, LIST_Y + 36, "No capsules equipped", 0.95f, RGB(190, 200, 225), C_BLACK); }
        int h = n ? LIST_H / n : 0;
        if (h > 156) h = 156;
        for (int i = 0; i < n; i++) {
            int y = LIST_Y + i * h, b = h - 12, kind = f->skill[i].type, t = f->skill[i].text;
            uint32_t c = kind == 0 ? RGB(40, 190, 90) : kind == 1 ? RGB(240, 190, 40) : RGB(236, 60, 60);
            box(x, y, w, b, 22, RGB(22, 30, 66), RGB(10, 14, 38), 225, mix(C_NIGHT, c, 150), 2.5f);
            int cd = b < 110 ? b - 14 : 104, cx = x + 16, cy = y + b / 2;
            box(cx, cy - cd / 2, cd, cd, (float)cd / 2, mix(c, C_WHITE, 40), mix(c, C_BLACK, 130), 255, mix(c, C_WHITE, 110), 3);
            Img *k = s_capsule[kind == 0 ? 1 : kind == 1 ? 2 : 0];
            Img *kt = k ? trimmed(art_crop(k, 0, 0, k->w, k->h)) : NULL;
            if (kt) {
                float z = (float)cd * 0.74f / (float)(kt->w > kt->h ? kt->w : kt->h);
                Img *o = art_scale(kt, (int)((float)kt->w * z), (int)((float)kt->h * z), 0);
                if (o) blit(o, cx + (cd - o->w) / 2, cy - o->h / 2);
                art_free(o); art_free(kt);
            }
            /* its buttons on the right */
            int right = x + w - 18;
            Img *bt[2] = {NULL, NULL};
            for (int q = 0; q < 2; q++)
                if (f->skill[i].press[q] && f->skill[i].press[q] <= 22) bt[q] = s_button[f->skill[i].press[q] - 1];
            int two = bt[0] && bt[1] && b >= 126;   /* one over the other */
            for (int q = 1; q >= 0; q--) {
                if (!bt[q]) continue;
                blit(bt[q], right - bt[q]->w, two ? (q ? cy + 4 : cy - 4 - bt[q]->h) : cy - bt[q]->h / 2);
                if (!two || !q) right -= bt[q]->w + 8;
            }
            char lv[16];
            snprintf(lv, sizeof lv, "Lv %d", f->skill[i].level);
            int tx = cx + cd + 20, tw = right - 14 - tx, tall = b >= 92, ny = tall ? y + b * 33 / 100 : cy;
            put_in(trimmed(art_load(ART_USA, t, -1, 0)), tx, ny, tw - 64, tall ? b * 36 / 100 : b - 24, 1.7f, 1.15f);
            text((float)(tx + tw) - text_w(lv, 0.62f), (float)ny - 9, lv, 0.62f, mix(c, C_WHITE, 120), C_BLACK);
            if (tall) {   /* what it costs; what it does */
                Img *d = kind >= 2 ? lines_after(art_load(ART_USA, t, -1, 2)) : art_load(ART_USA, t, -1, f->skill[i].press[0] ? 2 : 3);
                if (kind < 2 && f->skill[i].press[0]) { d = trimmed(d); without_word(d); without_word(d); }   /* (the arrow, the letter) */
                put_in(white(trimmed(d)), tx, y + b * 71 / 100, tw, b * 46 / 100, 1.4f, 1.4f);
            }
        }
    }
}
static int combo_pages(const PanelFighter *f) { int n = (f->combos + COMBO_ROWS * COMBO_COLS - 1) / (COMBO_ROWS * COMBO_COLS); return n ? n : 1; }
static void back_combos(const PanelState *s, const int id[2]) {   /* player 1's */
    const PanelFighter *f = &s->p[0];
    back_duel(id[0], id[1], 970, 170);
    nameplate(0, id[0], 16, 596);
    const int h = LIST_H / COMBO_ROWS;
    for (int i = 0; i < COMBO_ROWS * COMBO_COLS; i++) {
        int k = s_page * COMBO_ROWS * COMBO_COLS + i, x = 16 + i / COMBO_ROWS * 612, y = LIST_Y + i % COMBO_ROWS * h;
        if (k >= f->combos) break;
        box(x, y, 596, h - 6, 14, RGB(22, 30, 66), RGB(10, 14, 38), 215, 0, 0);
        x += 14;
        for (int j = 0; j < 10 && f->combo[k][j]; j++) {
            Img *b = f->combo[k][j] <= 22 ? s_button[f->combo[k][j] - 1] : NULL;
            if (!b) continue;
            blit(b, x, y + (h - 6 - b->h) / 2);
            x += b->w + 6;
        }
    }
}
static uint64_t hash(const void *p, size_t n, uint64_t h) {
    for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 1099511628211ull;
    return h;
}
enum { B_NONE, B_TITLE, B_HOME, B_SKILLS, B_COMBOS };
static void back_home(const int id[2]) {
    back_duel(id[0], id[1], 750, 0);
    for (int y = 0; y < TAB_Y - 16; y++) fill(0, y, PANEL_W, 1, C_NIGHT, (uint32_t)(255 * soft(((float)y - 440) / 260)));
    name_of(id[0], 48, 584, 0, 2.5f);
    name_of(id[1], PANEL_W - 48, 584, 1, 2.5f);
}
static void back(int page, const PanelState *s, const int id[2]) {
    int k[4] = {page, page > B_TITLE ? id[0] * 64 + id[1] : 0, page == B_COMBOS ? s_page : 0, s_art};
    uint64_t key = hash(k, sizeof k, 14695981039346656037ull);
    for (int p = 0; p < 2 && page == B_SKILLS; p++) key = hash(s->p[p].skill, sizeof s->p[p].skill, key);
    if (page == B_COMBOS) key = hash(s->p[0].combo, sizeof s->p[0].combo, key);
    if (key != s_back_key) {
        s_back_key = key;
        uint32_t *px = s_px;
        s_px = s_back;
        fill(0, 0, PANEL_W, PANEL_H, C_NIGHT, 255);
        if (s_art) switch (page) {
            case B_TITLE: back_title(); break;
            case B_HOME: back_home(id); break;
            case B_SKILLS: back_skills(s, id); break;
            case B_COMBOS: back_combos(s, id); break;
        }
        fill(0, TAB_Y - 16, PANEL_W, PANEL_H - TAB_Y + 16, C_NIGHT, 255);
        s_px = px;
    }
    memcpy(s_px, s_back, sizeof s_back);
}

/* ---- the screen */
static int s_pages = 1, s_fight, s_timed, s_unlocked;
typedef struct { int x, y, w, h; } Box;
static Box tab_box(int i) { return (Box){16 + i * 406, TAB_Y, 396, TAB_H}; }
static const Box k_next = {928, 16, 296, 116}, k_pause = {370, 640, 500, 120};
static Box cheat_box(int i) { return (Box){16 + i * 302, 792, 302, 132}; }
static int in(Box b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
static void button(Box b, const char *t, int on) {
    box(b.x, b.y, b.w, b.h, 26, on ? RGB(255, 196, 50) : RGB(34, 48, 100), on ? RGB(240, 120, 10) : RGB(18, 26, 64), 255, on ? RGB(255, 236, 160) : RGB(70, 92, 168), 2.5f);
    text_c(b.x + 24, b.w - 48, (float)(b.y + b.h / 2 - 17), t, 1.12f, C_WHITE, on ? RGB(130, 40, 0) : RGB(10, 14, 40));
}

/* the cheats: fill the gauges, the speed (runtime/cheats.c), the fight's clock, unlock everything (runtime/ux.c) */
enum { C_FILL, C_SPEED, C_TIMER, C_UNLOCK, N_CHEAT };
static uint32_t s_sure, s_flash;   /* until when, in ms: a second tap unlocks everything; the "fill" button is lit */
static int until(uint32_t t) { return t && (int32_t)(t - now_ms()) > 0; }
static const int k_sign[N_CHEAT] = {I_HEART, I_FAST, I_CLOCK, I_LOCK};
static void cheat_names(int fight, int timed, int unlocked, const char **name, int *on, int *live) {
    static const char *const speeds[4] = {"Speed", "Speed 1.5x", "Speed 2x", "Speed 2.5x"};
    int speed = *cheat_by_key("p1_speed") & 3, all = unlocked || ux_unlock_all(), sure = until(s_sure) && !all;
    on[C_FILL] = until(s_flash); on[C_SPEED] = speed; on[C_TIMER] = s_no_clock && timed; on[C_UNLOCK] = all || sure;
    live[C_FILL] = fight; live[C_SPEED] = 1; live[C_TIMER] = timed; live[C_UNLOCK] = 1;
    name[C_FILL] = "Fill health + ki";
    name[C_SPEED] = speeds[speed];
    name[C_TIMER] = on[C_TIMER] ? "Time stopped" : "Stop time";
    name[C_UNLOCK] = all ? "All unlocked" : sure ? "No undo! Tap again" : "Unlock all";
}
static void home(const PanelState *s) {   /* one thing stands out: the pause; the cheats are quiet until they are on */
    int lit = panel_buttons() != 0;
    Box b = k_pause;
    box(b.x, b.y, b.w, b.h, (float)b.h / 2, lit ? RGB(255, 226, 120) : RGB(255, 178, 44), lit ? RGB(250, 160, 40) : RGB(242, 112, 10), 255, 0, 0);
    const char *t = !s->fight ? "START" : s->paused ? "RESUME" : "PAUSE";
    int tw = (int)text_w(t, 1.5f), x = b.x + (b.w - tw - 72) / 2;
    sign(!s->fight || s->paused ? I_PLAY : I_PAUSE, x + 24, b.y + b.h / 2, 30, C_WHITE);
    text((float)(x + 72), (float)(b.y + b.h / 2 - 23), t, 1.5f, C_WHITE, RGB(150, 60, 0));
    const char *name[N_CHEAT];
    int on[N_CHEAT], live[N_CHEAT];
    cheat_names(s->fight, s->timed, s->unlocked, name, on, live);
    box(16, cheat_box(0).y, 4 * cheat_box(0).w, cheat_box(0).h, 30, RGB(26, 35, 74), RGB(22, 30, 64), 235, 0, 0);
    for (int i = 0; i < N_CHEAT; i++) {
        b = cheat_box(i);
        int cx = b.x + b.w / 2;
        uint32_t ink = on[i] ? RGB(255, 190, 60) : live[i] ? RGB(206, 216, 242) : RGB(84, 94, 134);
        if (i) fill(b.x - 1, b.y + 30, 2, b.h - 60, RGB(58, 70, 118), 255);
        sign(k_sign[i], i == C_FILL ? cx - 32 : cx, b.y + 46, 28, ink);
        if (i == C_FILL) sign(I_BOLT, cx + 32, b.y + 46, 28, ink);
        text_c(b.x + 16, b.w - 32, (float)b.y + 91, name[i], 0.78f, ink, RGB(22, 30, 64));
    }
}

void panel_draw(uint32_t *px) {
    static PanelState s;   /* (big) */
    pthread_mutex_lock(&s_mx);
    s = s_state;
    char ti[48], tx[160];
    memcpy(ti, s_title, sizeof ti);
    memcpy(tx, s_text, sizeof tx);
    pthread_mutex_unlock(&s_mx);
    s_px = px;
    int fight = s.running && s.fight, id[2];
    for (int i = 0; i < 2; i++) id[i] = s.p[i].id < 0 || s.p[i].id > 42 ? 42 : s.p[i].id;
    s_pages = combo_pages(&s.p[0]);
    if (s_page >= s_pages) s_page = 0;
    s_fight = fight;
    s_timed = s.timed;
    s_unlocked = s.unlocked;
    back(!s_art ? B_NONE : !fight ? B_TITLE : s_tab == T_SKILLS ? B_SKILLS : s_tab == T_COMBOS ? B_COMBOS : B_HOME, &s, id);
    static const char *const tabs[3] = {"HOME", "SKILLS", "COMBOS"};
    for (int i = 0; i < 3; i++) {
        Box b = tab_box(i);
        text_c(b.x, b.w, (float)(b.y + 36), tabs[i], 1.05f, s_tab == i ? C_WHITE : RGB(112, 124, 168), C_NIGHT);
        if (s_tab == i) box(b.x + b.w / 2 - 60, b.y + 84, 120, 8, 4, RGB(255, 170, 40), RGB(255, 170, 40), 255, 0, 0);
    }
    if (!s.running) {
        box(140, 380, 960, 260, 30, C_BLACK, C_BLACK, 170, 0, 0);
        text_c(160, 920, 430, ti, 2.0f, C_GOLD, C_BLACK);
        text_c(160, 920, 550, tx, 1.2f, C_WHITE, C_BLACK);
    } else if (s_tab == T_HOME) {
        for (int y = 400; y < TAB_Y - 16 && !fight; y++) fill(0, y, PANEL_W, 1, C_NIGHT, (uint32_t)(255 * soft(((float)y - 400) / 330)));
        home(&s);
    }
    else if (fight && s_tab == T_COMBOS && s_pages > 1) {
        char n[24];
        snprintf(n, sizeof n, "PAGE %d/%d", s_page + 1, s_pages);
        button(k_next, n, 0);
    } else if (!fight) {
        box(240, 790, 760, 124, 30, C_NIGHT, C_NIGHT, 225, RGB(66, 88, 160), 2.5f);
        text_c(260, 720, 836, s_tab == T_SKILLS ? "Start a fight to see the skills" : "Start a fight to see the combos", 1.1f, C_WHITE, C_BLACK);
    }
}

static void cheat_press(int i) {
    if (i == C_FILL && s_fight) {
        __atomic_store_n(&s_fill, 1, __ATOMIC_RELEASE);
        s_flash = (now_ms() + 400) | 1;
    } else if (i == C_TIMER && s_timed) s_no_clock = !s_no_clock;
    else if (i == C_SPEED) {
        int *v = cheat_by_key("p1_speed");
        *v = (*v + 1) & 3;
        __atomic_store_n(&s_dirty, 1, __ATOMIC_RELEASE);
    } else if (i == C_UNLOCK && !s_unlocked && !ux_unlock_all()) {   /* (for good) */
        if (!until(s_sure)) { s_sure = (now_ms() + 4000) | 1; return; }
        s_sure = 0;
        ux_unlock_toggle(1);
        __atomic_store_n(&s_dirty, 1, __ATOMIC_RELEASE);
    }
}

/* ------------------------------------------------------------------ the Mac's menu: SELECT held, the same cheats in a list */
static volatile int s_menu, s_menu_at;
int panel_menu(void) { return s_menu; }
int panel_fight(void) {
    pthread_mutex_lock(&s_mx);
    int f = !s_state.running || !s_state.fight ? 0 : s_state.paused ? 2 : 1;
    pthread_mutex_unlock(&s_mx);
    return f;
}
uint32_t panel_menu_pad(uint32_t b) {   /* the buttons the game gets; a short SELECT reaches it when let go */
    static uint32_t last, since, tap, until_start, eat;
    static int held, resume;
    uint32_t now = now_ms(), hit = b & ~last;
    last = b;
    eat &= b;   /* (what closed the menu is not the game's) */
    if (s_menu) {
        if (hit & 0x1000u) s_menu_at = (s_menu_at + N_CHEAT - 1) % N_CHEAT;
        if (hit & 0x4000u) s_menu_at = (s_menu_at + 1) % N_CHEAT;
        if (hit & 0x5000u) s_sure = 0;
        int before = ux_unlock_all();
        if (hit & 0x0840u) cheat_press(s_menu_at);   /* cross, START */
        int done = before != ux_unlock_all();        /* (the screen is loaded again: out of its way) */
        if (done || hit & 0x0130u) {                  /* SELECT, triangle, circle */
            s_menu = 0;
            s_sure = 0;
            eat = b;
            if (resume) until_start = (now + 130) | 1;
        }
        return until(until_start) && s_menu ? 0x0800u : 0;
    }
    if (netplay_active()) return b;          /* (no cheats in a match online) */
    if (hit & 0x0100u) { since = now; held = 1; }
    if (held && !(b & 0x0100u)) { held = 0; tap = (now + 100) | 1; }
    if (held && now - since >= 600) {
        held = 0;
        pthread_mutex_lock(&s_mx);
        resume = s_state.fight && !s_state.paused;   /* a fight waits, at the game's own pause */
        s_menu = s_state.running;
        s_unlocked = s_state.unlocked;
        pthread_mutex_unlock(&s_mx);
        if (resume) until_start = (now + 130) | 1;
        eat = b;
    }
    return (b & ~eat & ~0x0100u) | (until(tap) ? 0x0100u : 0) | (until(until_start) ? 0x0800u : 0);
}
void panel_menu_draw(uint32_t *px) {   /* the top left corner, MENU_W x MENU_H */
    pthread_mutex_lock(&s_mx);
    int fight = s_state.fight, timed = s_state.timed, unlocked = s_state.unlocked;
    pthread_mutex_unlock(&s_mx);
    s_fight = fight;
    s_timed = timed;
    s_unlocked = unlocked;
    const char *name[N_CHEAT];
    int on[N_CHEAT], live[N_CHEAT];
    cheat_names(fight, timed, unlocked, name, on, live);
    if (on[C_UNLOCK] && until(s_sure)) name[C_UNLOCK] = "No undo! Press again";
    s_px = px;
    fill(0, 0, MENU_W, MENU_H, C_NIGHT, 255);
    text_c(0, MENU_W, 34, "HACKS", 1.5f, C_GOLD, C_BLACK);
    for (int i = 0; i < N_CHEAT; i++) {
        int y = 108 + i * 92, at = i == s_menu_at;
        if (at) box(28, y, MENU_W - 56, 80, 24, RGB(255, 178, 44), RGB(242, 112, 10), 255, 0, 0);
        uint32_t ink = at ? C_WHITE : on[i] ? RGB(255, 190, 60) : RGB(206, 216, 242);
        if (!live[i]) ink = at ? RGB(250, 214, 170) : RGB(84, 94, 134);
        sign(k_sign[i], 80, y + 40, 24, ink);
        text(124, (float)y + 25, name[i], 1.1f, ink, at ? RGB(150, 60, 0) : C_NIGHT);
    }
    text_c(28, MENU_W - 56, 496, "X / START: choose      SELECT: close", 0.72f, RGB(150, 162, 206), C_NIGHT);
}

void panel_touch(int x, int y) {
    for (int i = 0; i < 3; i++)
        if (in(tab_box(i), x, y)) { s_tab = i; return; }
    if (s_tab == T_COMBOS && s_fight && y < TAB_Y - 16) s_page = (s_page + 1) % s_pages;   /* (anywhere on the list) */
    if (s_tab != T_HOME) return;
    if (in(k_pause, x, y)) s_press = (now_ms() + 130) | 1;
    for (int i = 0; i < N_CHEAT; i++) {
        if (!in(cheat_box(i), x, y)) continue;
        cheat_press(i);
    }
}
