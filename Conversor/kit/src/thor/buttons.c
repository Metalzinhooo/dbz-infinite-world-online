/* The buttons, drawn as the PS2's. The game's own lists say P K G E B C D for square, triangle, cross, circle, L2, L1, R1
   (its default controls): the bottom screen (panel.c) and the game's own command list (below) show the buttons instead. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "buttons.h"
#include "config.h"

int button_mark(char c, float x, float y) {   /* inside it: pixels from its middle (a button 54 high) */
    float t;
    switch (c) {
        case 'E': t = sqrtf(x * x + y * y); return t > 11.6f && t < 16.2f;
        case 'P': t = fabsf(x) > fabsf(y) ? fabsf(x) : fabsf(y); return t > 10 && t < 14.4f;
        case 'G': t = fabsf(x) > fabsf(y) ? fabsf(x) : fabsf(y); return t < 13.5f && (fabsf(x + y) < 3.4f || fabsf(x - y) < 3.4f);
        case 'K': y -= 4; t = y > 0.866f * fabsf(x) - 0.5f * y ? y : 0.866f * fabsf(x) - 0.5f * y; return t > 5.6f && t < 10;
        case '+': return (fabsf(x) < 1.8f && fabsf(y) < 6.5f) || (fabsf(y) < 1.8f && fabsf(x) < 6.5f);
        case '<': x = -x; break;
        case '^': t = x; x = -y; y = t; break;
        case 'v': t = x; x = y; y = t; break;
    }
    return (x > 0 && x < 15 && fabsf(y) < 15 - x) || (x > -14 && x <= 0 && fabsf(y) < 5.5f);
}
uint32_t button_color(char c) {   /* 0xBBGGRR */
    switch (c) {
        case 'P': return 0xD782FFu;
        case 'K': return 0x96E446u;
        case 'G': return 0xFFA578u;
        case 'E': return 0x645CFFu;
        case '+': return 0xD6C4BEu;
    }
    return 0xFFFFFFu;
}

/* ---- the game's sheets of buttons (216 x 168, known by their upload's hash): painted over as the texture is decoded,
   SCALE times bigger. Each button: its place, width, what is on it. */
/* what is on a button of the player's own: words in the port's letters (font.bin, 48 x 60 a letter, the capitals from row 17 to 45) */
extern const uint8_t k_thor_font[];
const char *plat_key_name(int sc);
static const char *button_word(char c) {                 /* NULL: the PS2's sign */
    static const char *const xbox[16] = {"", "", "", "", "Y", "B", "A", "X", "LB", "RB", "LT", "RT", "", "", "LS", "RS"};
    static const char *const ns[16] = {"", "", "", "", "X", "A", "B", "Y", "L", "R", "ZL", "ZR", "", "", "LS", "RS"};
    const int kind = input_kind(), in = c == 'P' ? IN_SQUARE : c == 'K' ? IN_TRIANGLE : c == 'G' ? IN_CROSS : c == 'E' ? IN_CIRCLE : c == 'l' ? IN_L1 : c == 'L' ? IN_L2 : c == 'R' ? IN_R1 : -1;
    if (kind == IK_SONY || in < 0) return NULL;
    const char *s = "";
    if (kind == IK_KEYS) { const int sc = input_key(in); if (sc && !(sc >= 79 && sc <= 82)) { static char hold[16][24]; static int at; char *o = hold[at = (at + 1) & 15]; strncpy(o, plat_key_name(sc), 23), s = o; } }
    else { const int b = input_button(in); if (b >= 0) s = (kind == IK_XBOX ? xbox : ns)[b]; }
    return *s ? s : NULL;
}
static uint32_t word_color(char c) {
    const char *s = button_word(c);
    if (input_kind() != IK_XBOX || !s || s[1]) return 0xFFFFFFu;
    return *s == 'A' ? 0x54D670u : *s == 'B' ? 0x4C54FFu : *s == 'X' ? 0xFF9C48u : 0x2CC8FFu;
}
static int word_mark(const char *s, float x, float y, float high, float wide) {      /* high: the capitals' height; closed up to wide */
    float w = 0, k = high / 29;
    for (const char *p = s; *p; p++) w += (float)k_thor_font[(uint8_t)*p > 32 && (uint8_t)*p < 127 ? *p - 32 : '?' - 32];
    float kx = w * k > wide ? wide / w : k;
    x = x / kx + w / 2, y = y / k + 31;
    if (y < 0 || y >= 60) return 0;
    for (const char *p = s; *p; p++) {
        const int g = (uint8_t)*p > 32 && (uint8_t)*p < 127 ? *p - 32 : '?' - 32;
        const float adv = (float)k_thor_font[g];
        if (x >= 0 && x < adv) { const int i = (int)(x + 8); return i < 48 && (k_thor_font[95 + g * 48 * 60 + (int)y * 48 + i] >> 4) > 7; }
        x -= adv;
    }
    return 0;
}
enum { SCALE = 4, SW = 216, SH = 168 };
typedef struct { uint8_t x, y, w; const char *t; } Cell;
static const Cell k_list[] = {
    {0, 0, 24, "<"}, {24, 0, 40, "<P"}, {64, 0, 64, "<P+K"}, {128, 0, 48, "P+K"}, {176, 0, 40, "<E"},
    {0, 24, 24, ">"}, {24, 24, 40, "<K"}, {128, 24, 48, "E+G"}, {176, 24, 40, ">E"},
    {0, 48, 24, "P"}, {24, 48, 40, "^E"}, {128, 48, 48, "P+G"},
    {0, 72, 24, "K"}, {24, 72, 40, ">P"}, {64, 72, 64, ">P+K"},
    {0, 96, 24, "G"}, {24, 96, 40, ">K"}, {0, 120, 24, "E"}, {24, 120, 40, "vE"},
    {0, 144, 24, "L2"}, {24, 144, 24, "L1"}, {48, 144, 24, "R1"}, {0, 0, 0, NULL}};
