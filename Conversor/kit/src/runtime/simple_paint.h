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
static void simple_texture(int look, int rich, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const int who = look % DEMONS, pack = look / DEMONS;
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
            if (!rich || part == D_TRIM || part == D_BOOTS || (!c->from && was[k] < 96) || !full) continue;
            const int ink = drawn_at(pack, (float)(k % w) * 128 / (float)w, (float)(k / w) * 128 / (float)w);
            if (!ink) continue;
            const uint32_t with = ink == 1 ? print : trim;
            const float s = part == D_SKIN ? .72f : .95f, l = (float)lum(p[0], p[1], p[2]) / (float)full;
            for (int j = 0; j < 3; j++) { const float v = (float)p[j] * (1 - s) + (float)(with >> (16 - 8 * j) & 255) * l * s; p[j] = (uint8_t)(v > 255 ? 255 : v); }
        }
    }
    for (uint32_t i = 0; i < n; i++) px[i] = (px[i] & 0xFFFFFF) | (uint32_t)a[i] << 24;
    free(a), free(was);
}
