/*
 * The ONLINE menu's lettering. The game's own menu words are pictures (a bold rounded sans: a red gradient, a black
 * outline, a white halo at 74%, a soft shadow to the lower left), so a word it never had needs a picture of ours.
 * Each letter is a few pen strokes (lines and arcs); the distance of a texel to the nearest stroke gives the fill,
 * the outline and the halo. The sizes and colours are those measured on the game's "DRAGON MISSION" picture:
 * 17 texels tall, an outline of 2, a halo of 2, (255,145,134) at the top to (247,12,32) at the bottom.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "online_text.h"
#include "emoji.h"

/* A letter: its width, then strokes on a grid where the capitals go from y 0 to 20 and small letters start at 6.
   Mx,y: the pen down there; Lx,y: a line to there; Acx,cy,rx,ry,a,b: an arc from angle a to b (degrees, clockwise,
   0 to the right), joined to the pen's last place. */
typedef struct { char ch; float w; const char *d; } Glyph;
static const Glyph k_glyph[] = {
    {' ', 6, ""},
    {'A', 16, "M0,20L8,0L16,20M3,13.5L13,13.5"},
    {'B', 14, "M0,0L0,20L9,20A9,15,5,5,90,-90M0,10L9,10M0,0L8.5,0A8.5,5,5,5,-90,90"},
    {'C', 16, "A8.5,10,8.5,10,-42,-318"},
    {'D', 15, "M0,0L0,20L6,20A6,10,9,10,90,-90L0,0"},
    {'E', 13, "M13,0L0,0L0,20L13,20M0,10L12,10"},
    {'F', 12, "M12,0L0,0L0,20M0,10L11,10"},
    {'G', 17, "A8.5,10,8.5,10,-42,-360L10.5,10.5"},
    {'H', 15, "M0,0L0,20M15,0L15,20M0,10L15,10"},
    {'I', 0, "M0,0L0,20"},
    {'J', 10, "M10,0L10,14A5,14,5,6,0,180"},
    {'K', 14, "M0,0L0,20M14,0L0,12M5,8L14,20"},
    {'L', 12, "M0,0L0,20L12,20"},
    {'M', 18, "M0,20L0,0L9,17L18,0L18,20"},
    {'N', 15, "M0,20L0,0L15,20L15,0"},
    {'O', 18, "A9,10,9,10,0,360"},
    {'P', 14, "M0,20L0,0L8.5,0A8.5,5.5,5.5,5.5,-90,90L0,11"},
    {'Q', 18, "A9,10,9,10,0,360M11.5,14.5L18,21"},
    {'R', 14, "M0,20L0,0L8.5,0A8.5,5.2,5.2,5.2,-90,90L0,10.4M8,10.4L14,20"},
    {'S', 14, "A7,5,6.3,5,-25,-270A7,15,7,5,-90,155"},
    {'T', 14, "M0,0L14,0M7,0L7,20"},
    {'U', 15, "M0,0L0,13A7.5,13,7.5,7,180,0L15,0"},
    {'V', 15, "M0,0L7.5,20L15,0"},
    {'W', 23, "M0,0L5.5,20L11.5,2L17.5,20L23,0"},
    {'X', 14, "M0,0L14,20M14,0L0,20"},
    {'Y', 15, "M0,0L7.5,10.5L15,0M7.5,10.5L7.5,20"},
    {'Z', 13, "M0,0L13,0L0,20L13,20"},
    {'\xC1', 16, "M0,20L8,0L16,20M3,13.5L13,13.5M7,-3L10,-6.5"},                /* (accents, as Latin-1) */
    {'\xC3', 16, "M0,20L8,0L16,20M3,13.5L13,13.5M3.5,-3L6.5,-5L9.5,-3L12.5,-5"},
    {'\xC7', 16, "A8.5,10,8.5,10,-42,-318M9,20L7,25"},
    {'\xCD', 0, "M0,0L0,20M-0.5,-3L2.5,-6.5"},
    {'\x01', 19, "M9.5,0L12,7L19,7.3L13.3,11.6L15.4,18.6L9.5,14.5L3.6,18.6L5.7,11.6L0,7.3L7,7L9.5,0"},   /* a star */
    {'0', 13, "A6.5,10,6.5,10,0,360"},
    {'1', 6, "M0,4L6,0L6,20"},
    {'2', 13, "A6.5,5.8,6.3,5.8,-165,35L0,20L13,20"},
    {'3', 13, "A6.3,5,5.8,5,-150,90A6.3,15,6.5,5,-90,150"},
    {'4', 14, "M11,20L11,0L0,14L14,14"},
    {'5', 13, "M12,0L2,0L1,9.5A6.3,13.5,6.5,6.5,-140,150"},
    {'6', 13, "A6.5,13.5,6.5,6.5,0,360M11.5,0.6A11.5,13.5,11.5,13,-95,-180"},
    {'7', 13, "M0,0L13,0L5,20"},
    {'8', 13, "A6.5,5,5.4,5,0,360A6.5,15,6.5,5,-90,270"},
    {'9', 13, "A6.5,6.5,6.5,6.5,0,360M1.5,19.4A1.5,6.5,11.5,13,85,0"},
    {'.', 0, "M0,20L0,20"},
    {',', 1, "M1,20L0,23.5"},
    {':', 0, "M0,7.5L0,7.5M0,19L0,19"},
    {'!', 0, "M0,0L0,13M0,20L0,20"},
    {'\'', 0, "M0,0L0,4"},
    {'-', 7, "M0,11.5L7,11.5"},
    {'_', 12, "M0,22L12,22"},
    {'/', 9, "M9,0L0,20"},
    {'+', 12, "M6,5L6,17M0,11L12,11"},
    {'=', 12, "M0,8L12,8M0,14L12,14"},
    {'?', 11, "A5.5,5.3,5.5,5.3,-170,75L5.5,13.5M5.5,20L5.5,20"},
    {'(', 4, "M4,-1A6,10,6,12,-110,-250"},
    {')', 4, "A-2,10,6,12,-70,70"},
    {'<', 9, "M9,4L0,10.5L9,17"},
    {'>', 9, "M0,4L9,10.5L0,17"},
    {'%', 18, "A4,5,4,5,0,360A14,15,4,5,0,360M14,0L4,20"},
    {'*', 10, "M5,0L5,10M0.5,2.5L9.5,7.5M9.5,2.5L0.5,7.5"},
    {'#', 14, "M5,0L3,20M11,0L9,20M0,6L14,6M0,14L14,14"},
    {'a', 11, "A5.5,13,5.5,7,0,360M11,6L11,20"},
    {'b', 11, "M0,0L0,20A5.5,13,5.5,7,180,540"},
    {'c', 10, "A5.5,13,5.5,7,-42,-318"},
    {'d', 11, "A5.5,13,5.5,7,0,360M11,0L11,20"},
    {'e', 11, "M0,13L11,13A5.5,13,5.5,7,0,-312"},
    {'f', 6, "M6.5,0A6.5,4,4,4,-90,-180L2.5,20M0,6.5L6,6.5"},
    {'g', 11, "A5.5,13,5.5,7,0,360M11,6L11,21A5.5,21,5.5,5,0,150"},
    {'h', 11, "M0,0L0,20M0,12A5.5,12,5.5,6,-180,0L11,20"},
    {'i', 0, "M0,6L0,20M0,0.5L0,0.5"},
    {'j', 2, "M2,6L2,22A-1,22,3,4,0,90M2,0.5L2,0.5"},
    {'k', 10, "M0,0L0,20M9.5,6L0,14.5M3.5,11.5L10,20"},
    {'l', 0, "M0,0L0,20"},
    {'m', 18, "M0,6L0,20M0,11A4.5,11,4.5,5,-180,0L9,20M9,11A13.5,11,4.5,5,-180,0L18,20"},
    {'n', 11, "M0,6L0,20M0,12A5.5,12,5.5,6,-180,0L11,20"},
    {'o', 11, "A5.5,13,5.5,7,0,360"},
    {'p', 11, "M0,6L0,26M0,13A5.5,13,5.5,7,-180,180"},
    {'q', 11, "A5.5,13,5.5,7,0,360M11,6L11,26"},
    {'r', 6, "M0,6L0,20M0,12A6,12,6,6,180,270"},
    {'s', 10, "A5,9.5,4.6,3.5,-25,-270A5,16.5,5,3.5,-90,155"},
    {'t', 6, "M2.5,1L2.5,16.5A6,16.5,3.5,3.5,180,90M0,6.5L6,6.5"},
    {'u', 11, "M0,6L0,14A5.5,14,5.5,6,180,0M11,6L11,20"},
    {'v', 11, "M0,6L5.5,20L11,6"},
    {'w', 17, "M0,6L4.2,20L8.5,7L12.8,20L17,6"},
    {'x', 10, "M0,6L10,20M10,6L0,20"},
    {'y', 11, "M0,6L5.5,20M11,6L5,23.5A2,23,3,3,20,110"},
    {'z', 9, "M0,6L9,6L0,20L9,20"},
};

