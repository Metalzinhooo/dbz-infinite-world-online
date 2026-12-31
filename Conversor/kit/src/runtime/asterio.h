/* The Minotaur let loose (High Tension, his second form; olimpo.h includes it): Asterios, the name he had before the Labyrinth. He has
   broken his chains and half of his mask; the hide is burnt black and what is under it runs in its cracks; his mane is
   fire, his horns are twice what they were and still hot at their points, and the Labyrinth is branded on his chest. */
/* a horn whose point is hot: hot, from which of its n parts on */
static void ast_horn(V3 o, V3 d, V3 to, float h, float t, float r, int n, float hot, int color) {
    d = unit(d), to = unit(sub(to, mul(d, dot(to, d))));
    const int was = s_seg;
    s_seg = 9;
    V3 c = o;
    for (int k = 0; k < n; k++) {
        const float q = (float)k / (float)n, z = (float)(k + 1) / (float)n, a = t * z, r0 = r * powf(1 - q, .75f), r1 = k + 1 == n ? 0 : r * powf(1 - z, .75f), step = h / (float)n;
        const V3 v = add(mul(d, cosf(a)), mul(to, sinf(a)));
        const int c_ = q < hot ? color : q < hot + (1 - hot) * .45f ? SK_SILVER : SK_GLOW;
        band(c, v, (float[]){-.06f, r0 * (k & 1 && q < hot ? 1.07f : 1)}, (float[]){step, r1}, (float[]){0, 1}, (float[]){0, 1}, c_);
        c = add(c, mul(v, step));
    }
    s_seg = was;
}
/* a crack in his hide: a ribbon laid on the surface it is in (garment.h's), and bent with it. From b0 to b1 along that, about a0
   round it, wide at its root, broken as cracks are */
