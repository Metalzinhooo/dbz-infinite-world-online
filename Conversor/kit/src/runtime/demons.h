/* The demons' pieces (suit.h includes it): one skin, SKIN_DEMON, that dresses each of these fighters his own way, and otherwise
   again at each of his forms, those too that the game shows with the same model. All of one family: dark plates, horns of
   bone, something that burns; and each his own: the ember, the bat king, the titan, the elder, the imp, the fallen one, the
   ice samurai, the monk, the king of a false hell, the scarab, the lord. Goku's third and fourth are suit.h's.
   A piece is fixed to a joint (JOINTED + J_...) or to the skull (SKULL), in the axes of the model as made (his arms straight
   out: x to his left, y up, z ahead), in Goku's measure: demon_size() makes it the fighter's. */
enum { SKULL = 199, JOINTED = 200 };
enum { FLAP_R = 90, FLAP_L, SWAY, FLOAT, SPIN, SPIN_BACK, SPIN_ARM, DRIFT };                  /* how a strip moves (Strip.wave) */
static void joint_(int j) { s_bone = JOINTED + j; }
static void side_(int j, int d) { s_bone = JOINTED + j + (d > 0 ? SIDE : 0); }
static V3 vx(int d, float x, float y, float z) { return (V3){(float)d * x, y, z}; }