/* pen: the stroke's radius; cap: the capitals' height on the pen's path; line, halo: how far those reach out of the
   fill; narrow: the letters' width over the grid's; gap: between two letters' fills; top: the first row of fill */
typedef struct { float pen, cap, line, halo, narrow, gap, top, lead; int shadow, plain, height; } Style;
static const Style k_style[OT_STYLES] = {
    [OT_MENU] = {2.05f, 12.9f, 2.0f, 2.3f, 0.96f, 2.4f, 12.0f, 0, 1, 0, 40},
    [OT_TITLE] = {2.95f, 20.2f, 2.3f, 0, 0.95f, 3.0f, 38.0f, 0, 0, 0, 104},
    [OT_HELP] = {0.98f, 13.8f, 0, 0, 0.66f, 1.3f, 3.0f, 26.0f, 0, 1, 78},
    [OT_SMALL] = {1.6f, 11.0f, 1.8f, 2.0f, 0.84f, 2.2f, 13.5f, 0, 1, 0, 40},
    [OT_TINY] = {0.98f, 9.4f, 1.5f, 0, 0.80f, 1.6f, 6.5f, 0, 0, 0, 24},
    [OT_KAME] = {2.05f, 12.9f, 2.4f, 0, 0.96f, 2.6f, 12.0f, 0, 1, 0, 40},
    [OT_PAUSE] = {2.05f, 12.9f, 2.0f, 2.3f, 0.96f, 2.4f, 12.0f, 0, 1, 0, 40},
    [OT_PAUSE_DIM] = {2.05f, 12.9f, 2.0f, 2.3f, 0.96f, 2.4f, 12.0f, 0, 1, 0, 40},
};

