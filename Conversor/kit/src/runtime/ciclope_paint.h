/* The Cyclops' own picture (packs_paint.h includes it), painted once, as the game's own are: one flat colour, a few lines of
   ink, thin at their ends, where a fold of the muscle under it is. Where each part is: x y w h (ciclope.h knows them by number) */
enum { CY_TORSO, CY_ARM, CY_LEG, CY_HEAD, CY_SKULL, CY_WOOD, CY_FUR, CY_TEETH, CY_HIDE, CY_BONE, CY_EYE, CY_HAIR, CY_WRAP, CY_PARTS };
#ifdef CY_PAINTER
static const float k_cy[CY_PARTS][4] = {{0, .25f, .5f, .375f}, {.5f, .25f, .25f, .375f}, {.75f, .25f, .25f, .375f}, {0, .625f, .375f, .375f}, {.375f, .625f, .1875f, .1875f}, {.5625f, .625f, .1875f, .1875f},
    {.75f, .625f, .125f, .1875f}, {.875f, .625f, .125f, .1875f}, {.375f, .8125f, .21875f, .1875f}, {.6875f, .8125f, .125f, .1875f}, {.8125f, .8125f, .1875f, .1875f}, {.59375f, .8125f, .09375f, .1875f}, {.375f, .125f, .625f, .125f}};
