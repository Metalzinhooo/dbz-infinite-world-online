/* The single epics (the driving lesson's, the desert fox, the monk, the nomad, the snow coats) in his higher forms (suit.h
   includes it): the same clothes, and on them what each form has of its own. Of plain colours alone: the picture of these skins
   is all whole clothes (skins.c, palette) */
static void g_pads(int k, int cap_, int rim, int tip, float s) {      /* caps on his shoulders: 0 round, 1 with a spire, 2 two plates, 3 a tyre */
    s *= .86f;
    BOTH {
        side_(J_SHOULDER_HALF, d);
        const V3 o = vx(d, .20f, .20f, 0), ax = unit(vx(d, .5f, 1, 0));
        if (k == 3) {
            const V3 c = add(o, mul(ax, .55f));
            ring(c, ax, -.30f, .30f, 1.12f * s, .42f, cap_), ring(c, ax, -.12f, .12f, 1.28f * s, .30f, rim), disc(add(c, mul(ax, .12f)), ax, .66f * s, .56f * s, .26f, rim, tip);
            continue;
        }
        ball(o, ax, 1.22f * s, 0, 1.15f, 4, cap_, 0), ring(o, ax, .40f * s, .58f * s, 1.19f * s, .14f, rim);
        if (k == 1) horn(add(o, mul(ax, 1.1f * s)), unit(vx(d, .7f, 1, -.1f)), vx(d, -1, 0, 0), 1.5f * s, .5f, .22f, .28f, 4, tip);
        if (k == 2) ball(add(o, vx(d, .10f, .42f, 0)), ax, .98f * s, 0, 1.05f, 4, tip, 0);
    }
}
static void g_wrists(int color, int rim, int fin, float s) {
    BOTH {
        side_(J_CUFF, d);
        const V3 ax = vx(-d, 1, 0, 0);
        band((V3){0, 0, 0}, ax, (float[]){.10f, .92f}, (float[]){1.45f, 1.04f}, (float[]){-.1f, 1}, (float[]){-.1f, 1}, color);
        ring((V3){0, 0, 0}, ax, .02f, .18f, .96f, .11f, rim), ring((V3){0, 0, 0}, ax, 1.36f, 1.54f, 1.06f, .12f, rim);
        for (int i = 0; fin >= 0 && i < 2; i++) horn(vx(-d, .45f + .6f * (float)i, .92f, -.1f), vx(-d, .5f, 1, -.35f), BACK, (1.4f - .35f * (float)i) * s, .35f, .09f, .32f, 3, fin);
    }
}
static void g_knees_at(float z, int color, int rim) { BOTH { side_(J_KNEE, d); ball((V3){0, -.05f, z}, AHEAD, .86f, 0, 1.15f, 3, color, 0); ring((V3){0, -.05f, z}, AHEAD, .30f, .46f, .80f, .12f, rim); } }
static void g_knees(int color, int rim) { g_knees_at(.55f, color, rim); }
static void g_shins(int color, int rim, int fin) {
    BOTH {
        side_(J_SHIN, d);
        shell((V3){0, .1f, .05f}, -1.15f, 1.15f, .50f, 1.02f, 1.12f, 2.7f, 1.14f, 1.26f, color, rim);
        if (fin >= 0) horn(vx(d, 1.05f, 2.2f, 0), vx(d, .55f, 1, -.45f), BACK, 1.2f, .5f, .09f, .36f, 4, fin);
    }
}
static void g_phones(int cup, int rim, int band_) {
    s_bone = SKULL;
    BOTH disc(vx(d, 1.10f, .35f, -.05f), vx(d, 1, 0, 0), .52f, .42f, .34f, cup, rim);
    s_shape.y = 1.30f, ring((V3){0, .95f, -.12f}, BACK, -.13f, .13f, 1.12f, .14f, band_), s_shape.y = 1;
}
static void g_glasses(int rim, int glass_, float up) {          /* on his brow (up) or his eyes */
    s_bone = SKULL;
    BOTH disc(vx(d, .46f, up, 1.12f), unit(vx(d, .24f, .1f, 1)), .40f, .32f, .22f, rim, glass_);
    ring((V3){0, up - .05f, -.02f}, UP, -.08f, .08f, 1.24f, .07f, rim);
}
static void g_box(V3 o, V3 ax, float s, int side, int top) { block(o, ax, s, s * .8f, s, side, top), block(sub(o, mul(ax, .01f)), ax, s * .22f, s * .84f, s * 1.06f, top, side); }
static void g_float(int n, float r, float y, int what, float s, int a, int b) {        /* things that hover about him: 0 balls, 1 parcels, 2 flakes, 3 stars, 4 lights */
    chest_(), s_wave = FLOAT;
    for (int i = 0; i < n; i++) {
        const float g = 2 * PI * ((float)i + .5f) / (float)n;
        const V3 o = {sinf(g) * r, y + .7f * sinf(g * 2 + .6f), cosf(g) * r * .8f - .3f}, v = unit((V3){sinf(g), .25f, cosf(g)});
        const int c = i & 1 ? b : a;
        if (what == 0) ball(o, UP, .34f * s, 0, PI, 5, c, 0);
        else if (what == 1) g_box(o, unit((V3){sinf(g) * .4f, 1, .2f}), .42f * s, a, b);
        else if (what == 2) flake(o, v, .55f * s, c);
        else if (what == 3) star5(o, v, .46f * s, c);
        else horn(o, UP, v, .95f * s, .3f, .20f * s, .20f * s, 4, c), horn(o, (V3){0, -1, 0}, v, .45f * s, .2f, .20f * s, .20f * s, 3, c);
    }
    s_wave = 0;
}
static void g_belt(int color, int rim, int gem, float r) { joint_(J_HIPS), s_shape.y = .84f, ring((V3){0, 1.60f, 0}, UP, 0, .46f, 2.10f, .20f, color), s_shape.y = 1, disc((V3){0, 1.85f, 1.80f}, AHEAD, r, r * .82f, .30f, rim, gem); }

