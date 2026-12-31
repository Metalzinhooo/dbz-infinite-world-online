/* The pictures of three of Olympus' epics: Atlas, Perseus, Medusa, painted as the game's own are: a flat colour, soft dark strokes of a
   brush where cloth folds and flesh turns, thin at their ends, a little light on the other side. EP_WHERE: where each part is, x y w h
   (skins3d.c, colour_at); EP_PAINTER: what is there (packs_paint.h) */
#ifndef EP_PARTS_
#define EP_PARTS_
#define P_PART 200                                          /* a strip's colour: from here on, a part of such a picture; its u and v lie within it */
enum { EA_TORSO, EA_ARM, EA_LEG, EA_WIDE, EA_WIDE2, EA_WIDE3, EA_BIG, EA_BIG2, EA_S0, EA_S1, EA_S2, EA_S3, EA_T0, EA_T1, EA_T2, EA_T3, EA_T4, EA_PARTS };
static const float k_ep_part[EA_PARTS][4] = {{0, .25f, .5f, .375f}, {.5f, .25f, .25f, .375f}, {.75f, .25f, .25f, .375f}, {0, .625f, .5f, .125f}, {0, .75f, .5f, .125f}, {0, .875f, .5f, .125f},
    {.5f, .625f, .25f, .25f}, {.75f, .625f, .25f, .25f}, {.5f, .875f, .125f, .125f}, {.625f, .875f, .125f, .125f}, {.75f, .875f, .125f, .125f}, {.875f, .875f, .125f, .125f},
    {.375f, .125f, .125f, .125f}, {.5f, .125f, .125f, .125f}, {.625f, .125f, .125f, .125f}, {.75f, .125f, .125f, .125f}, {.875f, .125f, .125f, .125f}};