/* the palette: 0 clear; 1.. the gradient (GRADS steps) over black (LEVELS amounts); then black; black over the halo;
   the halo over the shadow; the shadow; black over nothing */
enum { GRADS = 24, LEVELS = 6, P_FILL = 1, P_BLACK = P_FILL + GRADS * LEVELS, P_LINE = P_BLACK + 1, LINES = 8,
       P_HALO = P_LINE + LINES, HALOS = 8, SHADES = 6, P_EDGE = P_HALO + HALOS * SHADES, EDGES = 12,
       P_EMOJI = P_EDGE + EDGES };       /* (then the emojis' colours but the clear one) */
_Static_assert(P_EMOJI + sizeof k_emoji_pal / sizeof *k_emoji_pal - 1 <= 256, "the palette is full");
#define HALO_A 0.74f
#define SHADE_A 0.36f

static void put(uint8_t *p, float r, float g, float b, float a) {
    p[0] = (uint8_t)(r + 0.5f), p[1] = (uint8_t)(g + 0.5f), p[2] = (uint8_t)(b + 0.5f), p[3] = (uint8_t)(a * 128.0f + 0.5f);
}

void online_text_palette(uint8_t pal[1024], int style) {
    memset(pal, 0, 1024);
    for (int g = 0; g < GRADS; g++)
        for (int l = 0; l < LEVELS; l++) {
            float t = (float)g / (GRADS - 1), k = (float)(l + 1) / LEVELS;
            if (style == OT_KAME) put(pal + 4 * (P_FILL + g * LEVELS + l), k * (196 - 150 * t), k * (250 - 92 * t), k * 255, 1);   /* (pale cyan to blue) */
            else if (style == OT_TINY || style == OT_PAUSE) put(pal + 4 * (P_FILL + g * LEVELS + l), k * (255 - 18 * t), k * (255 - 12 * t), k * (255 - 4 * t), 1);
            else put(pal + 4 * (P_FILL + g * LEVELS + l), k * (255 - 8 * t), k * (145 - 133 * t), k * (134 - 102 * t), 1);
        }
    const float ink[3] = {style == OT_KAME ? 8.0f : 0, style == OT_KAME ? 24.0f : 0, style == OT_KAME ? 64.0f : 0};   /* (the outline: navy, or black) */
    put(pal + 4 * P_BLACK, ink[0], ink[1], ink[2], 1);
    for (int l = 0; l < LINES; l++) {      /* black, k of it, over the halo */
        float k = (float)(l + 1) / (LINES + 1), a = k + HALO_A * (1 - k), v = 255 * HALO_A * (1 - k) / a;
        put(pal + 4 * (P_LINE + l), v + ink[0] * k, v + ink[1] * k, v + ink[2] * k, a);
    }
    for (int h = 0; h < HALOS; h++)        /* the halo, h of it, over s of the shadow */
        for (int s = 0; s < SHADES; s++) {
            float w = HALO_A * h / (HALOS - 1), d = SHADE_A * s / (SHADES - 1), a = w + d * (1 - w), v = a > 0 ? 255 * w / a : 0;
            put(pal + 4 * (P_HALO + h * SHADES + s), v, v, v, a);
        }
    for (unsigned i = 1; i < sizeof k_emoji_pal / sizeof *k_emoji_pal; i++)
        put(pal + 4 * (P_EMOJI + i - 1), k_emoji_pal[i][0], k_emoji_pal[i][1], k_emoji_pal[i][2], k_emoji_pal[i][3] / 255.0f);
    for (int l = 0; l < EDGES; l++) put(pal + 4 * (P_EDGE + l), ink[0], ink[1], ink[2], (float)(l + 1) / (EDGES + 1));
}