static void grown_driver(int k) {                           /* the learner becomes a racer */
    if (k == 1) { g_glasses(SK_DARK, SK_GLASS, 1.32f); g_wrists(SK_DARK, SK_SILVER, -1, 1); return; }
    if (k == 2) { g_phones(SK_LIGHT1, SK_SILVER, SK_DARK); g_wrists(SK_DARK, SK_LIGHT1, -1, 1); g_knees(SK_DARK, SK_SILVER); g_belt(SK_DARK, SK_SILVER, SK_LIGHT1, .52f); return; }
    if (k == 3) { g_pads(3, SK_DARK, SK_SILVER, SK_LIGHT1, .92f); g_wrists(SK_LIGHT1, SK_SILVER, -1, 1); g_knees(SK_LIGHT1, SK_SILVER); g_glasses(SK_SILVER, SK_GLASS, 1.32f); g_belt(SK_DARK, SK_SILVER, SK_LIGHT1, .52f); return; }
    const int last = k == 5;                                /* (his hair hangs behind: the engine is at his hips) */
    g_pads(3, SK_DARK, SK_SILVER, last ? SK_ACCENT : SK_LIGHT1, last ? 1.12f : 1.0f);
    g_wrists(SK_DARK, SK_SILVER, SK_LIGHT1, .9f), g_knees(SK_DARK, SK_SILVER);
    joint_(J_HIPS);
    s_shape.y = .84f, ring((V3){0, 1.60f, 0}, UP, 0, .46f, 2.10f, .20f, SK_DARK), s_shape.y = 1;
    ring((V3){0, 1.75f, 1.95f}, AHEAD, -.10f, .10f, .72f, .13f, SK_DARK), disc((V3){0, 1.75f, 1.90f}, AHEAD, .24f, .20f, .22f, SK_SILVER, SK_LIGHT1);        /* a steering wheel for a buckle */
    for (int i = 0; i < 3; i++) { const float g = 2 * PI * (float)i / 3 + PI / 2; horn((V3){cosf(g) * .15f, 1.75f + sinf(g) * .15f, 1.98f}, (V3){cosf(g), sinf(g), 0}, AHEAD, .55f, 0, .09f, .07f, 2, SK_SILVER); }
    BOTH for (int i = 0; i < 2 + last; i++) {               /* exhausts, a flame at the end of each */
        const V3 o = vx(d, 1.95f, 1.5f - .42f * (float)i, -.55f), v = unit(vx(d, .55f, .10f - .22f * (float)i, -1));
        disc(add(o, mul(v, 1.0f)), v, .24f, .30f, 1.5f, SK_SILVER, SK_DARK);
        s_wave = FLOAT, horn(add(o, mul(v, 1.9f)), v, UP, 1.3f + .3f * (float)last, .2f, .24f, .24f, 5, i & 1 ? SK_LIGHT2 : SK_ACCENT), s_wave = 0;
    }
}
static void grown_postboy(int k) {                          /* the letters, then the parcels, that fly with him */
    joint_(J_HIPS), block((V3){1.95f, 1.0f, .2f}, unit((V3){1, 0, .15f}), .62f, .60f, .52f, SK_METAL, SK_TRIM), block((V3){2.15f, 1.35f, .2f}, unit((V3){1, .2f, .15f}), .30f, .62f, .30f, SK_ACCENT, SK_ACCENT);
    g_wrists(SK_ACCENT, SK_TRIM, k > 1 ? SK_LIGHT2 : -1, 1);
    if (k == 1) { g_pads(0, SK_ACCENT, SK_TRIM, SK_LIGHT2, 1.12f); g_knees(SK_ACCENT, SK_TRIM); return; }
    g_pads(2, SK_ACCENT, SK_TRIM, SK_MAIN, 1.28f), g_knees(SK_TRIM, SK_ACCENT);
    chest_(), g_box((V3){0, .5f, -2.1f}, UP, 1.25f, SK_METAL, SK_TRIM), g_box((V3){.2f, 2.35f, -2.1f}, UP, .80f, SK_LIGHT1, SK_LIGHT2);      /* on his back */
    g_float(5, 4.3f, .4f, 1, 1.15f, SK_METAL, SK_ACCENT);
}
static void grown_ranger(int k) {
    if (k < 2) return;                                      /* (the great hood is the first's) */
    g_pads(1, SK_DARK, SK_TRIM, SK_LIGHT2, 1.05f), g_wrists(SK_DARK, SK_TRIM, SK_LIGHT2, 1.1f), g_shins(SK_DARK, SK_TRIM, SK_LIGHT2), g_belt(SK_DARK, SK_TRIM, SK_GLASS, .55f);
    joint_(J_HIPS);                                         /* two more tails */
    BOTH { s_wave = SWAY; horn(vx(d, .55f, 1.2f, -1.4f), vx(d, .75f, .15f, -1), UP, 5.0f, 1.5f, .52f, .52f, 11, SK_MAIN), s_wave = 0; }
    g_float(4, 4.0f, 1.2f, 4, .9f, SK_GLASS, SK_LIGHT2);
}
static void grown_monk(int k) {                             /* the master of the waves */
    if (k < 1) return;
    g_pads(2, SK_TRIM, SK_ACCENT, SK_MAIN, 1.0f), g_wrists(SK_METAL, SK_TRIM, -1, 1), g_knees_at(1.05f, SK_METAL, SK_TRIM);
    joint_(J_HIPS);                                         /* great beads about his belt */
    for (int i = 0; i < 12; i++) { const float g = 2 * PI * (float)i / 12; ball((V3){sinf(g) * 2.25f, 1.55f + .16f * cosf(g), cosf(g) * 1.95f}, UP, .40f, 0, PI, 5, i ? SK_METAL : SK_GLASS, 0); }
    g_float(7, 4.2f, .9f, 0, 1.15f, SK_GLASS, SK_ACCENT);
    chest_(), s_wave = FLOAT, ring((V3){0, 2.9f, -2.9f}, BACK, -.08f, .08f, 3.0f, .16f, SK_TRIM), s_wave = 0;
}
static void grown_nomad(int k) {                            /* the night sky comes down to him, body after body */
    if (k == 1) { g_wrists(SK_TRIM, SK_METAL, -1, 1); g_belt(SK_TRIM, SK_METAL, SK_GLASS, .60f); g_float(3, 3.8f, 1.4f, 3, 1, SK_TRIM, SK_LIGHT2); return; }
    g_wrists(SK_TRIM, SK_METAL, k > 3 ? SK_GLASS : -1, 1), g_belt(SK_TRIM, SK_METAL, SK_GLASS, .60f);
    s_bone = SKULL, ring((V3){0, 1.42f, -.02f}, UP, 0, .18f, 1.24f, .10f, SK_TRIM), star5((V3){0, 1.55f, 1.28f}, AHEAD, .34f, SK_GLASS);
    if (k == 2) { g_float(5, 3.9f, 1.2f, 3, 1.1f, SK_TRIM, SK_GLASS); return; }
    g_pads(k == 5 ? 1 : 0, SK_MAIN, SK_TRIM, SK_GLASS, k == 5 ? 1.2f : 1.1f), g_knees(SK_TRIM, k > 3 ? SK_GLASS : SK_METAL);
    if (k == 3) {                                           /* a sun with its worlds behind him */
        const V3 o = {0, 1.2f, -2.6f};
        chest_(), s_wave = FLOAT;
        ball(o, BACK, .80f, 0, PI, 6, SK_TRIM, 0), ring(o, BACK, -.06f, .06f, 1.7f, .10f, SK_METAL), ring(o, BACK, -.06f, .06f, 2.7f, .10f, SK_TRIM);
        for (int i = 0; i < 4; i++) { const float g = .7f + 1.7f * (float)i, r = i & 1 ? 2.7f : 1.7f; ball(add(o, (V3){cosf(g) * r, sinf(g) * r, 0}), BACK, .34f, 0, PI, 5, i & 1 ? SK_GLASS : SK_ACCENT, 0); }
        s_wave = 0;
        return;
    }
    if (k == 4) { g_float(8, 4.2f, .6f, 3, 1.25f, SK_TRIM, SK_GLASS); return; }     /* (his hair is behind him) */
    const V3 ax = unit((V3){.22f, 1, .10f});
    joint_(J_HIPS), s_wave = FLOAT, ring((V3){0, .9f, 0}, ax, -.06f, .06f, 4.1f, .16f, SK_TRIM);
    for (int i = 0; i < 6; i++) { const float g = 2 * PI * (float)i / 6, x = sinf(g) * 4.0f, z = cosf(g) * 4.0f; ball((V3){x, .9f - .22f * x - .10f * z, z}, UP, .32f + .10f * (float)(i % 3), 0, PI, 5, i % 3 == 0 ? SK_ACCENT : i % 3 == 1 ? SK_GLASS : SK_METAL, 0); }
    s_wave = 0;
}
static void g_furs(float s, int color) {
    BOTH {
        side_(J_SHOULDER_HALF, d);
        for (int i = 0; i < 7; i++) { const float g = 2 * PI * (float)i / 7; horn(vx(d, .25f + .25f * cosf(g), .72f, .45f * sinf(g)), unit(vx(d, .55f + .5f * cosf(g), .75f, .8f * sinf(g))), (V3){0, -1, 0}, 1.25f * s, .7f, .34f * s, .34f * s, 4, color); }
    }
}
static void grown_coat(int k, int vegeta) {                 /* the cold about him turns to ice */
    if (k == 1) { g_furs(.95f, SK_SILVER); g_wrists(SK_DARK, SK_SILVER, -1, 1); if (vegeta) g_shins(SK_DARK, SK_SILVER, -1); else g_glasses(SK_DARK, SK_GLASS, 1.32f); return; }
    if (k == 2) { g_phones(SK_ACCENT, SK_SILVER, SK_SILVER); g_pads(0, SK_ACCENT, SK_SILVER, SK_GLASS, 1.08f); g_wrists(SK_ACCENT, SK_SILVER, SK_GLASS, .8f); g_knees(SK_ACCENT, SK_SILVER); return; }
    if (k == 3) { g_furs(1.1f, SK_SILVER); g_pads(1, SK_DARK, SK_SILVER, SK_GLASS, 1.1f); g_wrists(SK_DARK, SK_SILVER, SK_GLASS, 1.1f); if (vegeta) g_shins(SK_DARK, SK_SILVER, SK_GLASS); else g_knees_at(.95f, SK_DARK, SK_SILVER); g_belt(SK_DARK, SK_SILVER, SK_GLASS, .58f); return; }
    g_wrists(SK_GLASS, SK_SILVER, SK_GLASS, 1.2f), g_knees_at(.95f, SK_GLASS, SK_SILVER), g_belt(SK_DARK, SK_SILVER, SK_GLASS, .62f);
    if (k == 4) { g_pads(1, SK_GLASS, SK_SILVER, SK_GLASS, 1.0f); g_float(6, 4.1f, .8f, 2, 1.1f, SK_GLASS, SK_SILVER); return; }
    g_furs(1.35f, SK_SILVER);
    joint_(J_HIPS);                                         /* ice stands about his belt */
    for (int i = 0; i < 9; i++) { const float g = PI - 2.5f + 5.0f * (float)i / 8; horn((V3){sinf(g) * 2.05f, 1.5f, cosf(g) * 1.75f}, unit((V3){sinf(g), -.9f, cosf(g)}), UP, 1.5f + .5f * (float)(i & 1), .4f, .26f, .20f, 4, i & 1 ? SK_SILVER : SK_GLASS); }
}
/* the suit of one of these in a form: his usual one's pieces, and those of the form; made once */
static int grown_suit(int skin, int form, int base) {
    enum { MOST = 2600 };
    static uint8_t tried[7][6];
    if (skin < SKIN_DRIVER || skin > SKIN_COAT_VEGETA || form < 1 || form > 5) return base;
    const int w = skin - SKIN_DRIVER, i = SUIT_GROWN + 6 * w + form;
    if (tried[w][form]) return s_suit[i].at ? i : base;
    tried[w][form] = 1;
    Strip *to = calloc(MOST, sizeof *to);
    if (!to) return base;
    const int was = s_nstrip, most = s_most, n = s_suit[base].n < MOST ? s_suit[base].n : MOST;
    memcpy(to, s_suit[base].at, (size_t)n * sizeof *to);
    s_strip = to, s_nstrip = n, s_most = MOST, s_wave = s_glass = 0;
    if (skin == SKIN_DRIVER) grown_driver(form);
    else if (skin == SKIN_POSTBOY) grown_postboy(form);
    else if (skin == SKIN_RANGER) grown_ranger(form);
    else if (skin == SKIN_MONK) grown_monk(form);
    else if (skin == SKIN_NOMAD) grown_nomad(form);
    else grown_coat(form, skin == SKIN_COAT_VEGETA);
    if (s_nstrip >= MOST) rt_log("skins: single %d, form %d: too many strips", skin, form);
    Strip *const fit = realloc(to, (size_t)(s_nstrip + 1) * sizeof *to);
    s_suit[i].at = fit ? fit : to, s_suit[i].n = s_nstrip;
    s_strip = s_own, s_nstrip = was, s_most = most, s_wave = s_glass = 0;
    return i;
}
