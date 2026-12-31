/* The simple skins' colours and prints (skins.c includes it, after packs_paint.h): the fighter's own clothes, dyed in the
   colours of a collection, and no pieces; the rare ones with drawings on them. Three dyes for each, given out among the 42. */
typedef struct { uint32_t cloth[D_HAIR], print; } Dye;      /* (D_SKIN's: of one who wears nothing) */
static const Dye k_dyes[PACKS][3] = {
    [PACK_SPACE] = {{{0x6c7cc0, 0x1e2c62, 0x141e44, 0xe4e8f2, 0xf07c24}, 0xf4f8ff}, {{0xc8d0e4, 0x3a2a6c, 0x201a44, 0xd8dcea, 0x46c8f0}, 0xffe9a0}, {{0x5c98b4, 0x16485e, 0x122c40, 0xe8ecf4, 0xf0c040}, 0xe8fbff}},
    [PACK_DEMON] = {{{0xb04848, 0x7c1420, 0x2a161c, 0x181014, 0xe09a2c}, 0xff7a1c}, {{0x7c5a94, 0x2c1a26, 0x661420, 0x20141a, 0xc8ccd4}, 0xf0361c}, {{0x905078, 0x4c1a4c, 0x221426, 0x181018, 0xe8b040}, 0xd848f0}},
    [PACK_DESERT] = {{{0xdcb478, 0xd2a862, 0x8c5c32, 0x60402a, 0x2492a0}, 0x9c4a20}, {{0xc89060, 0xb4683a, 0xd8be8c, 0x5c3a26, 0xe0b030}, 0x5c2a18}, {{0xb8b0a0, 0xe4d8ba, 0xa07448, 0x6c4c30, 0xb03826}, 0x2a7c8c}},
    [PACK_CYBER] = {{{0x6c84a0, 0x1c2234, 0x141826, 0x28304a, 0x1ee0d8}, 0x24f0e4}, {{0x8c74a4, 0x26182e, 0x181222, 0x342440, 0xff3ca8}, 0xff48b4}, {{0x90946c, 0x22241e, 0x181a16, 0x34382c, 0xd8f02c}, 0xe0f838}},
    [PACK_DRUID] = {{{0x84a868, 0x44703a, 0x5c4630, 0x3c2c1e, 0xc8a850}, 0x86ac4c}, {{0xa89060, 0x6c5232, 0x3a5430, 0x32261a, 0x9cc85c}, 0x9a7a44}, {{0x70a090, 0x2c5c50, 0x44382a, 0x30241c, 0xd8c890}, 0x58a080}},
    [PACK_BASALT] = {{{0x90b0e0, 0x2a64c8, 0x222c40, 0xe8ecf2, 0xf0be28}, 0xf4f6fa}, {{0xe0a088, 0xcc3c2c, 0x2a2a34, 0xe8e8e8, 0xf2f2f2}, 0xffd23c}, {{0x90d0b0, 0x208a66, 0x24342e, 0xf0eee4, 0xf08a28}, 0xeafff0}},        /* (Capsule's) */
    [PACK_NATAL] = {{{0xe09090, 0xba2230, 0x1f6236, 0x3c2620, 0xf0f2f6}, 0xfafcff}, {{0x98c8a0, 0x1f6a3e, 0xa62430, 0x3c2620, 0xf0d060}, 0xf6f2e4}, {{0xb8d4ec, 0x2c5c9a, 0x24364e, 0xe4eaf2, 0xe03038}, 0xf4faff}}};