/* the marks of the other Latin-1 letters, about the letter's middle, over a capital (a small letter's: 5.5 lower) */
static const char k_base[] = "AAAAAAACEEEEIIIIDNOOOOO OUUUUY  aaaaaaaceeeeiiii nooooo ouuuuy y", k_sign[] = "`'^~:o ,`'^:`'^: ~`'^~: /`'^:'  `'^~:o ,`'^:`'^: ~`'^~: /`'^:' :";
static const Glyph k_dotless = {'i', 0, "M0,6L0,20"}, k_down[2] = {{'!', 0, "M0,6.5L0,20M0,0L0,0"}, {'?', 11, "A5.5,14.7,5.5,5.3,10,255L5.5,6.5M5.5,0L5.5,0"}};
static const Glyph *mark_of(char ch) {
    static const Glyph k[] = {{'\'', 1, "M-1,-3L2,-6.5"}, {'`', 1, "M1,-3L-2,-6.5"}, {'^', 1, "M-3.5,-3L0,-6L3.5,-3"}, {'~', 1, "M-4.5,-3L-1.5,-5L1.5,-3L4.5,-5"},
                              {':', 1, "M-3,-4.5L-3,-4.5M3,-4.5L3,-4.5"}, {'o', 1, "A0,-5,2,2,0,360"}, {',', 1, "M1,20L-1,25"}};
    uint8_t u = (uint8_t)ch;
    for (unsigned i = 0; u >= 0xc0 && i < sizeof k / sizeof *k; i++) if (k[i].ch == k_sign[u - 0xc0]) return &k[i];
    return NULL;
}
static const Glyph *glyph(char ch) {
    for (unsigned i = 0; i < sizeof k_glyph / sizeof *k_glyph; i++)
        if (k_glyph[i].ch == ch) return &k_glyph[i];
    if (ch == '\xA1' || ch == '\xBF') return &k_down[ch == '\xBF'];
    if ((uint8_t)ch >= 0xc0 && k_base[(uint8_t)ch - 0xc0] == 'i') return &k_dotless;
    if ((uint8_t)ch >= 0xc0 && k_base[(uint8_t)ch - 0xc0] != ' ') return glyph(k_base[(uint8_t)ch - 0xc0]);
    if (ch >= 'a' && ch <= 'z') return glyph((char)(ch - 32));
    return glyph('?');
}

typedef struct { float x0, y0, x1, y1; } Seg;
typedef struct { Seg *s; int n, cap; } Segs;

static void seg(Segs *o, float x0, float y0, float x1, float y1) {
    if (o->n == o->cap) {
        int cap = o->cap ? o->cap * 2 : 256;
        Seg *s = realloc(o->s, (size_t)cap * sizeof *s);
        if (!s) return;
        o->s = s, o->cap = cap;
    }
    o->s[o->n++] = (Seg){x0, y0, x1, y1};
}