typedef struct { float x, y; } P2;
static float cy_s(float a, float b, float x) { x = (x - a) / (b - a), x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float cy_h(float x, float at, float wide) { x = (x - at) / wide; return x * x > 9 ? 0 : expf(-x * x); }
static float cy_r(int x, int y) { uint32_t q = (uint32_t)(x + 911) * 73856093u ^ (uint32_t)(y + 577) * 19349663u; q = (q ^ q >> 13) * 1274126177u, q ^= q >> 16; return (float)(q & 0xFFFF) / 65535; }
/* a brush's stroke through points, thin at its ends, w wide: 0 to 1, how much of it is there */
static float cy_line(float x, float y, const P2 *p, int n, float w) {
    float best = 0;
    for (int i = 0; i + 1 < n; i++) {
        const float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y;
        float q = ((x - p[i].x) * dx + (y - p[i].y) * dy) / (dx * dx + dy * dy + 1e-6f);
        q = q < 0 ? 0 : q > 1 ? 1 : q;
        const float ex = x - p[i].x - q * dx, ey = y - p[i].y - q * dy, s = ((float)i + q) / (float)(n - 1), r = w * (.12f + .88f * sinf(3.1416f * (.06f + .88f * s))), d = 1 - sqrtf(ex * ex + ey * ey) / r;
        if (d > best) best = d;
    }
    return best > .5f ? 1 : best * 2;
}
#define INK(w, ...) do { static const P2 p_[] = {__VA_ARGS__}; const float l_ = cy_line(x, y, p_, (int)(sizeof p_ / sizeof *p_), w); if (l_ > ink) ink = l_; } while (0)

static uint32_t cy_torso(const uint32_t *c, float u, float v) {      /* x the way round from ahead, y up in rings */
    const float th = 6.28318f * (u - .5f), t = 12 * (1 - v);
    float x = ab(th) * 1.8f, y = t * .8f, ink = 0;
    INK(.050f, {.10f, 3.98f}, {.60f, 3.90f}, {1.30f, 3.92f}, {1.72f, 4.10f}, {1.95f, 4.50f});       /* under the chest */
    INK(.040f, {.35f, 6.55f}, {.90f, 6.72f}, {1.50f, 6.95f}); INK(.036f, {1.75f, 5.10f}, {2.00f, 5.55f}, {2.10f, 6.05f});
    INK(.032f, {.0f, 3.60f}, {.0f, 2.70f}, {.0f, 1.70f});                          /* the belly's plates */
    INK(.045f, {.10f, 3.18f}, {.45f, 3.12f}, {.85f, 3.24f}); INK(.045f, {.10f, 2.58f}, {.45f, 2.52f}, {.85f, 2.62f}); INK(.045f, {.10f, 1.95f}, {.45f, 1.90f}, {.82f, 2.02f});
    INK(.045f, {1.05f, 3.45f}, {1.12f, 2.70f}, {1.00f, 1.80f});
    INK(.050f, {1.70f, 3.55f}, {1.95f, 3.30f}, {2.25f, 3.40f}); INK(.050f, {1.75f, 3.10f}, {2.02f, 2.85f}, {2.32f, 2.98f}); INK(.045f, {1.75f, 2.65f}, {2.00f, 2.42f}, {2.28f, 2.56f});
    INK(.050f, {5.65f, 6.80f}, {5.62f, 4.60f}, {5.65f, 2.20f});                    /* his back */
    INK(.055f, {5.20f, 6.40f}, {4.65f, 6.05f}, {4.35f, 5.35f}, {4.60f, 4.75f}, {5.10f, 4.55f}); INK(.045f, {5.35f, 3.55f}, {4.85f, 3.10f}, {4.25f, 2.95f});
    x = th * 1.8f;                                           /* one old wound, sewn */
    INK(.045f, {-.45f, 5.75f}, {-1.05f, 5.15f}, {-1.45f, 4.40f});
    for (int i = 0; i < 4; i++) { const float q = .16f + .22f * (float)i; const P2 p[2] = {{-.45f - 1.0f * q - .15f, 5.75f - 1.35f * q + .10f}, {-.45f - 1.0f * q + .15f, 5.75f - 1.35f * q - .10f}}; const float l = cy_line(x, y, p, 2, .036f); ink = l > ink ? l : ink; }
    return mix(c[SK_SILVER], 0x101410, ink);
}
static uint32_t cy_arm(const uint32_t *c, float u, float v) {        /* x the way round (0 above, 1.57 ahead), y out along it */
    float x = 6.28318f * u, y = 1 + 6.45f * v, ink = 0;
    INK(.080f, {.75f, 1.40f}, {1.20f, 2.25f}, {.80f, 2.90f}, {.25f, 3.20f}); INK(.080f, {5.53f, 1.40f}, {5.08f, 2.25f}, {5.48f, 2.90f}, {6.03f, 3.20f});
    INK(.065f, {1.62f, 2.70f}, {1.55f, 3.30f}, {1.70f, 3.95f}); INK(.060f, {4.66f, 2.70f}, {4.75f, 3.30f}, {4.55f, 3.95f});
    INK(.055f, {1.15f, 4.30f}, {1.60f, 4.42f}, {2.10f, 4.28f}); INK(.055f, {4.25f, 4.45f}, {4.62f, 4.28f}, {5.0f, 4.45f});
    INK(.060f, {.80f, 4.60f}, {.62f, 5.20f}, {.85f, 6.0f}); INK(.060f, {2.45f, 4.70f}, {2.65f, 5.30f}, {2.45f, 6.1f}); INK(.050f, {5.35f, 4.80f}, {5.50f, 5.40f}, {5.30f, 6.1f});
    INK(.045f, {.10f, 1.70f}, {.20f, 2.15f}, {.12f, 2.60f}); INK(.045f, {2.95f, 3.05f}, {3.15f, 3.40f}, {3.05f, 3.80f});
    return mix(c[SK_SILVER], 0x101410, ink);
}
static uint32_t cy_leg(const uint32_t *c, float u, float v) {        /* x the way round from ahead, out, behind; y down it */
    float x = 6.28318f * u, y = 10.25f * v - .6f, ink = 0;
    if (y < 1.95f) return y > 1.86f ? 0x0c0c10 : c[SK_DARK];      /* (short breeches, under the hide) */
    INK(.075f, {.95f, 1.9f}, {.72f, 2.8f}, {.92f, 3.75f}); INK(.070f, {5.70f, 2.2f}, {5.52f, 3.0f}, {5.80f, 3.75f}); INK(.060f, {1.80f, 2.2f}, {1.68f, 3.0f}, {1.85f, 3.8f});
    INK(.075f, {.72f, 4.15f}, {.60f, 4.75f}, {.28f, 5.05f}); INK(.075f, {5.56f, 4.15f}, {5.68f, 4.75f}, {6.0f, 5.05f}); INK(.060f, {.40f, 3.98f}, {.10f, 3.90f}); INK(.060f, {5.95f, 3.95f}, {6.22f, 3.90f});
    INK(.070f, {1.35f, 5.40f}, {1.18f, 6.1f}, {1.38f, 6.8f}); INK(.070f, {4.95f, 5.40f}, {5.12f, 6.1f}, {4.92f, 6.8f}); INK(.060f, {3.14f, 5.5f}, {3.10f, 6.2f}, {3.14f, 6.8f});
    INK(.055f, {2.65f, 4.60f}, {3.14f, 4.74f}, {3.62f, 4.60f}); INK(.060f, {3.14f, 2.2f}, {3.18f, 3.0f}, {3.10f, 3.8f});
    return mix(c[SK_SILVER], 0x101410, ink);
}
static uint32_t cy_head(const uint32_t *c, float u, float v) {       /* x the way round, y its height */
    float x = ab(6.28318f * (u - .5f)), y = -.90f + 3.30f * (1 - v), ink = 0;
    INK(.036f, {.24f, .16f}, {.56f, .02f}, {.76f, -.24f}, {.80f, -.52f});          /* from his nose about his mouth */
    INK(.030f, {.18f, .22f}, {.50f, .16f}, {.82f, .34f}); INK(.026f, {.95f, .10f}, {1.08f, -.12f}, {1.05f, -.38f});
    INK(.032f, {.0f, 1.62f}, {.0f, 1.36f}); INK(.034f, {.42f, 1.86f}, {.70f, 1.80f}, {.95f, 1.66f}); INK(.030f, {.40f, 2.04f}, {.62f, 2.02f}, {.82f, 1.93f});
    INK(.028f, {1.02f, .96f}, {1.16f, 1.02f}, {1.28f, .98f}); INK(.028f, {1.02f, .80f}, {1.18f, .80f}, {1.28f, .72f}); INK(.028f, {1.35f, 1.62f}, {1.48f, 1.42f}, {1.45f, 1.20f});
    x = 6.28318f * (u - .5f);
    INK(.030f, {-.60f, .26f}, {-.80f, .02f}, {-.96f, -.26f});                      /* the same beast's claw */
    return mix(c[SK_SILVER], 0x101410, ink);
}
static uint32_t cy_eye(const uint32_t *c, float x, float y) {
    x = x * 2 - 1, y = y * 2 - 1;
    const float r = sqrtf(x * x + (y - .02f) * (y - .02f)), hx = x + .15f, hy = y + .15f, lx = x - .16f, ly = y - .19f;
    if (hx * hx + hy * hy < .0110f) return 0xffffff;
    if (r < .165f) return 0x0a0c0c;
    if (lx * lx + ly * ly < .0026f) return 0xffffff;
    if (r < .385f) return y < -.06f - .10f * x * x ? mix(c[SK_LIGHT1], 0x0a2a28, .50f) : c[SK_LIGHT1];
    if (r < .440f) return 0x0a0c0c;
    return 0xf6f4ea;
}
static uint32_t cy_skull(const uint32_t *c, float x, float y) {      /* a man's: from before, jaw and all */
    const float w = ab(x - .5f), ex = (w - .185f) / .125f, ey = (y - .44f - .12f * (w - .185f)) / .115f;
    float ink = 0;
    if (ex * ex + ey * ey < 1) return 0x141210;
    if (w < .055f * (y - .54f) / .10f && y > .54f && y < .645f) return 0x141210;
    if (y > .72f && y < .90f && w < .235f && (fr(w * 11 + .5f) < .14f || ab(y - .81f) < .012f)) return 0x141210;
    if (w < .25f && ab(y - .715f) < .009f) return 0x141210;
    x = w;
    INK(.014f, {.33f, .58f}, {.27f, .66f}, {.28f, .76f}); INK(.010f, {.02f, .20f}, {.05f, .27f}, {.03f, .33f});
    return mix(c[SK_TRIM], 0x141210, ink);
}
/* strokes along v, from its root, each of another length */
static float cy_strokes(float u, float v, float n, float wide, float seed) {
    const float i = floorf(u * n), h = cy_r((int)i, (int)seed), at = (i + .3f + .4f * cy_r((int)i, (int)seed + 9)) / n, l = .35f + .50f * h;
    return v < l && ab(u - at) < wide * (1 - v / l) ? 1 : 0;
}
static uint32_t cy_painted(const uint32_t *c, float x, float y) {
    int i = 0;
    while (i < CY_PARTS - 1 && !(x >= k_cy[i][0] && x < k_cy[i][0] + k_cy[i][2] && y >= k_cy[i][1] && y < k_cy[i][1] + k_cy[i][3])) i++;
    const float u = (x - k_cy[i][0]) / k_cy[i][2], v = (y - k_cy[i][1]) / k_cy[i][3];
    switch (i) {
    case CY_TORSO: return cy_torso(c, u, v);
    case CY_ARM: return cy_arm(c, u, v);
    case CY_LEG: return cy_leg(c, u, v);
    case CY_HEAD: return cy_head(c, u, v);
    case CY_EYE: return cy_eye(c, u, v);
    case CY_SKULL: return cy_skull(c, u, v);
    case CY_WOOD: {                                          /* its grain, a knot */
        const float kx = u - .30f, ky = (v - .74f) * 2.2f, r = sqrtf(kx * kx + ky * ky), w = u + .05f * sinf(v * 9) + (r < .30f ? kx * .5f * (1 - r / .30f) : 0);
        if (r < .035f || (r > .065f && r < .085f)) return 0x20120a;
        return r > .10f && fr(w * 9 + 9) < .10f && cy_r((int)floorf(w * 9 + 9), (int)(v * 5)) > .35f ? 0x20120a : c[SK_ACCENT];
    }
    case CY_FUR: return v > .70f + .10f * ab(fr(u * 5) * 2 - 1) ? mix(c[SK_METAL], c[SK_ACCENT], .75f) : cy_strokes(u, v, 6, .022f, 5) > 0 ? 0x2a2018 : c[SK_METAL];
    case CY_TEETH: return ab(v - .5f) < .040f || fr(u * 9) < .11f || v < .05f || v > .95f ? 0x141210 : c[SK_TRIM];
    case CY_HIDE: {                                          /* a hide with its edge bound, a few folds */
        const float f = ab(fr(u * 3 + .5f) * 2 - 1);
        if (v > .90f) return c[SK_TRIM];
        if (v > .875f) return 0x1c100a;
        return fr(u * 3 + .02f * sinf(v * 6)) < .035f * v || (ab(f - .5f) < .03f * (1 - v) && v < .55f) ? 0x1c100a : c[SK_ACCENT];
    }
    case CY_WRAP: { const float t = fr(v * 5 + u * 1.5f), n = fr(v * 5 - u * 1.5f + 3); return t < .13f || (n < .10f && u > .3f && u < .7f) ? 0x1c1610 : c[SK_TRIM]; }
    case CY_BONE: return v < .85f && ab(fr(v * 7) - .5f) < .055f && ab(fr(u * 2) - .5f) < .30f * (1 - v * .6f) ? 0x4a3c28 : c[SK_TRIM];
    case CY_HAIR: return cy_strokes(u, v * .75f, 5, .05f, 21) > 0 ? 0x434b5a : c[SK_DARK];
    }
    return c[SK_MAIN];
}
#endif
