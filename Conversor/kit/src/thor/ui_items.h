/* The shop's pictures of what it sells: the fighter himself in the suits, turning, and within the auras (when his model
   cannot be read, simple drawings: the auras moving around a shadow, the suits). An item is known by its
   icon (S and the skin's number, A and the aura's, M and the colour of magic's: runtime/skins.h). (only ui.c includes it) */
#include "../runtime/skins.h"
#include "ui_items3d.h"
static float n1(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65535.f; }
static float n2(float x, float y) {
    const float fx = floorf(x), fy = floorf(y);
    const int i = (int)fx, j = (int)fy;
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
    return (n1(i, j) * (1 - u) + n1(i + 1, j) * u) * (1 - v) + (n1(i, j + 1) * (1 - u) + n1(i + 1, j + 1) * u) * v;
}
static float near0(float d, float w) { return d < 0 ? -d < w ? 1 + d / w : 0 : d < w ? 1 - d / w : 0; }
static void glow(float *c, float r, float g, float b, float k) { if (k > 0) c[0] += r * k, c[1] += g * k, c[2] += b * k; }
static float hue(int i, float at) { return .5f + .5f * cosf(6.28318f * (at + (i == 1 ? .67f : i == 2 ? .33f : 0))); }
/* the game's flame, as it is around a fighter in a fight: thin wisps, seen through, that climb close to him and lean a little out.
   One for all the auras, that differ in colour alone: of each place how much light, and how much of it is the heart's.
   x -1 to 1 across, the rows from the top down to his feet */