#endif
#if defined EP_PAINTER && !defined EP_PAINTED
#define EP_PAINTED
typedef struct { float ink, sh, li, kx, ky, x, y; } EpBrush;
static float ep_h2(int x, int y) { return cy_r(x * 3 + 17, y * 5 + 3); }
static float ep_noise(float x, float y) {                    /* soft, 0 to 1 */
    const float fx = floorf(x), fy = floorf(y), a = x - fx, b = y - fy, p = a * a * (3 - 2 * a), q = b * b * (3 - 2 * b);
    const int i = (int)fx, j = (int)fy;
    return (ep_h2(i, j) * (1 - p) + ep_h2(i + 1, j) * p) * (1 - q) + (ep_h2(i, j + 1) * (1 - p) + ep_h2(i + 1, j + 1) * p) * q;
}
/* how much of a stroke is here: w wide in the middle, a point at its ends; soft 0 (ink) to 1 (a shade that fades) */
static float ep_stroke(const EpBrush *b, const P2 *p, int n, float w, float soft) {
    const float x = b->x * b->kx, y = b->y * b->ky;
    float best = 0;
    for (int i = 0; i + 1 < n; i++) {
        const float ax = p[i].x * b->kx, ay = p[i].y * b->ky, dx = p[i + 1].x * b->kx - ax, dy = p[i + 1].y * b->ky - ay;
        float q = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + 1e-6f);
        q = q < 0 ? 0 : q > 1 ? 1 : q;
        const float ex = x - ax - q * dx, ey = y - ay - q * dy, d2 = ex * ex + ey * ey;
        if (d2 > w * w) continue;
        const float s = ((float)i + q) / (float)(n - 1), d = 1 - sqrtf(d2) / (w * (.10f + .90f * sinf(3.1416f * (.05f + .90f * s))));
        if (d > best) best = d;
    }
    return soft > .5f ? cy_s(0, 1, best) : cy_s(0, .55f, best * (.80f + .40f * ep_noise(x * 9, y * 9)));
}
#define EPS(field, w, soft, ...) do { static const P2 p_[] = {__VA_ARGS__}; const float l_ = ep_stroke(&b, p_, (int)(sizeof p_ / sizeof *p_), w, soft); if (l_ > b.field) b.field = l_; } while (0)
#define LINE(w, ...) EPS(ink, w, 0, __VA_ARGS__)
#define SHADE(w, ...) EPS(sh, w, 1, __VA_ARGS__)
#define LIGHT(w, ...) EPS(li, w, 1, __VA_ARGS__)
static void ep_tick(EpBrush *b, float x0, float y0, float x1, float y1, float w) { const P2 p[2] = {{x0, y0}, {x1, y1}}; const float l = ep_stroke(b, p, 2, w, 0); if (l > b->ink) b->ink = l; }
static uint32_t ep_deep(uint32_t c, float k) {               /* the same hue in shade: red holds longer than the rest */
    const float r = (float)(c >> 16 & 255), g = (float)(c >> 8 & 255), l = (float)(c & 255);
    return (uint32_t)(r * (1 - .90f * k)) << 16 | (uint32_t)(g * (1 - 1.0f * k)) << 8 | (uint32_t)(l * (1 - .94f * k));
}
static uint32_t ep_put(uint32_t c, const EpBrush *b, float shade, float light) {
    uint32_t o = mix(c, ep_deep(c, .55f), b->sh * shade);
    o = mix(o, mix(c, 0xffffff, .55f), b->li * light * (1 - b->ink));
    return mix(o, ep_deep(c, .86f), b->ink * .92f);
}
/* ---- a man's skin. x turns from ahead to his left, y up him in rings; heavy: Atlas */
static uint32_t ep_man_torso(uint32_t c, float u, float v, int heavy) {
    const float th = 6.28318f * (u - .5f), t = 12 * (((1 - v) * 23 - 1) / 21);
    EpBrush b = {0, 0, 0, 1.75f, .75f, ab(th), t};
    const float k = heavy ? 1 : .8f;
    SHADE(.34f, {.0f, 5.0f}, {.45f, 4.55f}, {.95f, 4.95f}, {1.30f, 6.2f});                        /* the chest: what it throws under it */
    LINE(.060f, {.07f, 5.15f}, {.28f, 4.78f}, {.60f, 4.74f}, {.95f, 5.10f}, {1.17f, 5.95f}); LINE(.040f, {.80f, 4.72f}, {1.05f, 5.0f}, {1.22f, 5.5f});
    SHADE(.20f, {0, 8.6f}, {0, 6.6f}, {0, 5.0f}); LINE(.042f, {.0f, 7.9f}, {.02f, 6.6f}, {.0f, 5.3f});
    LIGHT(.26f, {.30f, 7.4f}, {.60f, 7.0f}, {.90f, 7.2f});
    LINE(.050f, {.09f, 8.75f}, {.36f, 8.85f}, {.70f, 9.15f}, {1.05f, 9.55f}); SHADE(.22f, {.10f, 8.55f}, {.40f, 8.55f}, {.80f, 8.9f}); LINE(.034f, {.16f, 9.25f}, {.34f, 9.20f}, {.55f, 9.40f});      /* collarbones */
    LINE(.036f, {.10f, 9.4f}, {.16f, 10.2f}, {.30f, 11.2f}); LINE(.030f, {1.12f, 8.4f}, {1.02f, 7.7f}, {1.10f, 7.0f}); SHADE(.24f, {1.30f, 8.6f}, {1.22f, 7.4f}, {1.35f, 6.2f});
    SHADE(.20f, {.0f, 4.7f}, {.0f, 3.0f}, {.0f, 1.0f}); LINE(.040f, {.0f, 4.55f}, {.01f, 3.6f}, {.0f, 2.5f}); LINE(.030f, {.0f, 2.2f}, {.0f, 1.7f});      /* the belly */
    LINE(.044f, {.07f, 4.12f}, {.24f, 4.02f}, {.43f, 4.18f}); LINE(.044f, {.07f, 3.28f}, {.24f, 3.18f}, {.42f, 3.32f}); LINE(.044f, {.07f, 2.44f}, {.22f, 2.36f}, {.40f, 2.50f});
    SHADE(.18f, {.05f, 3.95f}, {.25f, 3.84f}, {.46f, 4.0f}); SHADE(.18f, {.05f, 3.10f}, {.25f, 3.0f}, {.46f, 3.15f}); SHADE(.24f, {.56f, 4.6f}, {.60f, 3.4f}, {.52f, 1.6f}); LINE(.040f, {.54f, 4.45f}, {.60f, 3.5f}, {.55f, 2.4f});
    LINE(.046f, {.42f, .9f}, {.62f, 1.7f}, {.92f, 2.3f}); SHADE(.20f, {.36f, .7f}, {.60f, 1.4f}, {.95f, 2.0f});
    for (int i = 0; i < 4; i++) {                            /* the ribs' muscles, one over the other */
        const float y = 5.15f - .62f * (float)i, x = .92f + .05f * (float)i;
        const P2 p[3] = {{x, y - .10f}, {x + .17f, y - .42f}, {x + .36f, y - .12f}};
        const float l = ep_stroke(&b, p, 3, .046f * k, 0), s = ep_stroke(&b, p, 3, .17f, 1);
        if (l > b.ink) b.ink = l; if (s > b.sh) b.sh = s;
    }
    SHADE(.26f, {3.1416f, 10.5f}, {3.1416f, 6.0f}, {3.1416f, 1.0f}); LINE(.044f, {3.13f, 9.0f}, {3.12f, 6.5f}, {3.13f, 3.6f}); LINE(.030f, {3.12f, 3.2f}, {3.12f, 1.6f});      /* his back */
    LINE(.052f, {2.95f, 8.7f}, {2.62f, 8.2f}, {2.34f, 7.1f}, {2.48f, 6.2f}, {2.86f, 5.8f}); SHADE(.30f, {2.95f, 8.3f}, {2.66f, 7.7f}, {2.45f, 6.6f}, {2.75f, 5.7f}); LINE(.040f, {2.34f, 7.7f}, {2.08f, 7.9f}, {1.86f, 8.5f});
    LINE(.044f, {2.92f, 5.3f}, {2.55f, 4.4f}, {2.20f, 4.2f}, {1.90f, 4.9f}); SHADE(.24f, {2.96f, 5.0f}, {2.60f, 4.1f}, {2.15f, 3.9f}); LINE(.036f, {2.92f, 4.2f}, {2.72f, 3.2f}, {2.80f, 2.2f}); LINE(.040f, {2.95f, 10.6f}, {2.62f, 9.9f}, {2.15f, 9.7f});
    LIGHT(.24f, {2.66f, 7.3f}, {2.72f, 6.7f}); LIGHT(.22f, {2.35f, 5.4f}, {2.20f, 4.9f});
    b.x = th;
    if (heavy) { LINE(.036f, {-.95f, 7.6f}, {-.60f, 6.7f}, {-.35f, 5.9f}); ep_tick(&b, -.88f, 6.95f, -.66f, 7.35f, .03f); ep_tick(&b, -.68f, 6.45f, -.46f, 6.8f, .03f); LINE(.034f, {1.9f, 4.3f}, {2.2f, 3.7f}); }      /* old wounds */
    return ep_put(c, &b, .50f, .30f);
}
static uint32_t ep_man_arm(uint32_t c, float u, float v) {   /* x the way round (0 above, 1.57 ahead), y out along it */
    EpBrush b = {0, 0, 0, .78f, 1, 6.28318f * u, 1.10f + 5.8f * ((v * 12 - 1) / 10)};
    SHADE(.24f, {.70f, 1.5f}, {1.15f, 2.2f}, {.75f, 2.95f}, {.10f, 3.25f}); LINE(.056f, {.80f, 1.45f}, {1.18f, 2.2f}, {.82f, 2.85f}, {.22f, 3.18f});
    SHADE(.24f, {5.58f, 1.5f}, {5.13f, 2.2f}, {5.53f, 2.95f}, {6.2f, 3.25f}); LINE(.056f, {5.48f, 1.45f}, {5.10f, 2.2f}, {5.46f, 2.85f}, {6.06f, 3.18f});
    LINE(.032f, {.20f, 1.55f}, {.30f, 2.05f}, {.22f, 2.5f}); LINE(.032f, {5.98f, 1.7f}, {5.88f, 2.15f}, {5.98f, 2.6f}); LIGHT(.24f, {.40f, 1.8f}, {.45f, 2.5f});
    LINE(.050f, {1.75f, 2.45f}, {1.62f, 3.1f}, {1.72f, 3.85f}); SHADE(.20f, {1.85f, 2.4f}, {1.78f, 3.1f}, {1.85f, 3.9f}); LIGHT(.20f, {1.30f, 2.9f}, {1.25f, 3.4f}); LINE(.036f, {1.05f, 3.75f}, {1.35f, 3.95f}, {1.70f, 3.92f});
    LINE(.050f, {4.62f, 2.5f}, {4.72f, 3.1f}, {4.55f, 3.8f}); LINE(.036f, {4.1f, 3.0f}, {3.95f, 3.5f}, {4.05f, 3.9f}); SHADE(.20f, {4.4f, 2.6f}, {4.5f, 3.2f}, {4.35f, 3.8f});
    LINE(.044f, {1.10f, 4.22f}, {1.55f, 4.34f}, {2.05f, 4.18f}); LINE(.030f, {1.25f, 4.46f}, {1.55f, 4.52f}, {1.85f, 4.44f}); SHADE(.18f, {.9f, 4.2f}, {1.6f, 4.35f}, {2.3f, 4.15f}); LINE(.040f, {4.40f, 4.35f}, {4.70f, 4.15f}, {5.05f, 4.32f});
    LINE(.050f, {.72f, 4.45f}, {.55f, 5.1f}, {.80f, 5.95f}); SHADE(.20f, {.60f, 4.5f}, {.42f, 5.1f}, {.66f, 6.0f}); LINE(.046f, {2.50f, 4.55f}, {2.72f, 5.2f}, {2.50f, 6.0f}); LINE(.040f, {5.40f, 4.6f}, {5.58f, 5.3f}, {5.35f, 6.1f}); LINE(.032f, {1.60f, 5.1f}, {1.66f, 5.7f}, {1.58f, 6.4f});
    LIGHT(.20f, {1.15f, 4.7f}, {1.12f, 5.3f});
    LINE(.030f, {3.0f, 3.0f}, {3.15f, 3.4f}, {3.05f, 3.8f});
    return ep_put(c, &b, .48f, .28f);
}
static uint32_t ep_man_leg(uint32_t c, float u, float v) {   /* x the way round from ahead, out, behind; y down it */
    EpBrush b = {0, 0, 0, 1, 1, 6.28318f * u, -.6f + 10.1f * ((v * 19 - 1) / 17)};
    LINE(.060f, {.98f, 1.9f}, {.74f, 2.8f}, {.90f, 3.85f}); SHADE(.26f, {1.15f, 1.8f}, {.90f, 2.8f}, {1.05f, 3.9f}); LINE(.056f, {5.72f, 2.2f}, {5.50f, 3.0f}, {5.78f, 3.9f}); SHADE(.24f, {5.55f, 2.1f}, {5.35f, 3.0f}, {5.60f, 4.0f}); LINE(.036f, {.10f, 2.6f}, {.05f, 3.2f}, {.12f, 3.75f});
    LIGHT(.28f, {.35f, 2.3f}, {.30f, 3.2f}); LIGHT(.22f, {6.0f, 2.7f}, {5.98f, 3.3f});
    LINE(.052f, {.62f, 4.05f}, {.58f, 4.65f}, {.30f, 5.10f}); LINE(.052f, {5.66f, 4.05f}, {5.70f, 4.65f}, {5.98f, 5.10f}); LINE(.040f, {.44f, 4.05f}, {.14f, 3.92f}); LINE(.040f, {5.84f, 4.05f}, {6.14f, 3.92f}); LINE(.034f, {.20f, 4.95f}, {.34f, 4.80f}); LINE(.034f, {6.08f, 4.95f}, {5.94f, 4.80f}); SHADE(.24f, {.55f, 5.0f}, {.10f, 5.35f}); SHADE(.24f, {5.73f, 5.0f}, {6.18f, 5.35f});
    LINE(.052f, {1.32f, 5.2f}, {1.08f, 6.1f}, {1.28f, 7.1f}); LINE(.052f, {4.98f, 5.2f}, {5.20f, 6.1f}, {5.0f, 7.1f}); SHADE(.22f, {1.45f, 5.2f}, {1.22f, 6.1f}, {1.40f, 7.2f}); LINE(.034f, {.16f, 5.6f}, {.22f, 6.7f}, {.16f, 7.9f}); LIGHT(.20f, {.50f, 5.8f}, {.48f, 6.8f});
    LINE(.052f, {3.14f, 5.4f}, {3.10f, 6.2f}, {3.14f, 7.0f}); LINE(.046f, {2.45f, 6.9f}, {2.75f, 7.35f}, {3.05f, 7.1f}); LINE(.046f, {3.85f, 6.9f}, {3.55f, 7.45f}, {3.22f, 7.1f}); LINE(.040f, {2.72f, 4.55f}, {3.14f, 4.68f}, {3.56f, 4.55f}); LINE(.050f, {3.14f, 2.0f}, {3.20f, 3.0f}, {3.08f, 3.9f}); SHADE(.26f, {2.6f, 4.75f}, {3.14f, 4.9f}, {3.7f, 4.75f}); LINE(.036f, {2.85f, 7.9f}, {2.95f, 8.8f}); LINE(.036f, {3.45f, 7.9f}, {3.35f, 8.8f});
    return ep_put(c, &b, .48f, .28f);
}
static uint32_t ep_foot_skin(uint32_t c, float u, float v) {      /* his toes; v from the heel */
    const float s = sinf(6.28318f * u);
    EpBrush b = {0, 0, 0, 1, 1.3f, s > -.35f ? cosf(6.28318f * u) : 9, v};
    LINE(.050f, {-.62f, .80f}, {-.60f, .88f}, {-.56f, .97f}); LINE(.050f, {-.26f, .80f}, {-.24f, .88f}, {-.22f, .98f}); LINE(.050f, {.12f, .80f}, {.11f, .88f}, {.10f, .98f}); LINE(.050f, {.50f, .80f}, {.47f, .88f}, {.44f, .97f});
    SHADE(.12f, {-.80f, .80f}, {0, .77f}, {.80f, .80f}); LINE(.030f, {-.30f, .45f}, {-.26f, .58f}, {-.28f, .70f}); LINE(.030f, {.22f, .45f}, {.18f, .58f}, {.20f, .70f}); LINE(.036f, {.85f, .20f}, {.70f, .32f}, {.80f, .44f}); LINE(.036f, {-.85f, .20f}, {-.70f, .32f}, {-.80f, .44f});
    return ep_put(c, &b, .50f, 0);
}
static uint32_t ep_neck_skin(uint32_t c, float u, float v) {      /* u .25 ahead; v from the jaw to the shoulders */
    EpBrush b = {0, 0, 0, 1, .5f, ab(u - .25f) > .5f ? 1 - ab(u - .25f) : ab(u - .25f), v};
    SHADE(.10f, {.20f, .1f}, {.14f, .5f}, {.05f, .95f}); LINE(.020f, {.21f, .12f}, {.15f, .5f}, {.06f, .92f}); LINE(.014f, {.035f, .45f}, {.03f, .7f}); SHADE(.16f, {.0f, .02f}, {.12f, .04f}, {.24f, .02f}); LINE(.014f, {.29f, .3f}, {.27f, .7f});
    return ep_put(c, &b, .50f, 0);
}
/* ---- cloth that hangs in folds: q along its folds (whole: out, between: in), down 0 at the waist to 1 at its hem */
static uint32_t ep_folds(uint32_t c, float q, float down, float seed, float fine_) {
    const float i = floorf(q + .5f), e = q - i, h = ep_h2((int)i, (int)seed), h2 = ep_h2((int)i, (int)seed + 31);      /* e: from the middle of what lies in */
    EpBrush b = {0, 0, 0, 1, 1, 0, 0};
    const float bend = .10f * sinf(down * (3 + 3 * h) + 6 * h2), d = ab(e - bend), from = .02f + .20f * h2, to = .70f + .32f * h;
    const float on = cy_s(from - .06f, from + .16f, down) * cy_s(to + .04f, to - .22f, down);
    b.sh = cy_s(.34f, .02f, d) * (.35f + .65f * down) * cy_s(-.05f, .2f, down) * .95f;
    b.ink = cy_s(1.0f, .45f, d / (.012f + .085f * fine_ * on + 1e-4f)) * (on > .02f);
    const float e2 = q + .5f - floorf(q + .5f) - .5f, d2 = ab(ab(e2) - .30f - .06f * sinf(down * 5 + 9 * h)), on2 = h > .42f ? cy_s(.55f - .3f * h2, .75f - .3f * h2, down) * cy_s(1.02f, .84f, down) : cy_s(.42f, .15f, down) * cy_s(.0f, .08f, down);
    const float l2 = (e2 > 0) == (h2 > .5f) ? cy_s(1, .4f, d2 / (.008f + .050f * fine_ * on2)) * (on2 > .02f) : 0;
    if (l2 > b.ink) b.ink = l2;
    b.li = cy_s(.17f, .02f, ab(ab(e) - .46f)) * cy_s(.1f, .5f, down) * cy_s(1.0f, .7f, down);
    const float under = cy_s(.10f, .0f, down); if (under > b.sh) b.sh = under;      /* what the belt shades */
    return ep_put(c, &b, .62f, .32f);
}
/* ---- metal beaten by hand: its light in a band, dents, scratches, lines cut near its edges */
static uint32_t ep_metal(uint32_t c, float u, float v, int cut, float seed) {
    EpBrush b = {0, 0, 0, 1, 1, u, v};
    const float gx = u * 9, gy = v * 5, i = floorf(gx), j = floorf(gy), rx = gx - i - .3f - .4f * ep_h2((int)(i + seed), (int)j), ry = gy - j - .3f - .4f * ep_h2((int)i, (int)(j + seed)), r = sqrtf(rx * rx + ry * ry);
    b.sh = .55f * cy_s(.30f, .18f, r) * cy_s(-.05f, .12f, rx + ry) + .55f * cy_s(.60f, 1, v); b.li = .8f * cy_s(.30f, .18f, r) * cy_s(.02f, -.12f, rx + ry);
    b.li = fmaxf(b.li, cy_h(v, .30f + .03f * sinf(u * 19), .09f));
    for (int k = 0; k < 7; k++) { const float x = ep_h2(k, (int)seed + 5), y = .15f + .7f * ep_h2(k, (int)seed + 8), l = .03f + .05f * ep_h2(k, 3); ep_tick(&b, x, y, x + l, y + l * (k & 1 ? 1.4f : -1.2f), .007f); }
    if (cut) {
        const float e = v < .5f ? v : 1 - v;
        if (ab(e - .15f) < .018f || e < .025f) b.ink = 1;
        if (cut > 1 && e > .22f) {                           /* a key, as on their vases */
            const float s = fr(u * 10), y = (v - .22f) / .56f;
            const int gx_ = (int)(s * 7), gy_ = (int)(y * 5);
            static const char *const key[5] = {"#######", "#.....#", "#.###.#", "#.#...#", "#.#####"};
            if (gy_ >= 0 && gy_ < 5 && key[gy_][gx_] == '#') b.ink = fmaxf(b.ink, .85f);
        }
    }
    return ep_put(c, &b, .55f, .55f);
}
/* ---- leather: creased, worn at its edges, sewn */
static uint32_t ep_leather(uint32_t c, float u, float v, int sewn) {
    EpBrush b = {0, 0, 0, 1, 1, u, v};
    const float e = v < .5f ? v : 1 - v, n = ep_noise(u * 7, v * 7);
    b.sh = .8f * cy_s(.50f, .78f, n), b.li = .7f * cy_s(.42f, .16f, n) + .8f * cy_s(.05f, .0f, e);
    for (int k = 0; k < 11; k++) { const float x = ep_h2(k, 41), y = .12f + .7f * ep_h2(k, 43), l = .05f + .09f * ep_h2(k, 47); ep_tick(&b, x, y, x + l * (k & 1 ? 1 : .4f), y + l * (k & 1 ? .25f : 1), .014f); }
    if (sewn && ab(e - .13f) < .024f && fr(u * 16) < .60f) return mix(c, 0xf0dcb0, .55f);
    if (sewn && ab(e - .175f) < .018f) b.ink = fmaxf(b.ink, .7f);
    return ep_put(c, &b, .55f, .30f);
}
/* ---- stone: broken faces, cracks, the marks of a dry brush */
static uint32_t ep_stone(uint32_t c, float x, float y) {
    const float px = x * 5 + .5f * ep_noise(x * 9, y * 9), py = y * 5 + .5f * ep_noise(x * 9 + 7, y * 9 + 5);
    float d1 = 9, d2 = 9, id = 0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        const int cx = (int)floorf(px) + i, cy = (int)floorf(py) + j;
        const float ex = (float)cx + ep_h2(cx, cy) - px, ey = (float)cy + ep_h2(cx + 9, cy + 4) - py, d = sqrtf(ex * ex + ey * ey);
        if (d < d1) d2 = d1, d1 = d, id = ep_h2(cx + 3, cy + 8); else if (d < d2) d2 = d;
    }
    const float e = d2 - d1, wide = .015f + .13f * cy_s(.45f, .85f, ep_noise(x * 6 + 3, y * 6)), hatch = fr((x * 1.0f + y * .55f) * 26 + ep_noise(x * 5, y * 5));
    uint32_t o = id > .62f ? mix(c, 0xffffff, .10f) : id < .32f ? ep_deep(c, .20f) : c;
    if (hatch < .22f && ep_noise(x * 8 + 2, y * 8 + 9) > .60f) o = mix(o, ep_deep(c, .62f), .60f);
    if (e > wide && e < wide + .09f && id > .45f) o = mix(o, 0xffffff, .22f);
    return mix(o, ep_deep(c, .80f), cy_s(wide, wide * .4f, e) * .92f);
}
/* ---- the scales of a serpent, n across, their tips at growing y (rows): each its own green, lit at its lip, a keel down it */
static float ep_scale_at(float x, float y, float *tone, float *lit) {      /* x, y in scales: how much of an edge is here */
    float edge = 1; *tone = .5f, *lit = 0;
    for (int k = 1; k >= -1; k--) {                          /* (the row above lies over the next) */
        const int r = (int)floorf(y) - k;
        const float at = y - (float)r, sx = x + .5f * (float)(r & 1), p = (sx - floorf(sx) - .5f) * 2, tip = 2.0f - .96f * powf(ab(p), 1.6f);
        if (at < 0 || at > tip) continue;
        const float d = tip - at;
        *tone = ep_h2((int)floorf(sx), r), *lit = cy_s(.62f, .22f, d) * cy_s(.12f, .26f, d);
        edge = cy_s(.20f, .07f, d);
        if (ab(p) < .07f && at > 1.0f && d > .35f) edge = fmaxf(edge, .55f);
        break;
    }
    return edge;
}
static uint32_t ep_scales(uint32_t c, uint32_t c2, float x, float y, float shade) {
    float tone, lit; const float e = ep_scale_at(x, y, &tone, &lit);
    uint32_t o = tone > .72f ? mix(c, c2, .75f) : tone < .30f ? ep_deep(c, .26f) : mix(c, c2, .18f);
    o = mix(o, ep_deep(c, .55f), shade), o = mix(o, mix(c2, 0xffffff, .18f), lit * .55f);
    return mix(o, ep_deep(c, .84f), e * .92f);
}
/* skin that turns to scales where m passes from 0 to 1: first a few alone */
static uint32_t ep_half_scaled(uint32_t skin, uint32_t c, uint32_t c2, float x, float y, float m) {
    float tone, lit; const float e = ep_scale_at(x, y, &tone, &lit), on = cy_s(.0f, .12f, m * 1.5f - tone);
    return on <= 0 ? skin : mix(skin, ep_scales(mix(c, skin, .55f * (1 - m)), c2, x, y, 0), on * (e > .5f ? 1 : .95f));
}
static uint32_t ep_medusa(const uint32_t *c, int part, float u, float v) {
    const uint32_t skin = c[SK_SILVER], hide = c[SK_METAL], pale = c[SK_GLASS];
    switch (part) {
    case EA_TORSO: {
        const float th = 6.28318f * (u - .5f), t = 12 * (((1 - v) * 23 - 1) / 21), x = ab(th);
        EpBrush b = {0, 0, 0, 1.75f, .75f, x, t};
        SHADE(.20f, {.06f, 9.0f}, {.40f, 8.9f}, {.85f, 9.3f}); LINE(.040f, {.08f, 9.15f}, {.36f, 9.10f}, {.72f, 9.35f}, {1.02f, 9.75f}); LINE(.030f, {.08f, 9.5f}, {.14f, 10.3f}, {.28f, 11.2f}); LINE(.030f, {2.95f, 10.4f}, {2.62f, 9.8f}, {2.2f, 9.6f}); SHADE(.24f, {3.14f, 11}, {3.14f, 7}); LINE(.030f, {1.16f, 9.0f}, {1.08f, 8.4f});
        const uint32_t o = ep_half_scaled(ep_put(skin, &b, .5f, 0), hide, pale, u * 26, v * 26, cy_s(.9f, 2.4f, x) * cy_s(12, 9.5f, t) + cy_s(8.6f, 7.6f, t));
        return o;
    }
    case EA_ARM: {
        const float a = 6.28318f * u, y = 1.10f + 5.8f * ((v * 12 - 1) / 10);
        EpBrush b = {0, 0, 0, .78f, 1, a, y};
        SHADE(.20f, {.80f, 1.5f}, {1.10f, 2.2f}, {.70f, 2.95f}); LINE(.036f, {.95f, 1.6f}, {1.12f, 2.2f}, {.80f, 2.8f}); LINE(.032f, {1.70f, 2.6f}, {1.62f, 3.2f}, {1.72f, 3.8f}); LINE(.030f, {1.2f, 4.2f}, {1.55f, 4.3f}, {1.95f, 4.2f}); LINE(.032f, {4.62f, 2.7f}, {4.72f, 3.3f}, {4.55f, 3.9f});
        const float out = cy_s(-.4f, .9f, cosf(a - 5.3f)), m = cy_s(3.4f, 4.6f, y + .7f * out) + .75f * out * cy_s(2.9f, 1.6f, ab(y - 1.6f) + 1.2f);
        return ep_half_scaled(ep_put(skin, &b, .5f, 0), hide, pale, u * 13, y * 3.1f, m > 1 ? 1 : m);
    }
    case EA_LEG: {
        const float a = 6.28318f * u, y = -.6f + 10.1f * ((v * 19 - 1) / 17), ahead = ab(atan2f(sinf(a), cosf(a)));
        if (ahead < .40f && y > 5.4f) { const float q = fr(y * 2.2f), e = ab(ahead - .37f); return e < .035f || q < .13f ? ep_deep(hide, .8f) : mix(c[SK_LIGHT2], ep_deep(c[SK_LIGHT2], .4f), cy_s(.55f, 1, q)); }
        return ep_scales(hide, pale, u * 14, y * 2.7f, .55f * cy_h(y, 5.2f, .35f) + .4f * cy_h(ahead, 3.14f, .5f));
    }
    case EA_WIDE: {                                          /* the skirt: a shed skin, scales in it, deep folds */
        const float down = 1 - v, q = u * 17 * .33f + .60f * 17, i = floorf(q + .5f), e = q - i;
        const uint32_t o = ep_folds(c[SK_MAIN], q, down, 3, 1.25f);
        float tone, lit; const float l = ep_scale_at(u * 44, down * 17, &tone, &lit), on = cy_s(.40f, .95f, down + .35f * (ep_noise(u * 12, down * 3) - .5f));
        if (down > .955f) return ab(down - .965f) < .009f ? c[SK_DARK] : c[SK_TRIM];
        return mix(mix(o, pale, lit * .40f * on * (ab(e) > .15f)), c[SK_DARK], l * .75f * on);
    }
    case EA_WIDE2: return ep_scales(hide, pale, u * 7, v * 2, .45f * cy_s(.12f, .0f, ab(u - .5f) > .38f ? .5f - ab(u - .5f) : 1));      /* tail (each ring of it: two rows) */
    case EA_WIDE3: {                                         /* the closer scales over her chest */
        const float th = 6.28318f * (u - .5f), x = ab(th), y = (1 - v) * 4.4f;
        EpBrush b = {0, 0, 0, 1.75f, .75f, x, y};
        SHADE(.36f, {.10f, .35f}, {.45f, .10f}, {.95f, .40f}, {1.3f, 1.4f}); SHADE(.20f, {0, 3.6f}, {0, .8f});
        return ep_scales(c[SK_MAIN], hide, u * 34, v * 9, b.sh * .75f);
    }
    case EA_S0: case EA_S1: case EA_S2: {                    /* serpents: along v from their root to the head */
        const uint32_t to = part == EA_S0 ? c[SK_ACCENT] : part == EA_S1 ? hide : pale;
        const float back = cy_h(u, .5f, .20f), band_ = cy_s(.35f, .20f, ab(fr(v * 6) - .5f));
        return ep_scales(mix(to, c[SK_DARK], .55f * band_ * back), part == EA_S2 ? c[SK_LIGHT2] : pale, u * 6, v * 26, 0);
    }
    case EA_S3: { const float q = v; EpBrush b = {0, 0, 0, 1, 1, u, v}; b.sh = cy_s(.5f, 1, q), b.li = cy_h(q, .25f, .15f); if (q < .07f) b.ink = 1; ep_tick(&b, .2f, .5f, .32f, .62f, .03f); ep_tick(&b, .66f, .35f, .8f, .5f, .03f); return ep_put(c[SK_LIGHT2], &b, .6f, .4f); }      /* belly plate */
    case EA_T0: return ep_metal(c[SK_TRIM], u, v, 1, 4);
    case EA_T1: return ep_neck_skin(skin, u, v);
    case EA_T2: return ep_metal(c[SK_TRIM], u, v, 2, 4);
    case EA_T3: return ep_scales(hide, pale, u * 7, v * 5, 0);      /* feet */
    }
    return skin;
}
static uint32_t ep_perseus(const uint32_t *c, int part, float u, float v) {
    switch (part) {
    case EA_TORSO: return ep_man_torso(c[SK_SILVER], u, v, 0);
    case EA_ARM: return ep_man_arm(c[SK_SILVER], u, v);
    case EA_LEG: return ep_man_leg(c[SK_SILVER], u, v);
    case EA_WIDE: {
        const float down = 1 - v;
        if (down > .86f && down < .90f) return c[SK_TRIM];   /* a woven border above its hem */
        return ep_folds(down > .90f ? c[SK_ACCENT] : c[SK_MAIN], u * 15, down, 7, 1);
    }
    case EA_WIDE2: {                                         /* the tunic: drawn to the pin and to the belt */
        const float th = 6.28318f * (u - .5f), hi = 6.6f - .3f * cosf(th) + 2.9f * sinf(th), q = ((1 - v) * 15 - 1) / 13, t = .2f + (hi - .2f) * q;
        EpBrush b = {0, 0, 0, 1.75f, .75f, th, t};
        SHADE(.30f, {1.10f, 9.2f}, {.42f, 7.0f}, {-.55f, 4.4f}); LINE(.062f, {1.05f, 9.0f}, {.45f, 7.0f}, {-.40f, 4.9f}); SHADE(.28f, {1.15f, 8.7f}, {.65f, 6.0f}, {-.10f, 2.9f}); LINE(.056f, {1.10f, 8.5f}, {.62f, 6.0f}, {.02f, 3.4f}); SHADE(.28f, {1.25f, 8.2f}, {1.0f, 5.6f}, {.66f, 2.9f}); LINE(.056f, {1.22f, 7.9f}, {.98f, 5.7f}, {.70f, 3.6f});
        LINE(.040f, {.62f, 5.2f}, {.42f, 4.2f}, {.36f, 3.1f}); LINE(.040f, {-.62f, 4.2f}, {-.56f, 3.6f}, {-.62f, 2.9f}); LINE(.036f, {-1.10f, 3.6f}, {-1.0f, 3.2f}, {-1.05f, 2.8f}); LINE(.040f, {-.20f, 4.5f}, {-.22f, 3.7f}, {-.14f, 2.9f}); LINE(.040f, {1.55f, 5.4f}, {1.42f, 4.2f}, {1.45f, 3.0f});
        LIGHT(.24f, {.80f, 8.2f}, {.25f, 6.0f}, {-.40f, 4.2f}); LIGHT(.24f, {1.12f, 7.4f}, {.80f, 5.2f}, {.45f, 3.4f});
        LINE(.050f, {1.95f, 8.6f}, {2.35f, 6.4f}, {2.75f, 3.4f}); SHADE(.28f, {1.90f, 8.6f}, {2.25f, 6.2f}, {2.62f, 3.2f}); LINE(.050f, {1.75f, 7.6f}, {1.95f, 5.6f}, {2.15f, 3.2f}); LINE(.050f, {2.55f, 8.0f}, {3.0f, 5.6f}, {3.1f, 3.4f}); LINE(.040f, {-3.1f, 5.6f}, {-2.85f, 4.3f}, {-2.75f, 3.0f}); LINE(.040f, {-2.4f, 4.3f}, {-2.25f, 3.6f}, {-2.28f, 2.9f}); LINE(.040f, {-1.7f, 3.9f}, {-1.62f, 3.3f}, {-1.66f, 2.8f});
        return ep_put(c[SK_MAIN], &b, .55f, .30f);
    }
    case EA_WIDE3: {                                         /* the cap: a wreath of laurel cut about it, beaten above */
        if (v < .34f) {
            const float y = (v - .17f) / .13f, s = fr(u * 26) - .5f, up = y > 0 ? 1 : -1, lx = s * 1.0f + .25f - ab(y) * .55f, ly = ab(y) - .48f, l = lx * lx * 14 + ly * ly * 5.2f;
            if (v < .035f || ab(v - .32f) < .012f) return ep_deep(c[SK_TRIM], .8f);
            (void)up;
            if (ab(y) < .10f) return ep_deep(c[SK_TRIM], .7f);
            return l < 1 ? l > .62f || ab(lx) < .035f ? ep_deep(c[SK_TRIM], .75f) : mix(c[SK_TRIM], 0xffffff, .30f) : ep_deep(c[SK_TRIM], .30f);
        }
        uint32_t o = ep_metal(c[SK_TRIM], fr(u * 2), (v - .34f) / .66f, 0, 9);
        const float s = ab(fr(u * 6) - .5f);
        return s < .018f ? ep_deep(c[SK_TRIM], .75f) : s < .045f ? mix(o, 0xffffff, .25f) : o;      /* the seams of its plates */
    }
    case EA_BIG: {                                           /* the cloak: ep_cloak's folds */
        const float s = u * 2 - 1, f = s * 10.5f + .8f, q = f / 6.28318f + .25f + .03f * sinf(v * 5 + 3 * s);
        if (v > .955f) return c[SK_TRIM];
        if (v > .940f) return ep_deep(c[SK_ACCENT], .8f);
        const uint32_t o = ep_folds(c[SK_ACCENT], q * 1.0f, v, 13, .62f);
        const float q2 = (s * 19 + 1) / 6.28318f + .25f, e = q2 - floorf(q2 + .5f), l = cy_s(.10f, .03f, ab(e - .08f * sinf(v * 7))) * cy_s(.45f, .7f, v) * cy_s(1, .85f, v) * (ep_h2((int)floorf(q2 + .5f), 5) > .4f);
        return mix(o, ep_deep(c[SK_ACCENT], .84f), l * .85f);
    }
    case EA_BIG2: {                                          /* the shield, v from its rim or its middle: a mirror, a ring of the key */
        EpBrush b = {0, 0, 0, 1, 1, u, v};
        const float g = u * 6.28318f; b.li = powf(ab(cosf(g + .5f)), 14), b.sh = .8f * powf(ab(sinf(g + .3f)), 8);
        if (ab(v - .5f) < .02f) b.ink = 1;
        return ep_put(c[SK_LIGHT1], &b, .6f, .9f);
    }
    case EA_S0: return ep_metal(c[SK_TRIM], u, v, 1, 2);
    case EA_S1: return ep_leather(c[SK_GLASS], u, v, 1);
    case EA_S2: {                                            /* a feather */
        const float x = u - .5f, n = fr((v - ab(x) * .8f) * 9), gap = ep_h2((int)floorf((v - ab(x) * .8f) * 9), x > 0 ? 3 : 4);
        if (ab(x) < .035f * (1.3f - v)) return 0x8d8778;
        uint32_t o = mix(c[SK_LIGHT2], 0x9aa4b8, .45f * cy_s(.75f, 1, v) + .30f * cy_s(.30f, 0, v));
        return n < .16f && gap > .35f && ab(x) > .08f + .2f * gap ? mix(o, 0x4a4c58, .8f) : o;
    }
    case EA_S3: { EpBrush b = {0, 0, 0, 1, 1, u, v}; b.li = cy_h(fr(u * 2), .3f, .12f), b.sh = cy_s(.55f, .8f, fr(u * 2)); for (int k = 0; k < 5; k++) ep_tick(&b, ep_h2(k, 61), .1f + .18f * (float)k, ep_h2(k, 61) + .1f, .16f + .18f * (float)k, .012f); return ep_put(c[SK_METAL], &b, .6f, .8f); }      /* steel */
    case EA_T0: return ep_scales(c[SK_GLOW], c[SK_LIGHT2], u * 5, v * 3, 0);
    case EA_T1: return ep_neck_skin(c[SK_SILVER], u, v);
    case EA_T2: return ep_metal(c[SK_TRIM], u, v, 2, 2);
    case EA_T4: return ep_foot_skin(c[SK_SILVER], u, v);
    case EA_T3: { const float q = fr(u * 5); return q < .16f ? ep_deep(c[SK_ACCENT], .85f) : q > .75f ? mix(c[SK_ACCENT], 0xffffff, .16f) : c[SK_ACCENT]; }      /* the cloak bunched at his shoulder */
    }
    return c[SK_SILVER];
}
static uint32_t ep_atlas(const uint32_t *c, int part, float u, float v) {
    switch (part) {
    case EA_TORSO: return ep_man_torso(c[SK_SILVER], u, v, 1);
    case EA_ARM: return ep_man_arm(c[SK_SILVER], u, v);
    case EA_LEG: return ep_man_leg(c[SK_SILVER], u, v);
    case EA_WIDE: {
        const float down = 1 - v;
        if (ab(down - .83f) < .012f || ab(down - .93f) < .012f) return ep_deep(c[SK_ACCENT], .8f);
        if (down > .83f && down < .93f) return fr(u * 60) < .5f ? c[SK_TRIM] : ep_deep(c[SK_ACCENT], .45f);
        return ep_folds(c[SK_ACCENT], u * 11, down, 5, 1);
    }
    case EA_WIDE2: {                                         /* the night ahead of him: v 0 its hem */
        const float x = u - .5f, e = .5f - ab(x), m = fr(v * 14);
        if (e < .07f) return e > .060f || e < .010f ? ep_deep(c[SK_TRIM], .8f) : m < .22f || (m > .5f && m < .72f && e > .02f && e < .05f) ? ep_deep(c[SK_TRIM], .65f) : c[SK_TRIM];
        const float w = x + .10f * sinf(v * 5 + 1), n = ep_noise(u * 9, v * 5);
        uint32_t o = mix(c[SK_MAIN], 0x5a4c9a, cy_h(w, 0, .14f) * (.35f + .5f * n));
        const float l = ab(fr(x * 5.2f + .25f + .10f * sinf(v * 6)) - .5f);
        return l < .06f * cy_s(.95f, .5f, v) * (ep_h2((int)floorf(x * 5.2f + .25f), 6) + .3f) ? ep_deep(c[SK_MAIN], .7f) : o;
    }
    case EA_WIDE3: {                                         /* the belt: dark hide, plates of gold nailed on */
        const float q = fr(u * 14), e = q < .5f ? q : 1 - q;
        if (e < .07f) return e < .02f ? 0x07080f : ep_deep(c[SK_DARK], .3f);
        if (v < .20f || v > .80f) return ep_leather(mix(c[SK_DARK], 0x6a4a3a, .35f), u * 3, v, 0);
        const float r = sqrtf((q - .5f) * (q - .5f) + (v - .5f) * (v - .5f) * .6f);
        return v < .235f || v > .765f || ab(r - .17f) < .025f || ab(e - .09f) < .02f ? ep_deep(c[SK_TRIM], .82f) : r < .17f && q + v < .92f ? mix(c[SK_TRIM], 0xffffff, .5f) : ep_metal(c[SK_TRIM], fr(u * 7), v, 0, 6);
    }
    case EA_BIG: {                                           /* heaven: u from one side of it to the other, v from its top */
        const float w = v - .52f - .16f * sinf(u * 4.2f + .6f), n = ep_noise(u * 14, v * 14), n2 = ep_noise(u * 6 + 4, v * 6), s = ep_noise((u + v * .3f) * 26, (v - u * .5f) * 7);
        uint32_t o = mix(c[SK_MAIN], 0x101a48, .75f * cy_s(.45f, .75f, n2));
        o = mix(o, 0x4a4aa4, .75f * cy_h(w, 0, .15f) * (.4f + n)), o = mix(o, 0x9a98dc, .62f * cy_h(w + .05f * (n2 - .5f), 0, .05f) * cy_s(.30f, .62f, s)), o = mix(o, 0x7a4a9a, .45f * cy_h(w, .13f, .07f) * cy_s(.45f, .7f, n));
        if (s > .72f && ab(w) > .12f) o = mix(o, 0x0a1030, .55f);      /* (a dry brush, in the dark of it) */
        static const float st[14][2] = {{.12f, .20f}, {.24f, .13f}, {.33f, .24f}, {.47f, .17f}, {.56f, .28f}, {.70f, .16f}, {.86f, .24f}, {.10f, .70f}, {.22f, .82f}, {.38f, .74f}, {.50f, .86f}, {.62f, .72f}, {.76f, .84f}, {.90f, .74f}};
        EpBrush b = {0, 0, 0, 1, 1, u, v};
        for (int i = 0; i < 13; i++) if (i != 6) { const P2 p[2] = {{st[i][0], st[i][1]}, {st[i + 1][0], st[i + 1][1]}}; const float ax = u - p[0].x, ay = v - p[0].y, dx = p[1].x - p[0].x, dy = p[1].y - p[0].y; float q = (ax * dx + ay * dy) / (dx * dx + dy * dy); if (q > .1f && q < .9f && ab(ax * dy - ay * dx) / sqrtf(dx * dx + dy * dy) < .0035f) o = mix(o, c[SK_LIGHT1], .6f); }
        for (int i = 0; i < 14; i++) { const float x = ab(u - st[i][0]), y = ab(v - st[i][1]); if (x * y < .00003f && x + y < .032f) o = mix(o, 0xfffbe0, .95f); }
        const float gx = u * 17, gy = v * 17; const int i = (int)gx, j = (int)gy; const float h = ep_h2(i, j + 90), ex = fr(gx) - .5f, ey = fr(gy) - .5f;
        if (h > .62f && ex * ex + ey * ey < .008f * (h - .4f) * 3) o = mix(o, 0xf4f0ff, .85f);
        return o;
    }
    case EA_BIG2: return ep_stone(c[SK_METAL], u, v);
    case EA_S0: return ep_metal(c[SK_TRIM], u, v, 1, 2);
    case EA_S1: {                                            /* his beard */
        const float q = fr(u * 3 + .12f * sinf(v * 5)), h = ep_h2((int)(u * 3), 7);
        return q < .20f * cy_s(1, .4f, v * (.8f + .4f * h)) + .03f ? 0x5a2008 : q > .55f && q < .75f && v < .7f ? 0xff9a50 : mix(c[SK_GLASS], 0xb84a14, .7f * cy_s(.35f, 0, v));
    }
    case EA_S2: { const float n = ep_noise(u * 6, v * 6 + 3); return n > .62f ? 0xb4c4dc : ab(n - .60f) < .02f ? 0x5a6478 : c[SK_LIGHT2]; }      /* snow */
    case EA_S3: return ep_leather(c[SK_ACCENT], fr(u * 3), v, 1);
    case EA_T0: { const float q = fr(u * 9 + .3f * ep_noise(u * 9, v * 4)); return q < .12f ? ep_deep(c[SK_METAL], .8f) : v > .92f || v < .08f ? ep_deep(c[SK_METAL], .5f) : ep_stone(c[SK_METAL], u * .9f, v * .9f); }
    case EA_T1: return ep_neck_skin(c[SK_SILVER], u, v);
    case EA_T2: return ep_metal(c[SK_TRIM], u, v, 2, 2);
    case EA_T4: return ep_foot_skin(c[SK_SILVER], u, v);
    }
    return c[SK_SILVER];
}
static int ep_drawn(int look) { return look == DEMONS * PACK_TOP + 24 || look == DEMONS * PACK_TOP + 25 || look == DEMONS * PACK_TOP + 26; }
static uint32_t ep_painted(int look, const uint32_t *c, float x, float y) {
    int i = 0;
    while (i < EA_PARTS - 1 && !(x >= k_ep_part[i][0] && x < k_ep_part[i][0] + k_ep_part[i][2] && y >= k_ep_part[i][1] && y < k_ep_part[i][1] + k_ep_part[i][3])) i++;
    const float u = (x - k_ep_part[i][0]) / k_ep_part[i][2], v = (y - k_ep_part[i][1]) / k_ep_part[i][3];
    return look % DEMONS == 24 ? ep_atlas(c, i, u, v) : look % DEMONS == 25 ? ep_perseus(c, i, u, v) : ep_medusa(c, i, u, v);
}
#endif