static const Cell k_list2[] = {
    {0, 0, 24, "<"}, {24, 0, 40, "<P"}, {64, 0, 64, "<P+K"}, {128, 0, 48, "P+K"}, {176, 0, 40, "<E"},
    {0, 24, 24, ">"}, {24, 24, 40, "<K"}, {64, 24, 64, "<P+G"}, {128, 24, 48, "P+G"}, {176, 24, 40, ">E"},
    {0, 48, 24, "P"}, {24, 48, 40, "<G"}, {64, 48, 64, "<K+G"}, {128, 48, 48, "K+G"},
    {0, 72, 24, "K"}, {24, 72, 40, ">P"}, {64, 72, 64, ">P+K"}, {128, 72, 72, "P+K+G"},
    {0, 96, 24, "G"}, {24, 96, 40, ">K"}, {64, 96, 64, ">P+G"}, {128, 96, 88, "P+K+G+E"},
    {0, 120, 24, "E"}, {24, 120, 40, ">G"}, {64, 120, 64, ">K+G"}, {128, 120, 40, "vG"}, {168, 120, 40, "^G"}, {0, 0, 0, NULL}};
static const struct { uint64_t hash; const Cell *cells; } k_sheet[] = {
    {0x9f85a76892d76505ull, k_list}, {0xfe593ebb06a8deefull, k_list}, {0xa9c2c0db90cf73adull, k_list2}};

