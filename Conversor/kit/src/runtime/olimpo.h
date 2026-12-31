/* Lendas do Olimpo (prototype): Mr. Satan the Minotaur, a war beast of the labyrinth: a bull's head under an iron mask,
   thick horns, a hump of shoulders, one great spiked pauldron, chains, iron over hide, a double axe as tall as he is.
   Colours: MAIN hide, TRIM old bronze, DARK black hide and hoof, METAL iron, LIGHT1 embers, LIGHT2 bone, ACCENT dried blood */
static void chain(V3 a, V3 b, float sag, int n, float r) {   /* links from a to b, hanging */
    for (int i = 0; i <= n; i++) {
        const float q = (float)i / (float)n;
        V3 p = add(a, mul(sub(b, a), q));
        p.y -= sag * 4 * q * (1 - q);
        ring(p, i & 1 ? AHEAD : unit(sub(b, a)), -.055f, .055f, r, .065f, SK_METAL);
    }
}
static void spike(V3 o, V3 d, float h, float r, int color) { horn(o, unit(d), UP, h, .12f, r, r, 4, color); }
static void ast_head(void);
static void bull_head(int k) {
    s_bone = SKULL, s_hat = 1;
    ball((V3){0, .85f, -.20f}, UP, 1.50f, 0, PI, 10, SK_MAIN, 0);                              /* the skull */
    s_shape.x = .98f, s_shape.y = .74f;                                                        /* a long, heavy muzzle */
    disc((V3){0, .38f, .62f}, unit((V3){0, -.20f, 1}), 1.08f, .82f, 1.45f, SK_MAIN, SK_DARK);
    s_shape.x = .86f, s_shape.y = .64f;
    ball((V3){0, .09f, 2.02f}, unit((V3){0, -.20f, 1}), .88f, 0, PI / 2, 5, SK_DARK, 0);
    s_shape.x = .78f, s_shape.y = .36f;                                                        /* the jaw, open */
    disc((V3){0, -.46f, .60f}, unit((V3){0, -.34f, 1}), .92f, .66f, 1.30f, SK_DARK, SK_ACCENT);
    s_shape.x = s_shape.y = 1;
    BOTH {
        ball(vx(d, .34f, .22f, 2.74f), AHEAD, .16f, 0, PI, 4, SK_ACCENT, 0);                  /* nostrils */
        spike(vx(d, .42f, -.62f, 1.74f), vx(d, .15f, 1, .2f), .55f, .13f, SK_LIGHT2);         /* tusks of the lower jaw */
        spike(vx(d, .18f, -.70f, 1.86f), vx(d, 0, 1, .2f), .34f, .09f, SK_LIGHT2);
    }
    ring((V3){0, -.30f, 2.70f}, unit((V3){0, -.2f, 1}), -.09f, .09f, .44f, .12f, SK_TRIM);
    if (k) { ast_head(); return; }
    /* the mask: a plate over the brow, a ridge down the nose, a spike on the forehead */
    s_shape.x = 1.22f, s_shape.y = .52f;
    disc((V3){0, 1.46f, .80f}, unit((V3){0, .14f, 1}), 1.0f, .84f, .56f, SK_METAL, SK_METAL);
    s_shape.x = s_shape.y = 1;
    horn((V3){0, 1.60f, 1.34f}, unit((V3){0, -.55f, 1}), DOWN, 1.45f, .5f, .24f, .13f, 5, SK_METAL);
    spike((V3){0, 1.86f, 1.18f}, (V3){0, 1, .55f}, 1.15f, .24f, SK_LIGHT2);
    BOTH {
        ball(vx(d, .62f, 1.06f, 1.28f), unit(vx(d, .3f, 0, 1)), .24f, 0, PI, 5, SK_DARK, 0);
        ball(vx(d, .62f, 1.06f, 1.47f), unit(vx(d, .3f, 0, 1)), .13f, 0, PI, 4, SK_LIGHT1, 0); /* embers for eyes */
        horn(vx(d, .10f, 1.30f, 1.44f), unit(vx(d, 1, .42f, -.14f)), UP, 1.45f, .2f, .15f, .24f, 4, SK_DARK);
        for (int i = 0; i < 2; i++) ball(vx(d, .35f + .55f * (float)i, 1.60f, 1.36f - .12f * (float)i), AHEAD, .09f, 0, PI, 3, SK_TRIM, 0);
        frond(vx(d, 1.38f, .90f, -.20f), vx(d, 1, -.35f, -.1f), AHEAD, 1.35f, .46f, .3f, SK_DARK);
        /* horns as thick as his arm: out, forward and up, bone at the root, ringed with iron */
        horn(vx(d, 1.05f, 1.62f, -.05f), unit(vx(d, 1, .05f, .10f)), unit(vx(d, -.15f, .75f, .65f)), 4.2f, 1.60f, .60f, .60f, 12, SK_LIGHT2);
        ring(vx(d, 1.45f, 1.64f, .0f), unit(vx(d, 1, .08f, .10f)), -.22f, .22f, .58f, .12f, SK_METAL);
        ring(vx(d, 2.05f, 1.72f, .09f), unit(vx(d, 1, .22f, .18f)), -.09f, .09f, .53f, .10f, SK_TRIM);
    }
    for (int i = 0; i < 13; i++) {                                                             /* a black mane, down to his back */
        const float a = -2.0f + .333f * (float)i, x = sinf(a), z = -cosf(a);
        horn((V3){x * 1.28f, .80f, z * 1.28f - .20f}, unit((V3){x * .55f, -1, z * .6f}), BACK, 2.1f + .6f * (float)(i & 1), .4f, .36f, .24f, 5, SK_DARK);
    }
    for (int i = 0; i < 6; i++)                                                                /* and a crest over it */
        horn((V3){0, 2.22f - .10f * (float)(i * i) * .5f, .35f - .42f * (float)i}, unit((V3){0, 1, -.55f - .12f * (float)i}), BACK, 1.25f, .7f, .16f, .30f, 4, SK_DARK);
}
static void labrys(int hot) {                                   /* across his back, its blades over his shoulder */
    chest_();
    const V3 o = {-2.3f, -2.6f, -1.98f}, v = unit((V3){.55f, 1, 0}), u = unit((V3){1, -.55f, 0});
    disc(o, v, .24f, .24f, 8.2f, SK_DARK, SK_METAL);
    for (int i = 0; i < 4; i++) ring(add(o, mul(v, .5f + .45f * (float)i)), v, -.12f, .12f, .27f, .07f, SK_ACCENT);
    const V3 h = add(o, mul(v, 7.2f));
    for (int d = -1; d <= 1; d += 2)
        for (int j = -9; j <= 9; j++) {                      /* a crescent: iron, its edge ground bright, notched */
            const float a = .115f * (float)j, c = cosf(a), s = sinf(a);
            const V3 w = add(mul(u, c * (float)d), mul(v, s));
            const float len = 2.35f + .011f * (float)(j * j) - (j == 4 || j == -3 ? .45f : 0);
            horn(h, w, v, len, 0, .11f, .44f, 3, SK_METAL);
            if (hot) horn(add(h, mul(w, len * .90f)), w, v, len * .14f, 0, .118f, .26f, 2, SK_GLOW);      /* (let loose: its edge is alight) */
            ball(add(h, mul(w, len * .80f)), AHEAD, .15f, 0, PI, 3, abs(j) > 7 ? SK_TRIM : SK_LIGHT2, 0);
        }
    disc(add(h, (V3){0, 0, -.25f}), AHEAD, .52f, .52f, .5f, SK_TRIM, SK_ACCENT);
    spike(add(h, mul(v, .3f)), v, 2.0f, .24f, SK_LIGHT2);
    spike(o, mul(v, -1), .9f, .24f, SK_METAL);
}
/* the iron on his shin: laid on the boot itself (natal.h's n_shaft), so that no light passes between them */
static float s_greave[4];                                   /* from, to, how far off, how far round */
static Spot greave(float a, float b) {
    const float h = s_greave[0] + (s_greave[1] - s_greave[0]) * b, g = (a * 2 - 1) * s_greave[3], e = s_greave[2] * (1 - smooth(.90f, 1, fabsf(a * 2 - 1)) * 1.5f) * (b < .04f || b > .96f ? .0f : 1);
    Spot s = n_shaft(fr1(g / (2 * PI) + 1), h);
    s.p.x += sinf(g) * e, s.p.z += cosf(g) * e, s.u = a, s.v = b;
    return s;
}
static void mino_greave(int d, int hot) {
    side_(J_SHIN, d);
    s_greave[0] = .16f, s_greave[1] = .80f, s_greave[2] = .13f, s_greave[3] = 1.9f; if (!hot) sheet(greave, 6, SK_METAL, 1);
    s_greave[0] = hot ? .74f : .75f, s_greave[1] = hot ? .77f : .82f, s_greave[2] = hot ? .25f : .20f, sheet(greave, 5, hot ? SK_GLOW : SK_TRIM, 1);
}
static void war_skirt(void) {                                /* leather and iron in strips, a skull of bronze on his belt */
    joint_(J_HIPS);
    for (int i = 0; i < 11; i++) {
        const float a = .28f + 2 * PI * (float)i / 11, b = a + 2 * PI / 11 - .05f, drop = i & 1 ? .55f : .05f;
        shell((V3){0, 0, .10f}, a, b, -1.0f - drop, 2.42f, 2.22f, 1.55f, 1.96f, 1.70f, i & 1 ? SK_ACCENT : SK_DARK, SK_TRIM);
    }
    shell((V3){0, 0, .18f}, -.34f, .34f, -2.2f, 2.30f, 2.40f, 1.55f, 1.90f, 1.72f, SK_ACCENT, SK_TRIM);      /* the cloth ahead */
}
#include "asterio.h"
static void w_minotaur(int k) {
    const float slim = s_slim;
    if (k) s_slim *= 1.07f;
    edges(SK_TRIM, .13f, 0);
    bodice(0, .06f, SK_MAIN);
    edges(SK_DARK, .48f, 15); edge(neck_line, 1, body_hang, 1.6f);
    belted(SK_DARK, 0);
    war_skirt();
    sleeved(SK_MAIN);
    feet(SK_MAIN, SK_DARK, 0, 0);
    edges(SK_DARK, .42f, 16); BOTH { side_(J_SHIN, d); edge(shaft_line, 1, NULL, 1.8f); }
    BOTH {                                                   /* iron on forearms and shins, spiked */
        hug_wall(H_CUFF, d, .02f, 1.62f, .10f, .20f, ROUND, SK_METAL);
        hug_ring(H_CUFF, d, .08f, .26f, .15f, SK_TRIM), hug_ring(H_CUFF, d, 1.55f, .26f, .19f, SK_TRIM);
        mino_greave(d, 0);
        hug_bone(H_CUFF, d);                                  /* (the irons are lined at both ends: no gap about his hand) */
        for (int i = 0; i < 2; i++) {
            const float at = i ? 1.52f : .06f;
            V3 o = {0, 0, 0}; for (int j = 0; j < 8; j++) o = add(o, mul(hug_at(H_CUFF, d, at, PI / 4 * (float)j, 0), .125f));
            float r = 0; for (int j = 0; j < 8; j++) { const V3 v = sub(hug_at(H_CUFF, d, at, PI / 4 * (float)j, .12f), o); r = fmaxf(r, sqrtf(dot(v, v))); }
            const V3 way = unit(mul(sub(hug_at(H_CUFF, d, 1, 0, 0), hug_at(H_CUFF, d, 0, 0, 0)), i ? 1 : -1));
            disc(sub(o, mul(way, .12f)), way, r * .98f, r * .55f, .16f, SK_DARK, SK_DARK);
        }

        hug_bone(H_SHIN, d); spike(hug_at(H_SHIN, d, 2.25f, 0, .25f), (V3){0, .7f, 1}, 1.1f, .24f, SK_LIGHT2);
        hug_bone(H_CUFF, d); for (int i = 0; i < 3; i++) { const float y = .38f + .44f * (float)i; spike(hug_at(H_CUFF, d, y, 1.57f, .12f), hug_out(H_CUFF, d, y, 1.57f), .85f, .17f, SK_LIGHT2); }      /* rooted in the iron */
    }
    chest_();                                                /* a bull's chest and belly */
    BOTH { s_shape.x = 1.08f, s_shape.y = .74f; ball((V3){(float)d * .86f, .66f, .96f}, unit((V3){(float)d * .14f, 0, 1}), .96f, 0, PI / 2, 6, SK_MAIN, 0); s_shape.x = s_shape.y = 1; }
    for (int i = 0; i < 3; i++) BOTH ball((V3){(float)d * .40f, -.45f - .56f * (float)i, 1.14f - .05f * (float)i}, AHEAD, .40f, 0, PI / 2, 3, SK_MAIN, 0);
    ball((V3){0, 1.05f, -.60f}, BACK, 1.55f, 0, PI / 2, 6, SK_DARK, 0);                        /* the hump of its shoulders */
    if (!k) {
    chain((V3){-2.0f, 2.0f, 1.15f}, (V3){1.7f, -1.4f, 1.75f}, .45f, 17, .24f);                  /* chains across */
    chain((V3){2.0f, 1.9f, 1.15f}, (V3){-1.5f, -1.2f, 1.72f}, .95f, 17, .24f);
    disc((V3){0, .35f, 1.95f}, AHEAD, .60f, .52f, .24f, SK_METAL, SK_TRIM);                    /* where they are locked */
    BOTH horn((V3){(float)d * .14f, .50f, 2.22f}, unit((V3){(float)d, .5f, 0}), UP, .68f, .5f, .11f, .08f, 4, SK_DARK);
    }
    BOTH {                                                   /* fur on the shoulders */
        side_(J_SHOULDER_HALF, d);
        for (int i = 0; i < 11; i++) { const float a = -1.5f + .3f * (float)i; horn(vx(d, -.05f, .80f * cosf(a), .80f * sinf(a)), unit(vx(d, .35f + .25f * (float)(i & 1), cosf(a), sinf(a))), DOWN, 1.35f + .45f * (float)(i & 1), .55f, .36f, .36f, 4, SK_DARK); }
    }
    side_(J_SHOULDER_HALF, 1);                               /* one great pauldron of iron, its spikes */
    s_shape.y = 1.25f;
    ball(vx(1, .35f, .55f, 0), unit(vx(1, .45f, 1, 0)), 1.55f, 0, PI / 2, 6, SK_METAL, 0);
    s_shape.y = 1;
    ring(vx(1, .35f, .55f, 0), unit(vx(1, .45f, 1, 0)), -.14f, .14f, 1.55f, .16f, SK_TRIM);
    for (int i = 0; i < 3; i++) spike(vx(1, .9f, 1.75f - .12f * (float)abs(i - 1), .85f - .85f * (float)i), vx(1, .55f, 1, .45f - .45f * (float)i), 1.7f, .30f, SK_LIGHT2);
    for (int i = 0; i < 2; i++) ball(vx(1, .85f + .8f * (float)i, 1.0f - .25f * (float)i, 1.35f - .2f * (float)i), unit(vx(1, .4f, .6f, 1)), .17f, 0, PI, 3, SK_DARK, 0);
    side_(J_SHOULDER_HALF, -1);
    if (!k) chain(vx(-1, .2f, .9f, .75f), vx(-1, 1.6f, .1f, .80f), .5f, 6, .22f);
    chest_();                                                /* cracks that burn under its hide */
    const int form = k;
    { static const float k[9][5] = {{-1.35f,1.15f,1.90f,.8f,-.55f},{-.95f,.70f,1.96f,.3f,-1},{1.25f,.95f,1.92f,-.6f,-.8f},{.75f,.25f,1.80f,.9f,-.3f},{-.55f,-.45f,1.58f,-.7f,-.7f},{.45f,-1.0f,1.52f,.5f,-.85f},{-.25f,-1.55f,1.45f,.9f,-.45f},{1.45f,1.45f,1.78f,-1,-.2f},{-1.55f,.45f,1.68f,.4f,-.9f}};
      for (int i = 0; i < 9 && !form; i++) horn((V3){k[i][0], k[i][1], k[i][2]}, unit((V3){k[i][3], k[i][4], 0}), AHEAD, .85f, -.55f, .07f, .06f, 4, SK_LIGHT1); }
    if (!k) BOTH { side_(J_SHOULDER_HALF, d); for (int i = 0; i < 2; i++) horn(vx(d, .5f + .5f * (float)i, .25f, 1.0f), unit(vx(d, .5f, -1, 0)), AHEAD, .9f, .5f, .07f, .06f, 4, SK_LIGHT1); }
    chest_();
    s_shape.x = 1.9f; ball((V3){0, .05f, 1.02f}, AHEAD, .88f, 0, PI / 2, 6, SK_MAIN, 0); s_shape.x = 1;                /* (nothing of his own chest between) */
    if (k) ast_body(), ast_brand();
    bull_head(k);
    joint_(J_HIPS);
    {                                                        /* the tail, its tuft from where it ends */
        const V3 o = {0, .6f, -1.6f}, v = unit((V3){.45f, -.35f, -1}), to = unit(sub(DOWN, mul(v, dot(DOWN, v))));
        horn(o, v, to, 5.6f, 1.5f, .34f, .34f, 12, SK_MAIN);
        V3 e = o, way = v;
        const int hot = k;
        for (int k = 1; k <= 11; k++) { const float a = 1.5f * (float)k / 12; way = add(mul(v, cosf(a)), mul(to, sinf(a))); e = add(e, mul(way, 5.6f / 12)); }
        ball(e, UP, .24f, 0, PI, 5, SK_DARK, 0);
        for (int i = 0; i < 7 && hot; i++) horn(e, unit(add(way, (V3){.5f * sinf(2.4f * (float)i), 0, .5f * cosf(2.4f * (float)i)})), UP, i & 1 ? 1.9f : 1.3f, .6f, .24f, .24f, 5, i & 1 ? SK_SILVER : SK_GLOW);
        for (int i = 0; i < 9 && !hot; i++) horn(e, unit(add(way, (V3){.45f * sinf(2.4f * (float)i), 0, .45f * cosf(2.4f * (float)i)})), UP, 1.5f, .3f, .2f, .2f, 3, SK_DARK);
    }
    labrys(k);
    s_slim = slim;
}
/* Bardock as Ares, as the myths tell him and as he is drawn today: a god's bare body, cracked, embers in the cracks; a black
   helm made to his own head, two eyes burning in it and a mane like fire; a torn cloak whose hem still burns; on one shoulder
   the iron feathers of the birds of Ares, about one arm his serpent, the dragon of Thebes, and on his shield; a hound at his
   belt. Colours: MAIN black iron, TRIM old bronze, DARK, METAL iron's edge, LIGHT1 ember, LIGHT2 its heart, ACCENT blood,
   SILVER skin, GLASS skin's creases, GLOW eyes */