/* a sheet between four edges, seen from both sides: f(a, b) its places, its picture's u along a, v along b */
typedef V3 (*Leaf)(const void *arg, float a, float b);
static void leaf(Leaf f, const void *arg, int cols, int color) {
    enum { STEPS = 7 };
    for (int c = 0; c < cols; c++)
        for (int back = 0; back < 2; back++) {
            Strip *s = strip_new(color, 2 * (STEPS + 1));
            for (int k = 0; k <= STEPS; k++)
                for (int i = 0; i < 2; i++) {
                    const float a = (float)(c + i) / (float)cols, b = (float)k / STEPS, e = .02f;
                    const V3 p = f(arg, a, b), da = sub(f(arg, a + e, b), f(arg, a - e, b)), db = sub(f(arg, a, b + e), f(arg, a, b < e ? 0 : b - e));
                    V3 n = unit(cross(da, db));
                    if (dot(n, n) < .5f) n = (V3){0, 0, 1};
                    if (back) n = mul(n, -1);
                    s->p[2 * k + i] = add(p, mul(n, .02f)), s->n[2 * k + i] = n;
                    s->uv[2 * k + i][0] = a, s->uv[2 * k + i][1] = b;
                }
            wind(s);
        }
}
/* a bat's wing: a bone from his back to its elbow, fingers from there, skin between them, cut in at its edge */
typedef struct { V3 root, from, a, b; float in, belly; } Web;
static V3 web_at(const void *arg, float a, float b) {
    const Web *w = arg;
    const V3 t = add(mul(w->a, 1 - a), mul(w->b, a)), n = {0, 0, -1};
    const float s = sinf(PI * (a < 0 ? 0 : a > 1 ? 1 : a));
    const V3 from = add(mul(w->from, 1 - a), mul(w->root, a));
    return add(add(from, mul(sub(t, from), b * (1 - w->in * s))), mul(n, w->belly * s * b));
}
static void bat_wing(int d, V3 root, float size, float lift, int fingers, int skin, int bone) {
    const V3 elbow = add(root, mul(vx(d, 1.35f, 1.55f + lift, -.75f), size));
    s_wave = d > 0 ? FLAP_L : FLAP_R;
    horn(root, sub(elbow, root), UP, sqrtf(dot(sub(elbow, root), sub(elbow, root))) * 1.02f, -.15f, .22f * size, .22f * size, 3, bone);
    ball(elbow, UP, .2f * size, 0, PI, 3, bone, 0);
    horn(elbow, vx(d, .15f, 1, .2f), vx(d, 1, 0, 0), .85f * size, .7f, .1f * size, .12f * size, 3, P_HORN);      /* its thumb */
    V3 tip[6];
    for (int i = 0; i < fingers; i++) {
        const float q = (float)i / (float)(fingers - 1), a = 1.02f + .25f * lift - 2.05f * q, l = size * (3.9f - .3f * q - 1.1f * q * q);
        tip[i] = add(elbow, mul(vx(d, cosf(a), sinf(a), -.22f - .1f * q), l));
        horn(elbow, sub(tip[i], elbow), DOWN, l * 1.03f, 0, .075f * size, .075f * size, 3, bone);
    }
    for (int i = 0; i + 1 < fingers; i++) {
        const Web w = {elbow, elbow, tip[i], tip[i + 1], .24f, .22f * size};
        leaf(web_at, &w, 2, skin);
    }
    const Web last = {add(root, vx(d, .1f, -1.2f * size, -.1f)), elbow, tip[fingers - 1], add(root, vx(d, .25f, -1.9f * size, -.2f)), .2f, .15f * size};
    leaf(web_at, &last, 2, skin);
    s_wave = 0;
}
/* a wing of blades, as feathers in a fan: from is the angle of the first, to that of the last */
static void blade_wing(int d, V3 root, float size, float from, float to, int n, int color, int under) {
    s_wave = d > 0 ? FLAP_L : FLAP_R;
    for (int i = 0; i < n; i++) {
        const float q = n > 1 ? (float)i / (float)(n - 1) : 0, a = from + (to - from) * q, l = size * (4.6f - 2.2f * q);
        const V3 o = add(root, vx(d, .35f + .25f * q, .5f * sinf(a), -.1f * q)), to_ = vx(d, cosf(a), sinf(a), -.42f);
        horn(o, to_, UP, l, .32f, .06f * size, .30f * size, 4, color);
        if (i + 1 < n) horn(o, vx(d, cosf(a - .16f), sinf(a - .16f), -.34f), UP, l * .6f, .3f, .05f * size, .22f * size, 3, under);
    }
    s_wave = 0;
}
/* a cape in rags: from his shoulders down */
static V3 rags_at(const void *arg, float a, float b) {
    const float *k = arg, x = a * 2 - 1, cut = .10f * (float)fabs(sinf(a * 22)) + .06f * sinf(a * 9);
    const float w = k[0] + k[1] * b, down = k[2] * b * (1 - cut * b), t = x * 1.15f;
    return (V3){sinf(t) * w, 1.75f - down - .30f * x * x * (1 - b), -.35f - cosf(t) * (1.05f + k[3] * b)};
}
static void rags(float wide, float more, float tall, float out, int color) {
    const float k[4] = {wide, more, tall, out};
    joint_(J_CHEST);
    s_wave = SWAY;
    leaf(rags_at, k, 6, color);
    s_wave = 0;
}
/* a pair of horns at his temples. kind: 0 up, 1 a bull's, 2 a ram's, 3 a dragon's, swept back */
static void temples(int kind, float h, float r, int color) {
    s_bone = SKULL;
    for (int d = -1; d <= 1; d += 2) {
        const V3 o = vx(d, .84f, 1.62f, .15f);
        if (kind == 0) horn(o, vx(d, .55f, 1, .25f), BACK, h, .75f, r, r, 5, color);
        if (kind == 1) horn(o, vx(d, 1, .12f, .1f), UP, h, 1.45f, r, r, 7, color);
        if (kind == 2) horn(vx(d, .82f, 1.62f, -.1f), vx(d, .65f, .75f, -.6f), vx(d, .35f, -.7f, .55f), h, 4.1f, r, r * 1.25f, 10, color);
        if (kind == 3) horn(o, vx(d, .42f, .62f, -.7f), UP, h, .85f, r, r * 1.15f, 6, color);
    }
}
/* a band about his brow with n horns, the middle one the tallest */
static void crown(int n, float h, int band_, int color) {
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.35f, 1.35f, 1.38f, 1.12f, 1.24f, 1.66f, 1.14f, 1.22f, band_, SK_TRIM);
    for (int i = 0; i < n; i++) {
        const float a = n > 1 ? -1.15f + 2.3f * (float)i / (float)(n - 1) : 0, m = 1 - .55f * fabsf(a) / 1.15f;
        horn((V3){sinf(a) * 1.08f, 1.58f, cosf(a) * 1.16f}, (V3){sinf(a) * .45f, 1, cosf(a) * .30f}, BACK, h * m, .45f, .13f, .17f, 4, color);
    }
}
static void third_eye(void) {
    s_bone = SKULL;
    s_shape.x = .8f, s_shape.y = 1.25f;
    disc((V3){0, 1.62f, 1.12f}, unit((V3){0, .18f, 1}), .23f, .2f, .1f, SK_DARK, P_BOLT);
    s_shape.x = s_shape.y = 1;
}
/* what burns in his chest, with n thorns around it */
static void heart(float y, float z, float r, int n, int color) {
    joint_(J_CHEST);
    disc((V3){0, y, z}, AHEAD, r, r * .84f, .24f, SK_METAL, P_CORE);
    for (int i = 0; i < n; i++) {
        const float a = PI * 2 * (float)i / (float)n + PI / 2;
        const V3 d = {cosf(a), sinf(a), 0};
        horn(add((V3){0, y, z + .08f}, mul(d, r * .86f)), d, AHEAD, r * (i ? 1.0f : 1.5f), .45f, .1f, .1f, 2, color);
    }
}
static void ribs(int n) {
    joint_(J_CHEST);
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < n; i++)
            horn(vx(d, 1.95f - .12f * (float)i, .55f - .56f * (float)i, .35f), vx(d, .30f, .12f, 1), vx(-d, 1, 0, 0), 2.3f - .15f * (float)i, 1.45f, .15f, .2f, 5, P_HORN);
}
static void spine(int n, float h, int color) {
    joint_(J_CHEST);
    for (int i = 0; i < n; i++)
        horn((V3){0, 1.55f - .85f * (float)i, -1.25f}, (V3){0, .6f, -1}, DOWN, h * (1 - .13f * (float)i), .7f, .15f, .36f, 4, color);
}
/* the shoulders. kind: 0 a plate with a thorn, 1 a skull with tusks, 2 a samurai's, in rows, 3 crystals */
static void shoulders(int kind, float big, int only) {
    for (int d = -1; d <= 1; d += 2) {
        if (only && only != d) continue;
        side_(J_SHOULDER_HALF, d);
        const V3 ax = vx(d, .55f, 1, 0);
        if (kind != 2) {
            s_shape.x = 1.05f;
            ball(vx(d, .25f, .05f, 0), ax, 1.32f * big, 0, 1.2f, 4, kind == 1 ? P_SCALE : kind == 3 ? P_STRIPE : P_PANEL, 0);
            s_shape.x = 1;
            ring(vx(d, .25f, .05f, 0), ax, .36f * big, .56f * big, 1.32f * big, .16f, SK_TRIM);
        }
        if (kind == 0) {
            horn(vx(d, .75f, 1.0f * big, 0), vx(d, .55f, 1, 0), vx(d, -1, .2f, 0), 1.7f * big, .7f, .24f, .28f, 5, P_HORN);
            horn(vx(d, 1.15f, .65f * big, .1f), vx(d, 1, .55f, .1f), UP, 1.1f * big, .6f, .18f, .2f, 4, P_HORN);
        }
        if (kind == 1) {
            const V3 o = vx(d, .85f * big, .72f * big, .55f * big), f = unit(vx(d, .55f, .42f, 1));
            disc(o, f, .74f * big, .62f * big, .62f * big, P_HORN, P_SCREEN);
            for (int i = -1; i <= 1; i += 2) {
                horn(add(o, vx(d, .38f * (float)i * big, .42f * big, .25f)), vx(d, .5f * (float)i, 1, -.1f), BACK, 1.25f * big, .8f, .13f, .15f, 4, P_HORN);
                horn(add(o, vx(d, .26f * (float)i * big, -.42f * big, .5f)), vx(d, .15f * (float)i, -.7f, 1), UP, .7f * big, 1.1f, .09f, .1f, 3, SK_TRIM);
            }
        }
        if (kind == 2)
            for (int i = 0; i < 4; i++) {
                const float k = (float)i;
                const V3 a = unit(vx(d, .35f + .38f * k, 1.0f - .16f * k, 0)), o = vx(d, .02f + .30f * k, .12f - .22f * k, 0);
                s_shape.x = 1.12f;
                ball(o, a, (1.42f - .07f * k) * big, .1f, 1.08f, 3, i & 1 ? P_PANEL : P_SCALE, 0);
                s_shape.x = 1;
                ring(o, a, (.60f - .03f * k) * big, (.76f - .03f * k) * big, (1.34f - .07f * k) * big, .12f, SK_TRIM);
            }
        if (kind == 3)
            for (int i = 0; i < 6; i++) {
                static const float k[6][4] = {{.4f, 1, 0, 2.3f}, {.9f, .8f, .5f, 1.7f}, {.8f, .7f, -.7f, 1.8f}, {-.1f, 1, -.6f, 1.5f}, {1, .25f, .1f, 1.3f}, {.2f, 1, .7f, 1.1f}};
                const V3 t = unit(vx(d, k[i][0], k[i][1], k[i][2]));
                horn(add(vx(d, .25f, .05f, 0), mul(t, 1.05f * big)), t, UP, k[i][3] * big, .12f, .26f * big, .26f * big, 2, P_RAY);
            }
    }
}
/* the forearms: a bracer with its rings; claws of h over the hand, a blade of b off the elbow */
static void arms(int color, float claws, float blade) {
    for (int d = -1; d <= 1; d += 2) {
        side_(J_CUFF, d);
        const V3 ax = vx(-d, 1, 0, 0);                       /* (back to the elbow) */
        band((V3){0, 0, 0}, ax, (float[]){.05f, .76f}, (float[]){1.75f, 1.0f}, (float[]){-.12f, 1}, (float[]){-.12f, 1}, color);
        ring((V3){0, 0, 0}, ax, -.08f, .2f, .84f, .2f, SK_TRIM);
        ring((V3){0, 0, 0}, ax, 1.6f, 1.88f, 1.06f, .22f, SK_TRIM);
        if (blade > 0) horn((V3){(float)-d * 1.0f, .8f, -.2f}, vx(-d, .8f, .75f, -.3f), BACK, blade, .5f, .08f, .34f, 5, P_BLADE);
        side_(J_WRIST, d);
        for (int i = -1; claws > 0 && i <= 1; i++)
            horn((V3){(float)d * .25f, .62f, .05f + .34f * (float)i}, vx(d, 1, .22f, .10f * (float)i), DOWN, claws, .42f, .07f, .16f, 4, P_BLADE);
    }
}
static float s_knee = .72f;                                 /* how far ahead the knee is: less in tight clothes */
static void legs(int color, float thorn) {
    for (int d = -1; d <= 1; d += 2) {
        side_(J_SHIN, d);
        shell((V3){0, .1f, .05f}, -1.35f, 1.35f, .35f, 1.02f, 1.12f, 3.2f, 1.22f, 1.25f, color, SK_TRIM);
        side_(J_KNEE, d);
        ball((V3){0, -.05f, s_knee}, AHEAD, .84f, 0, 1.15f, 3, SK_ACCENT, 0);
        if (thorn > 0) horn((V3){0, .1f, s_knee + .7f}, (V3){0, .75f, .8f}, BACK, thorn * 1.15f, .5f, .22f, .28f, 4, P_HORN);
    }
}
/* his belt and what hangs from it, before and behind; what is on it a picture */
static void belt(int buckle, int cloth, float down) {
    joint_(J_HIPS);
    s_shape.y = .82f;
    if (s_who != 29) ring((V3){0, 1.75f, .02f}, UP, 0, .42f, 1.92f, .2f, SK_DARK);      /* (the fat Buu has a belt, and trousers wider than any) */
    s_shape.y = 1;
    disc((V3){0, 1.96f, 1.48f}, AHEAD, .56f, .48f, .26f, SK_TRIM, buckle);
    for (int d = -1; d <= 1; d += 2) horn(vx(d, .42f, 2.2f, 1.55f), vx(d, 1, .55f, .1f), UP, .8f, .9f, .1f, .1f, 3, P_HORN);
    if (down > 0) {
        shell((V3){0, 0, .1f}, -.34f, .34f, 1.8f - down, 1.95f, 2.0f, 1.8f, 1.8f, 1.5f, cloth, SK_TRIM);
        shell((V3){0, 0, -.1f}, PI - .5f, PI + .5f, 1.7f - down, 1.95f, 2.0f, 1.8f, 1.75f, 1.45f, cloth, SK_TRIM);
    }
}
static void high_collar(float up, float open, int color) {
    joint_(J_CHEST);
    shell((V3){0, .1f, -.05f}, open, 2 * PI - open, 1.3f, 1.42f, 1.2f, 1.5f + up, 1.98f, 1.62f, color, SK_TRIM);
}
/* a tail with a spade at its end */
static void spade_tail(float size) {
    joint_(J_HIPS);
    s_wave = SWAY;
    horn((V3){0, 1.1f, -1.2f}, (V3){0, -.35f, -1}, UP, 5.2f * size, 2.0f, .19f * size, .19f * size, 10, SK_ACCENT);
    s_wave = 0;
}
/* a ring over his head, or behind it; broken: a gap in it */
static void halo(V3 o, V3 ax, float r, int broken, int color) {
    enum { N = 14 };
    ax = unit(ax);
    const V3 u = unit(cross(fabsf(ax.y) > .9f ? AHEAD : UP, ax)), v = cross(ax, u);
    s_wave = FLOAT;
    for (int i = 0; i < N; i++) {
        if (broken && (i == 3 || i == 4 || i == 9)) continue;
        const float a = 2 * PI * (float)i / N, b = 2 * PI * ((float)i + (broken ? .82f : 1.02f)) / N;
        const V3 p = add(o, mul(add(mul(u, cosf(a)), mul(v, sinf(a))), r)), q = add(o, mul(add(mul(u, cosf(b)), mul(v, sinf(b))), r));
        const V3 way = sub(q, p);
        band(p, way, (float[]){0, .17f}, (float[]){sqrtf(dot(way, way)), .17f}, (float[]){0, 1}, (float[]){0, 1}, color);
        if (i % 2 == 0) horn(p, sub(p, o), UP, .75f, .2f, .12f, .12f, 2, color);
    }
    s_wave = 0;
}
/* n lights that go with him, in an arch at his back */
static void orbs(int n, float r, float size) {
    joint_(J_CHEST);
    s_wave = FLOAT;
    for (int i = 0; i < n; i++) {
        const float a = -.55f + (PI + 1.1f) * (float)i / (float)(n - 1);
        const V3 o = {cosf(a) * r, 1.0f + sinf(a) * r, -1.9f};
        horn(add(o, (V3){0, -.1f, 0}), UP, (V3){i & 1 ? 1 : -1, 0, 0}, size * 4.0f, .7f, size, size, 5, SK_LIGHT1);
        horn(add(o, (V3){size * .5f, 0, 0}), (V3){.5f, 1, 0}, (V3){-1, 0, 0}, size * 2.2f, .8f, size * .5f, size * .5f, 4, SK_LIGHT1);
        ball(add(o, (V3){0, -.05f, size * .55f}), UP, size * .62f, 0, PI, 4, SK_LIGHT2, 0);       /* (a flame around a light) */
        ball(sub(o, (V3){0, .1f, 0}), DOWN, size, 0, PI / 2, 3, SK_LIGHT1, 0);
    }
    s_wave = 0;
}
/* rays of fire behind his shoulders, as the third's sun has */
static void rays(int n, float l, int color) {
    joint_(J_CHEST);
    disc((V3){0, .8f, -1.25f}, BACK, .75f, .62f, .34f, SK_TRIM, P_CORE);
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < n; i++) {
            const float a = .98f - .44f * (float)i;
            horn(vx(d, .5f, .8f + .4f * sinf(a), -1.4f), vx(d, cosf(a), sinf(a), -.28f), (V3){0, 1, .3f}, l * (1 - .13f * (float)i), .35f, .10f, .44f, 5, i & 1 ? P_RAY : color);
        }
}

