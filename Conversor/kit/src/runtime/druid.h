/* The druids' (suit.h includes it, after cyber.h): bark, leaves, antlers, pelts, runes, and then each of them, k his form. With every form the
   forest grows: a bud, a branch, a tree. */
typedef struct { V3 o, v, s, u; float l, w, t, fold; } Frond;
static V3 frond_at(const void *arg, float a, float b) {
    const Frond *f = arg;
    const float q = b < 0 ? 0 : b > 1 ? 1 : b, x = a * 2 - 1, w = f->w * (.06f + sinf(PI * powf(q, .72f)));
    const V3 p = add(f->o, add(mul(f->v, f->l * sinf(f->t * b) / f->t), mul(f->u, f->l * (1 - cosf(f->t * b)) / f->t)));
    return add(p, add(mul(f->s, x * w), mul(f->u, f->fold * fabsf(x) * w)));
}
/* a leaf (a petal, a wing): from o along v, l long, w its half width, bending to u by the turn t */
static void frond(V3 o, V3 v, V3 u, float l, float w, float t, int color) {
    v = unit(v), u = unit(sub(u, mul(v, dot(u, v))));
    const int wide = w > .55f;
    const Frond f = {o, v, cross(v, u), u, l, w, fabsf(t) < .01f ? .01f : t, wide ? .22f : 0};
    leaf(frond_at, &f, wide ? 2 : 1, color);
}
/* a place along a horn of the same measures */
static V3 bough(V3 o, V3 v, V3 to, float h, float t, float q) {
    v = unit(v), to = unit(sub(to, mul(v, dot(to, v))));
    return add(o, add(mul(v, h * sinf(t * q) / t), mul(to, h * (1 - cosf(t * q)) / t)));
}
static void flower(V3 o, V3 ax, float r, int n, int petal, int core) {
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * (float)i / (float)n;
        const V3 d = add(mul(u, cosf(a)), mul(v, sinf(a)));
        frond(add(o, mul(d, .16f * r)), add(d, mul(ax, .55f)), mul(ax, -1), r, r * (n > 7 ? .24f : .36f), .8f, petal);
    }
    disc(o, ax, .30f * r, .20f * r, .26f * r, SK_TRIM, core);
}
static void shroom(V3 o, V3 v, float s, int color) {
    v = unit(v);
    disc(o, v, .20f * s, .15f * s, .62f * s, SK_TRIM, SK_TRIM);
    const V3 c = add(o, mul(v, .42f * s)), u = unit(cross(fabsf(v.x) > .9f ? UP : (V3){1, 0, 0}, v)), w = cross(v, u);
    ball(c, v, .56f * s, 0, 1.35f, 4, color, 0), disc(add(c, mul(v, .13f * s)), mul(v, -1), .55f * s, .50f * s, .04f, color, SK_TRIM);
    for (int i = 0; i < 4; i++) { const float a = 1.6f * (float)i; ball(add(c, mul(unit(add(v, add(mul(u, .75f * cosf(a)), mul(w, .75f * sinf(a))))), .53f * s)), v, .10f * s, 0, PI, 2, SK_LIGHT2, 0); }
}

/* ---- the head */
static void antlers(float h, int tines, int color) {
    s_bone = SKULL;
    BOTH {
        const V3 o = vx(d, .62f, 1.58f, -.02f), v = vx(d, .95f, .72f, -.38f), to = vx(d, -.55f, 1, .30f);
        horn(o, v, to, h, 1.15f, .17f, .17f, 7, color);
        for (int i = 0; i < tines; i++) {
            const float q = .22f + .56f * (float)i / (float)(tines > 1 ? tines - 1 : 1);
            horn(bough(o, v, to, h, 1.15f, q), i & 1 ? vx(d, .9f, .8f, -.25f) : vx(d, -.05f, .85f, .75f), UP, h * (.42f - .16f * q), .5f, .12f * (1 - .4f * q), .12f * (1 - .4f * q), 3, color);
        }
    }
}
static void wreath(int n, int color, int berries) {
    s_bone = SKULL;
    ring((V3){0, 1.38f, -.02f}, UP, 0, .18f, 1.22f, .14f, SK_METAL);
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * ((float)i + .5f) / (float)n, s = sinf(a), c = cosf(a), way = s > 0 ? 1.f : -1.f;
        frond((V3){s * 1.22f, 1.46f, c * 1.26f}, (V3){s * .5f + c * .9f * way, .75f, c * .5f - s * .9f * way}, (V3){s, 0, c}, .95f, .25f, .7f, i & 1 ? color : P_BLADE);
        if (berries && i % 2 == 0) ball((V3){s * 1.34f, 1.42f, c * 1.38f}, UP, .14f, 0, PI, 3, berries, 0);
    }
}
static void druid_hood(int cloth, float point) {
    s_bone = SKULL;
    ball((V3){0, .95f, -.15f}, AHEAD, 1.68f, .98f, PI, 6, cloth, 0);
    ring((V3){0, .95f, -.15f}, AHEAD, .84f, 1.06f, 1.40f, .16f, SK_TRIM);
    if (point > 0) horn((V3){0, 1.9f, -1.2f}, (V3){0, .35f, -1}, DOWN, point, 1.2f, .8f, .8f, 6, cloth);
    chest_();
    shell((V3){0, 0, 0}, -PI + .02f, PI - .02f, .9f, 1.95f, 1.6f, 1.75f, 1.2f, 1.1f, cloth, SK_TRIM);
}
static void druid_cowl(int cloth) { s_necked = 1;                               /* a hood, down on his back */
    chest_();
    ring((V3){0, 1.38f, .06f}, (V3){0, 1, .16f}, 0, .5f, 1.32f, .4f, cloth);
    shell((V3){0, 0, -.1f}, 1.7f, 2 * PI - 1.7f, .1f, 1.50f, 1.75f, 1.65f, 1.75f, 2.35f, cloth, SK_TRIM);
    disc((V3){0, 1.2f, 1.42f}, AHEAD, .32f, .27f, .24f, SK_TRIM, P_CORE);
}
/* a beast's head over his own and its skin down his back: 0 a wolf's, 1 a bear's, 2 a boar's, 3 a fox's */
static void pelt(int kind, float s, float tall) {
    s_bone = SKULL;
    const float y = 1.12f;
    ball((V3){0, y, -.12f}, UP, 1.46f * s, 0, 1.55f, 6, P_SCALE, 0);
    const V3 o = {0, y + .92f * s, .72f * s};
    if (kind == 1) ball(o, (V3){0, -.1f, 1}, .74f * s, 0, 1.6f, 5, SK_MAIN, 0), ball(add(o, (V3){0, .12f, .70f * s}), AHEAD, .20f * s, 0, PI, 3, SK_DARK, 0);
    else horn(o, (V3){0, -.10f, 1}, DOWN, (kind == 2 ? 1.5f : 1.75f) * s, .12f, .56f * s, .46f * s, 5, SK_MAIN), ball(add(o, (V3){0, -.10f * s, (kind == 2 ? 1.22f : 1.42f) * s}), AHEAD, (kind == 2 ? .26f : .17f) * s, 0, PI, 3, SK_DARK, 0);
    BOTH {
        ball(vx(d, .46f * s, y + 1.22f * s, .92f * s), UP, .14f * s, 0, PI, 3, SK_LIGHT1, 0);
        if (kind == 1) disc(vx(d, .95f * s, y + 1.12f * s, -.05f), unit(vx(d, .25f, .2f, 1)), .42f * s, .32f * s, .22f, P_SCALE, SK_ACCENT);
        else horn(vx(d, .74f * s, y + 1.12f * s, -.05f), vx(d, .35f, 1, -.05f), BACK, (kind == 3 ? 1.9f : 1.35f) * s, .15f, .16f * s, .40f * s, 4, P_SCALE), horn(vx(d, .74f * s, y + 1.16f * s, .08f), vx(d, .35f, 1, -.02f), BACK, (kind == 3 ? 1.4f : .95f) * s, .15f, .10f * s, .24f * s, 3, SK_ACCENT);
        if (kind == 2) horn(vx(d, .40f * s, y + .75f * s, 1.35f * s), vx(d, .75f, .15f, .7f), UP, 1.25f * s, 1.2f, .13f, .13f, 5, SK_TRIM);
        else for (int i = 0; i < 2; i++) horn(vx(d, .30f * s, y + .62f * s, (.95f + .30f * (float)i) * s), vx(d, .05f, -1, .1f), BACK, .42f * s, .3f, .08f, .09f, 2, SK_TRIM);
    }
    if (tall > 0) {
        rags(1.7f, .7f, tall, .8f, P_SCALE);
        chest_();
        BOTH horn(vx(d, 1.35f, 1.5f, .75f), vx(d, -.12f, -1, .32f), BACK, 2.6f, .5f, .22f, .40f, 5, P_SCALE);
    }
}
static void owl(float s) {                                  /* an owl's face, on his brow */
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.32f, 1.14f, 1.26f, 1.86f, 1.12f, 1.18f, P_SCALE, SK_TRIM);
    BOTH disc(vx(d, .42f, 1.68f, 1.08f), unit(vx(d, .22f, .05f, 1)), .42f * s, .32f * s, .22f, SK_TRIM, P_CORE), horn(vx(d, .62f, 1.85f, .95f), vx(d, .8f, 1, -.1f), BACK, 1.2f * s, .5f, .09f, .30f, 4, P_SCALE);
    horn((V3){0, 1.62f, 1.28f}, (V3){0, -.4f, 1}, DOWN, .55f, .9f, .12f, .14f, 3, SK_TRIM);
}
static void cap(float r, int color, int spots) {            /* a mushroom's */
    s_bone = SKULL;
    ball((V3){0, 1.22f, -.1f}, UP, r, 0, 1.28f, 6, color, 0);
    disc((V3){0, 1.22f + r * .30f, -.1f}, DOWN, r * .95f, r * .74f, .10f, color, P_STRIPE);
    for (int i = 0; i < spots; i++) { const float a = 2.4f * (float)i, b = i ? .45f + .55f * (float)(i % 3) / 2 : 0; ball((V3){r * .97f * sinf(b) * sinf(a), 1.22f + r * .97f * cosf(b), -.1f + r * .97f * sinf(b) * cosf(a)}, UP, r * (.10f + .05f * (float)(i % 2)), 0, PI, 3, SK_LIGHT2, 0); }
}
static void beard(float l) {
    s_bone = SKULL;
    for (int i = 0; i < 5; i++) { const float a = -.8f + .4f * (float)i; frond((V3){sinf(a) * .85f, -.15f, cosf(a) * 1.08f}, (V3){sinf(a) * .3f, -1, .35f}, BACK, l * (1 - .28f * fabsf(a)), .28f, .5f, i & 1 ? P_BLADE : SK_ACCENT); }
}
static void sprout(int n, float l, int color) { s_bone = SKULL; for (int i = 0; i < n; i++) { const float a = 2 * PI * (float)i / (float)n + .4f; frond((V3){0, 1.95f, -.05f}, (V3){sinf(a) * .55f, 1, cosf(a) * .55f}, (V3){sinf(a), -.2f, cosf(a)}, l, l * .20f, 1.1f, i & 1 ? color : P_BLADE); } }
static void feelers(float l) { s_bone = SKULL; BOTH { const V3 o = vx(d, .35f, 1.75f, .75f), v = vx(d, .5f, 1, .5f), to = vx(d, .6f, 0, .6f); horn(o, v, to, l, 1.2f, .06f, .06f, 6, SK_METAL), ball(bough(o, v, to, l, 1.2f, .97f), UP, .16f, 0, PI, 3, SK_LIGHT1, 0); } }

