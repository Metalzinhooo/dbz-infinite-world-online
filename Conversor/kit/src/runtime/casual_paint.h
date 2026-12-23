/* The clothes of the driving lesson (SKIN_DRIVER, SKIN_POSTBOY), painted over the game's own pictures. (only skins.c
   includes it; the pieces that go with them: casual.h)
   A cloth's picture keeps its folds: each texel is as dark as it was next to its cloth's lit colour, whatever its new
   colour. Where each part of a picture lies on the body was measured on the model (u and v below: 0 to 1).
   The pieces' picture, under its plain colours: casual_drawn */
enum { W_SHIRT, W_TROUSERS, W_UNDER, W_BOOTS, W_ARMS, W_ANKLES, W_BELT, W_BREAST };
static const struct { uint64_t hash; uint8_t what, lit; } k_piccolo[] = {      /* (lit: the brightest of the cloth's three) */
    {0x8441ebea0676a098ull, W_SHIRT, 107}, {0x47188d973fafdcd2ull, W_TROUSERS, 107}, {0xb077d68e38b2a226ull, W_ARMS, 0},
    {0x1e2b3b3147461fa8ull, W_ANKLES, 0}, {0x3691f9a9daa5bcedull, W_BOOTS, 133}, {0x72aa8efdee93fb9bull, W_BELT, 214}, {0x186e5251823a76b0ull, W_BREAST, 0}, {0x9313d4f54a36f15aull, W_BREAST, 0}, {0}};
static const uint32_t k_casual[2][SK_SOLIDS] = {
    /* MAIN      TRIM      DARK      METAL     LIGHT1    LIGHT2    ACCENT    SILVER    GLASS     GLOW */
    {0xdc3c22, 0x7c421c, 0x8e2414, 0x4e7cac, 0x355a84, 0xf6f6f2, 0xf0e8c0, 0xe6e4de, 0xc4b283, 0xe2c392},     /* red, brown, its inside, jeans and their lines, white, sneakers, buttons, soles, skin */
    {0xfcc81c, 0x9648b4, 0xb4880c, 0x4a7ca0, 0x2f566e, 0xf8f8f4, 0xf47424, 0x5c7ad2, 0x39468c, 0x6aa4e4}};    /* yellow, purple, its inside, jeans and their lines, white, orange, the cap, the letters, sneakers */

static float seg(float x, float y, float ax, float ay, float bx, float by) {      /* how far from a line */
    const float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
    float t = l > 0 ? ((x - ax) * dx + (y - ay) * dy) / l : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    x -= ax + dx * t; y -= ay + dy * t;
    return sqrtf(x * x + y * y);
}
/* how far from a letter's strokes, in a box 4 wide and 6 high, y down */
static float letter(char c, float x, float y) {
    static const struct { char c; const char *path; } k[] = {     /* (points, two digits each; a space lifts the pen) */
        {'P', "060030414233 03"}, {'O', "103041453616050110"}, {'S', "41301001021334453616 05"}, {'T', "0040 2026"},
        {'B', "06003041423303 3344453606"}, {'Y', "0023 402326"}, {'G', "41301001051636454323"}, {'K', "0006 4003 1346"}, {'U', "000516364540"}};
    float best = 99;
    if (x < -2 || x > 6 || y < -2 || y > 8) return best;
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        if (k[i].c != c) continue;
        int px = -1, py = -1;
        for (const char *p = k[i].path; *p;) {
            if (*p == ' ') { p++; px = -1; continue; }
            const int qx = p[0] - '0', qy = p[1] - '0';
            if (px >= 0) { const float d = seg(x, y, (float)px, (float)py, (float)qx, (float)qy); if (d < best) best = d; }
            px = qx, py = qy;
            p += 2;
        }
        /* (S's last curl and P's belly close on themselves) */
        if (c == 'P') { const float d = seg(x, y, 0, 3, 3, 3); if (d < best) best = d; }
        if (c == 'S') { const float d = seg(x, y, 0, 5, 1, 6); if (d < best) best = d; }
    }
    return best;
}
/* a word around x = 0, its letters h high; what comes back: the distance, in a letter's units */
static float word(const char *w, float x, float y, float h, float step) {
    const int n = (int)strlen(w);
    const float k = 6 / h;
    float best = 99;
    for (int i = 0; i < n; i++) {
        const float d = letter(w[i], (x - ((float)i - (float)(n - 1) / 2) * step) * k + 2, (y + h / 2) * k);
        if (d < best) best = d;
    }
    return best;
}
/* the shirt's cloth at x, y (as long as his arm's hand is wide, about): triangles strewn over it, each its own way; wrap:
   after how many squares it comes again */
