/* What is drawn on the suits of robes.h, and their colours (skins.c includes it). The picture's parts are those of the
   swordsman's (wild_paint.h): the body, the sleeves, the skirt, the bracers; then trousers, fur or a mantle, or the hat. */
static const uint32_t k_robes[4][SK_SOLIDS] = {
    /* MAIN    TRIM      DARK      METAL     LIGHT1    LIGHT2    ACCENT    SILVER    GLASS     GLOW */
    {0x1f8f96, 0xd9b765, 0x1c4552, 0xc26a3a, 0x145a62, 0xf1ead6, 0xf0903c, 0xdfe7ea, 0x7fe0d4, 0xf4c9a0},      /* the monk: sea green, straw, wooden beads, a sash of orange */
    {0x2c3a86, 0xe8b84a, 0x1b2148, 0xf0c558, 0x202a5e, 0xe9e2d2, 0xc65a3a, 0xd8dce8, 0x66d6f0, 0xf4c9a0},      /* the nomad: night blue, gold, sand */
{0xf4b320, 0xd8352f, 0x33363f, 0xf2f4f6, 0xb8541c, 0xfff6e0, 0xd8352f, 0xe4e9f0, 0x7fe0f0, 0xf4c9a0},      /* a jacket of sun yellow, charcoal, red */
    {0x6a35b0, 0xc9d2e2, 0x2a2140, 0xdfe6f2, 0x4a2284, 0xe9ecf6, 0xf0457f, 0xe4e9f0, 0xf07fb0, 0xf4c9a0}};     /* a coat of midnight blue, grey fur */