/* ---- the shoulders and the chest */
static void mantle(int rows, float l, int color) { s_necked = 1;          /* leaves over his shoulders, row on row */
    chest_();
    for (int i = rows - 1; i >= 0; i--) {
        const int n = 9 + 2 * i;
        const float r = (float)i;
        for (int j = 0; j < n; j++) {
            const float a = .42f + (2 * PI - .84f) * (float)j / (float)(n - 1), s = sinf(a), c = cosf(a);
            frond((V3){s * (1.42f + .40f * r), 1.74f - .20f * r, c * (1.30f + .34f * r) + .05f}, (V3){s, -.30f - .16f * r, c}, DOWN, l * (1.05f + .14f * r), .40f, .85f, (i + j) & 1 ? color : P_BLADE);
        }
    }
    ring((V3){0, 1.5f, .02f}, (V3){0, 1, .12f}, 0, .26f, 1.28f, .24f, SK_METAL);
}
static void leaf_pad(float big, int n, int color, int only) {
    big *= .88f;
    BOTH {
        if (only && only != d) continue;
        side_(J_SHOULDER_HALF, d);
        ball(vx(d, .22f, .05f, 0), vx(d, .6f, 1, 0), 1.24f * big, 0, 1.15f, 3, SK_MAIN, 0);
        for (int k = 0; k < 2; k++) for (int i = 0; i < n - k; i++) {
            const float q = n - k > 1 ? (float)i / (float)(n - k - 1) * 2 - 1 : 0;
            frond(vx(d, .05f + .35f * (float)k, (1.22f - .10f * (float)k) * big, .75f * q * big), vx(d, 1, .28f - .30f * q * q - .25f * (float)k, 1.05f * q), DOWN, (2.1f - .35f * (float)k) * big, .42f * big, .95f, k ? color : P_BLADE);
        }
    }
}
static void stump(float big, int shrooms, int only) {       /* bark, moss; mushrooms on it */
    big *= .80f;
    BOTH {
        if (only && only != d) continue;
        side_(J_SHOULDER_HALF, d);
        const V3 ax = vx(d, .55f, 1, 0), o = vx(d, .22f, .05f, 0);
        ball(o, ax, 1.32f * big, 0, 1.25f, 5, P_PANEL, 0), ring(o, ax, .30f * big, .50f * big, 1.32f * big, .18f, SK_ACCENT);
        static const float at[3][4] = {{.25f, 1, .35f, 1.15f}, {.85f, .8f, -.25f, .85f}, {.75f, .7f, .65f, .65f}};
        for (int i = 0; i < shrooms && i < 3; i++) { const V3 v = unit(vx(d, at[i][0], at[i][1], at[i][2])); shroom(add(o, mul(v, 1.22f * big)), add(v, (V3){0, .5f, 0}), at[i][3] * .78f * big, i & 1 ? SK_ACCENT : SK_LIGHT1); }
        if (!shrooms) horn(add(o, mul(unit(ax), 1.2f * big)), vx(d, .8f, 1, .1f), UP, 1.1f * big, .5f, .17f, .17f, 4, P_HORN), frond(add(o, mul(unit(ax), 1.5f * big)), vx(d, 1, .35f, .35f), DOWN, 1.1f * big, .30f, .8f, P_BLADE);
    }
}
static void bloom_pad(float big, int n, int petal, int only) {
    BOTH { if (only && only != d) continue; side_(J_SHOULDER_HALF, d); const V3 ax = unit(vx(d, .7f, 1, .15f)), o = vx(d, .22f, .05f, 0); ball(o, ax, 1.14f * big, 0, 1.2f, 4, SK_ACCENT, 0), flower(add(o, mul(ax, 1.05f * big)), ax, .98f * big, n, petal, P_CORE); }
}
static void amulet(int face) { s_necked = 1; chest_(); shell((V3){0, 0, .05f}, -.95f, .95f, .72f, 1.92f, 1.60f, 1.0f, 1.70f, 1.46f, SK_METAL, SK_TRIM); disc((V3){0, .62f, 1.42f}, AHEAD, .44f, .37f, .34f, SK_TRIM, face); BOTH frond(vx(d, .36f, .62f, 1.62f), vx(d, 1, .25f, .1f), AHEAD, .95f, .24f, .3f, P_BLADE); }
static void barkmail(void) {                                /* a cuirass of bark, a vine across it */
    chest_();
    BOTH shell((V3){0, 0, .02f}, d > 0 ? .06f : -1.2f, d > 0 ? 1.2f : -.06f, -.35f, 2.04f, 1.90f, 1.30f, 1.92f, 1.76f, P_PANEL, SK_TRIM);
    for (int i = 0; i < 2; i++) shell((V3){0, 0, .02f}, -.8f, .8f, -1.05f + .36f * (float)i, 1.82f + .1f * (float)i, 1.70f + .08f * (float)i, -.74f + .36f * (float)i, 1.90f + .1f * (float)i, 1.78f + .08f * (float)i, P_STRIPE, SK_METAL);
    disc((V3){0, .58f, 1.86f}, AHEAD, .40f, .32f, .22f, SK_TRIM, P_CORE);
}
static void garland(int petal) { chest_(); for (int i = 0; i < 6; i++) { const float q = (float)i / 5, x = 1.4f - 2.8f * q; const V3 o = {x, 1.5f - 2.1f * q, 1.55f - .16f * x * x}; if (i & 1) flower(o, unit((V3){x * .3f, .1f, 1}), .62f, 5, petal, SK_LIGHT2); else frond(o, (V3){.6f, .5f, .6f}, AHEAD, .8f, .25f, .4f, P_BLADE), frond(o, (V3){-.7f, -.5f, .6f}, AHEAD, .8f, .25f, .4f, SK_ACCENT); } }