static int strewn(float x, float y, int wrap) {
    const int cx = (int)floorf(x), cy = (int)floorf(y);
    for (int j = cy - 1; j <= cy + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            const int w = wrap ? ((i % wrap) + wrap) % wrap : i;
            uint32_t h = (uint32_t)(w + 77) * 0x9E3779B1u ^ (uint32_t)(j + 191) * 0x85EBCA77u;
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13;
            const float ox = (float)i + .5f + .22f * ((float)(h & 255) / 128 - 1) + ((j & 1) ? .25f : -.25f), oy = (float)j + .5f + .2f * ((float)(h >> 8 & 255) / 128 - 1);
            const float dx = x - ox, dy = y - oy;
            if (dx * dx + dy * dy > .25f) continue;
            const float a = (float)(h >> 16 & 255) / 255 * 6.283f, r = .25f + .06f * (float)(h >> 24 & 3) / 3;
            int in = 1;
            for (int k = 0; k < 3; k++) {       /* (long ones, not all alike) */
                const float b = a + 2.0944f * (float)k + (k == 1 ? .35f : 0);
                in &= dx * cosf(b) + dy * sinf(b) < r * (k ? .5f : .62f);
            }
            if (in) return 1;
        }
    return 0;
}
static uint32_t shirt_cloth(const uint32_t *c, float x, float y, int wrap) { return strewn(x, y, wrap) ? c[SK_TRIM] : c[SK_MAIN]; }
/* a line on the jeans, doubled by its stitches */
static uint32_t stitched(const uint32_t *c, float d, float w, uint32_t cloth) {
    return d < w ? c[SK_LIGHT1] : d > 2 * w && d < 3 * w ? mix(c[SK_METAL], c[SK_LIGHT2], .38f) : cloth;
}
static uint32_t jeans(const uint32_t *c, float u, float v) {      /* u: 0 his fly, .5 the side, 1 behind (both legs the same) */
    uint32_t o = c[SK_METAL];
    if (v < .055f) return v > .043f ? c[SK_LIGHT1] : fr(u * 5 + .2f) < .12f ? mix(c[SK_METAL], c[SK_LIGHT1], .6f) : mix(c[SK_METAL], c[SK_LIGHT2], .1f);     /* the waist, its loops */
    if (v < .20f && u < .17f) o = stitched(c, v < .15f ? ab(u - .125f) : seg(u, v, .125f, .15f, .055f, .195f), .008f, o);                                    /* the fly */
    if (v < .22f && u > .2f && u < .5f) {                                                                                                                 /* the front pockets */
        const float x = (u - .5f) / .23f, y = (v - .05f) / .13f;
        o = stitched(c, ab(sqrtf(x * x + y * y) - 1) * .12f, .005f, o);
    }
    if (v < .55f && u > .47f && u < .55f) o = stitched(c, ab(u - .5f), .0045f, o);                                                                         /* the outer seam */
    if (u > .6f && u < .88f && v > .11f && v < .30f) {                                                                                                    /* those behind */
        const float dx = ab(u - .74f), low = .265f - dx * .28f;
        float d = ab(dx - .1f + (v - .13f) * .1f);
        if (ab(v - .135f) < d) d = ab(v - .135f);
        if (ab(v - low) < d) d = ab(v - low);
        if (dx < .13f && v > .125f && v < low + .02f) o = stitched(c, d, .008f, o);
    }
    return o;
}
static uint32_t sneaker(const uint32_t *c, float u, float v, uint32_t body, uint32_t sole, uint32_t lace, int blue) {     /* the toes at u = .25 */
    const float x = ab(u - .25f), top = blue ? .68f : .61f;
    if (v > .95f) return v < .957f ? mix(body, 0, .55f) : sole;
    if (x < .19f && v > .885f) return v < .895f ? mix(body, 0, .55f) : blue ? lace : mix(body, lace, .6f);                 /* the toe */
    if (x < .085f && v > .60f && v < .86f) {                                                                              /* the tongue and its laces */
        if (x > .075f) return mix(body, 0, .45f);
        const float r = fr((v - .60f) * 19);
        return r < .5f ? (r < .08f || r > .42f ? mix(lace, 0, .45f) : lace) : mix(body, 0, .22f);
    }
    if (ab(v - top) < .008f) return mix(body, 0, .5f);
    if (u > .82f || u < .02f) return ab(u - .83f) < .008f ? mix(body, 0, .45f) : body;
    if (u > .52f && u < .74f && v > .72f && ab(u - .52f - (v - .72f) * .5f - .05f) < .035f) return blue ? c[SK_LIGHT2] : mix(body, 0, .16f);   /* the stripe at its side */
    return body;
}
static uint32_t dressed(const uint32_t *c, int post, int what, float u, float v, float *k) {
    if (post) switch (what) {
    case W_BREAST: {                                                     /* his face's: the breast alone, that it may not come through the tee */
        const float x = (u - .645f) * 5, y = 1 - (v - .84f) * 9.2f + .4f * x * x, n = .66f + .24f * x * x;
        *k = 1;
        return u < .632f || u > .885f || v < .70f || y > n + .14f ? ~0u : y > n ? c[SK_TRIM] : c[SK_MAIN];
    }
    case W_SHIRT:
        if (v < .33f && ab(u - .5f) < .19f && v > .1f) *k = 1;             /* (the hole of the neck: under the tee's front) */
        return c[SK_MAIN];
    case W_TROUSERS: return jeans(c, u, v);
    case W_BELT: *k = *k < .75f ? .75f : *k; return c[SK_MAIN];
    case W_ANKLES: *k = 1; return c[SK_LIGHT2];
    case W_BOOTS:
        if (v < .39f) { *k = 1; return u < .29f ? c[SK_LIGHT2] : c[SK_LIGHT2]; }
        *k = 1;
        if (v < .53f) return fr(v * 28) < .3f ? mix(c[SK_LIGHT2], c[SK_LIGHT1], .35f) : c[SK_LIGHT2];                       /* his socks */
        return sneaker(c, u, v, c[SK_GLOW], c[SK_LIGHT2], c[SK_LIGHT2], 1);
    case W_ARMS: {                                                       /* sleeves, with a few folds at the elbow and the cuffs */
        *k = 1;
        float d = 1;
        static const float fold[][4] = {{.05f, .50f, .22f, .54f}, {.12f, .60f, .30f, .57f}, {.55f, .48f, .70f, .53f}, {.62f, .60f, .80f, .56f}, {.35f, .38f, .45f, .47f},
                                        {.88f, .40f, .95f, .50f}, {.10f, .86f, .26f, .90f}, {.60f, .88f, .76f, .85f}, {.40f, .72f, .46f, .80f}};
        for (size_t i = 0; i < sizeof fold / sizeof *fold; i++) { const float e = seg(u, v, fold[i][0], fold[i][1], fold[i][2], fold[i][3]); if (e < d) d = e; }
        if (v < .27f && v > .02f) return c[SK_MAIN];                                      /* (the tee's shoulder, in its sleeve) */
        if (v > .925f) return v < .937f ? mix(c[SK_TRIM], 0, .6f) : mix(c[SK_TRIM], 0, .14f);
        return d < .005f ? mix(c[SK_TRIM], 0, .55f) : c[SK_TRIM];
    }
    default: return c[SK_MAIN];
    }
    switch (what) {
    case W_SHIRT:
        if (v < .33f && ab(u - .5f) < .19f && v > .1f) *k = 1;
        if (v < .5f && v > .3f && ab(ab(u - .5f) - .022f) < .004f) return mix(c[SK_MAIN], 0, .5f);                          /* where it is buttoned */
        return shirt_cloth(c, u * 14, v * 13, 0);
    case W_TROUSERS: return jeans(c, u, v);
    case W_UNDER:
        if (u > .5f) return c[SK_MAIN];
        if (v < .445f) {
            const float x = ab(u - .235f) * 4.6f, y = .55f - (v - .16f) * 5;
            if (x > (y + .12f) * .78f) return shirt_cloth(c, u * 12, v * 12, 0);
            *k = *k < .7f ? .8f : 1;
            return c[SK_LIGHT2];
        }                                                    /* the white one under it */
        if (v > .757f) return shirt_cloth(c, u * 24, v * 13, 0);                                                          /* (the belt) */
        if (u < .176f) return shirt_cloth(c, u * 24 + 5, v * 14, 0);                                                      /* its sleeves */
        *k = 1;
        return u < .353f ? c[SK_GLOW] : c[SK_METAL];                                                                     /* no wrist bands; no ropes */
    case W_BOOTS:
        *k = *k > .55f ? 1 : *k * 1.7f > 1 ? 1 : *k * 1.7f;
        if (v < .575f) { *k = 1; return ab(v - .5f) < .008f ? mix(c[SK_METAL], c[SK_LIGHT2], .38f) : c[SK_METAL]; }
        return sneaker(c, u, v, c[SK_ACCENT], c[SK_GLASS], c[SK_LIGHT2], 0);
    }
    return c[SK_MAIN];
}
/* the colours in one form: under the Kaioken's red light paler, or all would be black; his wrists' skin as his arms' */
static const uint32_t *casual_colours(int post, int form) {
    static _Thread_local uint32_t c[SK_SOLIDS];
    for (int i = 0; i < SK_SOLIDS; i++) c[i] = form == 1 ? mix(k_casual[post][i], 0xffffff, .3f) : k_casual[post][i];
    if (!post && form) c[SK_GLOW] = form == 1 ? 0xffe6c0 : 0xf8ecd8;
    if (!post && form == 1) c[SK_ACCENT] = 0xffffff, c[SK_METAL] = 0xe8dcf0;      /* (the shoes and what goes up into the jeans: the red light darkens them most) */
    return c;
}
/* the pieces' colours: that light does not reach them, so its red is in the colours */
static const uint32_t *piece_colours(int post, int form) {
    static _Thread_local uint32_t c[SK_SOLIDS];
    if (form != 1) return casual_colours(post, form);
    for (int i = 0; i < SK_SOLIDS; i++) {
        const uint32_t o = k_casual[post][i];
        const float r = (float)(o >> 16), g = (float)(o >> 8 & 255), b = (float)(o & 255), l = (2 * r + 5 * g + b) / 8, red = .55f * r + .60f * l + 30;
        c[i] = (uint32_t)(red > 250 ? 250 : red) << 16 | (uint32_t)(g * .52f + 8) << 8 | (uint32_t)(b * .55f + 8);
    }
    if (!post) c[SK_GLOW] = 0xc52b2c;                       /* his neck, as his face is then */
    return c;
}
static void casual_texture(int skin, int form, uint64_t hash, uint32_t *px, uint32_t w, uint32_t h) {
    const int post = skin == SKIN_POSTBOY;
    int what = -1, lit = 0;
    if (post) {
        for (int i = 0; k_piccolo[i].hash; i++) if (k_piccolo[i].hash == hash) what = k_piccolo[i].what, lit = k_piccolo[i].lit;
    } else
        for (const Cloth *q = k_goku; q->hash; q++)
            if (q->hash == hash) {
                what = q->part;
                for (int s = 0; s < 24; s += 8) if ((int)(q->from >> s & 255) > lit) lit = (int)(q->from >> s & 255);
            }
    if (what < 0) return;
    const uint32_t *c = casual_colours(post, form);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t *p = &px[y * w + x];
            int m = (int)(*p & 255);
            if ((int)(*p >> 8 & 255) > m) m = (int)(*p >> 8 & 255);
            if ((int)(*p >> 16 & 255) > m) m = (int)(*p >> 16 & 255);
            float k = lit ? (float)m / (float)lit : 1;
            if (k > 1) k = 1;
            if (form == 1 && !post && what == W_BOOTS && k < .8f) k = .8f;
            const uint32_t o = dressed(c, post, what, ((float)x + .5f) / (float)w, ((float)y + .5f) / (float)h, &k);
            uint32_t q = *p & 0xFF000000u;
            if (o == ~0u) continue;                 /* (as it is) */
            for (int i = 0; i < 3; i++) q |= (uint32_t)((float)(o >> (16 - 8 * i) & 255) * k + .5f) << (8 * i);
            *p = q;
        }
}
/* the jeans: along them from the waist (at .95) to the hem, around from ahead, out (.25), behind (.5), within (.75) */
static uint32_t jeans_cloth(const uint32_t *c, float u, float v) {
    const float y = .95f - u * 10.73f, x = v * 7.4f;      /* (lengths, as the model's) */
    const uint32_t line = mix(c[SK_METAL], c[SK_LIGHT2], .42f), dark = c[SK_LIGHT1];
    uint32_t o = c[SK_METAL];
    /* worn paler on the thighs, the knees and behind */
    const float pale = .30f * expf(-(y + 3.3f) * (y + 3.3f) / 2.2f - (v - .06f) * (v - .06f) / .010f) + .22f * expf(-(y + 5.0f) * (y + 5.0f) / .7f - (v - .05f) * (v - .05f) / .012f)
                     + .20f * expf(-(y + 1.7f) * (y + 1.7f) / .9f - (v - .42f) * (v - .42f) / .008f);
    o = mix(o, 0xffffff, pale);
    if (y > .50f) {                                       /* the waist, its loops, the button */
        if (y < .545f) return dark;
        if (v < .035f && y > .60f && y < .86f) return c[SK_GLASS];
        const float l = ab(v - .16f) < ab(v - .38f) ? ab(v - .16f) : ab(v - .38f);
        return l < .013f ? mix(c[SK_METAL], c[SK_LIGHT1], .55f) : l < .018f ? dark : y > .85f || y < .59f ? line : c[SK_METAL];
    }
    if (y > -1.45f && v < .12f) {                         /* the fly */
        const float d = y > -.75f ? ab(x - .42f) : seg(x, y, .42f, -.75f, .06f, -1.25f);
        if (v < .008f) return dark;
        if (d < .035f || (d > .075f && d < .105f)) return line;
    }
    if (y > -.75f && v > .09f && v < .25f) {              /* the pockets ahead */
        const float dx = (x - 1.85f) / 1.0f, dy = (y - .5f) / 1.05f, d = ab(sqrtf(dx * dx + dy * dy) - 1);
        if (d < .035f) return dark;
        if (d > .06f && d < .09f) return line;
    }
    if (y > -1.62f && y < -.12f && v > .29f && v < .47f) {                                /* those behind */
        const float dx = ab(x - 2.80f), low = -1.42f + dx * .32f;
        float d = ab(dx - .52f);
        if (ab(y + .22f) < d) d = ab(y + .22f);
        if (ab(y - low) < d) d = ab(y - low);
        if (dx < .60f && y < -.14f && y > low - .06f) {
            if (d < .035f) return dark;
            if (d > .065f && d < .095f) return line;
            const float w = ab(y + .62f + .22f * (.5f - dx) * (dx < .5f));
            if (w < .02f) return line;
        }
    }
    if (y < -9.12f) return y > -9.17f ? dark : ab(y + 9.68f) < .03f ? line : mix(c[SK_METAL], c[SK_LIGHT2], .20f);          /* turned up */
    if (ab(v - .25f) < .007f) return dark;                                               /* the seams */
    if (ab(v - .268f) < .004f) return line;
    if (y < -1.7f && ab(v - .75f) < .006f) return dark;
    static const float fold[][5] = {{.00f, -1.75f, 1.05f, -2.25f, .035f}, {.05f, -2.05f, .75f, -2.75f, .03f}, {2.6f, -1.95f, 3.7f, -2.15f, .035f}, {3.0f, -2.35f, 3.9f, -2.30f, .025f},
        {2.7f, -4.65f, 4.3f, -4.80f, .04f}, {2.9f, -5.05f, 4.0f, -5.25f, .03f}, {.75f, -4.45f, 1.35f, -4.62f, .025f}, {.7f, -5.45f, 1.4f, -5.25f, .025f},
        {.1f, -8.45f, 1.1f, -8.62f, .035f}, {.6f, -8.85f, 1.6f, -8.78f, .03f}, {2.7f, -8.55f, 3.9f, -8.42f, .035f}, {3.4f, -8.95f, 4.5f, -8.82f, .025f}, {5.4f, -8.6f, 6.3f, -8.72f, .03f}, {5.2f, -4.9f, 6.0f, -5.05f, .03f}, {3.3f, -6.6f, 3.6f, -7.7f, .02f}};
    for (size_t i = 0; i < sizeof fold / sizeof *fold; i++) {
        const float d = seg(x, y, fold[i][0], fold[i][1], fold[i][2], fold[i][3]);
        if (d < fold[i][4]) return dark;
        if (d < fold[i][4] + .10f && y < fold[i][1]) o = mix(o, dark, .35f);
    }
    return o;
}
/* a shirt's folds: how dark, 0 to 1; x across from his middle, y up, as long as the model's. Each a wedge, wide where the
   cloth is pulled from and thin where it ends */