/* a letter's strokes at x, y (the pen's path), sx and sy texels a grid unit */
static void strokes(Segs *o, const Glyph *g, float x, float y, float sx, float sy) {
    const char *p = g->d;
    float px = 0, py = 0;
    int down = 0;
    while (*p) {
        char op = *p++;
        float v[6] = {0};
        int n = op == 'A' ? 6 : 2;
        for (int i = 0; i < n; i++) {
            char *end;
            v[i] = strtof(p, &end);
            p = *end == ',' ? end + 1 : end;
        }
        if (op == 'A') {
            enum { STEPS = 22 };
            for (int i = 0; i <= STEPS; i++) {
                float a = (v[4] + (v[5] - v[4]) * i / STEPS) * 0.017453293f;
                float nx = v[0] + v[2] * cosf(a), ny = v[1] + v[3] * sinf(a);
                if (down) seg(o, x + px * sx, y + py * sy, x + nx * sx, y + ny * sy);
                px = nx, py = ny, down = 1;
            }
            down = *p == 'L';   /* (an arc is joined to a line after it, not to another letter part) */
        } else if (op == 'M') {
            px = v[0], py = v[1], down = 1;
            if (*p != 'L' && *p != 'A') seg(o, x + px * sx, y + py * sy, x + px * sx, y + py * sy);
        } else {
            seg(o, x + px * sx, y + py * sy, x + v[0] * sx, y + v[1] * sy);
            px = v[0], py = v[1], down = *p != 'A' || down;
        }
    }
}

/* an emoji: a letter as wide as its picture, dot for dot (twice that in the title's size) */
static int emoji_of(char ch) { int i = (uint8_t)ch - EMOJI_FIRST; return i >= 0 && i < EMOJI_COUNT ? i : -1; }
static int emoji_size(const Style *st) { return st->cap >= 20 ? 2 * EMOJI_N : EMOJI_N; }

static float line_width(const char *s, size_t n, const Style *st, float narrow) {
    float w = 0, u = st->cap / 20.0f * narrow;
    for (size_t i = 0; i < n; i++)
        w += (emoji_of(s[i]) >= 0 ? (float)emoji_size(st) : glyph(s[i])->w * u + (s[i] == ' ' ? 0 : 2 * st->pen)) + (i + 1 < n ? st->gap : 0);
    return w;
}

static float margin(const Style *st) { return st->line + st->halo + (st->shadow ? 3.0f : 1.0f); }

int online_text_height(int style) { return k_style[style].height; }

int online_text_width(const char *s, int style) {
    const Style *st = &k_style[style];
    float w = 0;
    for (const char *p = s;;) {
        size_t n = strcspn(p, "\n");
        float l = line_width(p, n, st, st->narrow);
        if (l > w) w = l;
        if (!p[n]) break;
        p += n + 1;
    }
    return (int)ceilf(w + 2 * margin(st));
}

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* how far each texel's middle is from the nearest stroke, up to far */
static float *distances(const Segs *o, int w, int h, float far) {
    float *d = malloc((size_t)w * (size_t)h * sizeof *d);
    if (!d) return NULL;
    for (int i = 0; i < w * h; i++) d[i] = far * far;
    for (int i = 0; i < o->n; i++) {
        const Seg *s = &o->s[i];
        float dx = s->x1 - s->x0, dy = s->y1 - s->y0, l = dx * dx + dy * dy;
        int x0 = (int)(fminf(s->x0, s->x1) - far), x1 = (int)(fmaxf(s->x0, s->x1) + far) + 1;
        int y0 = (int)(fminf(s->y0, s->y1) - far), y1 = (int)(fmaxf(s->y0, s->y1) + far) + 1;
        for (int y = y0 < 0 ? 0 : y0; y < h && y <= y1; y++)
            for (int x = x0 < 0 ? 0 : x0; x < w && x <= x1; x++) {
                float px = x + 0.5f - s->x0, py = y + 0.5f - s->y0, t = l > 0 ? clamp01((px * dx + py * dy) / l) : 0;
                float ex = px - t * dx, ey = py - t * dy, e = ex * ex + ey * ey;
                if (e < d[y * w + x]) d[y * w + x] = e;
            }
    }
    for (int i = 0; i < w * h; i++) d[i] = sqrtf(d[i]);
    return d;
}