/* ---- his back */
static void tree(int n, float l, int leafy, int blossom) {  /* branches off his back, n to a side; leafy: leaves to each */
    chest_();
    BOTH for (int i = 0; i < n; i++) {
        const float q = n > 1 ? (float)i / (float)(n - 1) : .3f, a = 1.18f - 1.15f * q, h = l * (1 - .20f * q);
        const V3 o = vx(d, .35f + .2f * q, 1.0f - .8f * q, -1.2f), v = vx(d, cosf(a), sinf(a), -.38f), to = vx(d, .15f, 1, .15f);
        horn(o, v, to, h, .75f, .24f, .24f, 7, P_HORN);
        horn(bough(o, v, to, h, .75f, .48f), vx(d, cosf(a - .8f), sinf(a - .8f), -.1f), UP, h * .42f, .6f, .13f, .13f, 4, P_HORN);
        s_wave = 0;
        for (int j = 0; j < leafy; j++) {
            const float p = 1 - .17f * (float)j;
            const V3 at = bough(o, v, to, h, .75f, p > .97f ? .96f : p);
            const float t = 2.4f * (float)j + q * 2;
            frond(at, vx(d, cosf(a) + .7f * cosf(t), sinf(a) + .8f * sinf(t) * (j ? 1 : 0), .35f * sinf(t * 1.7f)), DOWN, 1.35f + .12f * (float)(j % 3), .36f, .8f, j & 1 ? SK_ACCENT : P_BLADE);
        }
        if (blossom) flower(bough(o, v, to, h, .75f, .97f), unit(vx(d, .5f, .5f, .7f)), .85f, 5, blossom, SK_LIGHT2);
    }
}
static void plumes(float size, float from, float to, int n) {  /* a bird's wings: long feathers, short ones over them */
    chest_();
    BOTH {
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        for (int j = 0; j < 2; j++) for (int i = 0; i < n; i++) {
            const float q = n > 1 ? (float)i / (float)(n - 1) : 0, a = from + (to - from) * q + .08f * (float)j, l = size * (4.9f - 2.0f * q) * (j ? .45f : 1);
            frond(vx(d, .45f + .35f * q, .85f + .35f * sinf(a), -1.35f - .10f * (float)j), vx(d, cosf(a), sinf(a), -.36f), BACK, l, size * (j ? .40f : .46f), .35f, j ? (i & 1 ? SK_ACCENT : SK_MAIN) : P_SCALE);
        }
        s_wave = 0;
    }
}
static void moth(float s, int color, int under) {
    chest_();
    BOTH {
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        frond(vx(d, .45f, .9f, -1.35f), vx(d, 1, .72f, -.42f), BACK, 4.9f * s, 1.45f * s, .35f, color);
        frond(vx(d, .45f, .5f, -1.40f), vx(d, 1, -.52f, -.42f), BACK, 3.5f * s, 1.10f * s, .35f, under);
        s_wave = 0;
    }
}
static void wasp(float s) { chest_(); s_glass = 0x58; BOTH { s_wave = d > 0 ? FLAP_L : FLAP_R; for (int i = 0; i < 2; i++) frond(vx(d, .45f, .9f - .3f * (float)i, -1.35f), vx(d, 1, .55f - .5f * (float)i, -.40f), BACK, (5.4f - .7f * (float)i) * s, .62f * s, .25f, P_RAY); s_wave = 0; } s_glass = 0; }
static void moon(float r, int color) {                      /* a crescent, its points up */
    chest_();
    const V3 o = {0, .9f, -2.0f};
    disc((V3){0, .9f, -1.1f}, BACK, .42f, .36f, .8f, SK_METAL, SK_METAL);
    s_wave = FLOAT;
    BOTH horn(add(o, (V3){0, -r, 0}), vx(d, 1, 0, 0), UP, r * 2.75f, 2.55f, .13f, .46f * (r > 2.4f ? 1.25f : 1), 12, color);
    ball(add(o, (V3){0, -r, 0}), UP, .34f, 0, PI, 4, SK_LIGHT2, 0);
    s_wave = 0;
}
static void stones(int n, float r, float big) {             /* standing stones at his back, a rune on each, roots hold them */
    chest_();
    big *= .85f;
    for (int i = 0; i < n; i++) {
        const V3 o = fan(i, n, 1.30f, r * .78f, r * .55f, .5f);
        held(o, .15f, P_HORN), block(sub(o, (V3){0, 0, .17f * big}), AHEAD, .44f * big, .95f * big, .40f * big, SK_MAIN, P_BOLT), block(o, BACK, .44f * big, .95f * big, .25f * big, SK_MAIN, P_BOLT);
    }
}
static void wisps(int n, float r, float size) {             /* the forest's lights, as fruit on the twigs at his back */
    chest_();
    for (int i = 0; i < n; i++) {
        const V3 o = fan(i, n, 1.45f, r * (i & 1 ? .62f : .80f), r * (i & 1 ? .52f : .70f), .7f);
        held(o, .06f, P_HORN);
        ball(o, UP, size, 0, PI, 4, SK_LIGHT2, 0);
        s_glass = 0x3c, ball(o, UP, size * 1.8f, 0, PI, 4, SK_LIGHT1, 0), s_glass = 0;
        horn(add(o, (V3){0, size * .6f, 0}), UP, BACK, size * 3.6f, .6f, size * .5f, size * .5f, 3, SK_LIGHT1);
    }
}
static void willow(int n, float l) {                        /* its branches hang down his back, leaf after leaf */
    chest_();
    s_wave = SWAY;
    for (int i = 0; i < n; i++) {
        const float q = (float)i / (float)(n - 1) * 2 - 1, a = PI + q * 1.15f;
        const V3 o = {sinf(a) * 1.55f, 1.55f - .25f * q * q, cosf(a) * 1.25f}, v = {sinf(a) * .28f, -1, cosf(a) * .30f};
        horn(o, v, DOWN, l * (1 - .18f * fabsf(q)), 0.01f, .06f, .06f, 6, SK_METAL);
        for (int j = 0; j < 6; j++) { const float p = .10f + .15f * (float)j; frond(add(o, mul(unit(v), l * (1 - .18f * fabsf(q)) * p)), (V3){(j & 1 ? 1.f : -1.f) * .7f, -1, cosf(a) * .3f}, BACK, 1.25f, .20f, .4f, j & 1 ? SK_ACCENT : P_BLADE); }
    }
    s_wave = 0;
}
static void elytra(float s, int color) {                    /* a beetle's back */
    chest_();
    BOTH shell((V3){0, .05f, -.75f}, d > 0 ? 1.62f : -PI + .04f, d > 0 ? PI - .04f : -1.62f, -2.3f * s, 1.15f * s, 1.0f, .4f, 1.75f * s, 1.55f, color, SK_TRIM), shell((V3){0, .05f, -.75f}, d > 0 ? 1.62f : -PI + .04f, d > 0 ? PI - .04f : -1.62f, .4f, 1.75f * s, 1.55f, 1.6f, 1.2f * s, .9f, color, SK_TRIM);
    BOTH for (int i = 0; i < 3; i++) disc(vx(d, (.75f + .22f * (float)(i & 1)) * s, .85f - 1.05f * (float)i, i == 1 ? -2.05f : -1.92f), unit(vx(d, .45f, 0, -1)), .30f, .28f, .14f, SK_DARK, SK_DARK);
}
static void trap(float s, int n) {                          /* a plant with teeth, over his shoulders */
    chest_();
    BOTH for (int i = 0; i < n; i++) {
        const V3 o = vx(d, .7f, 1.0f - 1.2f * (float)i, -1.3f), v = vx(d, .9f, 1 - .8f * (float)i, -.45f), to = vx(d, .3f, .1f, 1);
        const float h = (3.4f + .5f * (float)i) * s;
        horn(o, v, to, h, 1.1f, .24f, .24f, 7, P_STRIPE);
        const V3 e = bough(o, v, to, h, 1.1f, .86f), ax = unit(vx(d, .45f, .1f, 1));
        for (int j = -1; j <= 1; j += 2) {
            const V3 up = {0, (float)j, 0}, a = unit(add(ax, mul(up, .75f)));
            ball(e, a, .82f * s, 0, 1.25f, 4, j > 0 ? SK_ACCENT : SK_MAIN, 0), disc(add(e, mul(a, .26f * s)), mul(a, -1), .78f * s, .5f * s, .12f, SK_ACCENT, SK_LIGHT1);
            for (int q = -2; q <= 2; q++) horn(add(e, add(mul(ax, .62f * s), (V3){.26f * s * (float)q, (float)j * .30f * s, 0})), add(ax, mul(up, -.35f)), mul(up, -1), .5f * s, .5f, .06f, .06f, 2, SK_TRIM);
        }
    }
}
static void roots(int n, float l) { chest_(); BOTH for (int i = 0; i < n; i++) { const V3 o = vx(d, .5f, 1.1f - .6f * (float)i, -1.2f), v = vx(d, 1, 1.05f - .75f * (float)i, -.55f); const float h = l - .3f * (float)i; horn(o, v, AHEAD, h, 1.8f, .22f, .26f, 9, i & 1 ? SK_METAL : P_STRIPE); for (int j = 1; j < 4; j++) { const V3 p = bough(o, v, AHEAD, h, 1.8f, .24f * (float)j); horn(p, vx(d, .5f, 1, .2f), BACK, .7f, .3f, .08f, .08f, 2, P_HORN); if (j & 1) frond(p, vx(d, .9f, -.3f, .5f), DOWN, 1.0f, .28f, .6f, P_BLADE); } } }
static void puff(float s, int color, int tip) {             /* a tail, full of fur, up his back */
    joint_(J_HIPS);
    s_wave = SWAY;
    V3 p = {0, .9f, -1.8f};
    for (int i = 0; i < 8; i++) {
        const float a = -.10f + .30f * (float)i, r = s * (.34f + .66f * sinf(PI * ((float)i + .8f) / 9));
        ball(p, UP, r, 0, PI, 5, i > 5 ? tip : color, 0);
        p = add(p, mul((V3){0, sinf(a), -cosf(a)}, .92f * s));
    }
    horn(p, (V3){0, .9f, .6f}, AHEAD, 1.0f * s, .8f, .40f * s, .40f * s, 4, tip);
    s_wave = 0;
}
/* a staff at his back: 0 a crook with a light, 1 a crystal among twigs, 2 a crescent, 3 a flower, 4 a scythe */
static void staff(int kind, float l, int d) {
    chest_();
    const V3 o = vx(d, 1.55f, -2.6f, -1.75f), v = unit(vx(d, -.55f, 1, 0)), side = vx(d, -1, -.55f, 0), e = add(o, mul(v, l));
    band(o, v, (float[]){0, .13f}, (float[]){l, .18f}, (float[]){0, 1}, (float[]){0, 1}, P_STRIPE);
    for (int i = 0; i < 3; i++) ring(add(o, mul(v, l * (.45f + .22f * (float)i))), v, -.09f, .09f, .20f, .1f, i == 1 ? SK_ACCENT : SK_TRIM);
    if (kind == 0) horn(e, v, side, 3.4f, 4.4f, .18f, .18f, 12, P_HORN), ball(add(e, add(mul(v, .35f), mul(unit(side), .72f))), UP, .34f, 0, PI, 4, SK_LIGHT1, 0);
    if (kind == 1) { horn(add(e, mul(v, .2f)), v, BACK, 1.7f, 0, .36f, .36f, 3, P_RAY); for (int i = 0; i < 4; i++) { const float a = PI / 2 * (float)i; const V3 w = add(mul(unit(side), cosf(a)), (V3){0, 0, sinf(a)}); horn(e, add(mul(v, .7f), w), v, 1.5f, 1.1f, .10f, .10f, 4, P_HORN); } }
    if (kind == 2) for (int s = -1; s <= 1; s += 2) horn(add(e, mul(v, .1f)), mul(side, (float)s), v, 2.5f, 2.2f, .09f, .28f, 7, SK_LIGHT2);
    if (kind == 2) ball(add(e, mul(v, 1.0f)), UP, .26f, 0, PI, 4, SK_LIGHT1, 0);
    if (kind == 3) flower(add(e, mul(v, .1f)), v, 1.25f, 8, SK_LIGHT1, SK_LIGHT2), flower(e, v, 1.0f, 5, P_BLADE, SK_LIGHT2);
    if (kind == 4) horn(sub(e, mul(v, .15f)), side, mul(v, -1), 4.4f, 1.25f, .07f, .42f, 9, SK_TRIM), ring(e, v, -.4f, .1f, .3f, .16f, SK_METAL);
}
static void bow(float s) {
    chest_();
    BOTH horn((V3){.1f, .6f, -1.75f}, vx(d, .85f, -.55f * (float)d + .15f, 0), (V3){.55f, 1, 0}, 3.7f * s, -.9f * (float)d, .13f, .20f, 7, P_HORN);
    disc((V3){-1.0f, -.9f, -1.5f}, unit((V3){-.25f, 1, -.05f}), .46f, .52f, 2.6f, P_STRIPE, SK_DARK);
    for (int i = 0; i < 4; i++) { const V3 a = {-1.75f + .18f * (float)(i & 1) - .12f, 1.6f + .12f * (float)i, -1.62f + .16f * (float)(i >> 1) - .1f}; horn(a, (V3){-.25f, 1, -.05f}, UP, 1.1f, 0, .05f, .05f, 2, SK_METAL), frond(add(a, (V3){-.05f, .35f, 0}), (V3){-.25f, 1, -.05f}, BACK, .9f, .2f, .1f, i & 1 ? SK_LIGHT1 : SK_ACCENT); }
}