static float folds(float x, float y, int back) {
    static const float k[2][8][5] = {
        {{2.45f, 3.05f, 1.35f, 2.15f, .11f}, {2.55f, 2.35f, 1.55f, 1.65f, .09f}, {2.7f, .95f, 1.35f, .62f, .10f}, {2.7f, .35f, 1.65f, .16f, .08f}, {1.75f, -1.75f, 1.62f, -.55f, .08f},
         {1.0f, -1.75f, .92f, -.95f, .06f}, {2.55f, -1.75f, 2.35f, -.75f, .08f}, {2.0f, 3.75f, 1.45f, 3.15f, .08f}},
        {{2.5f, 3.1f, 1.0f, 2.45f, .11f}, {2.5f, 2.3f, 1.25f, 1.75f, .09f}, {2.6f, .75f, .45f, 1.02f, .10f}, {2.6f, .15f, .8f, .50f, .08f}, {.85f, -1.75f, .75f, -.60f, .08f},
         {1.75f, -1.75f, 1.6f, -.70f, .08f}, {1.35f, 4.05f, .15f, 3.85f, .06f}, {2.5f, -1.75f, 2.35f, -.9f, .06f}}};
    for (int i = 0; i < 8; i++) {
        const float *f = k[back][i], X = ab(x), Y = y + (x < 0 ? .20f * (float)(i % 3 - 1) : 0), dx = f[2] - f[0], dy = f[3] - f[1], l = dx * dx + dy * dy;
        const float t = ((X - f[0]) * dx + (Y - f[1]) * dy) / l;
        if (t < 0 || t > 1) continue;
        const float bend = .10f * t * (1 - t) * 4, d = ab((X - f[0]) * dy - (Y - f[1]) * dx) / sqrtf(l) - bend;
        if (ab(d) < f[4] * (1 - t) + .008f) return 1;
    }
    return 0;
}
static float body_y(float t) {                            /* a ring's height (garment.h), about */
    static const float y[13] = {-1.45f, -.93f, -.25f, .55f, 1.4f, 2.3f, 3.0f, 3.5f, 3.95f, 4.3f, 4.6f, 4.8f, 4.95f};
    const int i = t >= 12 ? 11 : t < 0 ? 0 : (int)t;
    return y[i] + (y[i + 1] - y[i]) * (t - (float)i);
}
/* the pieces' picture, u and v of the whole of it (v from .25 on): the shirt's body, once around with his middle at .5, its
   neck up; its sleeves; (the long sleeves; the cap;) the jeans, lying down */
