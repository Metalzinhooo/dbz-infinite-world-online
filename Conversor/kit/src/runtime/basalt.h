/* The basalt (suit.h includes it, after druid.h): one fighter's alone, rags wound on a body of volcanic stone. Each of his forms
   opens it further: crystals grow out of the cracks, and what breaks off stays about him. */
static void rock(V3 o, V3 v, float r, float tall, int color) {      /* a boulder with uneven sides */
    s_shape.x = 1.14f, s_shape.y = .90f;
    v = unit(v);
    disc(o, v, r, r * .74f, tall, color == P_STRIPE ? SK_MAIN : color, color);
    disc(o, mul(v, -1), r, r * .55f, tall * .5f, color == P_STRIPE ? SK_METAL : color, color);
    s_shape.x = s_shape.y = 1;
}
static void basalt(int k) {
    /* the head: a brow of stone, rags over his mouth, their ends behind */
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.12f, 1.12f, .62f, 1.12f, 1.32f, .98f, 1.12f, 1.26f, P_STRIPE, SK_DARK);
    BOTH rock(vx(d, .50f, .80f, 1.08f), vx(d, .30f, .10f, 1), .30f, .20f, P_STRIPE);
    shell((V3){0, 0, 0}, -1.45f, 1.45f, -.95f, .90f, 1.10f, .12f, 1.11f, 1.33f, P_SCALE, SK_DARK);
    s_wave = SWAY;
    BOTH horn(vx(d, .35f, -.35f, -1.05f), vx(d, .35f, -.45f, -1), DOWN, 2.3f + .5f * (float)(d > 0), .8f, .30f, .05f, 5, P_SCALE);
    s_wave = 0;
    /* the chest: rags wound about it, and a stone where they cross */
    chest_();
    for (int i = 0; i < 3; i++) {
        const float y = -1.05f + .62f * (float)i, more = .05f * (float)i;
        shell((V3){0, 0, .02f}, -PI, PI, y, 1.92f + more, 1.56f + 2.4f * more, y + .56f, 1.96f + more, 1.64f + 2.4f * more, P_SCALE, SK_DARK);
    }
    rock((V3){0, .95f, 1.40f}, AHEAD, .62f + .06f * (float)k, .46f, P_STRIPE);
    for (int i = 0; i < 2 * k; i++) {
        const float a = PI * (float)i / (float)k + .4f;
        horn((V3){cosf(a) * .45f, .95f + sinf(a) * .45f, 1.72f}, (V3){cosf(a), sinf(a), .8f}, AHEAD, .55f + .16f * (float)k, .2f, .13f, .13f, 2, SK_LIGHT1);
    }
    /* the shoulders: a pile of rock on the left, the right one bound */
    side_(J_SHOULDER_HALF, 1);
    const V3 low = {-.30f, -.95f, 0};
    s_shape.x = 1.08f;
    ball(add(low, (V3){.25f, .05f, 0}), (V3){.55f, 1, 0}, 1.44f, 0, 1.45f, 5, SK_MAIN, 0);
    s_shape.x = 1;
    rock(add(low, (V3){.60f, 1.05f, .10f}), (V3){.45f, 1, .15f}, .86f, .52f, P_STRIPE);
    rock(add(low, (V3){1.15f, .62f, -.45f}), (V3){1, .6f, -.4f}, .60f, .50f, P_STRIPE);
    for (int i = 0; i <= k; i++) {
        static const float v[4][4] = {{.5f, 1, .1f, 1.0f}, {.9f, .8f, .5f, 1.3f}, {.2f, 1, -.6f, 1.7f}, {1, .5f, -.2f, 2.0f}};
        const V3 t = unit((V3){v[i][0], v[i][1], v[i][2]});
        horn(add(add(low, (V3){.45f, .35f, 0}), mul(t, .95f)), t, UP, v[i][3], .15f, .22f, .22f, 2, SK_LIGHT1);
    }
    side_(J_SHOULDER_HALF, -1);
    const V3 low_r = {.30f, -.95f, 0};
    ball(add(low_r, (V3){-.22f, .02f, 0}), (V3){-.55f, 1, 0}, 1.26f, 0, 1.45f, 5, P_SCALE, 0);
    if (k > 1) {
        rock(add(low_r, (V3){-.55f, .92f, 0}), (V3){-.45f, 1, 0}, .62f, .42f, P_STRIPE);
        horn(add(low_r, (V3){-.7f, 1.1f, 0}), (V3){-.5f, 1, 0}, UP, .7f + .3f * (float)k, .15f, .18f, .18f, 2, SK_LIGHT1);
    }
    /* the legs, his own trousers not there: cloth to the knee, wound round and round below */
    joint_(J_HIPS);
    shell((V3){0, 0, .02f}, -PI, PI, .10f, 1.72f, 1.42f, 1.95f, 1.80f, 1.46f, SK_ACCENT, SK_DARK);
    s_shape.y = .82f;
    ball((V3){0, .15f, 0}, DOWN, 1.70f, 0, PI / 2, 5, SK_ACCENT, 0);
    s_shape.y = 1;
    BOTH {
        side_(J_THIGH, d);
        ball((V3){0, 0, 0}, UP, 1.24f, 0, PI, 6, SK_ACCENT, 0);
        band((V3){0, 0, 0}, DOWN, (float[]){0, 1.24f}, (float[]){2.2f, 1.26f}, (float[]){0, 1}, (float[]){0, 1}, SK_ACCENT);
        band((V3){0, 0, 0}, DOWN, (float[]){2.2f, 1.30f}, (float[]){3.9f, 1.05f}, (float[]){0, 1}, (float[]){0, 1}, P_SCALE);
        side_(J_KNEE, d);
        ball((V3){0, 0, 0}, UP, 1.04f, 0, PI, 6, P_SCALE, 0);
        side_(J_SHIN, d);
        band((V3){0, 0, 0}, UP, (float[]){.2f, .92f}, (float[]){4.0f, 1.04f}, (float[]){0, 1}, (float[]){0, 1}, P_SCALE);
    }
    /* the belt: stones on a cord; torn cloth before, behind and at his left */
    joint_(J_HIPS);
    shell((V3){0, 0, .1f}, -.42f, .42f, -.75f, 1.95f, 2.0f, 1.8f, 1.8f, 1.5f, P_VENT, SK_DARK);
    shell((V3){0, 0, -.1f}, PI - .62f, PI + .62f, -1.35f, 2.0f, 2.05f, 1.75f, 1.75f, 1.45f, P_VENT, SK_DARK);
    shell((V3){0, 0, 0}, .95f, 1.75f, .15f, 2.12f, 1.85f, 1.8f, 1.90f, 1.55f, P_VENT, SK_DARK);
    s_shape.y = .82f;
    ring((V3){0, 1.75f, .02f}, UP, 0, .36f, 1.92f, .18f, SK_DARK);
    s_shape.y = 1;
    for (int i = 0; i < 9; i++) {
        const float a = PI * 2 * (float)i / 9, r = i ? .36f + .07f * (float)(i * 5 % 3) : .58f;
        rock((V3){sinf(a) * 1.92f, 1.92f, cosf(a) * 1.56f}, (V3){sinf(a), .06f, cosf(a)}, r, .34f, P_STRIPE);
    }
    /* the arms and the legs: bound, with bracelets and greaves of stone */
    BOTH {
        const V3 ax = vx(-d, 1, 0, 0);
        side_(J_CUFF, d);
        band((V3){0, 0, 0}, ax, (float[]){.02f, .80f}, (float[]){1.95f, 1.0f}, (float[]){0, 1}, (float[]){0, 1}, P_SCALE);
        ring((V3){0, 0, 0}, ax, .10f, .74f, .90f, .30f, P_STRIPE);
        for (int i = 0; i < 5; i++) {
            const float a = PI * 2 * (float)i / 5 + .5f;
            rock((V3){(float)-d * .42f, cosf(a) * 1.02f, sinf(a) * 1.02f}, (V3){0, cosf(a), sinf(a)}, .30f + .05f * (float)(i % 3), .24f, P_STRIPE);
        }
        for (int i = 0; i < k; i++) horn((V3){(float)-d * (.9f + .4f * (float)i), .95f, -.15f}, vx(-d, .7f, 1, -.2f), BACK, .8f + .2f * (float)k, .3f, .13f, .13f, 2, SK_LIGHT1);
        side_(J_SHIN, d);
        shell((V3){0, .1f, .05f}, -PI, PI, .35f, 1.02f, 1.12f, 2.5f, 1.20f, 1.24f, P_SCALE, SK_DARK);
        shell((V3){0, .1f, .05f}, -1.0f, 1.0f, .5f, 1.14f, 1.26f, 2.9f, 1.32f, 1.40f, P_STRIPE, SK_DARK);
        side_(J_KNEE, d);
        rock((V3){0, -.02f, s_knee}, AHEAD, .74f, .42f, P_STRIPE);
    }
    /* what broke off him: about his back, more each time */
    chest_();
    s_wave = FLOAT;
    for (int i = 0; i < 4 * k; i++) {
        const float a = -.35f + (PI + .7f) * ((float)i + .5f) / (float)(4 * k), r = 3.3f + .55f * (float)(i * 7 % 3), s = .30f + .10f * (float)(i * 5 % 3);
        const V3 o = {cosf(a) * r, 1.0f + sinf(a) * r, -1.7f - .3f * (float)(i % 2)}, v = {sinf(a * 5), 1, cosf(a * 3)};
        rock(o, v, s * 1.1f, s * .85f, P_STRIPE);
        if (k > 1 && i % 2) horn(add(o, mul(unit(v), s)), v, UP, s * 2.4f, .15f, s * .4f, s * .4f, 2, SK_LIGHT1);
    }
    s_wave = 0;
}
static void (*const k_basalt_make[DEMONS])(int) = {[CHR_SBUU] = basalt};