/* ---- the belt, the arms, the legs */
static void leaf_skirt(int n, float l, int color, int buckle) {
    waistband(buckle, 0, 0);
    for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) {
        const float a = 2 * PI * ((float)i + .5f * (float)k) / (float)n, s = sinf(a), c = cosf(a);
        frond((V3){s * (1.92f - .06f * (float)k), 1.85f, c * (1.60f - .06f * (float)k)}, (V3){s * .42f, -1, c * .42f}, (V3){s, 0, c}, l * (k ? 1.25f : 1), .44f, -.25f, (i + k) & 1 ? color : P_BLADE);
    }
}
static void satchel(int d) { joint_(J_HIPS); block(vx(d, 1.75f, 1.15f, .35f), unit(vx(d, 1, 0, .2f)), .46f, .48f, .40f, SK_METAL, P_SCREEN); horn(vx(-d, 1.75f, 1.7f, .5f), vx(-d, .3f, -1, .2f), vx(-d, .2f, .3f, 1), 2.3f, 2.4f, .06f, .24f, 8, SK_TRIM); }     /* a pouch; at his other side the golden sickle */
static void vines(int color, int face, float claws, float leaves) {
    cuffs(color, face, claws, 0);
    BOTH {
        side_(J_CUFF, d);
        for (int i = 0; leaves > 0 && i < 4; i++) { const float a = .45f + .75f * (float)(i - 1); frond((V3){(float)-d * (.9f + .25f * (float)(i & 1)), .62f * cosf(a), .62f * sinf(a)}, vx(-d, 1, .55f * cosf(a), .55f * sinf(a)), (V3){0, cosf(a), sinf(a)}, .80f * leaves, .20f, .5f, i & 1 ? SK_ACCENT : P_BLADE); }
    }
}
static void barkshin(int color, int face, float leaves) {
    greaves(color, face, 0);
    BOTH {
        side_(J_SHIN, d);
        for (int i = -2; leaves > 0 && i <= 2; i++) { const float a = .62f * (float)i; frond((V3){sinf(a) * 1.0f, 2.1f, cosf(a) * 1.0f}, (V3){sinf(a) * .7f, 1, cosf(a) * .7f}, (V3){sinf(a), -.3f, cosf(a)}, .80f * leaves, .20f, .8f, i & 1 ? SK_ACCENT : P_BLADE); }
    }
}
static void tail_ends(int color, float claws, float grown) { vines(color, 0, claws, grown), barkshin(color, 0, grown); }