static float seg(float x, float y, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - ax - t * dx, y - ay - t * dy);
}
static int letter(char c, float x, float y) {   /* L R 1 2, 16 x 24 about its middle */
    static const struct { char c; int8_t a[4]; } k[] = {
        {'L', {-6, -10, -6, 10}}, {'L', {-6, 10, 7, 10}},
        {'R', {-6, -10, -6, 11}}, {'R', {-6, -10, 3, -10}}, {'R', {3, -10, 7, -6}}, {'R', {7, -6, 7, -3}}, {'R', {7, -3, 3, 1}}, {'R', {3, 1, -6, 1}}, {'R', {1, 1, 8, 11}},
        {'1', {1, -10, 1, 11}}, {'1', {1, -10, -5, -5}},
        {'2', {-6, -7, -2, -10}}, {'2', {-2, -10, 3, -10}}, {'2', {3, -10, 7, -6}}, {'2', {7, -6, 6, -2}}, {'2', {6, -2, -6, 10}}, {'2', {-6, 10, 7, 10}}};
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++)
        if (k[i].c == c && seg(x, y, k[i].a[0], k[i].a[1], k[i].a[2], k[i].a[3]) < 2.6f) return 1;
    return 0;
}
static void cell(uint32_t *px, uint32_t W, const Cell *c) {
    const float u = 54.0f / (19.0f * SCALE), ux = u * 1.21f, h = 54, full = ((float)c->w - 2) * SCALE * ux;   /* (u: a pixel, in 54ths of the button; the game's lists are shown 1.21 times as wide) */
    const int n = (int)strlen(c->t), word = *c->t == 'L' || *c->t == 'R';
    float need = 0, r = word ? 16 : h / 2;
    for (int k = 0; k < n; k++) need += c->t[k] == '+' ? 18 : word ? 20 : 40;
    const float most = word ? 66 : need + 14 + 14 * (float)(n - 1), w = full < most ? full : most;
    const float gap = word || n < 2 ? 0 : (w - 14 - need) / (float)(n - 1);
    const char *shoulder = word ? button_word(c->t[0] == 'R' ? 'R' : c->t[1] == '1' ? 'l' : 'L') : NULL, *own_word[8] = {0};
    uint32_t own_color[8] = {0};
    for (int k = 0; k < n && k < 8 && !word; k++) own_word[k] = button_word(c->t[k]), own_color[k] = word_color(c->t[k]);
    for (int y = 0; y < 24 * SCALE; y++)
        for (int x = 0; x < c->w * SCALE; x++) {
            float R = 0, G = 0, B = 0, cov = 0;
            for (int q = 0; q < 16; q++) {
                float X = ((float)x + (float)(q & 3) / 4 + 0.125f - SCALE) * ux - (full - w) / 2, Y = ((float)y + (float)(q >> 2) / 4 + 0.125f - 2 * SCALE) * u;
                float qx = fabsf(X - w / 2) - w / 2 + r, qy = fabsf(Y - h / 2) - h / 2 + r;
                float d = (qx > 0 && qy > 0 ? hypotf(qx, qy) : qx > qy ? qx : qy) - r;
                if (d > 0) continue;
                float g = Y / h, cr = 72 - 50 * g, cg = 76 - 52 * g, cb = 92 - 58 * g, at = (w - need - gap * (float)(n - 1)) / 2;
                if (d > -2.6f) { cr = 140; cg = 146; cb = 168; }
                for (int k = 0; k < n; k++) {
                    float cw = c->t[k] == '+' ? 18 : word ? 20 : 40;
                    float mx = X - at - cw / 2, my = Y - h / 2;
                    const char *own = word ? k ? NULL : shoulder : own_word[k];
                    if (own) {
                        if (word ? word_mark(own, X - w / 2, my, 27, w - 14) : fabsf(mx) <= 20 && word_mark(own, mx, my, own[1] ? 24 : 32, 38)) {
                            const uint32_t q_ = word ? 0xFFFFFFu : own_color[k];
                            cr = (float)(q_ & 255); cg = (float)(q_ >> 8 & 255); cb = (float)(q_ >> 16 & 255);
                        }
                    } else if (word && shoulder) {
                    } else if (word ? letter(c->t[k], mx, my) : (fabsf(mx) <= 20 && button_mark(c->t[k], mx, my))) {
                        uint32_t m = word ? 0xFFFFFFu : button_color(c->t[k]);
                        cr = (float)(m & 255); cg = (float)(m >> 8 & 255); cb = (float)(m >> 16 & 255);
                    }
                    at += cw + gap;
                }
                R += cr; G += cg; B += cb; cov++;
            }
            uint32_t o = 0;
            if (cov > 0) o = (uint32_t)(R / cov) | (uint32_t)(G / cov) << 8 | (uint32_t)(B / cov) << 16 | (uint32_t)(cov * 8) << 24;   /* (the PS2's alpha: 128 is solid) */
            px[(c->y * SCALE + (uint32_t)y) * W + c->x * SCALE + (uint32_t)x] = o;
        }
}

