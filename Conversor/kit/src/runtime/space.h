/* The astronauts (Goku's own are suit.h's): the commander, the miner of asteroids, the envoy, the little pilot, the star-gazer, the
   one who travels in time, the cosmonaut of the moon, its champion, the emperor and the thing from out there. k: his form. */
static void space_vegeta(int k) {                               /* the commander: the more he burns, the more sails */
    visor(.72f, 1.16f, SK_GLASS), cups(.52f, k ? 1.5f : 1.0f, P_CORE);
    horn((V3){0, 1.36f, 1.28f}, (V3){0, 1, .35f}, BACK, .9f + .25f * (float)k, .6f, .12f, .3f, 4, P_BLADE);
    high_collar(.55f, 1.05f, SK_ACCENT);
    breast(P_STAR, 1);
    pads(1, 1.0f, P_STAR, 0);
    pack(.95f, P_PANEL, SK_SILVER, k ? 1.4f + .5f * (float)k : 0);
    joint_(J_CHEST);
    for (int d = -1; k && d <= 1; d += 2)
        for (int i = 0; i < 1 + k; i++) cells(vx(d, 1.2f, 1.1f - .95f * (float)i, -2.0f), (float)d, k == 3 ? 3 : 2, .82f + .06f * (float)k, .42f, .55f - .45f * (float)i);
    if (k == 3) saturn((V3){0, .6f, -2.4f}, AHEAD, 2.6f, .7f, P_RAY, SK_LIGHT1);
    waistband(P_STAR, SK_MAIN, 0), cuffs(SK_MAIN, P_SCREEN, 0, k > 1 ? 1.6f : 0);
    s_knee = .35f, greaves(SK_MAIN, P_VENT, .8f + .3f * (float)k), s_knee = .72f;
}
static void space_broly(int k) {                                /* the miner: drills; then the meteor he broke goes with him */
    visor(.70f, 1.20f, SK_LIGHT1), cups(.66f, 0, P_VENT);
    s_bone = SKULL;
    for (int d = -1; d <= 1; d += 2) disc(vx(d, .55f, 1.5f, 1.05f), (V3){(float)d * .1f, .1f, 1}, .26f, .32f, .42f, SK_METAL, SK_GLOW);   /* lamps */
    breast(P_CORE, 0);
    pads(2, k ? 1.15f : 1.05f, k ? P_CORE : P_STRIPE, 0);
    pack(k ? 1.35f : 1.15f, P_STRIPE, SK_ACCENT, k ? 2.8f : 0);
    for (int d = -1; d <= 1; d += 2) {
        side_(J_WRIST, d);
        const V3 ax = vx(d, 1, 0, 0), o = vx(d, .1f, .72f, 0);
        disc(o, ax, .36f, .36f, .4f, SK_METAL, SK_DARK);
        horn(add(o, mul(ax, .4f)), ax, UP, k ? 1.7f : 1.3f, 0, .34f, .34f, 6, k ? P_RAY : P_HORN);      /* a drill */
        for (int i = 0; i < 3; i++) ring(add(o, mul(ax, .5f + .30f * (float)i)), ax, 0, .1f, .32f - .075f * (float)i, .06f, SK_TRIM);
    }
    joint_(J_CHEST);
    if (k) worlds((V3){0, .2f, 0}, (V3){.25f, 1, .1f}, 4.6f, 9, .48f, P_STRIPE, SK_LIGHT1), saturn((V3){0, .2f, 0}, (V3){.25f, 1, .1f}, 4.0f, .3f, SK_LIGHT1, SK_GLOW);
    waistband(P_CORE, SK_MAIN, 0), cuffs(P_PANEL, 0, 0, 0), greaves(P_PANEL, P_VENT, 0);
}
static void space_piccolo(int k) {                              /* the envoy: a cape, then the station, then a whole world's ring */
    bowl(k == 2 ? 2.25f : 2.1f, 1.05f);
    s_bone = SKULL;
    if (k) for (int d = -1; d <= 1; d += 2) horn(vx(d, 1.5f, 2.5f, -.1f), vx(d, .45f, 1, 0), BACK, 1.6f + .5f * (float)k, .4f, .1f, .1f, 4, SK_TRIM), ball(vx(d, 2.15f + .22f * (float)k, 3.9f + .45f * (float)k, -.3f), UP, .24f, 0, PI, 4, SK_LIGHT1, 0);
    joint_(J_CHEST);
    if (!k) rags(1.8f, .8f, 6.6f, .8f, P_HEX);
    if (k) pack(1.1f, P_PANEL, SK_SILVER, k == 2 ? 2.4f : 0);
    joint_(J_CHEST);
    if (k == 1) {                                               /* a dish, and sails */
        for (int d = -1; d <= 1; d += 2) cells(vx(d, 1.2f, .5f, -2.0f), (float)d, 2, 1.0f, .8f, .25f);
        const V3 o = {0, 2.0f, -2.2f}, ax = unit((V3){.2f, .75f, .6f});
        band(o, ax, (float[]){0, .1f}, (float[]){.75f, 1.35f}, (float[]){-.8f, .6f}, (float[]){-.8f, .6f}, SK_SILVER);
        band(o, ax, (float[]){.08f, .1f}, (float[]){.80f, 1.33f}, (float[]){.8f, -.6f}, (float[]){.8f, -.6f}, SK_MAIN);
        horn(o, ax, UP, 1.5f, 0, .08f, .08f, 2, SK_TRIM), ball(add(o, mul(ax, 1.4f)), UP, .16f, 0, PI, 3, SK_LIGHT1, 0);
    }
    if (k == 2) saturn((V3){0, -.3f, 0}, (V3){.35f, 1, .2f}, 3.6f, 1.9f, SK_ACCENT, SK_LIGHT1), worlds((V3){0, -.3f, 0}, (V3){.35f, 1, .2f}, 5.9f, 6, .34f, SK_LIGHT2, SK_SILVER);
    breast(k ? P_CORE : P_STAR, k > 0), pads(k ? 1 : 0, 1.0f, P_STAR, 0);
    waistband(P_STAR, P_HEX, k ? 0 : 2.6f), cuffs(SK_MAIN, P_SCREEN, 0, 0), greaves(SK_MAIN, k ? P_CORE : 0, k ? 1.0f : 0);
}
static void space_kid(int k) {                                  /* the little pilot: his rocket as large as he is */
    cups(.62f, 1.6f, P_STAR), visor(1.42f, 1.86f, SK_GLASS);    /* (pushed up on his brow) */
    joint_(J_CHEST);
    const float h = k ? 1.3f : 1;
    const V3 o = {0, -1.5f * h, -2.1f * (k ? 1.1f : 1)};
    band(o, UP, (float[]){0, .85f * h}, (float[]){3.0f * h, .85f * h}, (float[]){0, 1}, (float[]){0, 1}, SK_MAIN);
    band(o, UP, (float[]){.7f * h, .88f * h}, (float[]){1.3f * h, .88f * h}, (float[]){0, 1}, (float[]){0, 1}, P_STRIPE);
    horn(add(o, (V3){0, 3.0f * h, 0}), UP, BACK, 1.9f * h, 0, .85f * h, .85f * h, 7, SK_ACCENT);
    disc(add(o, (V3){0, 2.2f * h, -.78f * h}), BACK, .42f, .36f, .18f, SK_TRIM, SK_GLASS);
    disc(o, DOWN, .5f * h, .8f * h, .5f, SK_METAL, SK_GLOW);
    for (int i = 0; i < 3; i++) { const float a = PI + (float)(i - 1) * 1.7f; horn(add(o, (V3){sinf(a) * .8f * h, 1.0f * h, cosf(a) * .8f * h}), (V3){sinf(a), -.9f, cosf(a)}, UP, 1.8f * h, .3f, .08f, .7f * h, 3, SK_ACCENT); }
    if (k) {
        s_wave = SWAY;
        horn(add(o, (V3){0, -.4f, 0}), DOWN, BACK, 4.6f, .3f, .75f, .75f, 7, SK_ACCENT), horn(add(o, (V3){0, -.4f, .1f}), DOWN, BACK, 3.0f, .2f, .5f, .5f, 5, SK_GLOW);
        s_wave = 0;
        worlds((V3){0, .6f, 0}, (V3){-.2f, 1, .3f}, 3.6f, 7, .26f, SK_LIGHT1, SK_LIGHT2);
    }
    breast(P_STAR, 0), pads(k ? 1 : 0, .95f, SK_LIGHT1, 0), waistband(P_STAR, SK_MAIN, 0), cuffs(SK_MAIN, P_SCREEN, 0, 0), greaves(SK_MAIN, 0, k ? 1.0f : 0);
}
static void space_gohan(int k) {                                /* the star-gazer: his observatory grows */
    visor(.74f, 1.14f, SK_GLASS), cups(.5f, k ? 0 : 1.2f, P_SCREEN);
    joint_(J_CHEST);
    if (k == 0) { const V3 o = {1.25f, .9f, -1.7f}, ax = unit((V3){.45f, 1, .25f}); disc(o, ax, .42f, .55f, 2.6f, SK_MAIN, SK_GLASS), ring(o, ax, .5f, .8f, .5f, .12f, SK_TRIM), ring(o, ax, 2.3f, 2.65f, .58f, .12f, SK_TRIM); }
    pack(.85f, k ? P_CORE : P_SCREEN, SK_SILVER, k == 3 ? 2.6f : 0);
    joint_(J_CHEST);
    for (int d = -1; k && k < 3 && d <= 1; d += 2) for (int i = 0; i < k; i++) cells(vx(d, 1.1f, 1.0f - 1.3f * (float)i, -2.0f), (float)d, 3 - i, .9f, .62f, .5f - .6f * (float)i);
    if (k == 2) worlds((V3){0, .4f, -1.0f}, (V3){0, .3f, 1}, 4.2f, 8, .3f, SK_LIGHT1, SK_SILVER);
    if (k == 3) {                                               /* a whole system at his back */
        saturn((V3){0, .8f, -2.5f}, AHEAD, 1.6f, .3f, SK_LIGHT1, SK_TRIM), saturn((V3){0, .8f, -2.5f}, (V3){.25f, .2f, 1}, 2.8f, .22f, SK_TRIM, SK_TRIM), saturn((V3){0, .8f, -2.5f}, (V3){-.25f, -.1f, 1}, 4.0f, .2f, SK_TRIM, SK_TRIM);
        worlds((V3){0, .8f, -2.5f}, (V3){.25f, .2f, 1}, 2.9f, 3, .42f, SK_ACCENT, SK_LIGHT2), worlds((V3){0, .8f, -2.5f}, (V3){-.25f, -.1f, 1}, 4.1f, 5, .34f, SK_LIGHT1, SK_SILVER);
        ball((V3){0, .8f, -2.6f}, BACK, 1.0f, 0, PI, 6, P_RAY, 0);
    }
    breast(P_SCREEN, k > 1), pads(k > 1 ? 1 : 0, .95f, SK_LIGHT1, 0), waistband(P_CORE, SK_MAIN, 0), cuffs(SK_MAIN, P_SCREEN, 0, 0), greaves(SK_MAIN, k ? P_VENT : 0, k ? .8f : 0);
}
static void space_trunks(int k) {                               /* he travels in time: a clock at his back, its hands his blades */
    visor(.74f, 1.12f, SK_LIGHT1), cups(.5f, 0, P_CORE);
    joint_(J_CHEST);
    const V3 o = {0, .7f, -1.75f};
    const float r = 1.5f + .75f * (float)k;
    disc((V3){0, .7f, -1.1f}, BACK, .6f, .5f, .6f, SK_METAL, P_CORE);
    ring(o, BACK, -.1f, .16f, r, .22f, SK_TRIM);
    if (k) ring(o, BACK, -.05f, .1f, r * 1.28f, .1f, SK_LIGHT1);
    for (int i = 0; i < 12; i++) {
        const float a = 2 * PI * (float)i / 12;
        const V3 d = {sinf(a), cosf(a), 0};
        horn(add(o, mul(d, r * .82f)), d, BACK, i % 3 ? .55f : .95f + .55f * (float)k, 0, .09f, i % 3 ? .1f : .22f, 2, i % 3 ? SK_LIGHT1 : P_BLADE);
    }
    horn(o, (V3){.7f, 1, -.15f}, BACK, r * 1.05f, 0, .08f, .2f, 3, SK_GLOW), horn(o, (V3){-.5f, .45f, -.15f}, BACK, r * .75f, 0, .08f, .26f, 3, SK_ACCENT);
    if (k == 2) for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 3; i++) horn(add(o, vx(d, 1.8f, .9f - .9f * (float)i, .1f)), vx(d, 1, .6f - .55f * (float)i, -.3f), UP, 3.6f - .5f * (float)i, .2f, .1f, .4f, 4, i & 1 ? P_RAY : P_BLADE);
    breast(P_CORE, k > 0), pads(k ? 1 : 2, k == 2 ? 1.12f : .95f, P_CORE, 0), waistband(P_CORE, SK_MAIN, 0), cuffs(SK_MAIN, P_CORE, 0, k ? 1.4f + .4f * (float)k : 0), greaves(SK_MAIN, P_SCREEN, k ? .9f : 0);
}
static void space_krillin(int k) {                              /* the cosmonaut: the moon itself behind him */
    bowl(1.95f, .95f);
    s_bone = SKULL;
    horn((V3){0, 2.85f, -.1f}, UP, BACK, 1.0f, 0, .08f, .08f, 2, SK_METAL), ball((V3){0, 3.9f, -.1f}, UP, .22f, 0, PI, 4, SK_LIGHT1, 0);
    pack(.9f, k ? P_CORE : P_PANEL, SK_SILVER, k ? 2.4f : 0);
    joint_(J_CHEST);
    if (k) {                                                    /* a crescent */
        s_wave = FLOAT;
        for (int d = -1; d <= 1; d += 2) horn((V3){0, -1.9f, -2.6f}, vx(d, 1, .05f, 0), UP, 7.6f, 2.6f, .3f, .95f, 12, P_BLADE);
        s_wave = 0;
        worlds((V3){0, 1.0f, -1.5f}, (V3){0, .25f, 1}, 3.9f, 8, .28f, SK_LIGHT1, SK_LIGHT2);
    }
    for (int d = -1; d <= 1; d += 2) horn(vx(d, .75f, .95f, 1.0f), vx(d, .75f, -.6f, .7f), BACK, 1.9f, 1.9f, .16f, .16f, 6, SK_ACCENT);       /* its hoses */
    breast(P_SCREEN, 0), pads(0, 1.0f, k ? P_CORE : P_STAR, 0), waistband(P_STAR, SK_MAIN, 0), cuffs(SK_MAIN, P_SCREEN, 0, 0), greaves(SK_MAIN, k ? P_CORE : 0, 0);
}
static void space_hercule(int k) {                              /* the first champion of the moon: he has brought his own flag */
    s_bone = SKULL;
    visor(.76f, 1.12f, SK_LIGHT1), cups(.6f, 1.4f, P_STAR);
    joint_(J_CHEST);
    if (!k) {
        horn((V3){1.1f, -1.2f, -1.7f}, (V3){.12f, 1, -.05f}, BACK, 8.2f, 0, .1f, .1f, 3, SK_SILVER);
        const float f[4] = {0};
        (void)f;
        s_wave = SWAY;
        shell((V3){3.1f, 0, -2.0f}, -1.35f, 1.35f, 4.2f, 1.9f, .5f, 6.4f, 1.9f, .5f, P_STAR, SK_TRIM);
        s_wave = 0;
    } else {
        for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 6; i++) { const float a = 1.4f - .42f * (float)i; horn(vx(d, .5f, .7f, -1.8f), vx(d, cosf(a), sinf(a), -.3f), UP, 6.0f - .55f * (float)i, .2f, .1f, .42f, 5, i & 1 ? P_RAY : P_STRIPE); }
        worlds((V3){0, .8f, -2.0f}, AHEAD, 5.6f, 10, .3f, SK_LIGHT1, SK_LIGHT2);
    }
    rags(1.85f, 1.2f, 8.2f, 1.3f, k ? P_STAR : SK_ACCENT);
    breast(P_STAR, 0), pads(1, k ? 1.15f : 1.05f, P_STAR, 0), waistband(0, SK_MAIN, 0);
    joint_(J_HIPS);
    disc((V3){0, 1.9f, 1.5f}, AHEAD, .98f, .85f, .34f, SK_TRIM, P_STAR);
    for (int d = -1; d <= 1; d += 2) disc(vx(d, 1.15f, 1.9f, 1.15f), unit(vx(d, .6f, 0, 1)), .42f, .34f, .28f, SK_TRIM, P_CORE);
    cuffs(SK_MAIN, P_STAR, 0, 0), greaves(SK_MAIN, P_STAR, k ? 1.0f : 0);
}
static void space_dabura(int k) {                               /* the emperor of a dark star */
    crown(k ? 7 : 5, k ? 2.2f : 1.5f, SK_TRIM, P_BLADE);
    high_collar(k ? 1.4f : 1.0f, 1.0f, SK_ACCENT);
    joint_(J_CHEST);
    if (k) {                                                    /* the star, eaten: a dark disc, light all around */
        const V3 o = {0, 1.2f, -2.9f};
        s_wave = FLOAT;
        disc(o, AHEAD, 2.5f, 2.5f, .12f, SK_DARK, SK_DARK), disc(o, BACK, 2.5f, 2.5f, .12f, SK_DARK, SK_DARK);
        s_wave = 0;
        saturn(o, AHEAD, 2.5f, .7f, SK_GLOW, SK_LIGHT1), saturn(o, (V3){.12f, 1, .35f}, 3.0f, 1.6f, SK_LIGHT1, SK_ACCENT);
    }
    breast(P_CORE, 1), pads(1, k ? 1.12f : 1.0f, P_STAR, 0);
    for (int d = -1; d <= 1; d += 2) { side_(J_SHOULDER_HALF, d); for (int i = 0; i < 3; i++) horn(vx(d, .7f + .35f * (float)i, 1.1f - .35f * (float)i, 0), vx(d, .5f + .35f * (float)i, 1, 0), vx(d, -1, .2f, 0), 1.8f - .3f * (float)i + .5f * (float)k, .4f, .1f, .34f, 4, P_BLADE); }
    waistband(P_STAR, P_HEX, 2.6f), cuffs(SK_MAIN, P_CORE, 0, 1.2f + (float)k), greaves(SK_MAIN, P_CORE, 1.0f + .6f * (float)k);
}
static void space_cell(int k) {                                 /* what came back in the capsule */
    s_bone = SKULL;
    if (k < 2) { s_glass = 0x24; ball((V3){0, .9f, .1f}, AHEAD, 1.9f, 0, 1.35f, 6, SK_GLASS, 0); s_glass = 0; ring((V3){0, .9f, .1f}, AHEAD, .3f, .56f, 1.88f, .2f, SK_TRIM); }
    else visor(.70f, 1.10f, SK_LIGHT1);
    cups(.5f, 0, P_CORE);
    joint_(J_CHEST);
    s_wave = SWAY;
    for (int d = -1; d <= 1; d += 2)                            /* tentacles, a light at the end of each */
        for (int i = 0; i < 1 + k; i++) {
            const float a = 1.0f - .62f * (float)i;
            horn(vx(d, .7f, .8f - .4f * (float)i, -1.3f), vx(d, cosf(a), sinf(a), -.5f), i & 1 ? DOWN : UP, 4.4f + .4f * (float)k - .3f * (float)i, i & 1 ? 1.5f : -1.5f, .3f, .3f, 9, i & 1 ? P_SCALE : SK_ACCENT);
        }
    s_wave = 0;
    if (k == 3) worlds((V3){0, .6f, -.5f}, (V3){.3f, 1, .2f}, 4.4f, 10, .32f, SK_LIGHT1, SK_LIGHT2), saturn((V3){0, .6f, -.5f}, (V3){.3f, 1, .2f}, 4.2f, .25f, SK_LIGHT1, SK_GLOW);
    breast(P_CORE, k > 1), pads(k > 1 ? 1 : 0, .95f, P_CORE, 0), pack(.8f, P_VENT, SK_GLASS, k == 3 ? 2.4f : 0);
    s_knee = .35f, waistband(P_CORE, SK_MAIN, 0), cuffs(P_PANEL, P_CORE, k > 1 ? 1.5f : 0, k ? 1.5f : 0), greaves(P_PANEL, P_VENT, k > 1 ? 1.1f : 0), s_knee = .72f;
}