LOOK(u_goku, if (k < 5) wreath(8 + k, SK_ACCENT, k == 1 ? SK_LIGHT1 : 0); if (k) antlers(k == 5 ? 4.6f : 1.6f + .75f * (float)k, 1 + (k > 1) + (k > 3), P_HORN); if (!k) druid_cowl(SK_ACCENT), rags(1.6f, .7f, 5.6f, .8f, P_VENT); if (k == 1) mantle(1, 1.5f, SK_LIGHT1), rags(1.6f, .8f, 6.2f, .9f, P_VENT); if (k > 1) mantle(k > 3 ? 3 : 2, 1.5f, SK_ACCENT); if (k == 3) wisps(6, 3.6f, .20f);
     if (k > 1 && k < 5) tree(k - 1 + (k == 4), 3.4f + .7f * (float)k, 3, k == 4 ? SK_LIGHT1 : 0); if (k == 5) rags(1.7f, .8f, 6.4f, .9f, P_SCALE), puff(.9f, P_SCALE, SK_LIGHT1); if (k < 2) amulet(P_CORE); else barkmail(); stump(.95f, 0, k ? 0 : 1); leaf_skirt(8, k > 1 ? 1.7f : 1.25f, SK_ACCENT, P_CORE); tail_ends(P_STRIPE, k == 5 ? 1.6f : 0, k > 1 ? 1 : .8f);)