/* ---- the skills' descriptions (pictures of text, known the same way): the letters in them. Each run: the letter, its
   place, how many side by side. */
static const struct { uint64_t hash; struct { char c; uint8_t x, y, n; } run[4]; } k_text[] = {
    {0x106bc73aee7fbc0aull, {{'E', 13, 0, 1}, {'E', 55, 0, 1}}},
    {0x84e10dac701dcdb8ull, {{'E', 13, 0, 1}, {'E', 55, 0, 1}}},
    {0x8ca6523412090ab1ull, {{'E', 13, 0, 1}, {'E', 55, 0, 1}}},
    {0x76a482b9afb86aa7ull, {{'E', 13, 0, 4}, {'E', 61, 0, 1}, {'E', 103, 0, 4}, {'E', 151, 0, 1}}},
    {0xe397d7cbf26660a5ull, {{'E', 13, 0, 8}, {'E', 13, 24, 8}}},
    {0x646c4e1f3213342dull, {{'E', 13, 0, 3}, {'E', 73, 0, 3}}},
    {0x4155cf05658ccb5ull, {{'E', 13, 0, 2}, {'E', 64, 0, 2}}},
    {0x80b08a76bd81e12aull, {{'E', 13, 0, 1}}},
    {0x872c0b484db9974ull, {{'E', 13, 0, 1}}},
    {0xd0914c649fe30a6dull, {{'E', 13, 0, 1}}},
    {0xd782d833d4063d8aull, {{'E', 13, 0, 1}}},
    {0xdc7ec3e7a2137547ull, {{'E', 13, 0, 1}}},
    {0xbd28e72cea49e8bfull, {{'E', 13, 0, 1}}},
    {0x93691111f630201full, {{'E', 13, 0, 1}}},
    {0xf96b877edd3db54dull, {{'E', 13, 0, 1}}},
    {0x623b9c0fc66873ddull, {{'E', 13, 0, 1}}},
    {0xe19ac08667fe376full, {{'P', 1, 0, 4}, {'E', 78, 0, 1}, {'K', 13, 24, 2}, {'E', 70, 24, 1}}},
    {0x6b25bfcf5d8db16dull, {{'P', 1, 0, 4}, {'E', 78, 0, 1}, {'K', 13, 24, 2}, {'E', 70, 24, 1}}},
    {0x750c5b99e6ce087bull, {{'K', 1, 0, 4}, {'E', 74, 0, 1}, {'P', 13, 24, 2}, {'E', 72, 24, 1}}},
    {0xff29b4cfbab5f871ull, {{'K', 1, 0, 4}, {'E', 74, 0, 1}, {'P', 13, 24, 2}, {'E', 72, 24, 1}}},
    {0x8c36ac09b24a4470ull, {{'G', 1, 48, 1}}}};
static void text_mark(uint32_t *px, uint32_t W, char c, int x0, int y0, int pitch) {   /* over a letter 15 rows high */
    const char *own = button_word(c);
    const uint32_t own_color = word_color(c);
    const float u = 54.0f / (10.9f * SCALE);
    for (int y = 3 * SCALE; y < 22 * SCALE; y++)
        for (int x = 0; x < pitch * SCALE; x++) {
            float R = 0, G = 0, B = 0, cov = 0;
            for (int q = 0; q < 16; q++) {
                float X = ((float)x + (float)(q & 3) / 4 + 0.125f - (float)(pitch * SCALE) / 2) * u * 10.9f / (float)pitch, Y = ((float)y + (float)(q >> 2) / 4 + 0.125f - 12.5f * SCALE) * u;
                if (hypotf(X, Y) > 27) continue;
                uint32_t m = own ? word_mark(own, X, Y, own[1] ? 25 : 32, 44) ? own_color : 0x281C1Au : button_mark(c, X / 1.25f, Y / 1.25f) ? button_color(c) : 0x281C1Au;
                R += (float)(m & 255); G += (float)(m >> 8 & 255); B += (float)(m >> 16 & 255); cov++;
            }
            px[(uint32_t)(y0 * SCALE + y) * W + (uint32_t)(x0 * SCALE + x)] = cov > 0 ? (uint32_t)(R / cov) | (uint32_t)(G / cov) << 8 | (uint32_t)(B / cov) << 16 | (uint32_t)(cov * 8) << 24 : 0;
        }
}