/* ---- each of them, k his form */
static void demon_goku(int k) {
    temples(0, 1.5f + .35f * (float)k, .17f, P_HORN);
    heart(.9f, 1.42f, .42f, 6, P_HORN);
    shoulders(0, .95f + .05f * (float)k, k ? 0 : 1);
    if (k) rays(1 + k, 3.6f + 1.15f * (float)k, P_BLADE);
    if (k == 3) temples(3, 2.6f, .2f, P_HORN), spine(3, 1.6f, P_BLADE), ribs(3);
    belt(P_CORE, P_SCALE, 2.6f);
    arms(k > 1 ? P_STRIPE : P_SCALE, k > 1 ? 1.6f : 0, k ? 1.6f : 0);
    legs(P_SCALE, k ? 1.2f : 0);
}
static void demon_vegeta(int k) {                           /* the bat king */
    crown(5, 1.15f + .2f * (float)k, SK_TRIM, P_HORN);
    if (k == 3) temples(2, 4.4f, .3f, P_HORN);
    high_collar(1.0f, .95f, SK_MAIN);
    heart(.55f, 1.4f, .36f, 4, P_BLADE);
    shoulders(0, .95f, 0);
    joint_(J_CHEST);
    if (k == 0) rags(1.75f, 1.0f, 8.2f, 1.2f, P_VENT);
    else for (int d = -1; d <= 1; d += 2) bat_wing(d, vx(d, .5f, .9f, -1.3f), k == 1 ? 1.15f : k == 2 ? 1.6f : 1.75f, k == 3 ? .3f : 0, k == 1 ? 4 : 5, P_VENT, SK_DARK);
    belt(P_STAR, P_VENT, 0);
    arms(P_PANEL, k ? 1.4f : 0, 1.2f + .4f * (float)k);
    s_knee = .35f;
    legs(P_PANEL, .9f);
    s_knee = .72f;
}
static void demon_broly(int k) {                            /* the titan: green fire under stone */
    temples(1, k ? 5.0f : 4.0f, .36f, P_HORN);
    if (k) temples(3, 3.2f, .24f, P_HORN);
    joint_(J_CHEST);
    heart(k ? .5f : .75f, k ? 1.7f : 1.5f, .55f, 8, P_HORN);
    shoulders(3, k ? 1.15f : 1.0f, 0);
    spine(k ? 5 : 4, k ? 3.0f : 1.9f, P_RAY);
    if (k) {
        joint_(J_CHEST);
        for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 3; i++) horn(vx(d, .85f + .1f * (float)i, 1.1f - .8f * (float)i, -1.2f), vx(d, .7f, .8f - .3f * (float)i, -1), UP, 2.6f - .5f * (float)i, .15f, .28f, .28f, 2, P_RAY);
    }
    belt(P_SCREEN, P_SCALE, 0);
    arms(P_STRIPE, k ? 1.7f : 0, 0);
    for (int d = -1; d <= 1; d += 2) {                      /* his chains, broken */
        side_(J_CUFF, d);
        for (int i = 0; i < 4; i++) ring(vx(-d, .1f, -1.0f - .42f * (float)i, i & 1 ? .08f : -.08f), i & 1 ? AHEAD : (V3){1, 0, 0}, -.07f, .07f, .27f, .12f, SK_METAL);
    }
    legs(P_STRIPE, 1.3f);
}
static void demon_piccolo(int k) {                          /* the elder: horns of a ram, of a dragon, then his wings */
    if (k == 0) temples(2, 3.6f, .26f, P_HORN);
    if (k == 1) temples(3, 3.4f, .26f, P_HORN), temples(0, 1.2f, .14f, P_HORN);
    if (k == 2) temples(1, 3.6f, .27f, P_HORN), temples(3, 3.0f, .22f, P_HORN), third_eye();
    shoulders(1, k ? 1.05f : .95f, 0);
    if (k) heart(.75f, 1.5f, .45f, 6, P_HORN), spine(4, 1.6f + .3f * (float)k, P_HORN);
    if (k < 2) high_collar(k ? .9f : .55f, 1.05f, P_PANEL);
    joint_(J_CHEST);
    if (k == 0) rags(1.7f, .7f, 6.4f, .8f, P_VENT);
    if (k == 2) for (int d = -1; d <= 1; d += 2) bat_wing(d, vx(d, .5f, .9f, -1.3f), 1.6f, .15f, 5, P_VENT, P_HORN);
    if (k) ribs(3);
    belt(P_SCREEN, P_SCALE, 2.8f);
    arms(P_SCALE, k ? 1.6f : 0, k == 2 ? 2.2f : 0);
    legs(P_SCALE, k ? 1.4f : .8f);
}
static void demon_kid(int k) {                              /* the imp */
    temples(0, k ? 2.0f : 1.1f, k ? .22f : .17f, P_HORN);
    joint_(J_CHEST);
    for (int d = -1; d <= 1; d += 2) bat_wing(d, vx(d, .45f, .8f, -1.2f), k ? 1.35f : .78f, 0, 4, P_VENT, SK_ACCENT);
    spade_tail(k ? 1.25f : 1);
    heart(.9f, 1.35f, .4f, k ? 8 : 5, P_HORN);
    if (k) shoulders(0, .9f, 0), crown(3, .9f, SK_TRIM, P_BLADE);
    belt(P_SCREEN, P_SCALE, k ? 2.0f : 0);
    arms(P_SCALE, k ? 1.3f : 0, 0);
    legs(P_SCALE, k ? 1.1f : 0);
}
static void demon_gohan(int k) {                            /* the fallen one: a wing more each time, until his halo is whole */
    s_bone = SKULL;
    halo((V3){0, 3.9f, -.35f}, (V3){.18f, 1, -.25f}, 1.25f, k < 3, k == 3 ? SK_GLOW : SK_LIGHT1);
    if (k < 3) { s_bone = SKULL; horn((V3){.84f, 1.62f, .15f}, (V3){.7f, 1, .1f}, BACK, 1.7f + .4f * (float)k, .8f, .18f, .2f, 5, P_HORN); }
    else temples(3, 2.4f, .2f, P_HORN);
    joint_(J_CHEST);
    for (int d = -1; d <= 1; d += 2) {
        if (d > 0 || k >= 2) blade_wing(d, vx(d, .45f, .8f, -1.3f), k ? 1.15f : .75f, 1.15f, -.45f, k ? 6 : 4, P_BLADE, P_VENT);
        if (k == 3) blade_wing(d, vx(d, .45f, .1f, -1.3f), .8f, -.55f, -1.25f, 4, P_RAY, P_VENT);
        if (d < 0 && k < 2) for (int i = 0; i < 2; i++) horn(vx(d, .5f, .9f - .4f * (float)i, -1.2f), vx(d, 1, .7f - .6f * (float)i, -.8f), UP, 1.1f, .3f, .16f, .2f, 3, P_HORN);     /* (what is left of the other) */
    }
    heart(.85f, 1.4f, .4f, 4, P_BLADE);
    shoulders(0, .9f, k < 2 ? -1 : 0);
    belt(P_STAR, P_PANEL, 2.9f);
    arms(P_PANEL, 0, k ? 1.5f : 0);
    legs(P_PANEL, .7f);
}
static void demon_trunks(int k) {                           /* the ice samurai */
    s_bone = SKULL;
    shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.4f, 1.12f, 1.24f, 1.72f, 1.16f, 1.22f, SK_MAIN, SK_TRIM);
    for (int d = -1; d <= 1; d += 2) horn(vx(d, .16f, 1.7f, 1.22f), vx(d, .75f, 1, .1f), UP, 2.0f + .5f * (float)k, .75f, .07f, .24f, 6, P_BLADE);     /* the crescent on its front */
    disc((V3){0, 1.66f, 1.2f}, AHEAD, .22f, .17f, .16f, SK_TRIM, P_BOLT);
    if (k == 2) {                                            /* the mask */
        shell((V3){0, 0, 0}, -1.0f, 1.0f, -.35f, .82f, 1.12f, .45f, 1.04f, 1.26f, P_PANEL, SK_TRIM);
        for (int d = -1; d <= 1; d += 2) horn(vx(d, .34f, .05f, 1.12f), vx(d, .25f, 1, .55f), BACK, .75f, .5f, .08f, .09f, 3, P_HORN);
    }
    shoulders(2, 1, 0);
    joint_(J_CHEST);
    if (k) {
        for (int d = -1; d <= 1; d += 2)
            for (int i = 0; i < 2 + k; i++) {
                const float a = 1.3f - .4f * (float)i;
                horn(vx(d, .35f, .5f + .4f * sinf(a), -1.45f), vx(d, cosf(a), sinf(a), -.35f), UP, (k == 2 ? 5.0f : 3.6f) - .55f * (float)i, .12f, .1f, .34f, 3, i & 1 ? P_BLADE : P_RAY);
            }
    }
    shell((V3){0, 0, .05f}, -.95f, .95f, -1.1f, 1.72f, 1.42f, .95f, 1.95f, 1.62f, P_SCALE, SK_TRIM);
    belt(P_BOLT, P_SCALE, 0);
    joint_(J_HIPS);
    for (int i = 0; i < 5; i++) {                            /* the skirt of plates */
        const float a = -2.0f + 1.0f * (float)i;
        shell((V3){0, 0, 0}, a - .40f, a + .40f, -.75f, 2.3f, 2.05f, 1.75f, 1.86f, 1.55f, i & 1 ? P_PANEL : P_SCALE, SK_TRIM);
    }
    arms(P_PANEL, 0, k ? 2.0f : 0);
    legs(P_PANEL, k ? 1.0f : 0);
}
static void demon_krillin(int k) {                          /* the monk: one horn, beads of skulls; then the lights about him */
    s_bone = SKULL;
    horn((V3){0, 1.95f, .95f}, (V3){0, .8f, .75f}, UP, k ? 2.3f : 1.5f, .55f, .2f, .22f, 5, P_HORN);
    if (k) temples(0, 1.6f, .18f, P_HORN);
    joint_(J_CHEST);
    for (int i = 0; i < 13; i++) {
        const float a = PI * 2 * (float)i / 13, c = cosf(a), s = sinf(a), r = i ? .34f : .5f;
        const V3 o = {s * 1.55f, 1.55f - .95f * (c > 0 ? c : -.1f * c), .15f + c * 1.62f};
        if (i % 3) ball(o, UP, r, 0, PI, 4, SK_TRIM, 0);
        else disc(sub(o, mul((V3){s, 0, c}, .1f)), unit((V3){s, .1f, c}), r * 1.2f, r, .34f, P_HORN, P_SCREEN);
    }
    if (k) orbs(8, 3.6f, .42f), shoulders(1, .9f, 0);
    belt(P_CORE, P_SCALE, 2.6f);
    arms(P_STRIPE, 0, k ? 1.4f : 0);
    legs(P_STRIPE, k ? .9f : 0);
}
static void demon_hercule(int k) {                          /* the king of a hell of gold paint */
    temples(1, k ? 5.6f : 4.2f, .36f, P_HORN);
    if (k) crown(7, 1.7f, SK_TRIM, P_BLADE);
    joint_(J_CHEST);
    rags(1.85f, 1.3f, 8.6f, 1.4f, P_VENT);
    high_collar(k ? 1.5f : 1.0f, 1.0f, SK_ACCENT);
    if (k) for (int d = -1; d <= 1; d += 2) blade_wing(d, vx(d, .5f, .9f, -1.7f), 1.15f, 1.1f, -.4f, 6, P_BLADE, P_RAY);
    shoulders(1, k ? 1.15f : 1.0f, 0);
    belt(P_SCREEN, P_SCALE, 0);
    joint_(J_HIPS);                                          /* the champion's, larger than any */
    disc((V3){0, 1.9f, 1.5f}, AHEAD, .95f, .82f, .34f, SK_TRIM, P_SCREEN);
    for (int d = -1; d <= 1; d += 2) disc(vx(d, 1.15f, 1.9f, 1.15f), unit(vx(d, .6f, 0, 1)), .42f, .34f, .28f, SK_TRIM, P_CORE);
    arms(P_PANEL, k ? 1.8f : 0, 0);
    legs(P_PANEL, .9f);
}
static void demon_dabura(int k) {                           /* the lord */
    crown(5, k ? 2.0f : 1.1f, SK_TRIM, P_BLADE);
    temples(k ? 1 : 3, k ? 5.0f : 3.0f, k ? .34f : .26f, P_HORN);
    heart(.75f, 1.35f, .48f, 8, P_BLADE);
    shoulders(1, k ? 1.0f : .85f, 0);
    joint_(J_CHEST);
    if (k) for (int d = -1; d <= 1; d += 2) bat_wing(d, vx(d, .5f, .9f, -1.4f), 1.75f, .25f, 5, P_VENT, P_HORN);
    else spine(3, 1.5f, P_BLADE);
    belt(P_STAR, P_VENT, 2.6f);
    arms(P_STRIPE, k ? 1.7f : 0, 1.3f + .8f * (float)k);
    legs(P_STRIPE, 1.1f);
}
static void demon_cell(int k) {                             /* the scarab */
    s_bone = SKULL;
    horn((V3){0, 1.9f, .85f}, (V3){0, .7f, .9f}, UP, 2.2f + .35f * (float)k, 1.0f, .18f, .28f, 6, P_HORN);
    for (int d = -1; k > 1 && d <= 1; d += 2) horn(vx(d, .5f, 1.8f, .85f), vx(d, .6f, .8f, .5f), UP, 1.6f, .9f, .12f, .16f, 4, P_BLADE);
    joint_(J_CHEST);
    heart(.7f, 1.35f, .4f, 6, P_BLADE);
    for (int d = -1; d <= 1; d += 2)                         /* a beetle's jaws over his shoulders */
        horn(vx(d, 1.0f, 1.25f, -.4f), vx(d, .7f, .8f, .3f), vx(-d, .5f, 0, 1), 2.4f + .3f * (float)k, 1.7f, .16f, .26f, 6, P_HORN);
    shoulders(k > 1 ? 3 : 0, .9f, 0);
    if (k == 3) {
        joint_(J_CHEST);
        for (int d = -1; d <= 1; d += 2) blade_wing(d, vx(d, .5f, .9f, -1.4f), 1.25f, .95f, -.7f, 5, P_RAY, P_BLADE);
    }
    belt(P_CORE, P_SCALE, 0);
    arms(P_SCALE, k == 3 ? 1.8f : 0, 1.8f + .5f * (float)k);
    s_knee = .35f;
    legs(P_SCALE, 1.1f);
    s_knee = .72f;
}
/* what makes Goku's measure the fighter's (k_fit) */
static V3 demon_size(int who, int form, int bone) {
    const int f = k_fit_of[who][form < 0 ? 0 : form < 6 ? form : 5];
    const float *k = k_fit[f].head;
    int j = bone - JOINTED;
    if (bone != SKULL) {
        if (j >= J_END) j -= SIDE;
        if (j == J_SHOULDER || j == J_SHOULDER_HALF) return (V3){k_fit[f].pad, k_fit[f].pad, k_fit[f].pad};
        k = j == J_HIPS ? k_fit[f].waist : (j >= J_THIGH && j <= J_ANKLE) || (j >= J_THIGH_HALF && j != J_CUFF) ? k_fit[f].leg : j >= J_ARM ? k_fit[f].arm : k_fit[f].body;
    }
    return (V3){k[0], k[1], k[2]};
}
/* a strip's place as it moves: a wing about his back, a cape and a tail that sway, what floats */
/* round and round: at his back, about HUB high there (and the other way), or about a forearm; dir: a normal */
#define HUB 1.0f
static V3 spin(int wave, V3 p, float now, int dir) {
    const float a = wave == SPIN ? now * .9f : wave == SPIN_BACK ? -now * 1.4f : now * 2.6f, c = cosf(a), s = sinf(a), y = p.y - (dir || wave == SPIN_ARM ? 0 : HUB);
    if (wave == SPIN_ARM) return (V3){p.x, p.y * c - p.z * s, p.y * s + p.z * c};
    return (V3){p.x * c - y * s, p.x * s + y * c + (dir ? 0 : HUB), p.z};
}
/* small solid things that come and go about him: up (0), down (1), or round him, twinkling (2). Theirs in uv: the middle, the
   turn, the kind and how fast (their colours are plain ones, that need none) */