static struct { Surface f; float a0, b0, b1, wide, seed, lift, out, amp; } s_ast;
static float ast_way(float t) {
    const float a = t * 2.6f + s_ast.seed, b = t * 7.3f + s_ast.seed * 2.3f;
    return s_ast.amp * ((fabsf(2 * fr1(a) - 1) * 2 - 1) * (.6f + .4f * sinf(t * 7 + s_ast.seed)) + .45f * (fabsf(2 * fr1(b) - 1) * 2 - 1));
}
static Spot ast_on(float t, float side) {
    const float e = .004f, b = s_ast.b0 + (s_ast.b1 - s_ast.b0) * t, a = s_ast.a0 + ast_way(t) + side * s_ast.wide * (.25f + .75f * powf(fmaxf(0, 1 - t), .7f)) * smooth(1.02f, .80f, t);
    Spot s = s_ast.f(a, b);
    const V3 n = unit(cross(sub(s_ast.f(a + e, b).p, s_ast.f(a - e, b).p), sub(s_ast.f(a, b + e).p, s_ast.f(a, b - e).p)));
    s.p = add(s.p, mul(n, s_ast.out * s_ast.lift * (1 - .75f * fabsf(side) * 2)));
    return s;
}
static Spot ast_ribbon(float a, float b) { return ast_on(a, b - .5f); }
static void ast_crack(Surface f, float a0, float b0, float b1, float wide, float seed, float out, Hang hang) {
    s_ast.f = f, s_ast.a0 = a0, s_ast.b0 = b0, s_ast.b1 = b1, s_ast.seed = seed, s_ast.out = out;
    s_ast.amp = hang == body_hang ? .022f : .042f;
    const float turn = b1 > b0 ? -out : out;
    s_ast.wide = wide * 2.1f, s_ast.lift = .07f, sheets(ast_ribbon, 1, 2, SK_SILVER, turn, hang);
    s_ast.wide = wide, s_ast.lift = .12f, sheets(ast_ribbon, 1, 2, SK_GLOW, turn, hang);
}
static void ast_head(void) {
    BOTH {
        const float eye = d > 0 ? .15f : .21f;               /* (the bare side burns the more) */
        ball(vx(d, .62f, 1.06f, 1.28f), unit(vx(d, .3f, 0, 1)), .27f, 0, PI, 5, SK_DARK, 0);
        ball(vx(d, .62f, 1.06f, 1.47f), unit(vx(d, .3f, 0, 1)), eye, 0, PI, 5, SK_GLOW, 0);
        horn(vx(d, .70f, 1.12f, 1.46f), unit(vx(d, .75f, .62f, -.05f)), BACK, d > 0 ? .8f : 1.5f, .9f, .10f, .15f, 6, SK_SILVER);
        horn(vx(d, .66f, 1.10f, 1.50f), unit(vx(d, .75f, .62f, -.05f)), BACK, d > 0 ? .5f : .95f, .9f, .07f, .10f, 5, SK_GLOW);
        ast_horn(vx(d, 1.00f, 1.60f, -.05f), unit(vx(d, 1, .10f, .16f)), unit(vx(d, -.42f, 1, .34f)), 6.6f, 2.0f, .70f, 16, .60f, SK_LIGHT2);
        ring(vx(d, 1.45f, 1.66f, .02f), unit(vx(d, 1, .16f, .16f)), -.20f, .20f, .68f, .12f, SK_METAL);
        ast_horn(vx(d, 1.10f, 1.02f, -.10f), unit(vx(d, 1, -.35f, .20f)), unit(vx(d, 0, .55f, 1)), 2.3f, 1.7f, .30f, 9, .62f, SK_DARK);       /* a second, short pair under them */
    }
    /* what is left of the mask: his left half, its edge torn */
    s_shape.x = .66f, s_shape.y = .52f;
    disc((V3){.56f, 1.46f, .82f}, unit((V3){.16f, .14f, 1}), 1.0f, .84f, .56f, SK_METAL, SK_METAL);
    s_shape.x = s_shape.y = 1;
    horn((V3){.10f, 1.55f, 1.34f}, unit((V3){.06f, -.55f, 1}), DOWN, 1.05f, .5f, .22f, .12f, 5, SK_METAL);
    for (int i = 0; i < 4; i++) horn((V3){.06f, 1.86f - .26f * (float)i, 1.10f + .08f * (float)i}, unit((V3){-1, .5f - .4f * (float)i, .25f}), DOWN, .46f + .16f * (float)(i & 1), .1f, .12f, .05f, 3, SK_METAL);
    { static const V3 k[5] = {{-.16f, 2.02f, .86f}, {-.40f, 1.74f, 1.18f}, {-.26f, 1.42f, 1.44f}, {-.52f, .72f, 1.62f}, {-.34f, .36f, 1.98f}};
      for (int i = 0; i < 4; i++) rod(k[i], k[i + 1], .050f - .007f * (float)i, SK_GLOW); }
    for (int i = 0; i < 9; i++) {                            /* the mane: black where it hangs, */
        const float a = -1.75f + .4375f * (float)i, x = sinf(a), z = -cosf(a);
        horn((V3){x * 1.26f, .80f, z * 1.26f - .20f}, unit((V3){x * .55f, -1, z * .6f}), BACK, 2.2f + .7f * (float)(i & 1), .4f, .38f, .26f, 5, SK_DARK);
    }
    for (int i = 0; i < 15; i++) {                           /* and fire over it, laid back by its own wind */
        const float a = -1.9f + .2714f * (float)i, x = sinf(a), z = -cosf(a), big = 1 + .35f * (float)(i % 3 == 1) + .35f * (1 - fabsf(a) / 1.9f);
        const V3 o = {x * 1.12f, 1.20f, z * 1.12f - .25f}, v = unit((V3){x * .75f, .42f, z * .85f - .25f});
        horn(o, v, UP, 2.0f * big, 1.05f, .40f, .24f, 7, i & 1 ? SK_ACCENT : SK_SILVER);
        if (i & 1) horn(add(o, mul(v, .25f)), v, UP, 1.35f * big, 1.05f, .24f, .15f, 6, SK_GLOW);
    }
    for (int i = 0; i < 6; i++) {
        const V3 o = {0, 2.20f - .055f * (float)(i * i), .42f - .40f * (float)i}, v = unit((V3){.16f * (float)(i & 1 ? 1 : -1), 1, -.50f - .14f * (float)i});
        horn(o, v, BACK, 2.15f - .10f * (float)i, .55f, .20f, .40f, 7, i & 1 ? SK_ACCENT : SK_SILVER);
        horn(o, v, BACK, 1.35f - .08f * (float)i, .55f, .12f, .24f, 6, SK_GLOW);
    }
}
/* the Labyrinth, burnt into his chest: the key about it, its heart open */
static void ast_brand(void) {
    enum { CELLS = 8 };
    static const float at[7][2] = {{0, 0}, {0, 1}, {.74f, 1}, {.74f, .42f}, {.37f, .42f}, {.37f, 0}, {1, 0}};
    const V3 o = {0, .62f, 1.98f};
    chest_();
    disc(add(o, mul(AHEAD, -.30f)), AHEAD, 1.02f, .94f, .40f, SK_DARK, SK_DARK);
#define BRAND(i_, j_, up_) add(o, (V3){(.50f + .32f * at[j_][1]) * sinf(2 * PI * ((float)(i_) + at[j_][0]) / CELLS), (.50f + .32f * at[j_][1]) * cosf(2 * PI * ((float)(i_) + at[j_][0]) / CELLS), up_})
    for (int i = 0; i < CELLS; i++) for (int j = 0; j < 6; j++) rod(BRAND(i, j, .09f), BRAND(i, j + 1, .09f), .05f, SK_GLOW);
#undef BRAND
    ring(add(o, mul(AHEAD, .05f)), AHEAD, -.05f, .05f, .34f, .06f, SK_SILVER), ball(add(o, mul(AHEAD, .06f)), AHEAD, .13f, 0, PI / 2, 4, SK_GLOW, 0);
}
static void ast_body(void) {
    Cuff c[12];
    for (int i = 0; i < 12; i++) { const float k = 1 - (1 - s_slim) * smooth(1.6f, 3.4f, k_warm[i].out); c[i] = k_warm[i], c[i].up *= k, c[i].down *= k, c[i].wide *= k; }      /* (natal.h's sleeve, his arm) */
    BOTH {
        s_arm.c = c, s_arm.n = 12, s_arm.way = (float)d;
        ast_crack(sleeve_at, .12f, .62f, .18f, .042f, 1.3f, (float)d, sleeve_hang);
        ast_crack(sleeve_at, .40f, .60f, .28f, .034f, 2.9f, (float)d, sleeve_hang);
        ast_crack(sleeve_at, .84f, .62f, .22f, .042f, 4.1f, (float)d, sleeve_hang);
        s_way = (float)d;
        ast_crack(n_leg, .07f, .50f, .74f, .034f, 1.9f, (float)-d, jeans_hang);
        ast_crack(n_leg, .24f, .47f, .76f, .038f, 3.7f, (float)-d, jeans_hang);
        ast_crack(n_leg, .44f, .50f, .74f, .034f, .7f, (float)-d, jeans_hang);
        ast_crack(shirt_body, .5f + .16f * (float)d, .30f, .74f, .013f, 2.2f + (float)d, 1, body_hang);      /* his flanks */
        ast_crack(shirt_body, .5f + .39f * (float)d, .28f, .86f, .015f, 5.1f + (float)d, 1, body_hang);      /* and his back */
    }
    ast_crack(shirt_body, .5f + .47f, .72f, .30f, .013f, 3.3f, 1, body_hang);
    BOTH {                                                   /* the irons are hot at their edges, a torn chain on each wrist */
        hug_ring(H_CUFF, d, .20f, .10f, .25f, SK_GLOW), hug_ring(H_CUFF, d, 1.42f, .10f, .25f, SK_GLOW);
        mino_greave(d, 1);
        hug_bone(H_CUFF, d);
        const V3 a = hug_at(H_CUFF, d, 1.50f, 3.0f, .20f), out = hug_out(H_CUFF, d, 1.50f, 3.0f);
        chain(a, add(a, add(mul(out, 2.3f), vx(d, .8f, 0, 0))), .12f, 8, .23f);
    }
    chest_();                                                /* his breast torn open from the brand on */
    BOTH {
        static const V3 k[3][5] = {{{.98f, .72f, 1.92f}, {1.22f, .84f, 1.90f}, {1.40f, 1.10f, 1.74f}, {1.66f, 1.22f, 1.56f}, {1.80f, 1.55f, 1.22f}},
                                   {{.55f, -.24f, 1.86f}, {.66f, -.56f, 1.66f}, {.56f, -.86f, 1.56f}, {.74f, -1.20f, 1.46f}, {.66f, -1.55f, 1.42f}},
                                   {{.92f, .30f, 1.90f}, {1.18f, .08f, 1.78f}, {1.30f, -.24f, 1.60f}, {1.52f, -.42f, 1.42f}, {1.60f, -.80f, 1.24f}}};
        for (int j = 0; j < 3; j++) for (int i = 0; i < 4; i++) {
            const V3 a = vx(d, k[j][i].x, k[j][i].y, k[j][i].z), b = vx(d, k[j][i + 1].x, k[j][i + 1].y, k[j][i + 1].z);
            rod(sub(a, (V3){0, 0, .07f}), sub(b, (V3){0, 0, .07f}), .10f - .015f * (float)i, SK_SILVER), rod(a, b, .055f - .008f * (float)i, SK_GLOW);
        }
    }
    side_(J_SHOULDER_HALF, -1);                              /* on the shoulder with no iron: his own bone, broken through */
    for (int i = 0; i < 4; i++) {
        const V3 o = vx(-1, .15f + .32f * (float)i, .72f - .10f * (float)i, i & 1 ? -.36f : .30f), v = unit(vx(-1, .10f + .34f * (float)i, 1, i & 1 ? -.45f : .25f));
        ring(add(o, mul(v, .18f)), v, -.08f, .08f, .36f, .10f, SK_GLOW);
        ast_horn(o, v, vx(-1, 1, .1f, 0), 2.7f - .35f * (float)i, .55f, .36f, 9, .72f, SK_LIGHT2);
    }
    side_(J_SHOULDER_HALF, 1);                               /* and the iron on the other split */
    { const V3 c = vx(1, .35f, .55f, 0), up = unit(vx(1, .45f, 1, 0));
      static const float k[6][2] = {{1.45f, .9f}, {1.15f, .65f}, {.95f, .95f}, {.70f, .70f}, {.45f, 1.05f}, {.15f, .8f}};
      V3 a, b, was = c;
      a = unit(cross(up, AHEAD)), b = cross(a, up);
      for (int i = 0; i < 6; i++) { const V3 n = add(mul(up, cosf(k[i][0])), mul(add(mul(a, cosf(k[i][1] + 1.0f)), mul(b, sinf(k[i][1] + 1.0f))), sinf(k[i][0]))), p = add(c, mul(n, 1.62f)); if (i) rod(was, p, .10f, SK_GLOW); was = p; } }
}