/* ---- the helm. His head there: eyes at y .55, chin at -.5, ears out to 1.2, the hair pressed within 1.05 of (0, .95, -.1).
   t around from ahead, y its height; over 1 a dome, y - 1 a part of its quarter turn */
static V3 ares_helm_at(float t, float y, float out) {
    const float c = cosf(t), s = sinf(t), up = y > 1 ? cosf((y - 1) * PI / 2) : 1;
    const float low = smooth(1.0f, -1.1f, y), x = 1.20f - .10f * low, z = c > 0 ? 1.50f - .04f * low : 1.46f - .30f * smooth(.7f, -.1f, y) + .42f * smooth(-.15f, -.65f, y);
    const float keel = c > 0 ? .10f * expf(-t * t / .02f) * smooth(1.9f, 1.1f, y) : 0, cheek = .05f * hump(y, .05f, .35f) * hump(fabsf(t), .75f, .35f);
    const float flat = c > 0 ? .62f * smooth(2.0f, .9f, y) * smooth(1.0f, .80f, fabsf(s)) : 0, e = 1 - flat + flat / (fabsf(s) + c + 1e-4f);      /* (its front in two planes that meet ahead, straight down) */
    const V3 n = unit((V3){s * up / x, y > 1 ? sinf((y - 1) * PI / 2) / 1.22f : .12f, c * up / z});
    return add((V3){s * x * powf(fabsf(up), 1.45f) * e, y > 1 ? 1 + 1.32f * sinf((y - 1) * PI / 2) : y, -.08f + c * z * up * e}, mul(n, out + keel + cheek));
}
#define ARES_EYE .80f
static float ares_brow(float t) { const float q = fabsf(t) / ARES_EYE; return .64f + .34f * q; }
static float ares_lid(float t) { const float q = fabsf(t) / ARES_EYE; return .30f + .68f * q * q * q; }
static float ares_rim(float t) {                             /* its lower edge: the cheeks in points, open at the ears, long at the nape */
    t = fabsf(atan2f(sinf(t), cosf(t)));
    return t < .30f ? -.85f - .43f * (t - .12f) / .18f : t < 1.05f ? -1.28f + .62f * (t - .30f) / .75f : -.66f + .22f * smooth(1.05f, 1.45f, t);
}
static float ares_slit(float y) { return .115f + .05f * smooth(0, -.9f, y); }
static float s_ares_d;
static Spot ares_h_brow(float a, float b) { const float t = (a * 2 - 1) * ARES_EYE, y = ares_brow(t); return (Spot){ares_helm_at(t, y + (2 - y) * b, 0), a, b}; }
static Spot ares_h_back(float a, float b) { const float t = ARES_EYE + (2 * PI - 2 * ARES_EYE) * a, y = ares_rim(t); return (Spot){ares_helm_at(t, y + (2 - y) * b, 0), a, b}; }
static Spot ares_h_cheek(float a, float b) {
    const float t0 = .115f + (ARES_EYE - .115f) * a, lo = ares_rim(t0), hi = ares_lid(t0), y = lo + (hi - lo) * b, t = t0 + (ares_slit(y) - .115f) * (1 - a);
    return (Spot){ares_helm_at(s_ares_d * t, y, 0), a, b};
}
static Spot ares_h_dark(float a, float b) { const float t = (a * 2 - 1) * 1.1f; return (Spot){ares_helm_at(t, -.95f + 2.08f * b, -.045f), 0, 0}; }
static Rail ares_r_brow(float a) { const float t = (a * 2 - 1) * ARES_EYE, y = ares_brow(t); return (Rail){ares_helm_at(t, y, .02f), {sinf(t), 0, cosf(t)}}; }
static Rail ares_r_lid(float a) { const float t = .115f + (ARES_EYE - .115f) * a; return (Rail){ares_helm_at(s_ares_d * t, ares_lid(t), .01f), {s_ares_d * sinf(t), 0, cosf(t)}}; }
static Rail ares_r_slit(float a) { const float y = -.86f + 1.16f * a, t = s_ares_d * ares_slit(y); return (Rail){ares_helm_at(t, y, .01f), {sinf(t), 0, cosf(t)}}; }
static Rail ares_r_rim(float a) { const float t = .20f + (2 * PI - .40f) * a; return (Rail){ares_helm_at(t, ares_rim(t), .01f), {sinf(t), 0, cosf(t)}}; }
static Rail ares_r_scroll(float a) {                         /* the brow's line running back and up over the temple */
    const float t = .10f + 1.22f * a, y = .88f + .50f * a;
    return (Rail){ares_helm_at(s_ares_d * t, y, .02f), {s_ares_d * sinf(t), .2f, cosf(t)}};
}
static Spot ares_eye(float a, float b) {                     /* a cut of fire, narrow towards the nose */
    const float t = .17f + .50f * a, w = .19f * powf(sinf(PI * (.10f + .84f * a)), .7f), y = .47f + .28f * a;
    return (Spot){ares_helm_at(s_ares_d * t, y + w * (b - .5f), s_ares_d > 0 || 1 ? -.02f : 0), a, b};
}
static Spot ares_eye_core(float a, float b) { const float t = .22f + .32f * a, w = .085f * sinf(PI * (.1f + .8f * a)), y = .50f + .18f * a; return (Spot){ares_helm_at(s_ares_d * t, y + w * (b - .5f), -.005f), a, b}; }
static V3 ares_ridge(float a, float r) { return (V3){0, 1 + (1.32f + r) * cosf(a), -.08f - (1.44f + r) * sinf(a)}; }      /* along the dome's top: a from above to behind */
static Spot ares_holder(float a, float b) {
    const float q = -.95f + 2.75f * a, g = PI * b, w = .13f * powf(sinf(PI * (.03f + .94f * a)), .35f);
    V3 p = ares_ridge(q, -.03f + .26f * sinf(g));
    p.x = cosf(g) * w;
    return (Spot){p, a, b};
}
static void ares_lock(float a, float x, float l, float w, float lean, int color, float more) {      /* one lock of the mane, its tip an ember */
    const V3 n = {0, cosf(a), -sinf(a)}, along = {0, -sinf(a), -cosf(a)}, o = add(ares_ridge(a, .10f), (V3){x * .6f, 0, 0}), v = unit(add(n, add(mul(along, lean), (V3){x * .9f, 0, 0})));
    horn(o, v, along, l, .75f, w * .55f, w, 7, color);
    if (more > 0) horn(add(o, mul(v, l * .30f)), v, along, l * .80f, .80f, w * .34f, w * .55f, 6, SK_LIGHT1);
}
static void ares_helm(void) {
    s_bone = SKULL, s_hat = 3;
    sheets(ares_h_brow, 1, 7, SK_MAIN, 1, NULL), sheets(ares_h_back, 3, 11, SK_MAIN, 1, NULL);
    sheets(ares_h_dark, 1, 4, SK_DARK, 1, NULL);
    fur(ares_r_rim, 3, .055f, 0, SK_TRIM, NULL), fur(ares_r_brow, 1, .10f, 0, SK_TRIM, NULL);
    BOTH {
        s_ares_d = (float)d;
        sheets(ares_h_cheek, 1, 6, SK_MAIN, (float)d, NULL);
        fur(ares_r_lid, 1, .045f, 0, SK_TRIM, NULL), fur(ares_r_slit, 1, .045f, 0, SK_TRIM, NULL), fur(ares_r_scroll, 1, .045f, 0, SK_TRIM, NULL);
        sheets(ares_eye, 1, 1, SK_LIGHT1, (float)d, NULL), sheets(ares_eye_core, 1, 1, SK_GLOW, (float)d, NULL);
        for (int i = 0; i < 3; i++)                          /* iron feathers swept back from the temples */
            horn(ares_helm_at((float)d * (1.42f + .10f * (float)i), 1.02f - .24f * (float)i, -.04f), unit(vx(d, .50f, .62f - .34f * (float)i, -1)), UP, 1.45f - .27f * (float)i, .30f, .06f, .20f, 6, i == 1 ? SK_TRIM : SK_METAL);
        ball(ares_helm_at((float)d * 1.42f, .86f, -.10f), vx(d, 1, .1f, .1f), .24f, 0, PI / 2, 4, SK_TRIM, 0);
    }
    horn(ares_helm_at(0, .86f, .02f), unit((V3){0, -1, -.05f}), BACK, 1.45f, .02f, .15f, .10f, 5, SK_TRIM);       /* over the nose */
    sheets(ares_holder, 1, 6, SK_TRIM, -1, NULL);
    for (int i = 0; i < 13; i++) {                           /* the mane: great locks laid back like flames in the wind */
        const float q = (float)i / 12, a = -.86f + 2.55f * q, l = .95f + 1.05f * sinf(PI * (.12f + .62f * q)) + .7f * smooth(.7f, 1, q);
        ares_lock(a, 0, l, .36f, .55f, SK_ACCENT, 1);
        if (i < 12) for (int d = -1; d <= 1; d += 2) ares_lock(a + .11f, (float)d * .30f, l * .80f, .28f, .75f, SK_ACCENT, (float)(i % 2));
    }
    for (int i = -2; i <= 2; i++)                            /* its tail down his back */
        horn(add(ares_ridge(1.75f, .05f), (V3){.10f * (float)i, 0, 0}), unit((V3){.10f * (float)i, -.75f, -1}), DOWN, 4.3f - .45f * (float)abs(i), .85f, .13f, .24f, 9, i & 1 ? SK_LIGHT1 : SK_ACCENT);
}
/* ---- his body: garment.h's, with a god's muscles on it. th from ahead to his left, t in rings */
static V3 ares_body(float th, float t, float out) {
    th = atan2f(sinf(th), cosf(th));
    const V3 p = body_at(th, t), n = body_out(th, t);
    const float u = fabsf(th), y = p.y, ahead = smooth(1.45f, 1.1f, u);
    const float pec = .40f * smooth(.03f, .30f, u) * smooth(1.32f, .80f, u) * smooth(1.92f, 2.22f, y + .10f * u) * smooth(4.1f, 3.0f, y);
    const float row = fabsf(sinf((y - .05f) * PI / .68f)), abs_ = (.19f * powf(row, .5f) * smooth(.02f, .12f, u) * smooth(.50f, .36f, u) + .05f * smooth(.60f, .75f, u) * smooth(1.2f, .9f, u)) * smooth(-.65f, -.3f, y) * smooth(2.0f, 1.8f, y);
    const float lat = .28f * hump(u, 1.62f, .42f) * hump(y, 2.5f, 1.1f), rib = .05f * sinf(y * 9 + u * 5) * hump(u, 1.12f, .20f) * hump(y, 1.55f, .55f);
    const float v = PI - u, back = smooth(1.7f, 2.1f, u) * (.16f * smooth(.03f, .30f, v) * hump(y, .7f, 1.3f) * smooth(.75f, .45f, v) + .20f * smooth(.04f, .35f, v) * hump(y, 3.2f, 1.0f) - .05f);
    return add(p, mul(n, out + .02f + ahead * (pec + abs_) + lat + rib + back));
}
static Spot ares_torso(float a, float b) { const float th = 2 * PI * (a - .5f); return (Spot){ares_body(th, (RINGS - 1) * b, 0), a, 1 - b}; }
/* a mark on him: a line through points (th, t), w wide in its middle; and a crack with its embers */
static const float (*s_mark)[2];
static int s_marks;
static float s_mark_w, s_mark_out, s_mark_way;
static int s_mark_on;                                        /* 0 his body, 1 an arm, 2 a leg */
static V3 ares_leg(float a, float y, float out);
static V3 ares_arm(float a, float u, float out);
static Spot ares_mark(float a, float b) {
    float f = a * (float)(s_marks - 1);
    int i = (int)f;
    i = i > s_marks - 2 ? s_marks - 2 : i, f -= (float)i;
    const float *p = s_mark[i], *q = s_mark[i + 1], w = s_mark_w * powf(sinf(PI * (.04f + .92f * a)), .8f) * (1 + .35f * sinf(a * 31));
    const float k = s_mark_on ? .9f : 1.75f, dx = (q[0] - p[0]) * k, dy = (q[1] - p[1]) * .8f, l = sqrtf(dx * dx + dy * dy) + 1e-4f, e = (b - .5f) * w;
    const float x = (p[0] + (q[0] - p[0]) * f - dy / l * e / k), y = p[1] + (q[1] - p[1]) * f + dx / l * e / .8f;
    return (Spot){s_mark_on == 1 ? ares_arm(x, y, s_mark_out) : s_mark_on == 2 ? ares_leg(x, y, s_mark_out) : ares_body(x * s_mark_way, y, s_mark_out), a, b};
}
static void ares_line(const float (*p)[2], int n, float w, float out, int color, float way) {
    s_mark = p, s_marks = n, s_mark_w = w, s_mark_out = out, s_mark_way = way;
    const Hang h = s_mark_on == 1 ? sleeve_hang : s_mark_on == 2 ? jeans_hang : body_hang;
    sheets(ares_mark, 1, 1, color, 1, h), sheets(ares_mark, 1, 1, color, -1, h);
}
static void ares_crack(const float (*p)[2], int n, float w, float way) { ares_line(p, n, w * 1.9f, .012f, SK_DARK, way), ares_line(p, n, w, .022f, SK_LIGHT1, way), ares_line(p, n, w * .36f, .030f, SK_GLOW, way); }
#define CRACK(w, way, ...) do { static const float p_[][2] = {__VA_ARGS__}; ares_crack(p_, (int)(sizeof p_ / sizeof *p_), w, way); } while (0)
#define CREASE(w, way, ...) do { static const float p_[][2] = {__VA_ARGS__}; ares_line(p_, (int)(sizeof p_ / sizeof *p_), w, .012f, SK_GLASS, way); } while (0)
/* ---- his arms and legs: u out along the arm, y down the leg, a around */
static V3 ares_arm(float a, float u, float out) {
    static const Cuff c[14] = {{1.10f, .80f, 1.02f, .92f}, {1.60f, 1.06f, 1.04f, 1.04f}, {2.10f, 1.10f, .96f, 1.10f}, {2.60f, .98f, .86f, .98f}, {3.05f, .96f, .90f, .90f}, {3.50f, .93f, .92f, .86f}, {3.95f, .80f, .84f, .78f}, {4.35f, .70f, .76f, .74f}, {4.80f, .80f, .80f, .86f}, {5.25f, .78f, .78f, .82f}, {5.70f, .66f, .68f, .70f}, {6.10f, .58f, .60f, .60f}, {6.50f, .56f, .58f, .58f}, {7.40f, .50f, .52f, .54f}};
    const float w = u < 0 ? -1.f : 1.f;
    u = fabsf(u);
    int i = 0;
    while (i < 12 && u > c[i + 1].out) i++;
    float q = (u - c[i].out) / (c[i + 1].out - c[i].out);
    q = q < 0 ? 0 : q > 1 ? 1 : q, q = q * q * (3 - 2 * q);
    const float s = sinf(a), k = cosf(a), y = k > 0 ? c[i].up + (c[i + 1].up - c[i].up) * q : c[i].down + (c[i + 1].down - c[i].down) * q, z = c[i].wide + (c[i + 1].wide - c[i].wide) * q;
    return (V3){w * u, 3.95f + k * (y * .93f + out), s * (z * .93f + out)};
}
static Spot ares_arms(float a, float b) { return (Spot){ares_arm(2 * PI * a, s_ares_d * (1.10f + 6.28f * b), 0), a, b}; }
static V3 ares_leg(float a, float y, float out) {            /* a from ahead, out, behind; its side is s_ares_d */
    const float c = cosf(a), s = sinf(a), t = (.95f - y) / 10.73f * (LEGS - 1);
    int i = 0;
    while (i < LEGS - 2 && y < k_leg[i + 1].y) i++;
    const Leg *g = &k_leg[i], *h = g + 1;
    float q = (g->y - y) / (g->y - h->y);
    q = q < 0 ? 0 : q > 1 ? 1 : q;
    const float e = q * q * (3 - 2 * q), top = smooth(-1.5f, -2.4f, y);
#define L(f) (g->f + (h->f - g->f) * e)
    const float k = 1.10f + .10f * hump(y, -2.9f, 1.1f) - .12f * hump(y, -4.95f, .50f) - .22f * smooth(-5.0f, -6.0f, y);
    float r = .15f * hump(y, -4.15f, .50f) * hump(fabsf(s), .72f, .30f) * (c > 0)      /* the drops over the knee */
        + .12f * hump(y, -3.0f, 1.0f) * hump(c, 1, .35f) - .07f * hump(y, -3.4f, .9f) * hump(fabsf(s), .55f, .10f) * (c > 0)
        + .06f * hump(y, -3.4f, 1.0f) * hump(c, -1, .4f) + .07f * hump(y, -4.85f, .28f) * hump(c, 1, .30f);
    const float x = L(mid) + (s > 0 ? L(out) * k + r + out : (L(in) * (1 - (1 - k) * top) + (r + out) * top)) * s, z = ((c > 0 ? L(ahead) : L(behind)) * k + r + out) * c;
#undef L
    (void)t;
    return (V3){s_ares_d * (x < .004f ? .004f : x), y, z};
}
static Spot ares_legs(float a, float b) { return (Spot){ares_leg(2 * PI * a, .6f - 7.6f * b, 0), a, b}; }
static void ares_flesh(void) {
    s_ease = 0, s_neck = 0;
    sheets(ares_torso, 3, 26, SK_SILVER, 1, body_hang);
    BOTH { s_ares_d = (float)d; sheets(ares_arms, 1, 16, SK_SILVER, (float)d, sleeve_hang), sheets(ares_legs, 1, 20, SK_SILVER, (float)-d, jeans_hang); }
    s_mark_on = 0;                                           /* the lines of an old warrior */
    BOTH {
        const float w = (float)d;
        CREASE(.075f, w, {.10f, 5.55f}, {.35f, 4.95f}, {.75f, 4.95f}, {1.05f, 5.45f}, {1.18f, 6.2f});
        CREASE(.050f, w, {.06f, 3.55f}, {.24f, 3.62f}, {.44f, 3.60f});
        CREASE(.050f, w, {.06f, 2.72f}, {.24f, 2.78f}, {.42f, 2.78f});
        CREASE(.050f, w, {.50f, 4.5f}, {.54f, 3.4f}, {.50f, 2.4f}, {.36f, 1.4f});
        CREASE(.055f, w, {.10f, 10.0f}, {.40f, 10.1f}, {.85f, 10.4f});
    }
    CREASE(.050f, 1, {0, 9.4f}, {.01f, 7.6f}, {-.01f, 5.6f}, {0, 4.0f}, {0, 1.9f});
    CREASE(.060f, 1, {3.14f, 9.6f}, {3.13f, 6}, {3.15f, 2});
    /* and the embers under his skin: from the wound of Diomedes' spear, low in his flank, up to his heart and down one arm */
    CRACK(.17f, -1, {.62f, 1.7f}, {.74f, 2.5f}, {.60f, 3.2f}, {.78f, 4.1f}, {.55f, 5.0f}, {.66f, 6.0f}, {.42f, 7.0f}, {.60f, 8.1f}, {.95f, 9.0f});
    CRACK(.11f, -1, {.55f, 5.0f}, {.30f, 5.6f}, {.24f, 6.5f}, {.05f, 7.2f});
    CRACK(.10f, -1, {.66f, 6.0f}, {.95f, 6.4f}, {1.10f, 7.3f});
    CRACK(.10f, -1, {.78f, 4.1f}, {1.05f, 3.7f}, {1.30f, 4.2f}, {1.55f, 3.9f});
    CRACK(.12f, 1, {2.55f, 8.8f}, {2.72f, 7.6f}, {2.52f, 6.6f}, {2.70f, 5.4f});
    s_mark_on = 1;
    CRACK(.15f, 1, {.75f, -1.55f}, {1.05f, -2.05f}, {.80f, -2.55f}, {1.15f, -3.05f}, {.95f, -3.6f}, {1.25f, -4.1f});
    CRACK(.10f, 1, {.80f, -2.55f}, {.40f, -2.8f}, {.20f, -3.3f});
    s_mark_on = 2, s_ares_d = 1;
    CRACK(.13f, 1, {.45f, -1.9f}, {.75f, -2.6f}, {.50f, -3.2f}, {.72f, -3.9f}, {.40f, -4.5f});
    s_mark_on = 0;
}
/* ---- a cut feather of iron: from o along v, lying flat against out; its rib of bronze */
static void ares_feather(V3 o, V3 v, V3 out, float l, float w, int color, int rib) {
    v = unit(v), out = unit(sub(out, mul(v, dot(out, v))));
    const V3 side = cross(v, out);
    s_seg = 8;
    for (int f = 0; f < 2; f++) {                            /* its two faces, a roof each, edges sharp */
        Strip *s = strip_new(color, 14);
        for (int half_ = 0, k = 0; half_ < 1; half_++)
            for (int i = 0; i <= 6; i++, k += 2) {
                const float q = (float)i / 6, r = w * (q < .72f ? .62f + .38f * smooth(0, .5f, q) : 1 - powf((q - .72f) / .28f, 1.4f));
                const V3 c = add(add(o, mul(v, l * q)), mul(out, .10f * sinf(PI * q) + .02f));
                s->p[k] = f ? c : add(c, mul(side, -r)), s->p[k + 1] = f ? add(c, mul(side, r)) : c;
                if (f == 0) s->p[k] = add(s->p[k], mul(out, -.09f)); else s->p[k + 1] = add(s->p[k + 1], mul(out, -.09f));
                s->n[k] = s->n[k + 1] = unit(add(out, mul(side, f ? .7f : -.7f)));
                s->uv[k][0] = 0, s->uv[k + 1][0] = 1, s->uv[k][1] = s->uv[k + 1][1] = q;
            }
        wind(s);
    }
    s_seg = SEG;
    if (rib) horn(add(o, mul(out, .05f)), v, out, l * .86f, 0, .045f, .10f, 3, rib);
}
static void ares_feathers(void) {
    side_(J_SHOULDER_HALF, 1);
    for (int r = 2; r >= 0; r--)
        for (int i = 0; i < 6 - r; i++) {
            const float g = -1.25f + 2.5f * ((float)i + .5f * (float)(r & 1)) / (float)(5 - r), up = 1.16f - .10f * (float)r;
            const V3 o = vx(1, -.30f + .52f * (float)r, up - .30f * (float)r * (float)r * .5f - .22f * g * g, sinf(g) * (.95f + .10f * (float)r)), v = vx(1, 1.0f, -.30f - .34f * (float)r - .20f * fabsf(g), sinf(g) * .60f), out = vx(1, .55f, 1, sinf(g) * .9f);
            ares_feather(o, v, out, 1.75f - .16f * fabsf(g), .42f, r == 1 ? SK_METAL : SK_MAIN, SK_TRIM);
        }
}
/* ---- cloth: the cloak about his neck and down his back, eaten by fire at its foot */
static float ares_jag(float a) { return fabsf(2 * fr1(a * 5.5f + .2f) - 1) * 1.5f + .55f * fabsf(2 * fr1(a * 13) - 1) + .8f * sinf(a * 7); }
enum { ARES_ROWS = 14, CLOAK = 100, CLOAK_IN };             /* (Strip.wave: olimpo_cape.h moves it, a cloth) */
static V3 ares_hung(float a, float b) {                     /* without its folds, all as long: b, from his shoulders down */
    const float s = a * 2 - 1, w = 2.05f + 1.25f * smooth(0, 1, b), top = 5.15f - .35f * s * s, th = s * 1.22f;
    return (V3){sinf(th) / sinf(1.22f) * w, top + (-8.4f - top) * b, -cosf(th * .95f) * (1.10f + .75f * smooth(0, .09f, b) + .80f * smooth(0, .6f, b) + .55f * b * b) + .15f * b};
}
static float ares_row(int r) { return r > ARES_ROWS ? 1.022f : (float)r / ARES_ROWS; }      /* (the last: its burning edge) */
static float ares_down(float a, float b) { const float s = a * 2 - 1, top = 5.15f - .35f * s * s; return b * (top + 7.6f - ares_jag(a)) / (top + 8.4f); }
static float ares_fold(float a, float b) { const float s = a * 2 - 1; return (.03f + .26f * b) * sinf(s * 13 + .8f) + .09f * b * sinf(s * 27 + 3 * b); }
static Spot ares_cloak(float a, float b) { V3 p = ares_hung(a, ares_down(a, b)); p.z -= ares_fold(a, b); return (Spot){p, a, b * ARES_ROWS}; }
static Spot ares_burnt(float a, float b) { Spot s = ares_cloak(a, 1 + .022f * b); s.v = ARES_ROWS + b; return s; }
static float s_cowl;
static Rail ares_cowl(float a) {                             /* its folds, wound about his neck */
    const float g = 2 * PI * a, k = s_cowl, c = cosf(g);
    return (Rail){{sinf(g) * (1.24f + .20f * k), 4.92f - .26f * k + (c < 0 ? .34f * c * c : -(.36f + .06f * k) * c * c) + .03f * sinf(g * 3 + k * 2), .02f + c * (c > 0 ? 1.20f + .15f * k : 1.12f + .16f * k)}, {sinf(g), .5f, c}};
}
static const Ring k_kilt[4] = {{1.80f, 1.42f, 1.52f, .30f, .30f, .30f}, {2.08f, 1.62f, 1.76f, -.80f, -.80f, -.80f}, {2.32f, 1.84f, 1.98f, -1.90f, -1.90f, -1.95f}, {2.46f, 1.96f, 2.12f, -2.90f, -2.80f, -3.10f}};
static Spot ares_kilt(float a, float b) {
    const float th = 2 * PI * (a - .5f), tear = .62f * fabsf(2 * fr1(a * 9) - 1) + .28f * fabsf(2 * fr1(a * 21 + .3f) - 1);
    Spot s = ringed(k_kilt, 4, th, b * (3 - tear));
    const float f = .13f * b * sinf(11 * th) + .05f * b * sinf(23 * th + 1);
    s.p.x += sinf(th) * f, s.p.z += cosf(th) * f, s.u = a, s.v = b;
    return s;
}
static Spot ares_kilt_in(float a, float b) { Spot s = ares_kilt(a, 1 - b); s.p.x *= .965f, s.p.z *= .96f; return s; }
static Spot ares_loin(float a, float b) {                    /* a long strip before him, torn */
    const float s = a * 2 - 1, w = .62f + .10f * b, end = 5.0f - 1.1f * fabsf(2 * fr1(a * 2.5f + .3f) - 1) - .4f * fabsf(s);
    return (Spot){{s * w, .60f - end * b, 1.78f + .62f * smooth(0, .5f, b) + .10f * b * sinf(s * 8 + b * 5)}, a, b};
}
static Spot ares_loin_in(float a, float b) { Spot s = ares_loin(a, b); s.p.z -= .04f; return s; }
static Spot ares_strap(float a, float b) {                   /* a strap over his right shoulder, down to his left side */
    const float th = 2 * PI * (a - .5f), t = 5.9f - 3.9f * sinf(th) + (b - .5f) * .95f;
    return (Spot){ares_body(th, t, .07f + .05f * sinf(PI * b)), a, b};
}
static void ares_dress(void) {
    sheets(ares_kilt, 3, 7, SK_ACCENT, -1, long_hang), sheets(ares_kilt_in, 3, 5, SK_DARK, -1, long_hang);
    sheets(ares_loin, 1, 8, SK_DARK, 1, long_hang), sheets(ares_loin_in, 1, 8, SK_DARK, -1, long_hang);
    sheets(ares_strap, 3, 3, SK_DARK, 1, body_hang);
    for (int i = 0; i < 7; i++) { const float th = -.95f + .27f * (float)i; const V3 n = body_out(th, 5.9f - 3.9f * sinf(th)); boss(ares_body(th, 5.9f - 3.9f * sinf(th), .11f), n, unit(sub(UP, mul(n, n.y))), .13f, .09f, 8, SK_TRIM, SK_TRIM, body_hang); }
    s_wave = CLOAK, sheets(ares_cloak, 3, ARES_ROWS, SK_ACCENT, 1, cape_hang), sheets(ares_burnt, 3, 1, SK_LIGHT1, 1, cape_hang);
    s_wave = CLOAK_IN, sheets(ares_cloak, 3, ARES_ROWS, SK_DARK, -1, cape_hang), sheets(ares_burnt, 3, 1, SK_LIGHT1, -1, cape_hang);
    s_wave = 0;
    for (int i = 0; i < 2; i++) s_cowl = (float)(1 - i), fur(ares_cowl, 2, .25f, 2, SK_ACCENT, body_hang);
    BOTH {                                                   /* the cloak held to it by a disc of bronze at each shoulder */
        const V3 n = unit(vx(d, .35f, .55f, 1)), o = vx(d, 1.22f, 4.42f, 1.12f);
        boss(o, n, unit(sub(UP, mul(n, n.y))), .36f, .20f, 12, SK_TRIM, SK_TRIM, body_hang), boss(add(o, mul(n, .18f)), n, unit(sub(UP, mul(n, n.y))), .17f, .08f, 10, SK_LIGHT1, SK_LIGHT1, body_hang);
    }
    joint_(J_HIPS);                                          /* the belt, and a hound of war on it */
    ring((V3){0, 1.28f, .08f}, UP, -.34f, .34f, 1.86f, .16f, SK_DARK);
    ring((V3){0, 1.58f, .08f}, UP, -.07f, .07f, 1.92f, .10f, SK_TRIM), ring((V3){0, .98f, .08f}, UP, -.07f, .07f, 1.92f, .10f, SK_TRIM);
    disc((V3){0, 1.40f, .08f}, UP, 1.95f, 1.30f, .24f, SK_DARK, SK_DARK);      /* (padded within: no gap about his waist) */
    const V3 o = {0, 1.22f, 1.90f};
    s_shape.y = 1.1f, disc(o, AHEAD, .66f, .52f, .26f, SK_TRIM, SK_MAIN), s_shape.y = 1;
    horn(add(o, (V3){0, .10f, .18f}), unit((V3){0, -.45f, 1}), DOWN, .95f, .2f, .34f, .30f, 5, SK_METAL);         /* its muzzle */
    ball(add(o, (V3){0, -.26f, .80f}), AHEAD, .13f, 0, PI, 4, SK_DARK, 0);
    BOTH {
        horn(add(o, vx(d, .30f, .34f, .12f)), unit(vx(d, .55f, 1, .1f)), BACK, .80f, .4f, .17f, .10f, 4, SK_METAL);
        horn(add(o, vx(d, .08f, .26f, .38f)), unit(vx(d, 1, .55f, .1f)), DOWN, .40f, .3f, .09f, .08f, 3, SK_TRIM);
        ball(add(o, vx(d, .20f, .14f, .38f)), AHEAD, .085f, 0, PI, 4, SK_GLOW, 0);
        horn(add(o, vx(d, .17f, -.18f, .46f)), unit(vx(d, .1f, -1, .25f)), BACK, .42f, .2f, .065f, .065f, 3, SK_LIGHT2);
        horn(add(o, vx(d, .32f, -.10f, .20f)), unit(vx(d, .5f, -1, .1f)), vx(d, -1, 0, 0), .62f, .5f, .12f, .08f, 4, SK_METAL);
        for (int i = 0; i < 3; i++) {                        /* feathers of iron over each hip */
            const float g = (float)d * (1.18f + .42f * (float)i);
            ares_feather((V3){sinf(g) * 1.98f, 1.05f, .08f + cosf(g) * 1.80f}, (V3){sinf(g) * .30f, -1, cosf(g) * .30f}, (V3){sinf(g), .1f, cosf(g)}, 2.35f - .30f * (float)i, .40f, i & 1 ? SK_METAL : SK_MAIN, SK_TRIM);
        }
    }
}
/* ---- greaves as the Greeks beat them, a leg's own muscles in the bronze, up over the knee; y from his ankle */
static V3 ares_greave_at(float a, float b, float out) {
    const float c = cosf(a), s = sinf(a), y = -.30f + (3.30f + .95f * smooth(.2f, 1, c)) * b;
    const float calf = .21f * hump(y, 1.9f, .85f) * (c < 0 ? 1 : .5f), r = .83f + .05f * smooth(0, 3, y) + calf + .06f * smooth(.25f, -.3f, y) + .09f * hump(c, 1, .10f) * smooth(.1f, .6f, y) + .13f * hump(y, 3.35f, .32f) * smooth(.4f, 1, c);
    return (V3){s * (r * .97f + out), y, c * (r * 1.06f + out) - .02f - .10f * smooth(.4f, 2, y) * smooth(3.2f, 2, y)};
}
static Spot ares_greave(float a, float b) { return (Spot){ares_greave_at(2 * PI * a, b, 0), a, b}; }
static Rail ares_greave_top(float a) { const float g = 2 * PI * a; return (Rail){ares_greave_at(g, 1, 0), {sinf(g), .3f, cosf(g)}}; }
static Rail ares_greave_foot(float a) { const float g = 2 * PI * a; return (Rail){ares_greave_at(g, 0, .01f), {sinf(g), 0, cosf(g)}}; }
static Rail ares_greave_curl(float a) { const float g = 5.2f * a, r = .48f * (1 - .8f * a), x = s_ares_d * (.95f + r * sinf(g)); return (Rail){ares_greave_at(x, .47f + .30f * r * cosf(g) / .48f, .015f), {sinf(x), 0, cosf(x)}}; }
static Spot ares_bracer(float a, float b) { const float g = 2 * PI * a; return (Spot){ares_arm(g, 4.40f + 2.20f * b, .07f + .10f * smooth(.35f, 0, b) * (.6f + .4f * cosf(g))), a, b}; }
static Rail ares_bracer_rim(float a) { const float g = 2 * PI * a; return (Rail){ares_arm(g, s_mark_w, s_mark_w < 5 ? .10f + .10f * (.6f + .4f * cosf(g)) : .08f), {0, cosf(g), sinf(g)}}; }
static Rail ares_wrist_ring(float a) { const float g = 2 * PI * a; return (Rail){ares_arm(g, s_mark_w, .21f), {0, cosf(g), sinf(g)}}; }
static Spot ares_wrist(float a, float b) {                   /* its two ends turned in, closed on arm and hand */
    const float g = 2 * PI * a, in = smooth(.12f, 0, b) + 1.75f * smooth(.88f, 1, b);
    return (Spot){ares_arm(g, s_ares_d * (6.38f + .86f * b), .20f + .025f * sinf(b * 6 * PI) - .34f * in), a, b};
}
static void ares_armour(void) {
    BOTH {
        s_ares_d = (float)d, sheets(ares_wrist, 1, 10, SK_DARK, (float)d, sleeve_hang);
        for (int i = 0; i < 2; i++) s_mark_w = (float)d * (6.52f + .56f * (float)i), fur(ares_wrist_ring, 1, .065f, 0, SK_TRIM, sleeve_hang);
    }
    BOTH {
        side_(J_SHIN, d);
        sheets(ares_greave, 1, 12, SK_MAIN, 1, NULL);
        fur(ares_greave_top, 1, .085f, 0, SK_TRIM, NULL), fur(ares_greave_foot, 1, .075f, 0, SK_TRIM, NULL);
        for (int i = -1; i <= 1; i += 2) {
            s_ares_d = (float)i, fur(ares_greave_curl, 1, .045f, 0, SK_TRIM, NULL);
            horn(ares_greave_at((float)i * .10f, .87f, .03f), unit((V3){(float)i, .55f, -.10f}), BACK, .62f, .5f, .09f, .07f, 4, SK_TRIM);      /* a scowl at the knee */
            horn(ares_greave_at((float)i * .17f, .80f, .0f), unit((V3){(float)i, .45f, 0}), BACK, .34f, .4f, .07f, .05f, 3, SK_LIGHT1);
        }
        horn(ares_greave_at(0, .84f, .02f), DOWN, AHEAD, .55f, .1f, .08f, .10f, 3, SK_TRIM);
        side_(J_ANKLE, d);                                   /* black iron on his feet */
        sheets(n_foot, 1, 9, SK_DARK, 1, NULL);
        s_shape.y = .60f, ball((V3){0, -.53f, -.18f}, UP, .97f * BOOT, 0, PI, 6, SK_DARK, 0), s_shape.y = 1;
        s_rail = sole_line, s_fat = .11f, s_tufts = 0, sheets(fur_at, 1, 4, SK_TRIM, 1, NULL);
        for (int i = 0; i < 3; i++) ares_feather((V3){0, .34f - .20f * (float)i, .35f + .48f * (float)i}, (V3){0, -.42f, 1}, (V3){0, 1, .4f}, 1.05f, .62f - .06f * (float)i, i & 1 ? SK_METAL : SK_MAIN, 0);
    }
    /* his left arm in iron, feathers along it */
    sheets(ares_bracer, 1, 6, SK_MAIN, 1, sleeve_hang), s_mark_w = 4.42f, fur(ares_bracer_rim, 1, .085f, 0, SK_TRIM, sleeve_hang), s_mark_w = 6.58f, fur(ares_bracer_rim, 1, .075f, 0, SK_TRIM, sleeve_hang);
    side_(J_CUFF, 1);
    for (int i = 0; i < 3; i++) { const V3 p = hug_at(H_CUFF, 1, .45f + .42f * (float)i, 0, -.06f); ares_feather(p, (V3){-1.1f, .75f, 0}, (V3){.6f, 1, 0}, 1.05f, .24f, i & 1 ? SK_MAIN : SK_METAL, SK_TRIM); }
    /* and about his right one the serpent */
    side_(J_CUFF, -1);
    V3 was = {0, 0, 0};
    float wr = 0;
    for (int i = 0; i <= 46; i++) {
        const float q = (float)i / 46, g = 1.4f + 15.5f * q, al = 2.05f - 2.0f * q, r = .07f + .13f * sinf(PI * powf(.06f + .90f * q, .75f));
        const V3 p = hug_at(H_CUFF, -1, al, g, r * .55f - .16f);
        if (i) rod(was, p, (r + wr) / 2, i % 6 ? SK_TRIM : SK_LIGHT2);
        was = p, wr = r;
    }
    const V3 h = hug_at(H_CUFF, -1, -.05f, 16.9f, .04f), out = hug_out(H_CUFF, -1, 0, 16.9f), on = {-1, 0, 0};
    const V3 fwd = dot(sub(hug_at(H_CUFF, -1, 0, 0, 0), hug_at(H_CUFF, -1, 1, 0, 0)), on) > 0 ? on : mul(on, -1);
    ball(h, out, .26f, 0, PI, 6, SK_TRIM, 0);
    horn(h, unit(add(fwd, mul(out, .35f))), out, .80f, .1f, .24f, .15f, 5, SK_TRIM), horn(h, unit(add(fwd, mul(out, -.12f))), mul(out, -1), .66f, .1f, .19f, .08f, 4, SK_LIGHT2);
    for (int i = -1; i <= 1; i += 2) { const V3 sd = mul(cross(fwd, out), (float)i); ball(add(h, add(mul(out, .17f), add(mul(sd, .13f), mul(fwd, .18f)))), out, .075f, 0, PI, 4, SK_GLOW, 0), horn(add(h, add(mul(out, .12f), mul(sd, .13f))), unit(add(mul(fwd, -1), add(mul(out, .7f), mul(sd, .4f)))), out, .48f, .3f, .08f, .06f, 3, SK_TRIM); }
}
/* ---- his spear, its point red hot, and the bowl of his shield with the serpent the vase painters gave him */
static Spot ares_bowl(float a, float b) {
    const float g = 2 * PI * a, r = 2.45f * (1 - b), z = .78f * sqrtf(fabsf(1 - .92f * r * r / (2.45f * 2.45f))) - .22f;
    return (Spot){{cosf(g) * r - .15f, sinf(g) * r - .10f, -2.85f - z}, a, b};
}
static Rail ares_snake(float a) {
    const float y = 1.55f - 3.0f * a, x = 1.05f * sinf(a * 8.6f + .2f) * (.55f + .45f * sinf(PI * (.10f + .80f * a))), r = sqrtf(x * x + y * y);
    return (Rail){{x - .15f, y - .10f, -2.85f - (.78f * sqrtf(fabsf(1 - .92f * r * r / 6.0f)) - .22f) - .05f}, {0, 0, -1}};
}
static void ares_arms_of_war(void) {
    chest_();
    const int first = s_nstrip;
    const V3 a = {3.1f, -5.2f, -2.70f}, b = {-3.0f, 6.3f, -2.70f}, v = unit(sub(b, a)), w = unit(cross(v, BACK));
    rod(a, b, .15f, SK_DARK);
    for (int i = 0; i < 4; i++) ring(add(b, mul(v, -.25f - .30f * (float)i)), v, -.09f, .09f, .20f, .09f, i & 1 ? SK_ACCENT : SK_TRIM);
    horn(b, v, BACK, 2.9f, 0, .50f, .13f, 7, SK_MAIN), horn(b, v, BACK, 2.55f, 0, .27f, .17f, 7, SK_LIGHT1), horn(b, v, BACK, 1.9f, 0, .10f, .21f, 6, SK_GLOW);
    for (int i = -1; i <= 1; i += 2) horn(add(b, mul(v, .10f)), unit(add(mul(w, (float)i), mul(v, -.25f))), v, .95f, 1.0f, .16f, .10f, 5, SK_MAIN);
    horn(a, mul(v, -1), BACK, 1.1f, 0, .20f, .20f, 4, SK_TRIM);
    sheets(ares_bowl, 2, 7, SK_MAIN, -1, NULL);
    ring((V3){-.15f, -.10f, -2.90f}, AHEAD, -.10f, .16f, 2.62f, .34f, SK_TRIM);
    disc((V3){-.15f, -.10f, -2.72f}, AHEAD, 2.5f, 2.5f, .03f, SK_DARK, SK_DARK);
    for (int i = 0; i < 20; i++) { const float g = 2 * PI * (float)i / 20; ball((V3){cosf(g) * 2.52f - .15f, sinf(g) * 2.52f - .10f, -3.02f}, BACK, .085f, 0, PI / 2, 3, SK_DARK, 0); }
    fur(ares_snake, 4, .24f, 9, SK_TRIM, NULL);
    const V3 h = ares_snake(0).o, n = {.55f, .75f, -.1f};
    horn(add(h, (V3){-.1f, -.1f, 0}), unit(n), BACK, .85f, 0, .32f, .20f, 5, SK_TRIM), ball(add(h, (V3){.06f, .10f, -.17f}), BACK, .085f, 0, PI, 4, SK_GLOW, 0);
    horn(add(h, mul(n, .62f)), unit(add(n, (V3){.3f, 0, 0})), DOWN, .55f, .6f, .05f, .05f, 3, SK_LIGHT1), horn(add(h, mul(n, .62f)), unit(add(n, (V3){-.3f, .2f, 0})), UP, .5f, .5f, .05f, .05f, 3, SK_LIGHT1);
    for (int i = first; i < s_nstrip; i++) for (int k = 0; k < s_strip[i].nv; k++) s_strip[i].p[k].z += .50f + .13f * s_strip[i].p[k].y;      /* (laid on him as his cloak falls, not upright behind it) */
}
static void w_ares(int k) {
    (void)k;
    ares_flesh(), ares_dress(), ares_feathers(), ares_armour(), ares_helm(), ares_arms_of_war();
}
