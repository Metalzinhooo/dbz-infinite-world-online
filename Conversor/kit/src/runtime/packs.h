/* What the packs' clothes are made of (suit.h includes it, after demons.h): pieces for the head, the back, the arms and the legs,
   in the measure and the spaces that demons.h tells of. Then the astronauts (space.h), the desert's (desert.h), the city's of neon (cyber.h), the druids (druid.h). */
static void waistband(int buckle, int cloth, float down) {
    joint_(J_HIPS);
    s_shape.y = .82f;
    if (s_who != 29) ring((V3){0, 1.75f, .02f}, UP, 0, .42f, 1.92f, .2f, SK_DARK);      /* (the fat Buu has a belt, and trousers wider than any) */
    s_shape.y = 1;
    if (buckle) disc((V3){0, 1.96f, 1.48f}, AHEAD, .52f, .45f, .26f, SK_TRIM, buckle);
    if (down > 0) {
        shell((V3){0, 0, .1f}, -.34f, .34f, 1.8f - down, 1.95f, 2.0f, 1.8f, 1.8f, 1.5f, cloth, SK_TRIM);
        shell((V3){0, 0, -.1f}, PI - .5f, PI + .5f, 1.7f - down, 1.95f, 2.0f, 1.8f, 1.75f, 1.45f, cloth, SK_TRIM);
    }
}
/* a globe of glass around his whole head, on its collar */
static void bowl(float r, float up) {
    s_bone = SKULL;
    const V3 c = {0, up, -.1f};
    s_glass = 0x24;
    ball(c, UP, r, 0, 2.35f, 8, SK_GLASS, 0);
    s_glass = 0x60;
    gleam(c, AHEAD, r + .02f, .95f, .22f, 1.8f, 2.9f, SK_GLOW);
    gleam(c, AHEAD, r + .02f, .62f, .10f, 2.0f, 2.7f, SK_GLOW);
    s_glass = 0;
    const float y = up + r * cosf(2.35f), w = r * sinf(2.35f);
    ring((V3){0, y, -.1f}, UP, -.12f, .26f, w + .05f, .2f, SK_TRIM);
    ring((V3){0, y - .2f, -.1f}, UP, -.22f, .12f, w + .12f, .3f, SK_SILVER);
}
static void visor(float y0, float y1, int color) {              /* over his eyes */
    s_bone = SKULL;
    s_glass = 0x58;
    plate((V3){0, 0, 0}, -1.2f, 1.2f, y0, 1.13f, 1.30f, y1, 1.15f, 1.32f, color);
    s_glass = 0x74;
    plate((V3){0, 0, 0}, -.9f, -.35f, y0 + .08f, 1.15f, 1.33f, y1 - .06f, 1.17f, 1.35f, SK_GLOW);
    s_glass = 0;
    shell((V3){0, 0, 0}, -1.3f, 1.3f, y1, 1.16f, 1.33f, y1 + .16f, 1.17f, 1.31f, SK_TRIM, SK_TRIM);
}
static void cups(float r, float mast, int face) {               /* over his ears, with an antenna on each */
    s_bone = SKULL;
    for (int d = -1; d <= 1; d += 2) {
        disc(vx(d, 1.02f, .72f, -.12f), vx(d, 1, 0, 0), r, r * .82f, .34f, SK_MAIN, face);
        ring(vx(d, 1.02f, .72f, -.12f), vx(d, 1, 0, 0), .06f, .2f, r * 1.05f, .1f, SK_TRIM);
        if (mast > 0) {
            horn(vx(d, 1.22f, .95f, -.2f), vx(d, .28f, 1, -.3f), BACK, mast, .2f, .09f, .09f, 3, SK_METAL);
            ball(add(vx(d, 1.22f, .95f, -.2f), mul(unit(vx(d, .28f, 1, -.42f)), mast)), UP, .15f, 0, PI, 3, SK_LIGHT1, 0);
        }
    }
}
/* what he carries: a box, two tanks, jets under them */
static void pack(float h, int face, int tank, float fire) {
    joint_(J_CHEST);
    block((V3){0, .1f, -1.1f}, BACK, 1.1f, h, 1.0f, SK_MAIN, face);
    for (int d = -1; d <= 1; d += 2) {
        const V3 o = vx(d, 1.25f, -h, -1.75f);
        band(o, UP, (float[]){0, .4f}, (float[]){1.7f * h, .4f}, (float[]){0, 1}, (float[]){0, 1}, tank);
        ball(add(o, (V3){0, 1.7f * h, 0}), UP, .4f, 0, PI / 2, 3, SK_ACCENT, 0);
        ring(o, UP, .4f, .62f, .44f, .1f, SK_TRIM);
        disc(o, DOWN, .28f, .46f, .45f, SK_METAL, SK_GLOW);
        if (fire > 0) {
            s_wave = SWAY;
            horn(add(o, (V3){0, -.4f, 0}), DOWN, BACK, fire, .15f, .34f, .34f, 5, P_RAY);
            horn(add(o, (V3){0, -.4f, 0}), DOWN, BACK, fire * .55f, .1f, .2f, .2f, 4, SK_GLOW);
            s_wave = 0;
        }
    }
}
static void breast(int face, int kind) {                        /* a panel on his chest; kind 1: a cuirass round it */
    joint_(J_CHEST);
    if (kind) {
        for (int d = -1; d <= 1; d += 2) shell((V3){0, 0, .02f}, d > 0 ? .10f : -1.15f, d > 0 ? 1.15f : -.10f, -.15f, 2.08f, 1.98f, 1.35f, 1.92f, 1.80f, SK_MAIN, SK_TRIM);
        for (int i = 0; i < 2; i++) shell((V3){0, 0, .02f}, -.75f, .75f, -.85f + .36f * (float)i, 1.84f + .1f * (float)i, 1.74f + .08f * (float)i, -.53f + .36f * (float)i, 1.92f + .1f * (float)i, 1.82f + .08f * (float)i, SK_DARK, SK_METAL);
    }
    disc((V3){0, .65f, 1.38f}, AHEAD, .44f, .38f, kind ? .62f : .34f, SK_TRIM, face);
}
/* the shoulders: 0 a round one with a lamp, 1 two plates, 2 a box with a face, 3 a ring alone */
static void pads(int kind, float big, int face, int only) {
    for (int d = -1; d <= 1; d += 2) {
        if (only && only != d) continue;
        side_(J_SHOULDER_HALF, d);
        const V3 ax = vx(d, .6f, 1, 0), o = vx(d, .22f, .05f, 0);
        if (kind == 3) { ring(o, ax, .1f, .42f, 1.22f * big, .24f, SK_TRIM); continue; }
        for (int i = 0; i < (kind == 1 ? 2 : 1); i++) {
            const V3 a = unit(vx(d, .55f + .5f * (float)i, 1 - .3f * (float)i, 0)), q = add(o, vx(d, .32f * (float)i, -.24f * (float)i, 0));
            ball(q, a, (1.32f - .08f * (float)i) * big, 0, 1.2f, 4, i ? SK_ACCENT : SK_MAIN, 0);
            ring(q, a, .36f * big, .54f * big, (1.32f - .08f * (float)i) * big, .15f, SK_TRIM);
        }
        const V3 top = add(o, mul(unit(ax), 1.22f * big));
        if (kind == 0) disc(top, ax, .4f * big, .32f * big, .3f, SK_METAL, face);
        if (kind == 2) block(top, ax, .58f * big, .58f * big, .5f, SK_ACCENT, face);
    }
}
/* the forearms: a cuff with its rings, on it a small screen; blade: off the elbow; claws: over the hand */
static void cuffs(int color, int face, float claws, float blade) {
    for (int d = -1; d <= 1; d += 2) {
        side_(J_CUFF, d);
        const V3 ax = vx(-d, 1, 0, 0);
        band((V3){0, 0, 0}, ax, (float[]){.0f, .74f}, (float[]){1.8f, 1.0f}, (float[]){-.12f, 1}, (float[]){-.12f, 1}, color);
        ring((V3){0, 0, 0}, ax, -.12f, .16f, .84f, .2f, SK_TRIM);
        ring((V3){0, 0, 0}, ax, 1.7f, 1.95f, 1.06f, .22f, SK_SILVER);
        if (face) block(vx(-d, .95f, .78f, 0), UP, .42f, .34f, .2f, SK_METAL, face);
        if (blade > 0) horn((V3){(float)-d * 1.0f, .8f, -.2f}, vx(-d, .8f, .75f, -.3f), BACK, blade, .5f, .08f, .34f, 5, P_BLADE);
        side_(J_WRIST, d);
        for (int i = -1; claws > 0 && i <= 1; i++) horn((V3){(float)d * .25f, .62f, .05f + .34f * (float)i}, vx(d, 1, .22f, .10f * (float)i), DOWN, claws, .42f, .07f, .16f, 4, P_BLADE);
    }
}
static void greaves(int color, int face, float fin) {
    for (int d = -1; d <= 1; d += 2) {
        side_(J_SHIN, d);
        shell((V3){0, .1f, .05f}, -1.35f, 1.35f, .35f, 1.02f, 1.12f, 3.2f, 1.22f, 1.25f, color, SK_TRIM);
        shell((V3){0, 0, 0}, -1.4f, 1.4f, 3.0f, 1.41f, 1.43f, 3.3f, 1.41f, 1.43f, SK_SILVER, SK_SILVER);      /* (open behind: his knee folds there) */
        if (face) block((V3){0, 1.9f, 1.05f}, AHEAD, .38f, .5f, .22f, SK_ACCENT, face);
        if (fin > 0) horn(vx(d, 1.0f, 2.2f, -.2f), vx(d, .9f, .5f, -.6f), UP, fin, .5f, .08f, .4f, 4, P_BLADE);
        side_(J_KNEE, d);
        ball((V3){0, -.05f, s_knee}, AHEAD, .84f, 0, 1.15f, 3, SK_ACCENT, 0);
        ring((V3){0, -.05f, s_knee}, AHEAD, .24f, .4f, .8f, .14f, SK_TRIM);
    }
}
/* a ring or worlds that would go round his body, for his arms and legs to go through as he fights: behind his back they go, upright */
static void behind(V3 *o, V3 *ax, float *r) {
    if (s_bone != JOINTED + J_CHEST || ax->y < .7f) return;
    if (o->z > -2) *o = (V3){0, .7f, -2.6f}, *r *= .70f;
    *ax = (V3){ax->x * .5f, .18f, 1};
}
/* a ring around o, whole, of radius r and w wide, flat as Saturn's */
static void saturn(V3 o, V3 ax, float r, float w, int in_, int out) {
    const int was = s_seg;
    s_seg = SEG;
    s_wave = FLOAT;
    behind(&o, &ax, &r);
    ax = unit(ax);
    band(o, ax, (float[]){.03f, r}, (float[]){.03f, r + w * .6f}, (float[]){1, 0}, (float[]){1, 0}, in_);
    band(o, ax, (float[]){.03f, r + w * .66f}, (float[]){.03f, r + w}, (float[]){1, 0}, (float[]){1, 0}, out);
    band(o, ax, (float[]){-.03f, r}, (float[]){-.03f, r + w * .6f}, (float[]){-1, 0}, (float[]){-1, 0}, in_);
    band(o, ax, (float[]){-.03f, r + w * .66f}, (float[]){-.03f, r + w}, (float[]){-1, 0}, (float[]){-1, 0}, out);
    s_wave = 0;
    s_seg = was;
}
/* small worlds, n of them, about him */
static void worlds(V3 o, V3 ax, float r, int n, float size, int a, int b) {
    behind(&o, &ax, &r);
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    s_wave = FLOAT;
    for (int i = 0; i < n; i++) {
        const float t = 2 * PI * (float)i / (float)n + .4f, s = size * (i % 3 == 0 ? 1.25f : i % 3 == 1 ? .75f : 1);
        const V3 p = add(o, mul(add(mul(u, cosf(t)), mul(v, sinf(t))), r));
        ball(p, UP, s, 0, PI, 5, i & 1 ? a : b, 0);
        if (i % 3 == 0) ring(p, (V3){.3f, 1, .2f}, -.03f, .03f, s * 1.6f, s * .3f, SK_TRIM);
    }
    s_wave = 0;
}