#ifndef AURA_W
enum { AURA_W = 128, AURA_H = 112 };
#endif
static void wisp(float f[AURA_H][AURA_W][2], float x, float y, float lean, float tall, float wide, float k) {
    const int top = (int)((1 - y - tall) * (AURA_H - 1)), low = (int)((1 - y) * (AURA_H - 1));
    for (int j = top < 0 ? 0 : top; j <= low && j < AURA_H; j++) {
        const float s = clamp01((1 - (float)j / (AURA_H - 1) - y) / tall), w = wide * (.25f + .75f * clamp01(s * 5)) * (1 - s * s), c = x + lean * s * s;
        const float a = k * clamp01(s * 4) * (1 - s);
        for (int i = (int)((c - w + 1) * .5f * (AURA_W - 1)); i <= (int)((c + w + 1) * .5f * (AURA_W - 1)) + 1; i++) {
            if (i < 0 || i >= AURA_W) continue;
            const float d = 1 - fabsf((float)i / (AURA_W - 1) * 2 - 1 - c) / (w + .008f);
            if (d <= 0) continue;
            f[j][i][0] += a * d * (1 - f[j][i][0]), f[j][i][1] += a * d * d * .5f;
        }
    }
}
static void aura_field(float t, float f[AURA_H][AURA_W][2]) {
    for (int j = 0; j < AURA_H; j++) {                   /* a breath of light by his body */
        const float y = 1 - (float)j / (AURA_H - 1), w = (.40f - .10f * y) * (1 - clamp01((y - .62f) / .36f) * clamp01((y - .62f) / .36f));
        for (int i = 0; i < AURA_W; i++) {
            const float a = clamp01(1 - fabsf((float)i / (AURA_W - 1) * 2 - 1) / (w + .001f));
            f[j][i][0] = .24f * a * clamp01(y * 7) * (1 - .5f * y), f[j][i][1] = .55f * a;
        }
    }
    for (int n = 0; n < 120; n++) {
        const float age = t * (1.15f + .8f * n1(n, 1)) + n1(n, 2) * 9, life = age - floorf(age);
        const int q = (int)floorf(age) % 4096;
        const float side = n & 1 ? 1.f : -1.f, up = n1(n, q + 7), y = .01f + .62f * up * (.35f + .65f * up) + life * .16f;
        const float out = (.10f + .38f * n1(n + 200, q)) * (1 - .78f * up * up), tall = (.18f + .24f * n1(n + 400, q)) * (1 - .25f * up);
        wisp(f, side * out, y, side * (.13f * (1 - y * 2.3f)) * (.4f + n1(n + 600, q)), tall, .018f + .040f * n1(n + 800, q), .60f * sinf(3.14159f * life));
    }
}
static void aura_tint(int kind, const float f[2], float t, float c[4]) {
    const AuraLook *l = &k_aura[kind];
    const float k = clamp01(f[0] * 1.25f), in = clamp01(f[1]) * clamp01(f[1]) * .5f;
    for (int i = 0; i < 3; i++) {
        const float edge = l->hue > 0 ? .34f + .66f * hue(i, .11f * t) : l->edge[i], heart = l->hue > 0 ? .72f + .28f * hue(i, .11f * t + .1f) : l->heart[i];
        c[i] = (edge + (heart - edge) * in) * k;
    }
    c[3] = k * .7f;
}
/* a small picture of light, over what is there: its sides fade out */
enum { GW = 64, GH = 56 };
static void pour(const float g[GH][GW][4], int x0, int y0, int w, int h) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float u = (float)x * (GW - 1.01f) / (float)w, v = (float)y * (GH - 1.01f) / (float)h, a = u - (float)(int)u, b = v - (float)(int)v;
            const float (*p)[4] = &g[(int)v][(int)u], (*q)[4] = &g[(int)v + 1][(int)u];
            float c[4];
            for (int i = 0; i < 4; i++) c[i] = (p[0][i] * (1 - a) + p[1][i] * a) * (1 - b) + (q[0][i] * (1 - a) + q[1][i] * a) * b;
            const int X = x0 + x, Y = y0 + y;
            if (X < 0 || Y < 0 || X >= UI_W || Y >= UI_H) continue;
            const float edge = clamp01((float)(x < w - 1 - x ? x : w - 1 - x) / 10) * clamp01((float)(y < h - 1 - y ? y : h - 1 - y) / 6);
            uint8_t *o = (uint8_t *)&U[Y * UI_W + X];
            for (int i = 0; i < 3; i++) { const float z = (float)o[i] * (1 - c[3] * edge) + c[i] * 255 * edge; o[i] = (uint8_t)(z > 255 ? 255 : z); }
        }
}
/* a colour of magic: a wave of it leaving a ball. x and y 0 to 1 */
static void magic_at_(int kind, float x, float y, float t, float c[4]) {
    float edge[3], heart[3];
    for (int i = 0; i < 3; i++) {
        edge[i] = kind == MAGIC_RAINBOW ? hue(i, x * .8f - t * .6f) : k_magic[kind].edge[i];
        heart[i] = k_magic[kind].heart[i];
    }
    const float dx = (x - .27f) * 1.14f, dy = y - .5f, d = sqrtf(dx * dx + dy * dy), a = n2(x * 9 - t * 9 + 5000, y * 7 + 30), pulse = 1 + .05f * sinf(t * 9);
    const float ball = .20f * pulse + (a - .5f) * .03f, wide = x > .27f ? .115f * pulse + (a - .5f) * .06f + .05f * clamp01((x - .62f) * 2.6f) : 0;
    const float in = fmaxf(clamp01((ball - d) * 9), wide > 0 ? clamp01((wide - fabsf(dy)) * 11) : 0);
    const float off = fminf(fmaxf(d - ball, 0), wide > 0 ? fmaxf(fabsf(dy) - wide, 0) : 9), far = expf(-off * 13) * (.75f + .5f * n2(x * 6 - t * 6 + 3000, y * 14));
    const float core = clamp01(in * 1.7f - .55f), rim = clamp01(in * 2.4f);
    for (int i = 0; i < 3; i++) c[i] = (edge[i] * (far * (1 - rim) + rim * 1.05f)) * (1 - core) + heart[i] * core;
    c[3] = clamp01(far * .45f + rim);
    const float sx = x * 9 - t * 3.2f + 5000, sy = y * 8 + 50;                /* sparks that it leaves behind */
    if (n1((int)sx, (int)sy + 90 * kind) > .74f) glow(c, heart[0], heart[1], heart[2], near0(fabsf(sx - floorf(sx) - .5f) * .7f + fabsf(sy - floorf(sy) - .5f) * 1.5f, .26f) * (1 - rim));
    for (int i = 0; i < 2; i++) {                                             /* and lightning around the ball */
        const int z = (int)(t * 9 + (float)i * 4.3f);
        const float turn = atan2f(dy, dx) * 1.6f + (float)(z % 50), r = ball + .05f + (n2(turn * 3 + 400, (float)(z % 97)) - .5f) * .12f;
        if (n1(z, i + 7) > .4f && n2(turn * .8f + 90, (float)i) > .45f) glow(c, heart[0], heart[1], heart[2], near0(d - r, .018f) * .9f);
    }
}
static void item_magic(int kind, int x0, int y0, int w, int h) {
    static float g[MAGICS + 1][GH][GW][4];
    static uint32_t at[MAGICS + 1];
    const uint32_t now = now_ms();
    if (!at[kind] || now - at[kind] > 50) {
        at[kind] = now;
        for (int j = 0; j < GH; j++)
            for (int i = 0; i < GW; i++) magic_at_(kind, (float)i / (GW - 1), (float)j / (GH - 1), (float)(now % 600000) * .001f, g[kind][j][i]);
    }
    pour(g[kind], x0, y0, w, h);
}
static void item_aura(int kind, int x0, int y0, int w, int h, int focus) {
    static float f[AURA_H][AURA_W][2];
    static uint32_t at;
    if (kind < 1 || kind > AURAS) return;
    const uint32_t now = now_ms();
    const float t = (float)(now % 600000) * .001f;
    if (!at || now - at > 45) at = now, aura_field(t, f);
    for (int y = 0; y < h; y++) {
        const int Y = y0 + y;
        if (Y < 0 || Y >= UI_H) continue;
        const float v = (float)y * (AURA_H - 1.01f) / (float)h, b = v - (float)(int)v, low = clamp01((float)(h - 1 - y) / 6) * clamp01((float)y / 6);
        const float (*p)[2] = f[(int)v], (*q)[2] = f[(int)v + 1];
        for (int x = 0; x < w; x++) {
            const int X = x0 + x;
            if (X < 0 || X >= UI_W) continue;
            const float u = (float)x * (AURA_W - 1.01f) / (float)w, a = u - (float)(int)u;
            const int i = (int)u;
            float s[2], c[4];
            for (int n = 0; n < 2; n++) s[n] = (p[i][n] * (1 - a) + p[i + 1][n] * a) * (1 - b) + (q[i][n] * (1 - a) + q[i + 1][n] * a) * b;
            if (s[0] < .004f) continue;
            s[0] *= low * clamp01((float)(x < w - 1 - x ? x : w - 1 - x) / 10);
            aura_tint(kind, s, t + 5.f * (float)y / (float)h, c);
            uint8_t *o = (uint8_t *)&U[Y * UI_W + X];
            for (int n = 0; n < 3; n++) { const float z = (float)o[n] * (1 - c[3]) + c[n] * 255; o[n] = (uint8_t)(z > 255 ? 255 : z); }
        }
    }
    if (item_fighter(0, x0, y0, w, h, focus, k_aura[kind].edge, .08f)) return;
    const float cx = (float)(x0 + w / 2), by = (float)(y0 + h), s = (float)h / 142;       /* the shadow of a fighter */
    static const float body[13][2] = {{-.34f, -.62f}, {.34f, -.62f}, {.62f, -.2f}, {.46f, -.08f}, {.26f, -.34f}, {.24f, .12f}, {.42f, 1}, {.16f, 1}, {0, .34f}, {-.16f, 1}, {-.42f, 1}, {-.24f, .12f}, {-.26f, -.34f}};
    static const float arm[4][2] = {{-.34f, -.62f}, {-.62f, -.2f}, {-.46f, -.08f}, {-.2f, -.4f}};
    const uint32_t ink = RGB(16, 14, 30);
    poly(body, 13, cx, by - 48 * s, 44 * s, ink), poly(arm, 4, cx, by - 48 * s, 44 * s, ink);
    disc(cx, by - 86 * s, 11 * s, ink, ink, 0, 0);
}
/* the driving lesson's: him in those clothes, down to the belt */
static void item_lesson(int skin, int x0, int y0, int w, int h) {
    const int post = skin == SKIN_POSTBOY;
    const float cx = (float)(x0 + w / 2), cy = (float)(y0 + h / 2 - 10);
    const uint32_t dark = RGB(20, 18, 32), cloth = post ? RGB(252, 200, 28) : RGB(222, 58, 34), skin_c = post ? RGB(126, 172, 58) : RGB(244, 196, 150), sleeve = post ? RGB(148, 70, 184) : skin_c;
    for (int d = -1; d <= 1; d += 2) {                                  /* arms, and the sleeves over them */
        box((int)cx + d * 47 - 9, (int)cy + 34, 18, 38, 8, sleeve, mix(sleeve, dark, 60), 255, dark, 1.5f);
        const float p[4][2] = {{(float)d * .5f, .40f}, {(float)d * .92f, .56f}, {(float)d * 1.06f, 1.02f}, {(float)d * .60f, 1.06f}};
        poly(p, 4, cx, cy, 56, mix(cloth, dark, 40));
    }
    box((int)cx - 36, (int)cy + 66, 72, 16, 4, RGB(76, 124, 176), RGB(52, 86, 130), 255, dark, 1.5f);          /* jeans */
    box((int)cx - 38, (int)cy + 20, 76, 50, 12, cloth, mix(cloth, dark, 45), 255, dark, 2);
    if (post) {
        box((int)cx - 19, (int)cy + 18, 38, 13, 6, skin_c, skin_c, 255, RGB(148, 70, 184), 3);
        text(cx, cy + 47, "POSTBOY", 9, RGB(170, 180, 255), MID, 62);
        for (int d = -1; d <= 1; d += 2) { const float p[3][2] = {{(float)d * .6f, .30f}, {(float)d * 1.35f, -.35f}, {(float)d * .7f, -.12f}}; poly(p, 3, cx, cy, 30, skin_c); }
        const float brim[4][2] = {{.55f, -.60f}, {1.75f, -.42f}, {1.72f, -.24f}, {.55f, -.16f}};
        poly(brim, 4, cx, cy, 28, RGB(244, 116, 32));
        disc(cx, cy, 24, skin_c, mix(skin_c, dark, 60), dark, 1.5f);
        const float cap[9][2] = {{-1, -.12f}, {-.96f, -.55f}, {-.66f, -.95f}, {-.22f, -1.14f}, {.22f, -1.14f}, {.66f, -.95f}, {.96f, -.55f}, {1, -.12f}, {0, -.26f}};
        poly(cap, 9, cx, cy, 27, RGB(92, 124, 212));
        disc(cx - 9, cy - 17, 2, C_WHITE, C_WHITE, 0, 0);
        disc(cx + 9, cy - 17, 2, C_WHITE, C_WHITE, 0, 0);
    } else {
        static const float spot[9][2] = {{-28, 32}, {-15, 48}, {-30, 56}, {14, 40}, {28, 34}, {25, 55}, {11, 60}, {-22, 40}, {30, 45}};
        static const float mark[3][2] = {{-.5f, .5f}, {.1f, -.6f}, {.6f, .3f}}, neck[3][2] = {{-1, 0}, {1, 0}, {0, 1.5f}}, vest[3][2] = {{-.6f, .6f}, {.6f, .6f}, {0, 1.5f}};
        static const float hair[11][2] = {{-.62f, .5f}, {-1, 0}, {-.62f, -.1f}, {-.75f, -.75f}, {-.25f, -.5f}, {.05f, -1}, {.3f, -.52f}, {.8f, -.7f}, {.6f, -.06f}, {.95f, .1f}, {.6f, .5f}};
        for (int i = 0; i < 9; i++) poly(mark, 3, cx + spot[i][0], cy + spot[i][1], 7, RGB(122, 66, 30));
        poly(neck, 3, cx, cy + 20, 16, skin_c);
        poly(vest, 3, cx, cy + 20, 16, C_WHITE);
        for (int i = 0; i < 2; i++) disc(cx, cy + 52 + 10 * (float)i, 2.2f, C_WHITE, C_WHITE, dark, .8f);
        poly(hair, 11, cx, cy - 8, 42, dark);
        disc(cx, cy, 22, skin_c, RGB(214, 150, 108), dark, 1.5f);
    }
}
static int item_skin(int skin, int x0, int y0, int w, int h, int focus) {
    static const uint32_t form[SKINS + 1][6][2] = {{{0}}, {{RGB(53, 53, 74), RGB(224, 168, 40)}, {RGB(106, 48, 56), RGB(255, 200, 96)}, {RGB(53, 53, 74), RGB(255, 208, 64)}, {RGB(42, 42, 82), RGB(255, 224, 112)}, {RGB(74, 42, 16), RGB(255, 224, 112)}, {RGB(32, 32, 40), RGB(138, 20, 32)}},
        {{RGB(250, 250, 255), RGB(250, 135, 45)}, {RGB(255, 190, 170), RGB(208, 40, 48)}, {RGB(58, 120, 240), RGB(255, 204, 60)}, {RGB(82, 56, 168), RGB(60, 228, 244)}, {RGB(255, 207, 72), RGB(250, 246, 236)}, {RGB(62, 62, 74), RGB(200, 32, 44)}},
        {{RGB(250, 250, 255), RGB(250, 135, 45)}, {RGB(255, 190, 170), RGB(208, 40, 48)}, {RGB(58, 120, 240), RGB(255, 204, 60)}, {RGB(82, 56, 168), RGB(60, 228, 244)}, {RGB(56, 42, 48), RGB(255, 190, 48)}, {RGB(40, 28, 44), RGB(184, 28, 48)}}};
    if (skin < 1 || skin > SKINS) return 0;
    if (item_fighter(skin, x0, y0, w, h, focus, NULL, 0)) return 1;
    if (skin > SKIN_POSTBOY) return 0;
    if (skin >= SKIN_DRIVER) { item_lesson(skin, x0, y0, w, h); return 1; }
    const int at = (int)(now_ms() / 1300 % 6);                          /* one form after another */
    const uint32_t a = form[skin][at][0], b = form[skin][at][1], dark = RGB(20, 18, 32);
    const float cx = (float)(x0 + w / 2), cy = (float)(y0 + h / 2 - 16);
    if (at >= 4 && skin == SKIN_DEMON)                                  /* the third's wings, the fourth's horns */
        for (int i = -2; i <= 2; i++) if (i) { const float p[3][2] = {{0, .3f}, {(float)i * .52f, -1 + .2f * (float)(i * i)}, {(float)i * .16f, .5f}}; poly(p, 3, cx, cy + 12, 62, at == 4 ? b : RGB(232, 220, 184)); }
    for (int d = -1; at >= 4 && skin == SKIN_ASTRONAUT && d <= 1; d += 2)
        for (int i = 0; i < 2; i++)                                     /* the third's cells, the fourth's arms of steel */
            if (at == 4) box((int)cx + d * (56 + 17 * i) - 7, (int)cy + 4 - 5 * i, 15, 34, 2, RGB(44, 120, 232), RGB(24, 50, 120), 255, RGB(240, 242, 250), 2);
            else box((int)cx + (i ? d * 70 : d * 52) - (i ? 7 : 22), (int)cy - 18 + 8 * i, i ? 14 : 44, i ? 54 : 13, 6, RGB(196, 200, 212), RGB(110, 114, 130), 255, dark, 1.5f);
    box((int)cx - 46, (int)cy + 26, 92, 44, 18, a, mix(a, dark, 70), 255, dark, 2);
    box((int)cx - 13, (int)cy + 40, 26, 18, 5, b, mix(b, dark, 60), 255, dark, 1.5f);
    box((int)cx - 34, (int)cy + 22, 68, 12, 6, b, b, 255, dark, 1.5f);
    if (skin == SKIN_ASTRONAUT || (skin == SKIN_DEMON && at < 4)) {
        disc(cx, cy, 34, a, mix(a, dark, 50), dark, 2);
        box((int)cx - 24, (int)cy - 15, 48, 32, 15, RGB(120, 200, 255), RGB(34, 70, 140), 255, b, 3);
        disc(cx - 10, cy - 5, 5, RGB(235, 250, 255), RGB(235, 250, 255), 0, 0);
        disc(cx + 36, cy, 7, b, b, dark, 1.5f);
    } else {
        static const float hair[11][2] = {{-.62f, .5f}, {-1, 0}, {-.62f, -.1f}, {-.75f, -.75f}, {-.25f, -.5f}, {.05f, -1}, {.3f, -.52f}, {.8f, -.7f}, {.6f, -.06f}, {.95f, .1f}, {.6f, .5f}};
        poly(hair, 11, cx, cy - 4, 42, at >= 2 && at < 5 ? RGB(255, 214, 70) : dark);
        disc(cx, cy + 4, 22, RGB(244, 196, 150), RGB(214, 150, 108), dark, 1.5f);
        if (skin == SKIN_DEMON) box((int)cx - 23, (int)cy - 5, 46, 11, 5, at == 4 ? RGB(255, 190, 60) : RGB(255, 70, 80), b, 235, dark, 1);
    }
    for (int i = 0; i < 6; i++) disc((float)(x0 + w / 2 - 50 + i * 20), (float)(y0 + h - 12), i == at ? 8.f : 6.f, form[skin][i][0], form[skin][i][1], i == at ? C_WHITE : dark, 1.5f);
    return 1;
}
/* 0: one this game does not know yet */
static int item_picture(const char *icon, int x, int y, int w, int h, int focus) {
    const int n = atoi(icon + (icon[0] != 0));
    if (icon[0] == 'A' && n > 0 && n <= AURAS) { item_aura(n, x, y, w, h, focus); return 1; }
    if (icon[0] == 'M' && n > 0 && n <= MAGICS) { item_magic(n, x, y, w, h); return 1; }
    if (icon[0] == 'S' && n > 0 && n <= SKINS) return item_skin(n, x, y, w, h, focus);
    return 0;
}
