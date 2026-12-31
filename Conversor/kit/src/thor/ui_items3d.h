/* The shop's pictures in three dimensions: the fighter himself (runtime/preview.c), and a dragon ball for what has no
   picture of its own. (only ui_items.h includes it) */
#include "../runtime/preview.h"
static int s_exact;                                      /* he fills the picture asked for, whatever its size (the chests') */
/* the fighter in a skin; c: a light on him, k of it. 0: he is not there yet, or his model cannot be read */
static int item_fighter(int skin, int x0, int y0, int w, int h, int focus, const float *c, float k) {
    static uint32_t px[SHARP_MOST];
    const int W = s_exact ? w : PREVIEW_W, H = s_exact ? h : PREVIEW_H;
    if (s_exact ? preview_sharp(skin, 0, w, h, px) < 1 : !preview_get(skin, focus, px)) return 0;
    x0 += (w - W) / 2, y0 += h - H;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint32_t p = px[y * W + x];
            if (!(p >> 24)) continue;
            if (c && p & 0xFFFFFF) p = (p & 0xFF000000u) | (mix(p, RGB((int)(c[0] * 255), (int)(c[1] * 255), (int)(c[2] * 255)), (uint32_t)(k * 255 * (.55f + .9f * (float)y / (float)H))) & 0xFFFFFF);
            dot(x0 + x, y0 + y, p, p >> 24);
        }
    return 1;
}
/* it sways, its stars inside */
static void item_ball(float cx, float cy, float r, int stars) {
    static const float at[7][2] = {{0, 0}, {-.3f, 0}, {.3f, 0}, {0, -.34f}, {-.33f, .2f}, {.33f, .2f}, {0, 0}};
    static const float four[4][2] = {{-.27f, -.27f}, {.27f, -.27f}, {-.27f, .27f}, {.27f, .27f}};
    const float t = s_over ? 0 : (float)(now_ms() % 628318u) * .001f, a = .7f * sinf(t * .9f)      /* (in a picture that is kept it faces us) */
       , ca = cosf(a), sa = sinf(a), tilt = .08f * sinf(t * .6f);
    static const float more[3][7][2] = {{{0, 0}, {-.36f, -.3f}, {.36f, -.3f}, {-.36f, .3f}, {.36f, .3f}}, {{0, -.44f}, {-.38f, -.2f}, {.38f, -.2f}, {-.38f, .24f}, {.38f, .24f}, {0, .46f}}, {{0, 0}, {0, -.48f}, {-.42f, -.24f}, {.42f, -.24f}, {-.42f, .24f}, {.42f, .24f}, {0, .48f}}};
    if (stars > 7) stars = 7;
    const float (*s)[2] = stars == 1 ? at : stars == 2 ? at + 1 : stars == 3 ? at + 3 : stars == 4 ? four : more[stars - 5];
    const float big = stars > 4 ? .82f : 1;
    for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
        for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
            const float u = ((float)x + .5f - cx) / r, v = ((float)y + .5f - cy) / r, q = u * u + v * v;
            if (q > 1.08f) continue;
            const float z = q < 1 ? sqrtf(1 - q) : 0, li = clamp01(.5f - .42f * u - .52f * v + .38f * z), e = clamp01((q - .72f) * 3.4f);
            float c[3] = {214 + 41 * li, 74 + 132 * li, 8 + 66 * li * li}, in = 0;
            for (int i = 0; i < 3; i++) c[i] *= 1 - .42f * e * (1 - li * .6f);
            const float X = u * (1 - .18f * z), Y = v * (1 - .18f * z) - tilt;      /* (seen through the glass) */
            for (int i = 0; i < stars; i++) {
                const float dx = (X - s[i][0] * ca - .3f * sa) / ca / big, dy = (Y - s[i][1]) / big, d = sqrtf(dx * dx + dy * dy);
                if (d > .24f) continue;
                const float w = atan2f(dx, -dy) * .7957747f, p = fabsf(w - floorf(w + .5f)) * 2;      /* 0 at a point of the star, 1 between two */
                in = fmaxf(in, clamp01((.2f * .39f / (.39f + .61f * p * 1.9f) + .012f - d) * r + .5f));
            }
            c[0] += (206 - c[0]) * in, c[1] += (22 - c[1]) * in, c[2] += (18 - c[2]) * in;
            const float hx = u + .42f, hy = v + .46f, hi = clamp01(1 - (hx * hx * 14 + hy * hy * 26)), lo = clamp01(1 - fabsf(q - .8f) * 9) * clamp01(u * .7f + v * .8f - .35f);
            for (int i = 0; i < 3; i++) c[i] += (255 - c[i]) * (hi * .85f + lo * .5f);
            dot(x, y, RGB((int)c[0], (int)c[1], (int)c[2]), (uint32_t)(255 * clamp01((1 - sqrtf(q)) * r + .5f)));
        }
}