static uint32_t casual_drawn(const uint32_t *c, int post, float u, float v) {
    if (v < (post ? .53f : .66f)) {
        const float t = 12 * (1 - (v - .252f) / (post ? .273f : .403f)), y = body_y(t), a = (u - .5f) * 2, back = ab(a) > .5f, x = (back ? (a > 0 ? 1 - a : -1 - a) : a) * 5.6f;
        const float f = folds(x, y, back);
        uint32_t o = post ? c[SK_MAIN] : shirt_cloth(c, u * 26, (y + 2) * 2.15f, 26);
        if (post) {
            if (!back) {
                const float d = word("POSTBOY", x, -(y - 2.75f), .60f, .41f);
                if (d < .55f) return c[SK_GLASS];
                if (d < .80f) return mix(c[SK_MAIN], c[SK_GLASS], .35f);
            }
            if (ab(y + 1.05f) < .026f) return mix(c[SK_MAIN], 0, .35f);
        } else {
            if (ab(y + 1.28f) < .026f) return mix(o, 0, .40f);                              /* the hem's stitches */
            if (!back && y < 3.3f && (ab(x - .24f) < .022f || ab(x + .24f) < .022f)) return mix(o, 0, .50f);      /* where it is buttoned */
        }
        return f > 0 ? mix(o, 0, post ? .17f : .26f) : o;
    }
    if (post && u >= .5f && v < .6225f) {                 /* the long sleeves: plain, their cuffs ribbed */
        const float b = (v - .532f) / .088f;
        return b < .885f ? c[SK_TRIM] : b < .90f ? mix(c[SK_TRIM], 0, .55f) : mix(c[SK_TRIM], 0, fr(u * 60) < .3f ? .22f : .08f);
    }
    if (v < (post ? .6225f : .76f)) {                     /* the short ones: from the shoulder to the hem */
        const float w = post ? u * 2 : u, b = post ? (v - .532f) / .088f : (v - .665f) / .09f, x = w * 6.6f, y = b * 2.5f;
        const uint32_t o = post ? c[SK_MAIN] : shirt_cloth(c, w * 14, y * 2.15f + 3, 14);
        static const float k[3][4] = {{1.2f, 1.3f, 1.5f, 2.0f}, {3.1f, 1.0f, 3.4f, 1.7f}, {4.9f, 1.4f, 5.2f, 2.1f}};
        if (ab(b - .90f) < .016f) return mix(o, 0, .40f);
        for (int i = 0; i < 3; i++) if (seg(x, y, k[i][0], k[i][1], k[i][2], k[i][3]) < .035f) return mix(o, 0, .34f);
        return o;
    }
    if (post && v < .814f) {
        const float t = (v - .625f) / .1875f;
        if (u < .5f) {                                                    /* the white panel, as seen from behind him */
            const float x = (u * 2 - .5f) * 1.9f, y = (t - .5f) * 1.3f, d = word("GOKUU", x, y - .13f, .42f, .37f);
            return d < .62f ? c[SK_ACCENT] : d < 1.12f ? mix(c[SK_ACCENT], 0, .75f) : c[SK_LIGHT2];
        }
        const float x = fr((u - .5f) * 2 * 6);
        return x < .035f || x > .965f ? mix(c[SK_SILVER], 0, .5f) : t > .93f ? mix(c[SK_SILVER], 0, .3f) : c[SK_SILVER];     /* the six gores' seams */
    }
    return jeans_cloth(c, u, post ? (v - .8155f) / .1805f : (v - .765f) / .23f);
}