/* the light he is in: 0 the usual; 1 the Kaioken's red, that does not reach the pieces; 2 a Super Saiyan's, with deep shades */
static int light_of(int skin, int form) {
    const int chr = skin_chr(skin);
    return chr == CHR_GOKU ? (form == 1 ? 1 : form >= 2 && form <= 4 && skin != SKIN_DRIVER ? 2 : 0) : (chr == CHR_TRUNKS || chr == CHR_VEGETA) && form >= 1 ? 2 : 0;
}
static const uint32_t *robe_colours(int skin, int light) {
    static _Thread_local uint32_t c[SK_SOLIDS];
    const uint32_t *k = skin == SKIN_RANGER ? k_fox : k_robes[skin - SKIN_MONK];
    for (int i = 0; i < SK_SOLIDS; i++) {
        const uint32_t o = k[i];
        if (light == 1) {
            const float r = (float)(o >> 16), g = (float)(o >> 8 & 255), b = (float)(o & 255), l = (2 * r + 5 * g + b) / 8, red = .55f * r + .60f * l + 58;
            c[i] = (uint32_t)(red > 250 ? 250 : red) << 16 | (uint32_t)(g * .52f + 8) << 8 | (uint32_t)(b * .55f + 8);
        } else {
            c[i] = 0;
            for (int j = 0; j < 24; j += 8) { const uint32_t v = light ? (o >> j & 255) * 122 / 100 + 26 : o >> j & 255; c[i] |= (v > 255 ? 255 : v) << j; }
        }
    }
    return c;
}
/* Goku's own under them: his wrist bands and his boots, in the usual light and in the red one (that darkens them) */
static const Look k_robe_look[2][2] = {{{{0, 0, 0x202a5e, 0x8a5a34}, {0}}, {{0, 0, 0xc8b8d8, 0xf0dcc8}, {0}}}, {{{0, 0, 0, 0}, {0}}, {{0, 0, 0, 0}, {0}}}};
static float fold_of(float x, float y) {                    /* trousers' folds, x once around (7.4), y down from the waist (10.7) */
    static const float k[8][4] = {{.4f, 2.6f, 1.6f, 3.2f}, {2.7f, 2.4f, 3.9f, 2.9f}, {.3f, 5.6f, 1.5f, 5.9f}, {2.8f, 5.4f, 4.2f, 5.7f}, {5.2f, 5.8f, 6.4f, 5.5f}, {.6f, 8.9f, 1.8f, 9.3f}, {3.0f, 9.2f, 4.4f, 8.9f}, {5.4f, 8.8f, 6.6f, 9.2f}};
    float best = 9;
    for (int i = 0; i < 8; i++) { const float d = seg(x, y, k[i][0], k[i][1], k[i][2], k[i][3]); if (d < best) best = d; }
    return best;
}
static uint32_t plain_trousers(uint32_t c, uint32_t side, float u, float v) {
    const float x = v * 7.4f, y = u * 10.73f;
    if (ab(v - .25f) < .022f && side) return side;
    return fold_of(x, y) < .045f ? mix(c, 0, .38f) : c;
}
static float hashed(int x, int y) { const uint32_t h = (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u; return (float)((h ^ h >> 15) * 0x2C1B3C6Du >> 12 & 1023) / 1023; }
/* a night sky: stars of three sizes, some of them joined. x y of about a hand each; wrap: after how many x it comes again */
static uint32_t sky(const uint32_t *c, float x, float y, int wrap) {
    const int cx = (int)floorf(x), cy = (int)floorf(y);
#define STAR_X(i, j) ((float)(i) + .2f + .6f * hashed(((i) % wrap + wrap) % wrap, (j)))
#define STAR_Y(i, j) ((float)(j) + .2f + .6f * hashed(((i) % wrap + wrap) % wrap + 77, (j)))
    for (int j = cy - 1; j <= cy + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            const float sx = STAR_X(i, j), sy = STAR_Y(i, j), q = hashed(((i) % wrap + wrap) % wrap + 31, j), dx = ab(x - sx), dy = ab(y - sy);
            const float r = q > .6f ? .20f : .10f;
            if (dx + dy + 5 * (dx < dy ? dx : dy) < r) return q > .6f ? c[SK_METAL] : c[SK_LIGHT2];
            if (q > .45f && seg(x, y, sx, sy, STAR_X(i + 1, j), STAR_Y(i + 1, j)) < .018f) return mix(c[SK_MAIN], c[SK_LIGHT2], .55f);
        }
#undef STAR_X
#undef STAR_Y
    return c[SK_MAIN];
}
/* waves one behind the other, as rows of arcs: x comes again after a whole number */
static uint32_t waves(const uint32_t *c, float x, float y) {
    for (int k = 0; k < 3; k++) {                            /* (the nearest row first: it covers those behind) */
        const float row = floorf(y * 2) + (float)k, X = fr(x + ((int)row & 1 ? .5f : 0) + 8) - .5f, Y = (row + 1) * .5f - y, r = sqrtf(X * X + Y * Y);
        if (r < .5f) return r > .43f ? c[SK_LIGHT2] : r > .30f && r < .35f ? c[SK_LIGHT2] : r > .16f && r < .21f ? c[SK_LIGHT2] : c[SK_MAIN];
    }
    return c[SK_MAIN];
}
/* a bolt of lightning in a square of 1 about 0, 0: how far inside its outline, about */
static float bolt(float x, float y) {
    const float a = y > -.06f ? ab(x + .10f - .42f * y) - .13f - .10f * y : 9, b = y < .10f ? ab(x - .06f - .42f * y) - .17f * (y + .62f) : 9;
    return -(a < b ? a : b) - (ab(y) > .60f ? 1 : 0);
}
/* a sun behind two peaks, in a disc of 1 */
static uint32_t peaks(const uint32_t *c, float x, float y, uint32_t under) {
    const float r = sqrtf(x * x + y * y);
    if (r > 1) return under;
    if (r > .88f) return c[SK_DARK];
    const float a = .48f - 1.15f * ab(x + .18f), b = .12f - 1.0f * ab(x - .42f), h = a > b ? a : b;
    if (y < h) return y > h - .24f - .07f * sinf(x * 22) ? c[SK_LIGHT2] : c[SK_DARK];
    return (x - .30f) * (x - .30f) + (y - .34f) * (y - .34f) < .085f ? c[SK_MAIN] : c[SK_TRIM];
}
static uint32_t jacket_drawn(int his_long, const uint32_t *c, float u, float v) {      /* 0 Goku's, 1 Vegeta's */
    const int coat = his_long;
    if (v < .503f) {
        const float t = 12 * (1 - (v - .252f) / .248f), y = body_y(t), a = (u - .5f) * 2, back = ab(a) > .5f, x = (back ? (a > 0 ? 1 - a : -1 - a) : a) * 5.6f, X = ab(x);
        const uint32_t dim = folds(x, y, back) > 0;
        if (!coat) {
            const float yoke = y - 3.05f + (back ? .22f : -.22f) * X;          /* charcoal over the shoulders, a red line under it */
            if (!back && X < .045f) return c[SK_METAL];
            if (!back && X < .15f) return c[SK_DARK];
            if (yoke > 0) return dim ? mix(c[SK_DARK], 0, .25f) : c[SK_DARK];
            if (yoke > -.20f) return c[SK_TRIM];
            if (yoke > -.27f) return c[SK_LIGHT2];
            if (back) { const uint32_t o = peaks(c, x / .92f, (y - 1.45f) / .92f, 0x1000000); if (o != 0x1000000) return o; }
            else { const uint32_t o = peaks(c, (x - 1.02f) / .42f, (y - 2.18f) / .42f, 0x1000000); if (o != 0x1000000) return o; }
            if (!back && y > -.55f && y < .85f) { const float e = X - (1.45f - .42f * (y + .55f)); if (ab(e) < .045f) return c[SK_DARK]; if (e > .045f && e < .13f) return c[SK_TRIM]; }     /* slanted pockets */
            return dim ? mix(c[SK_MAIN], c[SK_LIGHT1], .40f) : c[SK_MAIN];
        }
        const float e = x - (.42f + .20f * y);
        if (!back) {
            if (ab(e) < .055f) return c[SK_ACCENT];
            if (e < 0 && e > -.36f) { const float q = fr(y * 1.35f + 10) - .5f, dx = (e + .22f) * 1.35f; if (dx * dx + q * q < .011f) return c[SK_METAL]; }
            if (e > .055f && e < .12f) return c[SK_DARK];
            const float b = bolt((x + 1.05f) / .85f, (y - 2.55f) / .85f);
            if (b > .035f) return c[SK_METAL];
            if (b > -.02f) return c[SK_DARK];
        } else {
            const float b = bolt((x + .05f) / 2.7f, (y - 2.15f) / 2.7f);
            if (b > .022f) return c[SK_ACCENT];
            if (b > 0) return c[SK_METAL];
        }
        const uint32_t o = !back && e > 0 ? c[SK_LIGHT1] : c[SK_MAIN];
        return dim ? mix(o, 0, .24f) : o;
    }
    if (v < .601f) {
        const float b = (v - .505f) / .093f, x = u * 6.6f, y = b * 4.7f;
        static const float k[5][4] = {{1.2f, .5f, 1.6f, 1.1f}, {5.0f, .6f, 5.3f, 1.1f}, {.6f, 2.4f, 2.0f, 2.7f}, {2.8f, 2.7f, 4.1f, 2.4f}, {4.7f, 2.5f, 5.9f, 2.8f}};
        if (b > .89f) return fr(u * 30) < .3f ? mix(c[SK_DARK], 0, .35f) : c[SK_DARK];          /* knitted */
        if (!coat) {
            if (b < .20f) return c[SK_DARK];
            if (b < .245f) return c[SK_TRIM];
            if (b < .262f) return c[SK_LIGHT2];
            if (b > .80f) return b < .835f ? c[SK_LIGHT2] : c[SK_TRIM];
        } else {
            const float z = b - .30f - .05f * (ab(fr(u * 5) - .5f) * 4 - 1);
            if (ab(z) < .020f) return c[SK_ACCENT];
            if (ab(z) < .036f) return c[SK_METAL];
            if (z < 0) return c[SK_LIGHT1];
        }
        for (int i = 0; i < 5; i++) if (seg(x, y, k[i][0], k[i][1], k[i][2], k[i][3]) < .04f) return mix(c[SK_MAIN], c[SK_LIGHT1], .65f);
        return c[SK_MAIN];
    }
    if (v < .675f) {                                         /* the long one's tails */
        const float y = (v - .605f) / .067f, p = ab(u - .5f);
        if (p < .004f) return c[SK_DARK];
        if (y > .955f || p < .010f) return c[SK_METAL];
        if (y > .90f || p < .022f) return c[SK_ACCENT];
        return y > .885f ? c[SK_DARK] : ab(sinf(u * 6.2831853f * 6)) < .06f ? c[SK_LIGHT1] : c[SK_MAIN];
    }
    if (v < .751f) {                                         /* and its cuffs, turned back */
        const float y = (v - .678f) / .070f;
        return y < .10f ? c[SK_METAL] : y < .20f ? c[SK_ACCENT] : y > .93f ? c[SK_METAL] : c[SK_DARK];
    }
    {                                                        /* the hood, down */
        const float b = ((v - .755f) / .241f - .04f) / .30f;
        return b > .30f && b < .37f ? c[SK_LIGHT2] : b > .22f && b <= .30f ? c[SK_TRIM] : b > .37f && b < .62f ? c[SK_DARK] : c[SK_MAIN];
    }
}
static uint32_t robes_drawn(int which, const uint32_t *c, float u, float v) {      /* 0 the monk's, 1 the nomad's, 2 and 3 the jackets' */
    if (which >= 2) return jacket_drawn(which == 3, c, u, v);
    if (v < .503f) {
        const float t = 12 * (1 - (v - .252f) / .248f), y = body_y(t), a = (u - .5f) * 2, back = ab(a) > .5f, x = (back ? (a > 0 ? 1 - a : -1 - a) : a) * 5.6f, X = ab(x);
        if (which == 1) {                                    /* the sky, wrapped across him with a border of gold */
            const float e = y - 2.0f - .75f * x;
            if (!back && e > 0 && e < .10f) return mix(c[SK_TRIM], 0, .4f);
            if (!back && e >= .10f && e < .30f) return c[SK_TRIM];
            if (!back && e >= .30f) return folds(x, y, back) > 0 ? mix(c[SK_LIGHT2], 0, .22f) : c[SK_LIGHT2];
            const uint32_t o = sky(c, u * 14, y * 1.25f + 8, 14);
            return folds(x, y, back) > 0 ? mix(o, 0, .25f) : o;
        }
        /* the monk's: crossed ahead, a light collar; behind, a wave in a ring */
        if (!back) {
            const float e = (y - 1.35f) - 1.30f * (x + .35f), f = (y - 1.35f) + 1.30f * (x - .35f) * -1;
            const float d = ab(e) / 1.64f, d2 = ab(y - 1.35f - 1.30f * (.35f - x)) / 1.64f;
            (void)f;
            if (d < .17f && y > .9f) return d > .135f ? mix(c[SK_LIGHT2], 0, .55f) : c[SK_LIGHT2];
            if (d2 < .17f && x < -.0f && y > 1.6f) return d2 > .135f ? mix(c[SK_LIGHT2], 0, .55f) : c[SK_LIGHT2];
        } else {
            const float dx = x, dy = y - 2.5f, r = sqrtf(dx * dx + dy * dy), an = atan2f(dy, dx);
            if (r < 1.02f) {
                if (r > .90f) return c[SK_LIGHT2];
                return ab(fr(r * 2.1f - an / 6.2831853f + 4) - .5f) < .17f && r > .10f ? c[SK_LIGHT2] : c[SK_LIGHT1];
            }
        }
        if (y < .2f) return waves(c, u * 16, (y + 2) * 1.3f);
        return folds(x, y, back) > 0 ? mix(c[SK_MAIN], 0, .28f) : c[SK_MAIN];
    }
    if (v < .601f) {
        const float b = (v - .505f) / .093f;
        if (which == 1) {
            static const float k[5][4] = {{1.2f, .5f, 1.6f, 1.3f}, {3.1f, .3f, 3.5f, 1.2f}, {5.0f, .7f, 5.3f, 1.5f}, {.6f, 2.0f, 2.0f, 2.3f}, {2.8f, 2.4f, 4.1f, 2.1f}};
            for (int i = 0; i < 5; i++) if (seg(u * 6.6f, b * 4.7f, k[i][0], k[i][1], k[i][2], k[i][3]) < .035f) return mix(c[SK_LIGHT2], 0, .30f);
            return c[SK_LIGHT2];
        }
        if (b > .93f) return c[SK_LIGHT2];
        if (b > .62f) return waves(c, u * 8, b * 3);
        return ab(b - .60f) < .012f ? c[SK_LIGHT2] : c[SK_MAIN];
    }
    if (v < .675f) {
        const float y = (v - .605f) / .067f, p = ab(u - .5f);
        if (which == 1) return y > .93f || p < .008f ? c[SK_TRIM] : y > .90f ? mix(c[SK_DARK], 0, .3f) : sky(c, u * 14, y * 3, 14);
        return y > .94f ? c[SK_LIGHT2] : y > .30f ? waves(c, u * 14, y * 2.2f) : c[SK_MAIN];
    }
    if (v < .751f) {                                         /* the nomad's bracers: wound strips, a stone's colour */
        const float y = (v - .678f) / .070f, q = fr(y * 5 + u * 2);
        return y < .10f || y > .90f ? c[SK_TRIM] : q < .10f ? mix(c[SK_DARK], 0, .5f) : q < .5f ? c[SK_DARK] : c[SK_LIGHT1];
    }
    if (which == 0) {                                        /* straw: rings, its strands, the rim bound */
        const float r = (v - .757f) / .235f, w = r * 11, q = fr(w), s = fr(u * 90 + floorf(w) * .5f);
        if (r > .95f) return mix(c[SK_TRIM], 0, .45f);
        if (r > .60f && r < .67f) return c[SK_ACCENT];
        return q < .12f ? mix(c[SK_TRIM], 0, .42f) : s < .14f ? mix(c[SK_TRIM], 0, .24f) : c[SK_TRIM];
    }
    if (v < .876f) return plain_trousers(which == 1 ? mix(c[SK_LIGHT1], c[SK_LIGHT2], .16f) : c[SK_DARK], 0, u, (v - .757f) / .113f);
    {                                                        /* the mantle: the moon as it goes round, over a border of gold */
        const float b = (v - .7985f) / .1975f, y = (b - .62f) / .37f, x = fr(u * 12) - .5f, dy = (y - .70f) * 1.05f, r = sqrtf(x * x + dy * dy), way = fr(u) * 2 - 1;
        if (y > .955f) return c[SK_TRIM];
        if (ab(y - .915f) < .012f || ab(y - .49f) < .012f) return c[SK_TRIM];
        if (r < .15f) { const float s = x + way * .30f, q = sqrtf(s * s + dy * dy); return q < .15f ? c[SK_LIGHT1] : c[SK_METAL]; }
        if (y > .49f && y < .915f) return c[SK_MAIN];
        return c[SK_LIGHT2];
    }
}