static uint32_t *bigger(uint32_t **pixels, uint32_t tw, uint32_t th) {
    const uint32_t W = tw * SCALE, H = th * SCALE;
    uint32_t *p = malloc((size_t)W * H * 4);
    if (!p) return NULL;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++) p[y * W + x] = (*pixels)[y / SCALE * tw + x / SCALE];
    free(*pixels);
    return *pixels = p;
}
/* a picture of text made bigger keeps its soft edges: its alpha between the texels */
static void soft(uint32_t *p, uint32_t tw, uint32_t th, uint32_t pw, uint32_t ph) {   /* pw x ph: the picture in the texture */
    const uint32_t W = tw * SCALE;
    uint8_t *a = malloc((size_t)tw * th);
    if (!a) return;
    for (uint32_t y = 0; y < th; y++)
        for (uint32_t x = 0; x < tw; x++) a[y * tw + x] = (uint8_t)(p[y * SCALE * W + x * SCALE] >> 24);
    for (uint32_t y = 0; y < ph * SCALE; y++)
        for (uint32_t x = 0; x < pw * SCALE; x++) {
            float fx = ((float)x + 0.5f) / SCALE - 0.5f, fy = ((float)y + 0.5f) / SCALE - 0.5f;
            int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
            float v = 0;
            for (int q = 0; q < 4; q++) {
                int xx = x0 + (q & 1), yy = y0 + (q >> 1);
                if (xx < 0 || yy < 0 || xx >= (int)pw || yy >= (int)ph) continue;
                v += (float)a[yy * (int)tw + xx] * (q & 1 ? fx - (float)x0 : 1 - fx + (float)x0) * (q >> 1 ? fy - (float)y0 : 1 - fy + (float)y0);
            }
            p[y * W + x] = (p[y * W + x] & 0xFFFFFFu) | (uint32_t)v << 24;
        }
    free(a);
}
int buttons_texture(uint64_t hash, uint32_t **pixels, uint32_t tw, uint32_t th, uint32_t pw, uint32_t ph, int relief) {
    if (!hash) return 1;
    for (unsigned i = 0; i < sizeof k_sheet / sizeof *k_sheet; i++) {
        if (hash != k_sheet[i].hash || tw < SW || th < SH) continue;
        uint32_t *p = bigger(pixels, tw, th);
        if (!p) return 1;
        for (const Cell *c = k_sheet[i].cells; c->t; c++) cell(p, tw * SCALE, c);
        return SCALE;
    }
    for (unsigned i = 0; i < sizeof k_text / sizeof *k_text; i++) {
        if (hash != k_text[i].hash || tw < 112 || th < 48) continue;
        uint32_t *p = bigger(pixels, tw, th);
        if (!p) return 1;
        const uint32_t sw = pw + (relief ? 2u : 0u);
        soft(p, tw, th, sw < tw ? sw : tw, ph < th ? ph : th);
        for (int r = 0; r < 4 && k_text[i].run[r].n; r++)
            for (int k = 0; k < k_text[i].run[r].n; k++) {
                const char c = k_text[i].run[r].c;
                const int pitch = c == 'K' ? 8 : 9;
                if (!k)   /* (the first letter's soft edge) */
                    for (int y = 0; y < 24 * SCALE; y++)
                        for (int x = -SCALE * 3 / 2; x < 0; x++) {
                            int at = (k_text[i].run[r].x + (relief ? 1 : 0)) * SCALE + x;
                            if (at >= 0) p[(uint32_t)(k_text[i].run[r].y * SCALE + y) * tw * SCALE + (uint32_t)at] = 0;
                        }
                text_mark(p, tw * SCALE, c, k_text[i].run[r].x + (relief ? 1 : 0) + k * pitch, k_text[i].run[r].y, pitch);
            }
        return SCALE;
    }
    return 1;
}
