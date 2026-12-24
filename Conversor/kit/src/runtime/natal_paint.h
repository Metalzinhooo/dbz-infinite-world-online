/* Christmas's pictures (packs_paint.h): the coat's cloth, a jumper's knitting, wrapping paper, a buckle, snow, a candy cane, gold stars, a string of lights,
   needles of fir, holly, wood, ice */
static float line_(float x, float y, float ax, float ay, float bx, float by) {
    const float ex = bx - ax, ey = by - ay;
    float t = ((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const float dx = x - ax - t * ex, dy = y - ay - t * ey;
    return sqrtf(dx * dx + dy * dy);
}
static float flake_(float x, float y) {                      /* how near a snowflake's lines, about 0, 1 across */
    const float r = sqrtf(x * x + y * y), s = PI_ / 3;
    float a = atan2f(y, x) + 7 * PI_, best = r > .5f ? 9 : 1;
    a -= s * floorf(a / s + .5f);
    const float u = r * cosf(a), v = ab(r * sinf(a));
    best = u < .48f ? v : 9;
    for (int i = 1; i < 3; i++) { const float d = line_(u, v, .15f * (float)i, 0, .15f * (float)i + .11f, .12f); if (d < best) best = d; }
    return best;
}
static uint32_t natal_drawn(const uint32_t *c, int which, float x, float y) {
    const float dx = x - .5f, dy = y - .5f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
    switch (which) {
    case P_PANEL: return y > .80f ? c[SK_SILVER] : flake_(fr(x * 3) - .5f, fr(y * 3.75f) - .5f) < .035f ? mix(c[SK_MAIN], c[SK_TRIM], .75f) : mix(c[SK_MAIN], c[SK_DARK], .06f);
    case P_VENT: {                                          /* knitted: rows of zigzags, of deer, of snow */
        const int col = (int)(x * 48), row = (int)(y * 44);
        const uint32_t base = (row / 11) & 1 ? c[SK_ACCENT] : c[SK_MAIN], ink = c[SK_SILVER];
        const int k = row % 11, u = col % 12;
        static const uint16_t deer[8] = {0x0A0, 0x0E0, 0x040, 0x0C0, 0x7C0, 0x7C0, 0x440, 0x440}, snow[8] = {0x000, 0x248, 0x150, 0x0E0, 0x3F8, 0x0E0, 0x150, 0x248};
        int on = 0;
        if (k == 0) on = (col & 1);
        else if (k == 10) on = (col % 4) < 2;
        else if (k >= 1 && k <= 8) on = ((row / 11) & 1 ? snow : deer)[k - 1] >> (11 - u) & 1;
        const float s = fr(x * 48) - .5f, t = fr(y * 44);
        const float stitch = ab(fr(t + ab(s) * 1.1f) - .5f);
        return mix(on ? ink : base, c[SK_DARK], stitch > .38f ? .20f : 0);
    }
    case P_HEX: {                                           /* paper: slanted stripes, stars between */
        const float q = fr(x * 3 + y * 3 + 4);
        if (q < .10f || (q > .44f && q < .54f)) return c[SK_TRIM];
        const float u = fr(x * 6 + 4) - .5f, v = fr(y * 6 + 4) - .5f;
        return u * u + v * v < .022f ? c[SK_SILVER] : q < .5f ? c[SK_LIGHT1] : mix(c[SK_LIGHT1], c[SK_DARK], .28f);
    }
    case P_CORE: { const float m = ab(dx) > ab(dy) ? ab(dx) : ab(dy); return m > .46f ? c[SK_DARK] : m > .27f ? mix(c[SK_TRIM], 0xffffff, .35f * (.5f - y)) : ab(dx) < .05f && dy > -.3f ? c[SK_TRIM] : c[SK_DARK]; }
    case P_SCREEN: { const float d = flake_(dx * 1.08f, dy * 1.08f); return d < .028f ? 0xffffff : d < .05f ? c[SK_LIGHT2] : mix(c[SK_ACCENT], c[SK_DARK], r * .7f); }
    case P_STRIPE: {                                        /* it goes round: slanted, it meets itself */
        const float q = fr(x + y * 3 + 8);
        return q < .46f ? c[SK_LIGHT1] : q < .52f ? mix(c[SK_LIGHT1], c[SK_SILVER], .5f) : q > .70f && q < .76f ? mix(c[SK_LIGHT1], c[SK_SILVER], .25f) : c[SK_SILVER];
    }
    case P_STAR: {
        const float w = PI_ * 2 / 5, q = ab(fr((a + PI_ / 2) / w + 5.5f) - .5f) * 2, edge = .19f + .24f * (1 - q) * (1 - q * .35f);
        return r < edge * .8f ? mix(c[SK_TRIM], 0xffffff, .45f * (.6f - y)) : r < edge ? mix(c[SK_TRIM], c[SK_DARK], .3f) : mix(c[SK_ACCENT], c[SK_DARK], .15f + .4f * r);
    }
    case P_BOLT: {
        const float w = .5f + .10f * sinf(x * 12.57f), d = ab(fr(y * 2) - w);
        const int n = (int)(x * 6);
        const float u = fr(x * 6) - .5f, v = (fr(y * 2) - w - .13f) * 3;
        if (u * u * 3 + v * v < .16f) return n % 3 == 0 ? c[SK_LIGHT1] : n % 3 == 1 ? c[SK_LIGHT2] : c[SK_GLOW];
        return d < .025f ? c[SK_DARK] : c[SK_MAIN];
    }
    case P_SCALE: {                                         /* needles: they fall in tufts, row on row, a little snow on them */
        const int row = (int)(y * 5);
        const float u = fr(x * 6 + (float)(row & 1) * .5f) - .5f, v = fr(y * 5), n = ab(fr(u * 9 + 5 + (v - .5f) * u * 5) - .5f);
        const uint32_t leaf_ = mix(0x2f8a3e, 0x0d3d22, .15f + .75f * (1 - v));
        if (v > .84f - .9f * u * u && v < .97f - .9f * u * u && ((int)(x * 6) + row) % 3 == 0) return 0xf4faff;
        return n < .13f ? mix(leaf_, 0x072514, .7f) : v > .8f ? mix(leaf_, 0x74c860, .45f) : leaf_;
    }
    case P_BLADE: return ab(dx) < .05f ? 0x9ad46a : ab(fr(y * 5 + ab(dx) * 2.4f) - .5f) < .07f ? 0x4fae4c : mix(0x1f8a3a, 0x0c4a22, ab(dx) * 1.7f);
    case P_HORN: return fr(x * 6 + .3f * sinf(y * 9) + 1) < .2f ? 0x6e4322 : mix(0x94602f, 0xe6c896, y * y);
    case P_RAY: {
        const float q = ab(fr(x * 2.5f + y * 1.3f + 3) - .5f), s = ab(fr(x * 1.4f - y * 2.1f + 5) - .5f);
        return q < .035f || s < .03f ? 0xffffff : mix(mix(c[SK_LIGHT2], 0xffffff, .55f), 0x8cc8f4, q + s * .7f);
    }
    }
    return drawn(c, which, x, y);
}
