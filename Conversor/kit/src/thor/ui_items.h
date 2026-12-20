/* The shop's pictures of what it sells, drawn here: the auras moving around a shadow, the suits. An item is known by its
   icon (S and the skin's number, A and the aura's: runtime/skins.h). (only ui.c includes it) */
#include "../runtime/skins.h"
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
/* as runtime/gpu/aura.h draws it, with fewer streaks. x -1 to 1, y 0 at the feet to 1; c: light, and how much of what is behind it hides */
static float lick(float x, float y, float t, float n, float v, float s) {
    const int d = (x >= 0 ? 37 : 0) + (int)(s * 10);
    const float q = y * n - t * v + (float)d * .1f + n2(y * 3 - t * 1.7f + 900, (float)d) * .7f, f = q - floorf(q);
    return (1 - f) * clamp01(f * 2.2f) * 1.25f * (.35f + 1.1f * n1((int)floorf(q), d));
}
static float flame(float x, float y, float t, float s, float big) {
    const float a = fabsf(x) / big, up = y / (.45f + .55f * big), z = clamp01((up - .16f) / .82f);
    const float w = .46f * clamp01((up + .14f) * 3.7f) * (1 - z * z * (3 - 2 * z)) + .02f + (lick(x, y, t, 3.1f, 2.3f, s) * .2f + lick(x, y, t, 6.3f, 3.7f, s + 2) * .085f) * (.35f + .65f * up) * clamp01((1 - up) * 2.6f) * clamp01(up * 10);
    const float top = .97f - a * 1.05f + (n2(x * 8 + s + 90, t * 4.5f) - .55f) * .42f * clamp01((a - .02f) * 5);
    return fminf(w - a, (top - up) * .42f);
}
static void aura_at(int kind, float x, float y, float t, float c[4]) {
    const AuraLook *l = &k_aura[kind];
    const float d = flame(x, y, t, 0, 1), o = l->second > 0 ? flame(x, y, t * .8f, 4, 1.34f) : -1;
    const float line = n2(x * 13 + 90, y * 1.6f - t * 5 + 4000), q = d + (line - .5f) * .13f, deep = clamp01((d - .14f) * 4.2f), thin = 1 - .62f * clamp01((y - .35f) * 1.59f);
    const float s1 = clamp01((q + .05f) * 5), e = s1 * (.35f + .65f * s1), s2 = clamp01((o + (line - .5f) * .12f + .06f) * 3.1f), out = l->second * s2 * s2 * .5f * thin;
    const float m = clamp01((q - .02f) * 6.7f), h = .55f * clamp01((q - .11f) * 10) * clamp01((.36f - q) * 6.3f), lit = line * line * line * line * line * .45f, near = .13f * thin * (1 - e) * (d < 0 ? expf(d * 9) : 1);
    for (int i = 0; i < 3; i++) {
        float v = l->c[0][i] + (l->c[1][i] - l->c[0][i]) * m;
        v += (l->c[2][i] - v) * h;
        v += (l->c[3][i] - v) * deep * .8f;
        v = (v * (.6f + .6f * line) + l->c[2][i] * lit) * (1 - .62f * deep);
        c[i] = l->c[0][i] * out + v * e * thin * 1.25f + l->c[1][i] * near;
    }
    c[3] = e * (1 - .62f * deep) * thin * fminf(l->hide * 1.35f, .9f);
    const float sx = x * 7 + 70, sy = y * 12 - t * 2.6f + 4000;
    if (l->motes > 0 && n1((int)sx + 50 * kind, (int)sy) > .7f) glow(c, l->c[2][0], l->c[2][1], l->c[2][2], near0(fabsf(sx - floorf(sx) - .5f) * 1.6f + fabsf(sy - floorf(sy) - .5f) * .8f, .24f) * l->motes);
    for (int i = 0; l->bolts > 0 && i < 4; i++) {
        const int z = (int)(t * 8 + (float)i * 3.7f);
        const float low = n1(i, z) * .55f, at = n1(z + 5, i) * 1.3f - .65f + (n2(y * 11 + (float)(z % 100) * 7, (float)i) - .5f) * .5f;
        if (n1(z, i) > .45f && y > low && y < low + .34f) glow(c, .75f, .9f, 1, near0(x - at, .05f) * 1.6f * l->bolts);
    }
}
static void item_aura(int kind, int x0, int y0, int w, int h) {
    enum { GW = 64, GH = 56 };
    static float g[AURAS + 1][GH][GW][4];
    static uint32_t at[AURAS + 1];
    if (kind < 1 || kind > AURAS) return;
    const uint32_t now = now_ms();
    if (!at[kind] || now - at[kind] > 60) {
        at[kind] = now;
        for (int j = 0; j < GH; j++)
            for (int i = 0; i < GW; i++) aura_at(kind, ((float)i / (GW - 1) * 2 - 1) * 1.02f, 1 - (float)j / (GH - 1), (float)(now % 600000) * .001f, g[kind][j][i]);
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float u = (float)x * (GW - 1.01f) / (float)w, v = (float)y * (GH - 1.01f) / (float)h, a = u - (float)(int)u, b = v - (float)(int)v;
            const float (*p)[4] = &g[kind][(int)v][(int)u], (*q)[4] = &g[kind][(int)v + 1][(int)u];
            float c[4];
            for (int i = 0; i < 4; i++) c[i] = (p[0][i] * (1 - a) + p[1][i] * a) * (1 - b) + (q[0][i] * (1 - a) + q[1][i] * a) * b;
            const int X = x0 + x, Y = y0 + y;
            if (X < 0 || Y < 0 || X >= UI_W || Y >= UI_H) continue;
            const float edge = clamp01((float)(x < w - 1 - x ? x : w - 1 - x) / 10) * clamp01((float)(y < h - 1 - y ? y : h - 1 - y) / 6);
            uint8_t *o = (uint8_t *)&U[Y * UI_W + X];
            for (int i = 0; i < 3; i++) { const float z = (float)o[i] * (1 - c[3] * edge) + c[i] * 255 * edge; o[i] = (uint8_t)(z > 255 ? 255 : z); }
        }
    const float cx = (float)(x0 + w / 2), by = (float)(y0 + h), s = (float)h / 142;       /* the shadow of a fighter */
    static const float body[13][2] = {{-.34f, -.62f}, {.34f, -.62f}, {.62f, -.2f}, {.46f, -.08f}, {.26f, -.34f}, {.24f, .12f}, {.42f, 1}, {.16f, 1}, {0, .34f}, {-.16f, 1}, {-.42f, 1}, {-.24f, .12f}, {-.26f, -.34f}};
    static const float arm[4][2] = {{-.34f, -.62f}, {-.62f, -.2f}, {-.46f, -.08f}, {-.2f, -.4f}};
    const uint32_t ink = RGB(16, 14, 30);
    poly(body, 13, cx, by - 48 * s, 44 * s, ink), poly(arm, 4, cx, by - 48 * s, 44 * s, ink);
    disc(cx, by - 86 * s, 11 * s, ink, ink, 0, 0);
}
static void item_skin(int skin, int x0, int y0, int w, int h) {
    static const uint32_t form[SKINS + 1][6][2] = {{{0}}, {{RGB(53, 53, 74), RGB(224, 168, 40)}, {RGB(106, 48, 56), RGB(255, 200, 96)}, {RGB(53, 53, 74), RGB(255, 208, 64)}, {RGB(42, 42, 82), RGB(255, 224, 112)}, {RGB(74, 42, 16), RGB(255, 224, 112)}, {RGB(32, 32, 40), RGB(138, 20, 32)}},
        {{RGB(250, 250, 255), RGB(250, 135, 45)}, {RGB(255, 190, 170), RGB(208, 40, 48)}, {RGB(58, 120, 240), RGB(255, 204, 60)}, {RGB(82, 56, 168), RGB(60, 228, 244)}, {RGB(255, 207, 72), RGB(250, 246, 236)}, {RGB(62, 62, 74), RGB(200, 32, 44)}},
        {{RGB(250, 250, 255), RGB(250, 135, 45)}, {RGB(255, 190, 170), RGB(208, 40, 48)}, {RGB(58, 120, 240), RGB(255, 204, 60)}, {RGB(82, 56, 168), RGB(60, 228, 244)}, {RGB(56, 42, 48), RGB(255, 190, 48)}, {RGB(40, 28, 44), RGB(184, 28, 48)}}};
    if (skin < 1 || skin > SKINS) return;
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
}
/* 0: one this game does not know yet */
static int item_picture(const char *icon, int x, int y, int w, int h) {
    const int n = atoi(icon + (icon[0] != 0));
    if (icon[0] == 'A' && n > 0 && n <= AURAS) { item_aura(n, x, y, w, h); return 1; }
    if (icon[0] == 'S' && n > 0 && n <= SKINS) { item_skin(n, x, y, w, h); return 1; }
    return 0;
}