LOOK(u_ggt, s_bone = SKULL; if (k < 2) { ball((V3){0, 1.30f, -.1f}, UP, 1.42f, 0, 1.0f, 5, P_SCALE, 0); horn((V3){0, 2.65f, -.1f}, (V3){.1f, 1, 0}, BACK, .8f, .7f, .16f, .16f, 3, SK_METAL); frond((V3){0, 2.75f, -.1f}, (V3){1, .7f, 0}, DOWN, 1.2f, .34f, .8f, P_BLADE); } else wreath(10, SK_LIGHT1, SK_LIGHT2), antlers(3.4f, 2, P_HORN); if (k) tree(1 + k, 3.6f + .6f * (float)k, 3, k == 2 ? SK_LIGHT1 : 0); else druid_cowl(SK_ACCENT); if (k) mantle(k, 1.4f, SK_ACCENT); garland(SK_LIGHT1); stump(.9f, k ? 0 : 1, k ? 0 : -1); leaf_skirt(8, 1.2f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 0, .8f);)
LOOK(u_kid, cap(k ? 2.25f : 2.05f, SK_LIGHT1, k ? 9 : 7); if (k) wisps(8, 3.6f, .20f), stump(.95f, 3, 0), mantle(2, 1.4f, SK_ACCENT); else druid_cowl(SK_ACCENT), stump(.85f, 1, 1); amulet(P_STAR); satchel(1); leaf_skirt(8, k ? 1.5f : 1.1f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 0, .8f);)
LOOK(u_teen, wreath(9, SK_ACCENT, 0); willow(5 + 2 * k, 5.4f + .5f * (float)k); if (k) moon(1.6f + .4f * (float)k, SK_LIGHT2); if (k == 2) wisps(6, 3.8f, .20f), antlers(2.6f, 2, P_HORN); mantle(1 + (k > 0), 1.4f, SK_ACCENT); amulet(P_SCREEN); leaf_pad(.85f, 3, SK_ACCENT, 0); leaf_skirt(8, 1.4f, SK_ACCENT, P_SCREEN); tail_ends(P_HEX, 0, k ? .9f : 0);)
LOOK(u_gohan, owl(.9f + .08f * (float)k); plumes(.70f + .20f * (float)k, 1.1f, -.3f - .15f * (float)k, 4 + k); if (k == 1) mantle(1, 1.4f, P_SCALE); if (k == 2) stones(4, 4.0f, .8f), mantle(2, 1.4f, P_SCALE); if (k == 3) moon(2.4f, SK_LIGHT2), wisps(6, 4.0f, .20f), mantle(2, 1.5f, P_SCALE); if (!k) druid_cowl(SK_ACCENT), rags(1.6f, .7f, 5.4f, .8f, P_SCALE); amulet(P_SCREEN); leaf_pad(.9f, 3, P_SCALE, 0); leaf_skirt(8, 1.5f, P_SCALE, P_SCREEN); tail_ends(P_HEX, k > 1 ? 1.1f : 0, k ? .8f : 0);)
LOOK(u_saiya, druid_hood(P_PANEL, 0); antlers(3.4f, 2, P_HORN); s_bone = SKULL; for (int i = 0; i < 3; i++) frond((V3){0, 2.5f - .25f * (float)i, .35f - .7f * (float)i}, (V3){0, 1, -.7f}, BACK, 1.6f, .34f, .7f, P_BLADE); barkmail(); mantle(1, 1.5f, SK_ACCENT); stump(1, 0, 0); leaf_skirt(8, 1.8f, SK_ACCENT, P_SCREEN); tail_ends(P_PANEL, 0, 1);)
LOOK(u_goten, s_bone = SKULL; BOTH horn(vx(d, .72f, 1.75f, -.05f), vx(d, .25f, 1, 0), BACK, k ? 1.5f : 1.1f, .3f, .18f, .34f, 4, P_SCALE), frond(vx(d, .80f, 2.4f + .3f * (float)k, 0), vx(d, .3f, 1, -.1f), BACK, .9f, .16f, .4f, SK_ACCENT); wreath(8, SK_ACCENT, SK_LIGHT1); puff(k ? 1.35f : 1.0f, P_SCALE, SK_LIGHT1); if (k) mantle(2, 1.3f, SK_LIGHT1), wisps(5, 3.4f, .18f); else druid_cowl(SK_ACCENT); amulet(P_STAR); stump(.85f, 0, k ? 0 : 1); leaf_skirt(8, 1.1f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 0, k ? .9f : 0);)
LOOK(u_vegeta, if (k < 3) crown(7, 1.0f + .3f * (float)k, SK_METAL, P_HORN); else pelt(0, 1.1f, 0), antlers(3.6f, 2, P_HORN); high_collar(.9f, .95f, P_SCALE); if (!k) rags(1.8f, 1.0f, 7.8f, 1.1f, P_SCALE); if (k == 1) plumes(1.05f, 1.1f, -.6f, 6); if (k == 2) plumes(1.30f, 1.15f, -.8f, 8), roots(1, 5.0f); if (k == 3) rags(1.8f, 1.0f, 7.0f, 1.0f, P_SCALE), roots(2, 5.4f); amulet(P_CORE); leaf_pad(.95f, 4, P_SCALE, 0); chest_(); waistband(P_CORE, P_VENT, 2.4f); vines(P_PANEL, P_CORE, k == 3 ? 1.6f : 0, k ? .9f : 0); barkshin(P_PANEL, P_CORE, k > 1 ? 1 : 0);)
LOOK(u_vgt, if (k) pelt(0, 1.12f, 6.6f), antlers(2.8f, 1, P_HORN); else headband(SK_ACCENT, P_SCREEN, 2.6f), druid_cowl(SK_ACCENT), rags(1.6f, .7f, 5.4f, .8f, P_VENT); bow(k ? 1.15f : 1); bandolier(SK_METAL); leaf_pad(.9f, 3, SK_ACCENT, k ? 0 : 1); waistband(P_SCREEN, 0, 0); satchel(1); tail_ends(P_STRIPE, k ? 1.6f : 0, k ? .9f : 0);)
LOOK(u_trunks, wreath(8, SK_LIGHT2, SK_LIGHT1); staff(k ? 4 : 2, 6.0f + .5f * (float)k, 1); if (k) moon(1.5f + .5f * (float)k, SK_LIGHT2); if (k == 2) wisps(7, 3.9f, .2f), tree(2, 4.4f, 3, SK_LIGHT1); mantle(1 + (k > 0), 1.4f, SK_ACCENT); barkmail(); stump(.92f, 0, 0); leaf_skirt(8, 1.6f, SK_ACCENT, P_SCREEN); tail_ends(P_HEX, 0, k ? 1 : .7f);)
LOOK(u_ktr, pelt(3, k ? 1.12f : 1.0f, 0); puff(k ? 1.3f : 1.0f, P_SCALE, SK_LIGHT2); if (k) mantle(2, 1.3f, SK_ACCENT), wisps(6, 3.4f, .18f); else druid_cowl(SK_ACCENT); amulet(P_CORE); leaf_pad(.82f, 3, SK_ACCENT, k ? 0 : -1); leaf_skirt(8, 1.1f, SK_ACCENT, P_CORE); tail_ends(P_STRIPE, k ? 1.1f : 0, k ? .8f : 0);)
LOOK(u_krillin, s_bone = SKULL; for (int j = 0; j < 3; j++) for (int i = 0; i < 8; i++) { const float a = PI / 4 * ((float)i + .5f * (float)j), t = .30f + .42f * (float)j; frond((V3){sinf(a) * (.35f + .25f * (float)j), 2.02f - .16f * (float)j, -.1f + cosf(a) * (.35f + .25f * (float)j)}, (V3){sinf(a) * t, 1 - .22f * (float)j, cosf(a) * t}, (V3){-sinf(a), .2f, -cosf(a)}, k ? 1.65f : 1.25f, k ? .44f : .36f, .5f, j == 2 ? P_BLADE : j ? SK_LIGHT1 : SK_LIGHT2); } ball((V3){0, 2.15f, -.1f}, UP, .36f, 0, PI, 4, SK_TRIM, 0); ring((V3){0, 1.45f, -.02f}, UP, 0, .22f, 1.06f, .10f, SK_METAL); if (k) stones(5, 4.0f, .85f), wisps(6, 3.2f, .18f), mantle(2, 1.4f, SK_LIGHT1); else mantle(1, 1.3f, SK_LIGHT1); amulet(P_STAR); bloom_pad(.78f, 6, SK_LIGHT1, 0); leaf_skirt(8, k ? 1.6f : 1.2f, SK_LIGHT1, P_STAR); tail_ends(P_HEX, 0, k ? .9f : 0);)
LOOK(u_piccolo, antlers(2.8f + .9f * (float)k, 2 + (k > 0), P_HORN); wreath(9, SK_ACCENT, k ? SK_LIGHT1 : 0); if (!k) rags(1.8f, 1.1f, 7.6f, 1.0f, P_VENT), staff(0, 6.4f, 1); if (k) barkmail(), tree(1 + k, 4.8f + .7f * (float)k, 3 + k, k == 2 ? SK_LIGHT1 : 0); if (k == 2) roots(2, 5.6f), wisps(8, 4.4f, .22f); mantle(2 + (k > 1), 1.6f, SK_ACCENT); if (!k) amulet(P_SCREEN); stump(1, k ? 2 : 0, 0); waistband(P_SCREEN, P_VENT, 3.0f); tail_ends(P_PANEL, k == 2 ? 1.4f : 0, 1);)
LOOK(u_tien, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .26f, 1.09f, .11f, P_STRIPE); disc((V3){0, 1.62f, 1.10f}, unit((V3){0, .15f, 1}), .36f, .29f, .3f, SK_TRIM, P_CORE); BOTH frond(vx(d, .35f, 1.62f, 1.18f), vx(d, 1, .45f, -.1f), UP, 1.4f, .30f, .4f, P_BLADE); stones(6, 3.9f, 1.05f); rags(1.7f, .8f, 6.6f, .9f, P_VENT); mantle(1, 1.5f, SK_ACCENT); amulet(P_BOLT); pads(2, 1, P_BOLT, 0); waistband(P_BOLT, P_VENT, 3.0f); tail_ends(P_HEX, 0, 0);)
LOOK(u_yam, pelt(0, 1.12f, 6.2f); puff(.95f, P_SCALE, SK_TRIM); bandolier(SK_METAL); amulet(P_SCREEN); leaf_pad(.95f, 3, P_SCALE, 0); waistband(P_SCREEN, P_VENT, 1.9f); satchel(-1); tail_ends(P_STRIPE, 1.7f, .8f);)
LOOK(u_hercule, pelt(1, k ? 1.42f : 1.32f, 8.2f); s_bone = SKULL; shell((V3){0, 0, -.1f}, 1.45f, 2 * PI - 1.45f, -.75f, 1.35f, 1.25f, 1.35f, 1.72f, 1.60f, P_SCALE, SK_TRIM); if (k) antlers(4.2f, 2, P_HORN), tree(3, 5.0f, 4, SK_LIGHT1), wisps(6, 4.4f, .22f); garland(SK_LIGHT1); stump(1.1f, k ? 0 : 2, 0); leaf_skirt(9, 1.6f, SK_ACCENT, 0); joint_(J_HIPS); disc((V3){0, 1.9f, 1.55f}, AHEAD, .98f, .86f, .34f, SK_TRIM, P_STAR); BOTH disc(vx(d, 1.15f, 1.9f, 1.18f), unit(vx(d, .6f, 0, 1)), .42f, .34f, .28f, SK_TRIM, P_CORE); tail_ends(P_STRIPE, 1.3f, 1);)
LOOK(u_videl, wreath(8, SK_LIGHT1, SK_LIGHT2); feelers(1.7f); moth(.88f, P_RAY, P_RAY); garland(SK_LIGHT1); leaf_pad(.8f, 3, SK_ACCENT, 0); leaf_skirt(8, 1.5f, SK_LIGHT1, P_STAR); tail_ends(P_STRIPE, 0, .8f);)
LOOK(u_sa2, druid_hood(P_SCALE, 0); feelers(1.6f + .5f * (float)k); s_bone = SKULL; BOTH ball(vx(d, .95f, 1.85f, .55f), unit(vx(d, .6f, .5f, .6f)), .52f, 0, 1.6f, 4, SK_LIGHT1, 0); wasp(.85f + .2f * (float)k); if (k) wisps(6, 3.8f, .18f); barkmail(); leaf_pad(.85f, 3, SK_ACCENT, 0); leaf_skirt(8, 1.5f, SK_ACCENT, P_CORE); tail_ends(P_PANEL, 0, k ? .9f : 0);)
LOOK(u_pan, feelers(1.4f); wreath(8, SK_ACCENT, SK_LIGHT2); elytra(.95f, SK_LIGHT1); garland(SK_LIGHT2); leaf_pad(.78f, 3, SK_ACCENT, 0); leaf_skirt(8, 1.1f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 0, .8f);)
LOOK(u_raditz, pelt(2, 1.18f, 0); spine(4, 1.6f, P_HORN); rags(1.8f, .9f, 5.0f, .8f, P_SCALE); barkmail(); stump(1.02f, 0, 0); thorns(J_KNEE, 5, 1.4f); waistband(P_SCREEN, P_VENT, 2.4f); tail_ends(P_PANEL, 1.6f, .9f);)
LOOK(u_nappa, s_bone = SKULL; ball((V3){0, 1.05f, -.15f}, UP, 1.36f, 0, 1.05f, 4, SK_ACCENT, 0); shroom((V3){.35f, 2.2f, .1f}, (V3){.2f, 1, .1f}, 1.3f, SK_LIGHT1); shroom((V3){-.5f, 2.1f, -.2f}, (V3){-.3f, 1, 0}, .9f, SK_LIGHT1); shroom((V3){-.1f, 2.1f, -.75f}, (V3){0, 1, -.4f}, .75f, SK_LIGHT1); beard(1.6f); barkmail(); stump(1.12f, 3, 0); tree(2, 4.4f, 3, 0); waistband(P_CORE, P_VENT, 2.2f); tail_ends(P_PANEL, 0, 1);)
LOOK(u_ginyu, crown(5, 1.0f, SK_TRIM, P_HORN); antlers(5.0f, 3, P_HORN); high_collar(.9f, 1.0f, SK_ACCENT); rags(1.8f, 1.2f, 8.2f, 1.2f, P_VENT); staff(1, 6.8f, 1); mantle(2, 1.6f, SK_LIGHT1); amulet(P_STAR); stump(1.05f, 0, 0); waistband(P_STAR, P_VENT, 2.4f); tail_ends(P_HEX, 0, 1);)
LOOK(u_recoome, temples(1, 4.2f, .34f, P_HORN); s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .34f, 1.28f, .2f, P_STRIPE); rags(1.7f, .9f, 5.6f, .9f, P_SCALE); mantle(1, 1.5f, P_SCALE); stump(.92f, 0, 0); chest_(); disc((V3){0, .2f, 1.62f}, AHEAD, .85f, .74f, .34f, SK_TRIM, P_SCREEN); waistband(P_SCREEN, P_VENT, 2.2f); tail_ends(P_PANEL, 0, 1);)
LOOK(u_frieza, if (k == 0) { s_bone = SKULL; wreath(8, SK_LIGHT1, 0); joint_(J_HIPS); flower((V3){0, 1.35f, 0}, UP, 2.7f, 9, SK_LIGHT1, SK_LIGHT2); flower((V3){0, 1.15f, 0}, UP, 3.0f, 8, P_BLADE, SK_LIGHT2); } if (k == 1) crown(5, 1.2f, SK_METAL, P_HORN), trap(.95f, 1); if (k == 2) roots(3, 5.8f), spine(4, 2.0f, P_HORN); if (k > 2) wreath(10, SK_LIGHT1, SK_LIGHT2), antlers(1.6f + .8f * (float)(k - 2), k - 2, P_HORN); if (k > 2) tree(k - 1, 3.8f + .5f * (float)(k - 2), k == 5 ? 4 : 3, SK_LIGHT1); if (k == 4) wisps(7, 4.0f, .2f); if (k == 5) stones(5, 4.6f, .9f);
     mantle(1 + (k > 3), 1.4f, SK_LIGHT1); amulet(P_STAR); if (k > 2) bloom_pad(.82f, 6, SK_LIGHT1, 0); else leaf_pad(.9f, 3, SK_ACCENT, 0); waistband(P_STAR, P_VENT, 2.0f); tail_ends(P_HEX, k == 2 || k == 5 ? 1.4f : 0, k ? .9f : 0);)