static V3 drift(const float uv[][2], V3 p, float now, int dir) {
    const V3 c = {uv[0][0], uv[0][1], uv[1][0]};
    const float at = now * uv[2][1] + uv[1][1], q = at - floorf(at), n = floorf(at), kind = uv[2][0];
    const float big = kind > 2 ? 1 : kind > 1 ? .25f + .75f * fabsf(sinf(PI * q * 2)) : q < .15f ? q / .15f : q > .6f ? (1 - q) / .4f : 1;
    const float a = now * (kind > 1 ? .5f : .8f) + uv[1][1] * 9, ca = cosf(a), sa = sinf(a), g = uv[1][1] * 33.3f + (kind > 1 ? now * .35f : 1.3f * q + n * 2.4f), r = c.x * (kind > 1 ? 1 : kind > 0 ? 1 + .15f * sinf(5 * q + g) : 1.12f - .3f * q);
    if (!dir) p = sub(p, c);
    p = (V3){p.x * ca + p.z * sa, p.y, p.z * ca - p.x * sa};       /* (it turns) */
    if (kind == 1) p = (V3){p.x, p.y * ca - p.z * sa, p.y * sa + p.z * ca};
    if (dir) return p;
    p = mul(p, big);
    return (V3){p.x + sinf(g) * r, p.y + (kind > 1 ? c.y + .4f * sinf(now * .7f + g) : kind > 0 ? 8.2f - 13.6f * q : -5.4f + 13.4f * q), p.z + cosf(g) * r - .3f};
}
static V3 demon_move(int wave, V3 p, float now) {
    if (wave >= SPIN) return spin(wave, p, now, 0);
    if (wave == FLAP_R || wave == FLAP_L) {
        const float d = wave == FLAP_L ? 1.f : -1.f, x = p.x * d - .5f, a = .16f * sinf(now * 3) + .06f * sinf(now * 7.3f + x), z = p.z + 1.3f;
        return (V3){d * (.5f + x * cosf(a) + z * sinf(a)), p.y + .10f * x * sinf(now * 3 - .6f), -1.3f + z * cosf(a) - x * sinf(a)};
    }
    if (wave == SWAY) {
        const float l = p.y < 1.7f ? (1.7f - p.y) * .12f : 0;
        return (V3){p.x + l * .35f * sinf(now * 2.1f + p.y * .5f), p.y, p.z - l * (.35f + .45f * sinf(now * 2.6f + p.y * .7f + p.x * .6f))};
    }
    return (V3){p.x, p.y + .16f * sinf(now * 2.2f + p.x * .8f), p.z};
}