int online_text_draw(const char *s, int style, uint8_t *px, int w, int h) {
    const Style *st = &k_style[style];
    Segs o = {0};
    struct { int x, y, w, i; } em[64];
    int ems = 0;
    float mg = margin(st), want = (float)online_text_width(s, style), squeeze = 1;
    if (want > w) squeeze = (w - 2 * mg) / (want - 2 * mg);   /* (the whole line closed up, pen and gaps as they are drawn below) */
    float block = want > w ? (float)w : want, y = st->top + st->pen;
    for (const char *p = s;;) {
        size_t n = strcspn(p, "\n");
        float x = mg, u = st->cap / 20.0f;
        if (strchr(s, '\n')) x += (block - 2 * mg - line_width(p, n, st, st->narrow) * squeeze) / 2;
        for (size_t i = 0; i < n; i++) {
            const int e = emoji_of(p[i]);
            if (e >= 0) {
                const float wide = (float)emoji_size(st) * squeeze;
                if (ems < 64) {
                    em[ems].x = (int)(x + 0.5f), em[ems].y = (int)(y + (st->cap - (float)emoji_size(st)) / 2 + 0.5f);
                    em[ems].w = (int)(wide + 0.5f), em[ems++].i = e;
                }
                x += wide + st->gap * squeeze;
                continue;
            }
            const Glyph *g = glyph(p[i]);
            float pen = p[i] == ' ' ? 0 : st->pen;
            float adv = (g->w * u * st->narrow + 2 * pen + st->gap) * squeeze;
            float wide = adv - st->gap * squeeze - 2 * pen;
            if (wide < 0) wide = 0;
            strokes(&o, g, x + pen, y, g->w > 0 ? wide / g->w : 0, u);
            const Glyph *mk = g->ch != p[i] ? mark_of(p[i]) : NULL;
            if (mk) strokes(&o, mk, x + pen + wide / 2, y + (g->ch >= 'a' && mk->ch != ',' ? 5.5f * u : 0), u * st->narrow * squeeze, u);
            x += adv;
        }
        if (!p[n]) break;
        p += n + 1;
        y += st->lead;
    }
    memset(px, 0, (size_t)w * (size_t)h);
    float far = st->pen + st->line + st->halo + 6, capt = st->cap + 2 * st->pen - 1;
    float *dist = distances(&o, w, h, far);
    free(o.s);
    if (!dist) return 0;
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) {
            float d = dist[yy * w + xx], fill = clamp01(st->pen + 0.5f - d);
            uint8_t *q = &px[yy * w + xx];
            if (st->plain) {
                int e = (int)(fill * (EDGES + 1) + 0.5f);
                *q = (uint8_t)(e > EDGES ? P_BLACK : e > 0 ? P_EDGE + e - 1 : 0);
                continue;
            }
            float line = clamp01(st->pen + st->line + 0.5f - d);
            int f = (int)(fill * LEVELS + 0.5f);
            if (f > 0) {
                int g = (int)(clamp01((yy - st->top) / capt) * (GRADS - 1) + 0.5f);
                *q = (uint8_t)(P_FILL + g * LEVELS + f - 1);
            } else if (st->halo <= 0) {
                int e = (int)(line * (EDGES + 1) + 0.5f);
                *q = (uint8_t)(e > EDGES ? P_BLACK : e > 0 ? P_EDGE + e - 1 : 0);
            } else {
                int l = (int)(line * (LINES + 1) + 0.5f);
                if (l > LINES) { *q = P_BLACK; continue; }
                if (l > 0) { *q = (uint8_t)(P_LINE + l - 1); continue; }
                float hl = clamp01(st->pen + st->line + st->halo + 0.5f - d), sh = 0;
                if (st->shadow && hl < 1 && yy >= 2 && xx + 2 < w)
                    sh = clamp01((st->pen + st->line + st->halo + 1.6f - dist[(yy - 2) * w + xx + 2]) / 3.5f);
                int hi = (int)(hl * (HALOS - 1) + 0.5f), si = (int)(sh * (SHADES - 1) + 0.5f);
                *q = (uint8_t)(hi | si ? P_HALO + hi * SHADES + si : 0);
            }
        }
    free(dist);
    for (int k = 0; k < ems; k++)
        for (int j = 0, size = emoji_size(st); j < size; j++)
            for (int i = 0; i < em[k].w; i++) {
                int c = k_emoji[em[k].i][j * EMOJI_N / size * EMOJI_N + i * EMOJI_N / em[k].w], xx = em[k].x + i, yy = em[k].y + j;
                if (c && xx >= 0 && xx < w && yy >= 0 && yy < h) px[yy * w + xx] = (uint8_t)(P_EMOJI + c - 1);
            }
    return (int)block;
}
