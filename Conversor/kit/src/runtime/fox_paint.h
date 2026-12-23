/* What is drawn on the desert fox's pieces (fox.h); skins.c includes it. The parts of the picture as in robes_paint.h */
static const uint32_t k_fox[SK_SOLIDS] = {
    /* MAIN    TRIM      DARK      METAL     LIGHT1    LIGHT2    ACCENT    SILVER    GLASS     GLOW */
    0xe67a2e, 0x18a3a0, 0x4a2a22, 0xf0be4a, 0xa84a1e, 0xfff0d6, 0xead2a0, 0xd8dfe6, 0x3fd0f0, 0xf4c9a0};      /* fox orange, turquoise, dark brown, brass, the lining, pale fur, sand, steel, a stone */
/* steps up and down, x comes again after 1: how far above the line */
static float steps(float x) { const float q = ab(fr(x) - .5f) * 2; return floorf(q * 4) / 3; }
static uint32_t fur_(uint32_t c, float x, float y) {        /* short strokes */
    const float row = floorf(y), q = fr(x + row * .37f), p = fr(y), d = ab(q - .5f);
    return d < .07f && p < .55f ? mix(c, 0, .20f) : c;
}
static uint32_t fox_drawn(const uint32_t *c, float u, float v) {
    if (v < .503f) {                                      /* the tunic: sand, a seam ahead with loops of cord */
        const float t = 12 * (1 - (v - .252f) / .248f), y = body_y(t), a = (u - .5f) * 2, back = ab(a) > .5f, x = (back ? (a > 0 ? 1 - a : -1 - a) : a) * 5.6f, X = ab(x);
        if (!back && X < .035f) return mix(c[SK_ACCENT], 0, .55f);
        if (!back && X < .42f) { const float q = fr(y * 1.7f + 10) - .5f; if (ab(q) < .11f) return X > .33f ? c[SK_METAL] : c[SK_TRIM]; if (ab(q) < .16f) return mix(c[SK_ACCENT], 0, .45f); }
        return folds(x, y, back) > 0 ? mix(c[SK_ACCENT], c[SK_LIGHT1], .32f) : c[SK_ACCENT];
    }
    if (v < .601f) {                                      /* the sleeves: pale, a band of turquoise above the elbow */
        const float x = u * 6.6f, y = (v - .505f) / .093f * 4.7f;
        static const float k[6][4] = {{1.2f, .5f, 1.6f, 1.2f}, {5.0f, .6f, 5.3f, 1.2f}, {.6f, 2.3f, 2.0f, 2.6f}, {2.8f, 2.6f, 4.1f, 2.3f}, {4.7f, 2.4f, 5.9f, 2.7f}, {1.6f, 3.0f, 2.9f, 3.1f}};
        if (y > 1.45f && y < 1.95f) { const float s = 1.55f + .25f * steps(u * 8); return y < 1.50f || y > 1.90f ? c[SK_METAL] : y > s ? c[SK_TRIM] : c[SK_LIGHT2]; }
        for (int i = 0; i < 6; i++) if (seg(x, y, k[i][0], k[i][1], k[i][2], k[i][3]) < .035f) return mix(c[SK_LIGHT2], c[SK_LIGHT1], .45f);
        return c[SK_LIGHT2];
    }
    if (v < .675f) {                                      /* the tunic's skirt: dunes along its foot */
        const float y = (v - .605f) / .067f, d = .70f + .09f * sinf(u * 6.2831853f * 5), e = .82f + .06f * sinf(u * 6.2831853f * 7 + 1);
        if (ab(u - .5f) < .006f) return mix(c[SK_ACCENT], 0, .55f);
        return y > .955f ? c[SK_METAL] : y > e ? c[SK_LIGHT1] : y > d ? c[SK_MAIN] : y > d - .035f ? c[SK_LIGHT2] : c[SK_ACCENT];
    }
    if (v < .751f) {                                      /* bands of cloth wound around his arms */
        const float y = (v - .678f) / .070f, q = fr(y * 4.5f + u * 2);
        return y < .08f || y > .93f ? c[SK_METAL] : q < .12f ? mix(c[SK_TRIM], 0, .55f) : q > .82f ? mix(c[SK_TRIM], 0xffffff, .22f) : c[SK_TRIM];
    }
    if (v < .843f) {                                      /* the hood: a pale blaze over the crown, a seam, a line of thread by the edge */
        const float b = (v - .757f) / .083f, a = ab(u - .5f);
        const float blaze = .050f * (1 - b * 1.25f);
        if (b < .10f) return c[SK_LIGHT1];
        if (b > .13f && b < .19f) return fr(u * 44) < .55f ? c[SK_METAL] : c[SK_MAIN];
        if (b < .80f && a < blaze) return c[SK_LIGHT2];
        if (b < .83f && a < blaze + .008f) return c[SK_LIGHT1];
        if (b > .80f && a < .004f) return c[SK_LIGHT1];
        return c[SK_MAIN];
    }
    if (v < .891f) {                                      /* the tail: its tip pale, in tufts */
        const float b = (v - .846f) / .042f, tip = .66f + .09f * ab(fr(u * 9) - .5f) * 2;
        return b > tip ? fur_(c[SK_LIGHT2], u * 14, b * 16) : b > tip - .035f ? c[SK_LIGHT1] : fur_(c[SK_MAIN], u * 14, b * 16);
    }
    {                                                     /* the poncho: woven, two bands of steps and a row of suns */
        const float b = (v - .894f) / .100f, y = b, s = steps(u * 14) * .055f;
        if (y > .955f) return fr(u * 90) < .5f ? c[SK_LIGHT2] : c[SK_LIGHT1];          /* fringe */
        if (y > .935f) return c[SK_DARK];
        if (y > .80f) return y > .905f - s ? c[SK_TRIM] : c[SK_LIGHT2];
        if (y > .785f) return c[SK_DARK];
        if (y > .60f && y < .785f) {
            const float dx = (fr(u * 16) - .5f) * 1.10f, dy = (y - .692f) * 5.2f, r = sqrtf(dx * dx + dy * dy), n = atan2f(dy, dx);
            if (r < .17f) return c[SK_METAL];
            if (r > .21f && r < .36f && ab(fr(n / 6.2831853f * 8) - .5f) < .20f) return c[SK_METAL];
            return c[SK_MAIN];
        }
        if (y > .585f) return c[SK_DARK];
        if (y > .52f) return c[SK_LIGHT2];
        if (y > .505f) return c[SK_DARK];
        return c[SK_MAIN];
    }
}