LOOK(u_a16, wreath(9, SK_ACCENT, SK_LIGHT1); tree(3, 5.0f, 5, 0); chest_(); BOTH { const V3 o = vx(d, 2.55f, 2.75f, -.9f); ball(o, UP, .40f, 0, PI, 5, d > 0 ? SK_LIGHT1 : SK_ACCENT, 0), ball(add(o, (V3){0, .42f, .22f}), UP, .27f, 0, PI, 4, d > 0 ? SK_LIGHT1 : SK_ACCENT, 0), horn(add(o, (V3){0, .42f, .44f}), AHEAD, DOWN, .3f, 0, .08f, .08f, 2, SK_TRIM), frond(add(o, (V3){0, .05f, -.25f}), (V3){0, .3f, -1}, UP, .9f, .18f, .3f, SK_MAIN), disc(sub(o, (V3){0, .55f, 0}), UP, .35f, .62f, .32f, P_STRIPE, SK_DARK); } barkmail(); stump(.88f, 2, 0); leaf_skirt(9, 1.6f, SK_ACCENT, P_STAR); tail_ends(P_PANEL, 0, 1);)
LOOK(u_a17, druid_cowl(P_VENT); rags(1.6f, .7f, 6.0f, .8f, P_VENT); bow(1.08f); s_bone = SKULL; ring((V3){0, 1.38f, -.02f}, UP, 0, .16f, 1.22f, .12f, SK_METAL); for (int i = 0; i < 3; i++) frond((V3){1.05f, 1.45f, -.35f - .15f * (float)i}, (V3){.5f, 1, -.5f - .3f * (float)i}, BACK, 1.8f - .3f * (float)i, .22f, .4f, i & 1 ? SK_LIGHT1 : P_SCALE); bandolier(SK_METAL); leaf_pad(.88f, 3, P_SCALE, 1); waistband(P_SCREEN, 0, 0); satchel(1); tail_ends(P_STRIPE, 0, .8f);)
LOOK(u_a18, wreath(10, SK_LIGHT2, SK_LIGHT1); moon(2.3f, SK_LIGHT2); wisps(5, 3.8f, .18f); mantle(1, 1.3f, SK_LIGHT2); amulet(P_SCREEN); bloom_pad(.75f, 6, SK_LIGHT2, 0); waistband(P_SCREEN, P_VENT, 3.0f); tail_ends(P_HEX, 0, .7f);)
LOOK(u_gero, cap(2.10f, SK_ACCENT, 8); beard(2.8f); rags(1.7f, .7f, 7.0f, .9f, P_VENT); staff(0, 6.6f, 1); stump(.95f, 3, 0); chest_(); BOTH for (int i = 0; i < 2; i++) shroom(vx(d, .55f + .5f * (float)i, .9f - .7f * (float)i, -1.35f), vx(d, .5f, 1, -.8f), 1.2f - .2f * (float)i, i ? SK_ACCENT : SK_LIGHT1); amulet(P_CORE); waistband(P_CORE, P_VENT, 2.8f); satchel(1); tail_ends(P_STRIPE, 1.0f, 0);)
LOOK(u_cell, s_bone = SKULL; BOTH horn(vx(d, .55f, 1.7f, .75f), vx(d, .75f, .8f, .8f), vx(-d, .8f, .5f, .5f), 2.0f + .45f * (float)k, 1.6f, .16f, .24f, 7, P_HORN); elytra(.95f + .04f * (float)k, P_BLADE); if (k == 1) trap(.9f, 1); if (k > 1) wasp(.85f + .12f * (float)k); if (k == 3) tree(2, 5.0f, 3, SK_LIGHT1), wisps(6, 4.2f, .2f); mantle(1 + (k == 3), 1.3f, SK_ACCENT); amulet(P_CORE); leaf_pad(.92f, 3, SK_ACCENT, 0); waistband(P_CORE, P_VENT, 1.7f); tail_ends(P_PANEL, k > 1 ? 1.4f : 0, k ? .9f : 0);)
LOOK(u_buu, s_bone = SKULL; BOTH for (int i = 0; i < 3; i++) { const float a = .52f + 1.05f * (float)i; s_shape.x = .72f; ball((V3){(float)d * sinf(a) * .62f, 1.55f, -.05f + cosf(a) * .62f}, UP, .98f, .35f, 1.75f, 4, SK_LIGHT1, 0); s_shape.x = 1; } horn((V3){0, 2.25f, -.05f}, (V3){.15f, 1, 0}, (V3){1, .2f, 0}, 1.4f, 1.3f, .24f, .24f, 5, P_HORN); BOTH frond((V3){0, 2.45f, -.05f}, vx(d, 1, .35f, .3f), DOWN, 1.8f, .5f, .8f, P_BLADE);
     mantle(2, 1.5f, SK_ACCENT); BOTH { side_(J_SHOULDER_HALF, d); const V3 o = vx(d, .35f, .42f, 0); for (int i = 0; i < 6; i++) { const float a = PI / 3 * (float)i; ball(add(o, (V3){sinf(a) * .30f, .22f, cosf(a) * .30f}), UP, .60f, 0, 2.2f, 4, SK_LIGHT1, 0); } horn(add(o, (V3){0, .72f, 0}), vx(d, .2f, 1, 0), BACK, .6f, 1, .12f, .12f, 3, P_HORN); } leaf_skirt(9, 1.4f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 0, .9f);)