static float speck(int a, int b) { uint32_t q = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u; q = (q ^ q >> 13) * 1274126177u; return (float)((q ^ q >> 16) & 1023) / 1023; }
/* which of the dyes a cloth takes; -1: it stays. Some clothes are told of as skin there, and four have a body of one colour, that is dyed */
static int dye_of(int who, const DemonCloth *c) {
    const uint32_t q = c->from;
    if (c->part == D_HAIR) return -1;
    if (c->part != D_SKIN) return c->part;
    if (who == 8) return q == 0x573235 ? D_TOP : q == 0x42485c ? D_LEGS : -1;
    if (who == 34) return q == 0x474852 ? D_LEGS : -1;
    if (who == 38) return q >> 16 == 0x42 || q >> 16 == 0x43 ? D_LEGS : -1;
    if (who == CHR_CELL) return !q ? -1 : lum((int)(q >> 16), (int)(q >> 8 & 255), (int)(q & 255)) < 450 ? D_LEGS : D_SKIN;
    if (who == 36 || who == 40) return q ? D_SKIN : -1;
    return who == 33 || who == 37 ? D_SKIN : -1;
}
/* the rare ones' drawings, large, in two inks: 1, 2 which one is at x, y; 0: the cloth */
static int drawn_at(int pack, float x, float y) {
    const float big = pack == PACK_CYBER ? 24 : pack == PACK_DEMON ? 22 : 30;
    const int j = (int)(y / big), i = (int)((x + (j & 1 ? big / 2 : 0)) / big);
    const float u = (fr((x + (j & 1 ? big / 2 : 0)) / big) - .5f) * big, v = (fr(y / big) - .5f) * big, r = sqrtf(u * u + v * v), k = speck(i + 5, j + 3);
    switch (pack) {
    case PACK_SPACE: {                                      /* worlds with their rings, stars of four rays, and dust */
        if ((i + j) % 2 == 0) {
            const float a = u * .92f + v * .38f, b = (v * .92f - u * .38f) * 3.2f, q = sqrtf(a * a + b * b);
            if (q > 9.6f && q < 12.6f && (b > 0 || r > 6.4f)) return 2;
            return r < 6.4f ? (ab(v + u * .4f) < 1.3f ? 2 : 1) : 0;
        }
        { const float s = 1 - (ab(u) + ab(v)) / 11, thin = fminf(ab(u), ab(v)); if (s > 0 && thin < 2.2f * s + .3f) return 1; }
        return ab(ab(u) - 11) + ab(ab(v) - 10) < 1.7f ? 2 : 0;
    }
    case PACK_DEMON: {                                      /* tongues of fire, one within another */
        const float h = (v + 11) / 22, lean = sinf(h * 5 + k * 6) * 2.2f * h, w = 7.2f * sinf(3.14159265f * powf(1 - h, .62f)) * (1 - .25f * h), a = ab(u - lean);
        const float h2 = (v + 11) / 13, w2 = h2 < 1 ? 4.0f * sinf(3.14159265f * powf(1 - h2, .62f)) : 0;
        return a < w2 ? 2 : a < w ? 1 : 0;
    }
    case PACK_DESERT: {                                     /* a row of suns, a row of pyramids, a woven border between */
        const float edge_ = 15 - ab(v);
        if (edge_ < 1.1f) return 2;
        if (edge_ < 4.2f && ab(edge_ - 2.6f - (ab(fr(x / 7.5f) - .5f) * 4 - 1)) < .8f) return 1;
        if (j & 1) return r < 4 ? 1 : r > 5.2f && r < 9.6f && cosf(8 * atan2f(v, u)) > .35f + (r - 5.2f) * .13f ? 2 : 0;
        const float h = (v + 8.5f) / 17, w = (1 - h) * 11.5f;
        return h > 0 && h < 1 && ab(u) < w ? u > w * .25f ? 2 : 1 : 0;
    }
    case PACK_CYBER: {                                      /* a board: chips, joints, wide traces that turn */
        const float a = ab(u), b = ab(v);
        if (k > .72f) { if (a < 5 && b < 5) return a < 2.6f && b < 2.6f ? 2 : a > 3.8f || b > 3.8f ? 1 : 0; return b < .9f || (a < .9f) ? 1 : 0; }
        if (k > .45f) return r < 2 ? 0 : r < 4.2f ? 2 : b < .9f ? 1 : 0;
        if (k > .2f) return (a < .9f && v < .9f) || (b < .9f && u > -.9f) ? 1 : ab(u - v - 7) < 1 && u > 3 ? 2 : 0;
        return b < .9f || ab(b - 4) < .7f ? 1 : 0;
    }
    case PACK_DRUID: {                                      /* leaves with their ribs, and a flower now and then */
        if (k > .62f) return r < 2.4f ? 1 : r < 6.2f + 3.2f * cosf(5 * atan2f(v, u)) ? 2 : 0;
        const float a = 6.28f * speck(i + 1, j + 7), p = (u * cosf(a) + v * sinf(a)) / 12.5f, q = (v * cosf(a) - u * sinf(a)) / 12.5f, w = .46f * (1 - p * p) * (1 - .25f * p);
        if (ab(p) > 1 || ab(q) > w) return 0;
        return ab(q) < .055f || ab(fr((p * 2.4f - ab(q) * 2.6f) + 4) - .5f) < .09f ? 2 : 1;
    }
    case PACK_NATAL: {                                      /* knitted: large flakes, firs, a border of dots between */
        const float s = 1.7f, gx = floorf(x / s) * s + s / 2, gy = floorf(y / s) * s + s / 2, row = fr(gy / 44) * 44, dx = ab(fr(gx / 22.1f) * 22.1f - 11.05f), dy = ab(row - 11);
        if (dy < 9 && (dx < 1 || dy < 1 || ab(dx - dy) < 1) && dx < 9 && dx + dy < 12) return 1;
        if (ab(dx + dy - 7.6f) < 1 && fminf(dx, dy) < 3.2f) return 1;
        if (ab(row - 23) < 1 || ab(row - 42.6f) < 1) return 2;
        { const float h = (row - 26) / 14, step = fr(h * 3); if (h > 0 && h < 1 && dx < (1 - floorf(h * 3) / 3.6f) * 7.5f * (1 - .62f * step) + .5f) return 2; }
        return 0;
    }
    default: {                                              /* (Capsule's: two wide bands across, and its round badge) */
        const float d = fr((x + y) / 60) * 60;
        if (d < 11) return 1;
        if (d > 14.5f && d < 18) return 2;
        const float cx = fr(x / 60) * 60 - 25, cy = fr(y / 60) * 60 - 16, q = sqrtf(cx * cx + cy * cy);
        return q < 7.5f ? q > 5.6f || (q > 1.6f && q < 3.8f && cx < 1.4f) ? 1 : 2 : 0;
    }
    }
}
static float seg_(float x, float y, float ax, float ay, float bx, float by) {      /* how far x, y is from a line */
    const float dx = bx - ax, dy = by - ay; float t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + .001f);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return sqrtf((x - ax - dx * t) * (x - ax - dx * t) + (y - ay - dy * t) * (y - ay - dy * t));
}
static int wrap8(int a, int n) { a %= n; return a < 0 ? a + n : a; }
static float cloud(float x, float y, int n) {               /* soft noise, n cells a side, that joins at the picture's edges */
    const float cx = x * (float)n / 128, cy = y * (float)n / 128; const int i = (int)floorf(cx), j = (int)floorf(cy);
    float u = cx - (float)i, v = cy - (float)j; u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
#define K(a, b) speck(wrap8(a, n) + 11 * n, wrap8(b, n) + 3)
    return (K(i, j) * (1 - u) + K(i + 1, j) * u) * (1 - v) + (K(i, j + 1) * (1 - u) + K(i + 1, j + 1) * u) * v;
#undef K
}
static float cells_edge(float x, float y, int n) {          /* how far from the nearest crack between cells */
    const float s = 128.f / (float)n; const int i = (int)floorf(x / s), j = (int)floorf(y / s); float a = 1e9f, b = 1e9f;
    for (int q = -1; q < 2; q++) for (int w = -1; w < 2; w++) {
        const int ii = i + q, jj = j + w; const float px = ((float)ii + .15f + .7f * speck(wrap8(ii, n) + 71, wrap8(jj, n) + 5)) * s, py = ((float)jj + .15f + .7f * speck(wrap8(ii, n) + 9, wrap8(jj, n) + 83)) * s, d = sqrtf((x - px) * (x - px) + (y - py) * (y - py));
        if (d < a) b = a, a = d; else if (d < b) b = d;
    }
    return b - a;
}
/* a border along a cloth: two lines and a small motif between. v from its middle; 12 high */
static int border_(int pack, float x, float v) {
    const float a = ab(v), u = fr(x / 16) * 16 - 8;
    if (a > 7) return 0;
    if (a > 5.4f) return 2;
    if (a > 4.4f) return 3;
    switch (pack) {
    case PACK_SPACE: return ab(u) + a < 3 ? 1 : ab(ab(u) - 6) < .9f && a < 1 ? 1 : 3;
    case PACK_DEMON: return ab(v - (ab(u) - 4) * .8f) < 1.3f ? 1 : 3;                       /* (teeth) */
    case PACK_DESERT: return (ab(u) < 5 && v > -3.2f && ab(u) < 1.2f * (v + 3.4f)) ? 1 : 3;     /* (lotus) */
    case PACK_CYBER: return fr((x + v) / 8) < .5f ? 1 : 3;
    case PACK_DRUID: { const float w = 3 * sinf(x * 6.2832f / 32); return ab(v - w) < 1.1f || ab(v + w) < 1.1f ? 1 : 3; }      /* (plait) */
    case PACK_NATAL: return ab(ab(u) - 4 + ab(v)) < 1 ? 1 : ab(u) < 1.2f && a < 1.2f ? 2 : 3;
    default: return (int)floorf(x / 4) + (int)floorf((v + 8) / 4) & 1 ? 1 : 3;              /* (checks) */
    }
}
/* the drawings of a collection, four kinds each; inks: 1 the print, 2 the trim, 3 the cloth darker, 4 lighter. All of them join at 128 */
static int design_at(int pack, int kind, float x, float y) {
    const float px = fr(x / 64) * 64 - 32, py = fr(y / 64) * 64 - 32, pr = sqrtf(px * px + py * py), pa = atan2f(py, px);
    const float qx = fr(x / 32) * 32 - 16, qy = fr(y / 32) * 32 - 16, qr = sqrtf(qx * qx + qy * qy);
    const int ci = wrap8((int)floorf(x / 32), 4), cj = wrap8((int)floorf(y / 32), 4), bi = wrap8((int)floorf(x / 64), 2), bj = wrap8((int)floorf(y / 64), 2);
    if (kind == 0) { const int k = drawn_at(pack, x, y); return k ? k : cloud(x, y, 8) > .62f ? 3 : 0; }
    switch (pack * 4 + kind) {
    case PACK_SPACE * 4 + 1: {                              /* a chart of the sky: circles of the orbits, stars joined by lines */
        for (int i = 0; i < 3; i++) if (ab(pr - 12 - 8 * (float)i) < .7f && fr(pa * 6 / 6.2832f + .3f * (float)i) < .82f) return 2;
        if (pr < 5) return pr < 3 ? 2 : 1;
        { const float a = 1.3f + 2.1f * (float)(bi + 2 * bj), ox = 20 * cosf(a), oy = 20 * sinf(a), d = sqrtf((px - ox) * (px - ox) + (py - oy) * (py - oy)); if (d < 3.4f) return d < 2 ? 1 : 3; }
        { const float s[5][2] = {{8, 58}, {38, 66}, {60, 48}, {90, 70}, {118, 54}}; for (int i = 0; i < 5; i++) { const float d = ab(x - s[i][0]) + ab(y - s[i][1]); if (d < 3) return 1; if (i < 4 && seg_(x, y, s[i][0], s[i][1], s[i + 1][0], s[i + 1][1]) < .7f) return 1; } }
        return cloud(x, y, 6) > .58f ? 3 : 0;
    }
    case PACK_SPACE * 4 + 2: {                              /* a pilot's: quilted panels, seams, labels */
        const float sx = ab(qx), sy = ab(qy);
        if (sx > 14.9f || sy > 14.9f) return 3;
        if ((ci + cj * 3) % 5 == 0) return sx < 9 && sy < 6 ? sx > 7.8f || sy > 4.8f ? 2 : ab(qy) < 1 || ab(qy - 3) < .6f ? 1 : 3 : 0;
        if ((ci * 3 + cj) % 4 == 1) return fr((x + y) / 10.6667f) < .5f && sy < 5 ? 1 : sy < 6.2f ? 2 : 0;
        if (ab(sx - 12) + ab(sy - 12) < 1.8f) return 2;
        return ab(fr(y / 8) * 8 - 4) < .6f ? 4 : 0;
    }
    case PACK_SPACE * 4 + 3: {                              /* a cloud of stars, in bands of light */
        const float c = cloud(x, y, 4) * .6f + cloud(x, y, 9) * .3f + cloud(x, y, 18) * .1f, h = speck((int)x / 3 + 17, (int)y / 3 + 5);
        if (h > .985f) return 1;
        if (ab(qx) * ab(qy) < 1.4f && ab(qx) + ab(qy) < 7 && (ci * 5 + cj * 3) % 7 == 1) return 1;
        return c > .66f ? 1 : c > .60f ? 2 : c > .52f ? 4 : c < .36f ? 3 : 0;
    }
    case PACK_DEMON * 4 + 1: {                              /* scales as waves, one over another, as on a warrior's silk */
        const int j = (int)floorf(y / 16); const float u = fr(x / 32 + (j & 1 ? .5f : 0)) * 32 - 16, v = fr(y / 16) * 16;
        float d = sqrtf(u * u + (v - 16) * (v - 16)) ; if (d > 16) d = sqrtf((ab(u) - 16) * (ab(u) - 16) + v * v);
        return d > 14.6f ? 2 : ab(d - 10) < 1.1f ? 1 : ab(d - 5.4f) < 1.1f ? 1 : d > 11.4f ? 0 : 3;
    }
    case PACK_DEMON * 4 + 2: {                              /* a seal: rings, a star of seven, signs between */
        if (ab(pr - 28) < 1.2f || ab(pr - 20) < .9f) return 1;
        if (pr > 21 && pr < 27) { const float s = fr(pa * 14 / 6.2832f) - .5f; return ab(s) < .28f && ab(pr - 24) < 1.9f && !(ab(s) < .12f && pr > 24) ? 2 : 3; }
        if (pr < 20) { for (int i = 0; i < 7; i++) { const float a = 6.2832f * (float)i / 7, b = 6.2832f * (float)(i + 3) / 7; if (seg_(px, py, 19 * cosf(a), 19 * sinf(a), 19 * cosf(b), 19 * sinf(b)) < .8f) return 1; } return pr < 3.5f ? 2 : 3; }
        return ab(px) + ab(py) > 56 ? 2 : 0;
    }
    case PACK_DEMON * 4 + 3: { const float e = cells_edge(x, y, 6); return e < 1.6f ? 1 : e < 3.4f ? 2 : e < 6 ? 3 : 0; }      /* burnt ground, fire in its cracks */
    case PACK_DESERT * 4 + 1: {                             /* a frieze: eyes, columns of lotus, chevrons */
        const float v = fr(y / 64) * 64;
        if (v < 14) return border_(pack, x, v - 7);
        if (v > 50) return ab(fr((v + ab(qx) * .6f) / 7) - .5f) < .22f ? 1 : ab(fr((v + ab(qx) * .6f) / 7 + .5f) - .5f) < .15f ? 2 : 0;
        const float w = v - 32, lid = 7 * (1 - px * px / 400);
        if (ab(px) < 20 && ab(w) < lid) return ab(ab(w) - lid) < 1.5f ? 1 : sqrtf(px * px + w * w) < 4.6f ? sqrtf(px * px + w * w) < 2.2f ? 1 : 2 : 0;
        if (ab(px) < 24 && ab(w + 11 - px * px * .012f) < 1.3f) return 1;
        if (seg_(px, w, -3, 7, -7, 16) < 1.3f || seg_(px, w, 5, 7, 15, 14) < 1.2f) return 1;
        return ab(px) > 27 ? ab(px) > 29 ? 2 : 1 : 0;
    }
    case PACK_DESERT * 4 + 2: {                             /* a carpet of the tents: stepped lozenges, one in another */
        const float d = floorf(ab(px) / 4) * 4 + floorf(ab(py) / 4) * 4;
        if (d < 4) return 2; if (d < 12) return 1; if (d < 16) return 0; if (d < 20) return 2; if (d < 28) return 3; if (d < 32) return 1;
        return d > 48 ? 2 : d > 40 ? 1 : d < 36 ? 0 : 3;
    }
    case PACK_DESERT * 4 + 3: {                             /* a falcon's wing: rows of feathers */
        const int j = (int)floorf(y / 21.3334f); const float u = fr(x / 16 + (j & 1 ? .5f : 0)) * 16 - 8, v = fr(y / 21.3334f) * 21.3334f, tip = 21 - u * u * .16f;
        if (v > tip - 1.6f) return 3; if (v > tip - 4.4f) return 2; if (ab(u) > 7.2f) return 3;
        return ab(u) < .7f ? 3 : v > tip - 11 ? 1 : ab(fr((v + ab(u) * 1.2f) / 4) - .5f) < .14f ? 3 : 0;
    }
    case PACK_CYBER * 4 + 1: {                              /* a net of six sides, some of them lit */
        const float hx = x / 16, hy = y / 14.2222f; const int j = (int)floorf(hy); const float o = j & 1 ? .5f : 0; float best = 1e9f, next = 1e9f; int bi_ = 0, bj_ = 0;
        for (int q = -1; q < 2; q++) for (int w = -1; w < 2; w++) { const int jj = j + q; const float oo = jj & 1 ? .5f : 0, cx = floorf(hx - o) + (float)w + oo + .5f, cy = (float)jj + .5f, d = (hx - cx) * (hx - cx) * 256 + (hy - cy) * (hy - cy) * 202; if (d < best) next = best, best = d, bi_ = (int)floorf(cx), bj_ = jj; else if (d < next) next = d; }
        const float e = sqrtf(next) - sqrtf(best), k = speck(wrap8(bi_, 8) + 31, wrap8(bj_, 9) + 7);
        return e < 1.7f ? k > .5f ? 1 : 3 : k > .86f ? 1 : k > .74f ? 2 : k < .25f ? 3 : 0;
    }
    case PACK_CYBER * 4 + 2: {                              /* signs that fall, broken by the noise of the line */
        const int g = (int)floorf(x / 5.3334f), h = (int)floorf(y / 5.3334f), col = wrap8(g / 4, 6), row = wrap8(h / 5, 5); const float k = speck(col * 7 + wrap8(g, 4), row * 9 + wrap8(h, 5) + 40);
        if (fr(y / 42.6667f) < .10f) return speck((int)(x / 9), (int)(y / 42.6667f)) > .4f ? 2 : 1;
        if (wrap8(g, 4) == 3 || wrap8(h, 5) == 4) return 0;
        return k > .52f && speck(col + 3, row + 90) > .28f ? speck(col + 13, row + 50) > .75f ? 2 : 1 : ab(fr(y / 4) - .5f) < .2f ? 3 : 0;
    }
    case PACK_CYBER * 4 + 3: {                              /* panels cut aslant, arrows, bars */
        const float d = fr((x + y) / 64) * 64, e = fr((x - y) / 32) * 32;
        if (d < 2) return 1; if (d < 16) return fr((x - y) / 8) < .5f ? 3 : 0; if (d < 18) return 1;
        if (d > 26 && d < 40 && e < 22 && ab(ab(d - 33) - (e - 8) * .6f) < 1.6f) return 2;
        return d > 50 && d < 53 ? 2 : d > 55 && d < 56.4f ? 1 : d > 44 ? 3 : 0;
    }
    case PACK_DRUID * 4 + 1: {                              /* a knot without an end: bands over and under */
        const float a = fr((x + y) / 32) * 32 - 16, b = fr((x - y) / 32) * 32 - 16; const int over = ((int)floorf((x + y) / 32) + (int)floorf((x - y) / 32)) & 1;
        const float p1 = ab(a), p2 = ab(b), one = over ? p1 : p2, two = over ? p2 : p1;
        if (one < 5) return one > 3.6f ? 2 : one < .8f ? 3 : 1;
        if (one < 6.6f) return 3;
        if (two < 5) return two > 3.6f ? 2 : two < .8f ? 3 : 1;
        return p1 + p2 > 27 ? 2 : 0;
    }
    case PACK_DRUID * 4 + 2: {                              /* wood: rings of the years about its knots */
        const float w = 1.6f * sinf(y * 6.2832f / 64 + 2 * cloud(x, y, 4)) , a = pr + 6 * cloud(x, y, 6) + w, k = fr(a / 6.2f);
        if (pr < 5) return 2; return k < .22f ? 3 : k < .34f ? 1 : k > .8f ? 4 : 0;
    }
    case PACK_DRUID * 4 + 3: {                              /* three spirals from one middle, ivy between */
        for (int i = 0; i < 3; i++) { const float a = 6.2832f * (float)i / 3 + .5f, cx = 13 * cosf(a), cy = 13 * sinf(a), dx = px - cx, dy = py - cy, r = sqrtf(dx * dx + dy * dy); if (r < 12.4f) return ab(fr(r / 4.6f - (atan2f(dy, dx) - a) / 6.2832f) - .5f) < .24f ? 1 : 3; }
        if (pr < 28 && pr > 26.2f) return 2;
        { const float ux = 32 - ab(px), uy = 32 - ab(py), l = (ux + uy) / 18, w = ab(ux - uy) / 9; if (l < 1 && w < .9f * (1 - l) * (l + .35f)) return w < .08f ? 3 : 2; }
        return 0;
    }
    case PACK_BASALT * 4 + 1: {                             /* a team's jacket: thin lines, bands, its round badge with a letter */
        const float v = fr(y / 64) * 64;
        if (v < 5 || (v > 14 && v < 19)) return 1; if (v >= 5 && v <= 14) return 2;
        if (pr < 17 && bi == bj) return 0;
        { const float cy = v - 42, r = sqrtf(px * px + cy * cy), t = atan2f(cy, px); if (bi == 0 && r < 15) return r > 13 ? 1 : r > 11.8f ? 2 : r > 4.6f && r < 9 && ab(t) > .75f ? 1 : 3; }
        return fr(x / 8) < .12f ? 4 : 0;
    }
    case PACK_BASALT * 4 + 2: {                             /* the eighties: triangles, squiggles, dots */
        const int k = (ci * 3 + cj * 5) % 4;
        if (k == 0) return qy > -8 && qy < 8 && ab(qx) < (qy + 8) * .62f ? qy > 6 || ab(qx) > (qy + 8) * .62f - 1.8f ? 1 : 3 : 0;
        if (k == 1) return ab(qx) < 13 && ab(qy - 4 * sinf(qx * .72f)) < 1.7f ? 2 : 0;
        if (k == 2) return qr < 8 ? qr > 5.6f ? 1 : 2 : 0;
        return fr(qx / 6.4f) < .4f && fr(qy / 6.4f) < .4f && ab(qx) < 13 && ab(qy) < 13 ? 1 : 0;
    }
    case PACK_BASALT * 4 + 3: {                             /* a racer's: blocks of colour, a flag of checks */
        const float d = fr((x + y * .5f) / 128) * 128;
        if (d < 40) return 3; if (d < 44) return 1; if (d < 60) return ((int)floorf(x / 5.3334f) + (int)floorf(y / 5.3334f)) & 1 ? 1 : 2; if (d < 64) return 1; if (d > 84 && d < 92) return 2;
        return d > 95 && d < 98 ? 1 : 0;
    }
    case PACK_NATAL * 4 + 1: {                              /* a tartan */
        const float a = ab(qx), b = ab(qy); const int t = ((int)x + (int)y) & 3;
        if (ab(a - 11) < .8f || ab(b - 11) < .8f) return 1; if (a < 1 || b < 1) return 2;
        return a < 6 && b < 6 ? 3 : a < 6 || b < 6 ? t < 2 ? 3 : 0 : 0;
    }
    case PACK_NATAL * 4 + 2: {                              /* the ribbons of the north: rows, no two alike */
        const float v = fr(y / 64) * 64;
        if (v < 14) return border_(pack, x, v - 7);
        if (v < 18) return fr(x / 8) < .5f ? 1 : 2; if (v < 24) return 0;
        if (v < 40) return ab((v - 32) - (ab(fr(x / 16) * 16 - 8) - 4) * 1.4f) < 1.8f ? 1 : ab((v - 27) - (ab(fr(x / 16) * 16 - 8) - 4) * 1.4f) < 1 ? 2 : 0;
        if (v < 43) return 2; if (v < 54) return ab(fr(x / 10.6667f) * 10.6667f - 5.3f) + ab(v - 48.5f) < 4 ? 1 : 3;
        return v < 57 ? 2 : 0;
    }
    case PACK_NATAL * 4 + 3: {                              /* flakes as large as a hand, sweets, holly */
        const int k = (bi + bj) & 1;
        if (!k) { const float s = ab(fr(pa * 6 / 6.2832f) - .5f) * 6.2832f / 6 * pr, l = 1.3f; if (pr < 27 && s < l) return 1; for (int i = 1; i < 4; i++) { const float at = 7 * (float)i; if (pr > at && pr < at + 7 && ab(s - (pr - at) * .75f) < 1.1f) return 1; } return pr < 4.5f ? 2 : pr < 29 && pr > 27.6f ? 4 : 0; }
        { const float r = sqrtf((px + 10) * (px + 10) + (py + 10) * (py + 10)); if (r < 9.5f) return fr(atan2f(py + 10, px + 10) * 4 / 6.2832f + r * .05f) < .5f ? 1 : 2; }
        { const float ax = px - 11, ay = py - 10, r = sqrtf(ax * ax + ay * ay); if (r < 3.2f) return 1; for (int i = 0; i < 2; i++) { const float a = i ? .4f : 2.5f, p = (ax * cosf(a) + ay * sinf(a) - 9) / 8, q = (ay * cosf(a) - ax * sinf(a)) / 8; if (ab(p) < 1 && ab(q) < .45f * (1 - p * p) + .12f * cosf(p * 12)) return ab(q) < .07f ? 3 : 2; } }
        return 0;
    }
    }
    return 0;
}
/* which drawing, how large and which way: the top not as the legs, nor one fighter as the next */
static int rare_ink(int pack, int who, int part, float x, float y) {
    static const uint8_t k_top[4] = {0, 2, 1, 3}, k_low[4] = {3, 1, 2, 0};
    const int q = (who + who / 4) & 3, trim = part == D_TRIM || part == D_BOOTS;
    if (trim) { const float d = fr((x + y) / 16), e = fr((x - y) / 16); return d < .09f || e < .09f ? 3 : ab(d - .545f) + ab(e - .545f) < .16f ? 1 : 0; }      /* (quilted, a stud in each) */
    const int kind = part == D_LEGS ? k_low[q] : k_top[q];
    if (part == D_LEGS) {                                   /* (bands along it, plain cloth and the drawing by turns) */
        const float v = fr(y / 64) * 64;
        if (v < 14) return border_(pack, x, v - 7);
        if (kind == k_top[q]) return cloud(x, y, 8) > .6f ? 3 : 0;
    }
    if (who % 5 == 2) { const float t = x; x = y, y = t; }
    if (who % 3 == 1) x = 128 - x;
    return design_at(pack, kind, x, y);
}
#include "olimpo_simple.h"
static void simple_texture(int look, int rich, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const int who = look % DEMONS, pack = look / DEMONS;
    if (pack == PACK_OLIMPO) { greek_texture(who, rich, hash, px, w, h); return; }
    const Dye *d = &k_dyes[pack][(who + who / 3 + (rich ? 1 : 0)) % 3];      /* (the common one: only this; the rare one: drawings on it) */
    const uint32_t n = w * h;
    if (hash == TAN_SHADE) return;
    uint8_t *a = malloc(n), *was = malloc(n);
    if (!a || !was) { free(a), free(was); return; }
    for (uint32_t i = 0; i < n; i++) { const uint8_t *p = (const uint8_t *)&px[i]; was[i] = (uint8_t)((p[0] + p[1] + p[2]) / 3), a[i] = p[3], px[i] &= 0xFFFFFF; }
    for (int i = k_demon_first[who]; i < k_demon_first[who + 1]; i++) {
        const DemonCloth *c = &k_demon_cloth[i];
        const int part = c->hash == hash ? dye_of(who, c) : -1;
        if (part < 0) continue;
        uint32_t to = d->cloth[part], print = d->print, trim = d->cloth[D_TRIM];
        for (int j = 0; c->less && j < 24; j += 8) {       /* (its shade takes that away again) */
            const uint32_t v = (to >> j & 255) + (c->less >> j & 255), q = (print >> j & 255) + (c->less >> j & 255);
            to = (to & ~(255u << j)) | (v > 255 ? 255 : v) << j, print = (print & ~(255u << j)) | (q > 255 ? 255 : q) << j;
            const uint32_t e = (trim >> j & 255) + (c->less >> j & 255);
            trim = (trim & ~(255u << j)) | (e > 255 ? 255 : e) << j;
        }
        if (c->from) recolour(px, n, c->from, to, 1, 1);
        else for (uint32_t k = 0; k < n; k++) {
            uint8_t *p = (uint8_t *)&px[k];
            for (int j = 0; j < 3; j++) p[j] = (uint8_t)(p[j] * (to >> (16 - 8 * j) & 255) / 255);
            p[3] = 1;
        }
        const int full = lum((int)(to >> 16 & 255), (int)(to >> 8 & 255), (int)(to & 255));
        for (uint32_t k = 0; k < n; k++) {
            uint8_t *p = (uint8_t *)&px[k];
            if (p[3] != 1) continue;
            p[3] = 2;                                       /* (done, print and all) */
            if (!rich || (!c->from && was[k] < 96) || !full) continue;
            const int ink = rare_ink(pack, who, part, (float)(k % w) * 128 / (float)w, (float)(k / w) * 128 / (float)w);
            if (!ink) continue;
            if (ink > 2) { const float m = ink == 3 ? .74f : 1.22f; for (int j = 0; j < 3; j++) { const float v = (float)p[j] * m; p[j] = (uint8_t)(v > 255 ? 255 : v); } continue; }
            const uint32_t with = ink == 1 ? print : trim;
            const float s = part == D_SKIN ? .72f : .95f, l = (float)lum(p[0], p[1], p[2]) / (float)full;
            for (int j = 0; j < 3; j++) { const float v = (float)p[j] * (1 - s) + (float)(with >> (16 - 8 * j) & 255) * l * s; p[j] = (uint8_t)(v > 255 ? 255 : v); }
        }
    }
    for (uint32_t i = 0; i < n; i++) px[i] = (px[i] & 0xFFFFFF) | (uint32_t)a[i] << 24;
    free(a), free(was);
}