LOOK(u_sbuu, sprout(7, 2.0f, SK_LIGHT1); trap(.80f, 2); barkmail(); mantle(1, 1.5f, SK_ACCENT); leaf_pad(1, 4, SK_ACCENT, 0); waistband(P_STAR, P_VENT, 2.4f); tail_ends(P_STRIPE, 1.3f, 1);)
LOOK(u_kbuu, sprout(6, 1.8f, SK_ACCENT); roots(3, 4.6f); thorns(J_SHOULDER_HALF, 6, 1.7f); garland(SK_LIGHT1); leaf_skirt(8, 1.3f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 1.6f, .9f);)
LOOK(u_dabura, temples(2, k ? 5.0f : 4.0f, .32f, P_HORN); if (k) antlers(5.2f, 3, P_HORN), plumes(1.35f, 1.1f, -.8f, 8), roots(2, 5.6f); else staff(4, 7.0f, 1); mantle(2, 1.6f, P_SCALE); amulet(P_CORE); stump(1, 0, 0); waistband(P_CORE, P_VENT, 3.0f); tail_ends(P_PANEL, k ? 1.7f : 0, 1);)
LOOK(u_cooler, antlers(2.4f + 1.1f * (float)k, 1 + k, P_RAY); wreath(9, SK_LIGHT2, SK_LIGHT1); if (!k) rags(1.7f, .9f, 6.8f, 1.0f, P_VENT); if (k) tree(1 + k, 4.4f + .7f * (float)k, 3, k == 2 ? SK_LIGHT2 : 0); if (k == 2) stones(5, 4.6f, 1.0f), wisps(6, 4.0f, .2f); barkmail(); mantle(1 + (k > 0), 1.5f, SK_LIGHT2); stump(1, 0, 0); waistband(P_BOLT, P_VENT, 2.0f); tail_ends(P_PANEL, k ? 1.4f : 0, .8f + .1f * (float)k);)
LOOK(u_bardock, headband(SK_LIGHT1, P_SCREEN, 3.8f); s_bone = SKULL; for (int i = 0; i < 4; i++) frond((V3){-1.0f, 1.5f, -.1f - .25f * (float)i}, (V3){-.45f, 1, -.3f - .3f * (float)i}, BACK, 2.0f - .25f * (float)i, .24f, .4f, i & 1 ? SK_LIGHT1 : P_SCALE); plumes(.92f, .5f, -.9f, 6); chest_(); for (int i = 0; i < 3; i++) block((V3){0, 2.1f - 1.25f * (float)i, -1.45f}, BACK, .70f - .06f * (float)i, .58f, .55f, SK_METAL, i == 1 ? P_SCREEN : i ? P_BOLT : P_CORE); BOTH horn(vx(d, .6f, 2.2f, -1.7f), vx(d, 1, .35f, 0), UP, 1.6f, .4f, .1f, .36f, 4, P_SCALE); bandolier(SK_METAL); leaf_pad(.95f, 3, P_SCALE, -1); stump(.95f, 0, 1); waistband(P_SCREEN, P_VENT, 2.0f); tail_ends(P_STRIPE, 0, .9f);)
LOOK(u_broly, antlers(k ? 5.4f : 3.6f, k ? 3 : 2, P_HORN); wreath(9, SK_ACCENT, 0); stump(k ? 1.2f : 1.05f, k ? 0 : 3, 0); tree(k ? 4 : 2, k ? 6.0f : 4.6f, k ? 5 : 3, 0); if (k) roots(2, 6.0f), wisps(7, 4.8f, .24f), barkmail(); else amulet(P_CORE); mantle(k ? 2 : 1, 1.7f, SK_ACCENT); waistband(P_CORE, P_VENT, 2.0f); vines(P_PANEL, 0, k ? 1.6f : 0, 1.1f); barkshin(P_PANEL, P_CORE, 1.1f);)
LOOK(u_syn, temples(3, 3.0f + .8f * (float)k, .26f, P_HORN); if (k) antlers(4.4f, 2, P_HORN); chest_(); for (int i = 0; i < 7; i++) { const float a = -.5f + (PI + 1.0f) * (float)i / 6; const V3 o = {cosf(a) * 3.7f, 1 + sinf(a) * 3.2f, -2.0f}; if (!i) arch((V3){0, 1, -2.0f}, 3.7f, 3.2f, -.5f, PI + .5f, P_HORN); ball(o, UP, .44f, 0, PI, 5, SK_LIGHT1, 0), frond(add(o, (V3){0, .35f, 0}), (V3){cosf(a), .8f, .3f}, DOWN, 1.1f, .30f, .9f, P_BLADE), frond(add(o, (V3){0, .35f, 0}), (V3){-cosf(a) - .3f, .8f, .2f}, DOWN, .9f, .26f, .9f, SK_ACCENT); s_wave = 0; } if (k) roots(3, 6.2f), tree(2, 5.4f, 3, SK_LIGHT1); barkmail(); stump(1.02f, 0, 0); waistband(P_CORE, P_VENT, 2.2f); tail_ends(P_PANEL, 1.4f, k ? 1 : .8f);)
LOOK(u_saiba, sprout(6, 1.5f, SK_ACCENT); s_bone = SKULL; flower((V3){0, 2.35f, -.05f}, (V3){0, .75f, 1}, 1.10f, 10, SK_LIGHT1, SK_DARK); disc((V3){0, 1.85f, -.05f}, UP, .12f, .10f, .8f, SK_ACCENT, SK_ACCENT); mantle(1, 1.4f, SK_ACCENT); leaf_pad(.85f, 3, SK_ACCENT, 0); chest_(); shroom((V3){.5f, .8f, -1.1f}, (V3){.3f, 1, -.8f}, 1.1f, SK_LIGHT1); leaf_skirt(8, 1.0f, SK_ACCENT, P_STAR); tail_ends(P_STRIPE, 1.2f, .8f);)
LOOK(u_baby, crown(7, 1.3f, SK_TRIM, P_HORN); wreath(9, SK_ACCENT, SK_LIGHT2); high_collar(.9f, 1.0f, P_VENT); rags(1.8f, 1.1f, 7.8f, 1.1f, P_VENT); roots(2, 5.2f); barkmail(); bloom_pad(.95f, 7, SK_LIGHT1, 0); waistband(P_STAR, P_VENT, 2.4f); tail_ends(P_HEX, 0, 1);)
LOOK(u_s17, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .34f, 1.28f, .2f, P_PANEL); disc((V3){0, 1.52f, 1.22f}, AHEAD, .32f, .26f, .22f, SK_TRIM, P_CORE); chest_(); BOTH for (int i = 0; i < 2; i++) block(vx(d, .95f + .75f * (float)i, 1.3f - .8f * (float)i, -1.3f), unit(vx(d, .35f, .5f, -1)), .55f, 1.25f - .25f * (float)i, .55f, SK_MAIN, P_BOLT); stones(4, 4.8f, 1.15f); barkmail(); pads(2, 1.15f, P_BOLT, 0); BOTH { side_(J_SHOULDER_HALF, d); frond(vx(d, .4f, 1.5f, .5f), vx(d, .9f, .5f, .4f), DOWN, 1.4f, .4f, .9f, P_BLADE), frond(vx(d, .4f, 1.5f, -.5f), vx(d, .7f, .5f, -.6f), DOWN, 1.4f, .4f, .9f, SK_ACCENT); } waistband(P_BOLT, P_VENT, 1.8f); vines(P_PANEL, P_BOLT, 0, 1); barkshin(P_PANEL, P_BOLT, 1);)
LOOK(u_janemba, temples(1, 3.8f, .30f, P_HORN); antlers(4.4f, 3, P_HORN); tree(4, 5.6f, 1, 0); barkmail(); spine(4, 2.0f, P_HORN); stump(1.08f, 2, 0); wisps(6, 4.6f, .24f); waistband(P_CORE, P_VENT, 2.8f); tail_ends(P_PANEL, 1.6f, .9f);)
LOOK(u_pikkon, s_bone = SKULL; ring((V3){0, 1.36f, 0}, UP, 0, .24f, 1.26f, .16f, P_STRIPE); flower((V3){0, 1.66f, 1.12f}, (V3){0, .25f, 1}, .85f, 6, SK_LIGHT1, SK_LIGHT2); chest_(); halo((V3){0, 1.4f, -2.1f}, AHEAD, 2.7f, 0, P_HORN); s_wave = FLOAT; for (int i = 0; i < 6; i++) { const float a = PI / 3 * (float)i; frond((V3){sinf(a) * 2.8f, 1.4f + cosf(a) * 2.8f, -2.1f}, (V3){sinf(a), cosf(a), 0}, BACK, 1.3f, .4f, .4f, i & 1 ? SK_LIGHT1 : P_BLADE); } s_wave = 0; rags(1.7f, .9f, 6.8f, .9f, P_VENT); mantle(2, 1.5f, SK_ACCENT); amulet(P_STAR); leaf_pad(.95f, 3, SK_ACCENT, 0); waistband(P_STAR, P_VENT, 3.0f); tail_ends(P_HEX, 0, .8f);)
static void (*const k_druid_make[DEMONS])(int) = {u_goku, u_ggt, u_kid, u_teen, u_gohan, u_saiya, u_goten, u_vegeta, u_vgt, u_trunks, u_ktr, u_krillin, u_piccolo, u_tien, u_yam, u_hercule, u_videl, u_sa2, u_pan, u_raditz, u_nappa, u_ginyu, u_recoome, u_frieza, u_a16, u_a17, u_a18, u_gero, u_cell, u_buu, u_sbuu, u_kbuu, u_dabura, u_cooler, u_bardock, u_broly, u_syn, u_saiba, u_baby, u_s17, u_janemba, u_pikkon};
