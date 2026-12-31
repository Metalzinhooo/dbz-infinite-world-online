/* Whole clothes, cut for the fighters (casual.h includes it): a shirt with its collar, a tee, long sleeves, jeans. The
   game's own clothes are not drawn under them (skins3d.c).
   They are made around him as his model was, arms straight out, in Goku's measure (Piccolo's body is his, 1.125 times as
   large), and bend with him: each vertex goes with up to four of his joints, and at a shoulder, an elbow, a hip and a knee
   with joints turned half way too, so that the cloth goes round them instead of folding flat. */
#define COLS 40                                             /* pieces around the body, two strips of SEG */
typedef struct { uint8_t b[PER][4]; float w[PER][4]; } Sewn;
static Sewn *s_sewn[MAX_SEWN / 256];                        /* (256 at a time, when there are so many) */
#define SEWN_AT(i) (&s_sewn[(i) >> 8][(i) & 255])
static int s_nsewn;
typedef struct { V3 p; float u, v; } Spot;
typedef Spot (*Surface)(float a, float b);
typedef void (*Hang)(V3 p, float w[JOINTS]);                /* which joints the cloth at p goes with */
#define P_WHOLE 64                                          /* a strip's colour: its u and v are the whole picture's */
static float smooth(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float hump(float x, float at, float wide) { x = (x - at) / wide; return expf(-x * x); }

static void sew(Strip *s, Hang hang) {
    if (s_nsewn >= MAX_SEWN || (!s_sewn[s_nsewn >> 8] && !(s_sewn[s_nsewn >> 8] = calloc(256, sizeof(Sewn))))) { s->nv = 0; return; }
    Sewn *to = SEWN_AT(s_nsewn);
    for (int k = 0; k < s->nv; k++) {
        float w[JOINTS] = {0}, sum = 0;
        hang(s->p[k], w);
        for (int i = 0; i < 4; i++) {
            int best = 0;
            for (int j = 1; j < JOINTS; j++) if (w[j] > w[best] + 1e-5f) best = j;      /* (as good as even: the same on both sides of a seam) */
            to->b[k][i] = (uint8_t)best;
            sum += to->w[k][i] = w[best];
            w[best] = 0;
        }
        for (int i = 0; i < 4; i++) to->w[k][i] /= sum > 0 ? sum : 1;
    }
    s->bone = SEWN + s_nsewn++;
}
/* a surface told by a function of a and b (0 to 1), n strips of SEG along a; hang: NULL when it is fixed to the bone at hand */
static int s_round;                                         /* the surface goes on past its edges: its two ends are one seam */
static float s_lining;                                       /* how far within the cloth its other side lies: the game draws both sides of all, and two in one place fight */
static void sheets(Surface f, int n, int rows, int color, float side, Hang hang) {
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < n; c++) {
            Strip *s = strip_new(color, PER);
            for (int k = 0; k < PER; k++) {
                const float a = ((float)(k >> 1) / SEG + (float)c) / (float)n, b = (float)(r + (k & 1)) / (float)rows, e = .004f;
                const float a0 = s_round ? a : a < e ? e : a > 1 - e ? 1 - e : a, b0 = b < .02f ? .02f : b > .98f ? .98f : b;
                const Spot q = f(a, b);
                const V3 da = sub(f(a0 + e, b0).p, f(a0 - e, b0).p), db = sub(f(a0, b0 + e).p, f(a0, b0 - e).p);
                s->p[k] = q.p;
                s->n[k] = mul(unit(cross(da, db)), side);
                s->p[k] = add(s->p[k], mul(s->n[k], s_lining));
                s->uv[k][0] = q.u;
                s->uv[k][1] = q.v;
            }
            wind(s);
            if (hang) sew(s, hang);
        }
}
static void sheet(Surface f, int rows, int color, float side) { sheets(f, 1, rows, color, side, NULL); }

/* ---- how it hangs */
static void arm_hang(int l, float u, float whole, float w[JOINTS]) {      /* u: how far out from his middle */
    const float in = 1 - smooth(1.4f, 2.2f, u), full = smooth(2.0f, 3.1f, u), e1 = smooth(3.7f, 4.3f, u), e2 = smooth(4.3f, 4.9f, u), h = smooth(6.0f, 6.7f, u) * .5f;
    w[J_CHEST] += whole * in * .5f;
    w[J_BLADE + l] += whole * in * .5f;
    w[J_SHOULDER_HALF + l] += whole * (1 - in - full);
    w[J_ARM + l] += whole * full * (1 - e1);
    w[J_ELBOW_HALF + l] += whole * full * (e1 - e2);
    w[J_ELBOW + l] += whole * full * e2 * (1 - h);
    w[J_WRIST_HALF + l] += whole * full * e2 * h;
}
static void body_hang(V3 p, float w[JOINTS]) {
    const float up = smooth(-.6f, 1.6f, p.y), ch = smooth(1.4f, 3.0f, p.y), ax = fabsf(p.x), a = smooth(1.35f, 2.5f, ax) * smooth(2.3f, 3.6f, p.y);
    const float tail = .60f * smooth(-.2f, -1.9f, p.y), left = smooth(-.8f, .8f, p.x);
    const int l = p.x > 0 ? SIDE : 0;
    w[J_HIPS] += (1 - up) * (1 - tail);
    w[J_THIGH_HALF] += (1 - up) * tail * (1 - left);
    w[J_THIGH_HALF + SIDE] += (1 - up) * tail * left;
    w[J_SPINE] += up * (1 - ch);
    w[J_CHEST] += up * ch * (1 - a);
    w[J_BLADE + l] += up * ch * a * .4f;
    w[J_SHOULDER_HALF + l] += up * ch * a * .6f;
}
static void sleeve_hang(V3 p, float w[JOINTS]) { arm_hang(p.x > 0 ? SIDE : 0, fabsf(p.x), 1, w); }
static void jeans_hang(V3 p, float w[JOINTS]) {
    const float h1 = smooth(.3f, -1.1f, p.y), h2 = smooth(-.9f, -2.7f, p.y), k1 = smooth(-4.0f, -4.75f, p.y), k2 = smooth(-4.75f, -5.5f, p.y), an = .4f * smooth(-8.5f, -9.6f, p.y);
    const float other = .5f * smooth(-2.1f, -1.5f, p.y) * (1 - smooth(0, .8f, fabsf(p.x)));      /* (where the two legs are one) */
    const int l = p.x > 0 ? SIDE : 0;
    w[J_HIPS] += 1 - h1;
    w[J_THIGH_HALF + l] += (h1 - h2) * (1 - other);
    w[J_THIGH_HALF + SIDE - l] += (h1 - h2) * other;
    w[J_THIGH + l] += h2 * (1 - k1);
    w[J_KNEE_HALF + l] += k1 - k2;
    w[J_KNEE + l] += k2 * (1 - an);
    w[J_ANKLE + l] += k2 * an;
}

/* ---- the body of a shirt: rings from its hem up to its neck, over the shoulders. A ring's half width, how far ahead and
   behind it goes, and its height at his sides, ahead and behind */
typedef struct { float x, ahead, behind, side_y, ahead_y, behind_y; } Ring;
#define RINGS 13
static const Ring k_ring[RINGS] = {
    {1.84f, 1.40f, 1.54f, -1.36f, -1.48f, -1.50f}, {1.79f, 1.38f, 1.50f, -.90f, -.94f, -.94f}, {1.69f, 1.35f, 1.42f, -.25f, -.25f, -.25f}, {1.62f, 1.32f, 1.28f, .55f, .55f, .55f}, {1.66f, 1.38f, 1.26f, 1.40f, 1.40f, 1.40f}, {1.82f, 1.57f, 1.43f, 2.30f, 2.25f, 2.30f}, {1.95f, 1.63f, 1.50f, 3.05f, 2.95f, 3.00f}, {2.04f, 1.61f, 1.50f, 3.65f, 3.38f, 3.55f}, {2.05f, 1.54f, 1.41f, 4.16f, 3.70f, 4.00f}, {1.90f, 1.45f, 1.28f, 4.60f, 3.96f, 4.36f}, {1.56f, 1.34f, 1.09f, 4.84f, 4.18f, 4.66f}, {1.12f, 1.22f, .91f, 4.96f, 4.36f, 4.88f}, {.80f, 1.10f, .79f, 5.03f, 4.48f, 5.01f}};
static float s_girth;                                       /* a shirt tucked into jeans: how much fuller its waist is (0: it hangs out over them) */
static float s_hem, s_open, s_ease, s_neck;                         /* where the hem is, in rings; the V's foot (0: a round neck); how much closer to the body; how much wider his neck is */
static float ring_at(int field, float t) {                  /* (Catmull-Rom between the rings) */
    int i = (int)t;
    i = i < 0 ? 0 : i > RINGS - 2 ? RINGS - 2 : i;
    const float q = t - (float)i;
#define R(k) (((const float *)&k_ring[(k) < 0 ? 0 : (k) > RINGS - 1 ? RINGS - 1 : (k)])[field])
    const float a = R(i - 1), b = R(i), c = R(i + 1), d = R(i + 2);
#undef R
    return b + .5f * q * (c - a + q * (2 * a - 5 * b + 4 * c - d + q * (3 * (b - c) + d - a)));
}
static float s_box;                                         /* a shirt worn out over jeans: it falls straight from the chest, no waist (0: cut to him) */
static float s_slim = 1;                                    /* how close the whole clothes are cut (natal.h): 1 as a shirt, loose */
static V3 body_at(float th, float t) {                      /* th from ahead (0) to his left */
    const float c0 = cosf(th), s0 = sinf(th), e = .80f + .2f * smooth(8, 12, t), c = spow(c0, e), s = spow(s0, e);
    const float low = smooth(5.5f, 0, t), fold = low * (.055f * sinf(5 * th + .7f) + .035f * sinf(9 * th + 2)) + .030f * hump(t, 3.2f, 1.6f) * sinf(t * 7 + 2 * sinf(th * 2) + th);
    const float pull = .035f * hump(t, 7, 1.3f) * sinf(fabsf(s0) * 9 + t * 3) * fabsf(c0);
    const float nk = s_neck * smooth(8, 11.2f, t), x = ring_at(0, t) - s_ease + fold + pull + nk, z = ring_at(c0 > 0 ? 1 : 2, t) - s_ease + fold + pull + (c0 > 0 ? 0 : nk);
    const float cut_ = 1 - (1 - s_slim) * (.35f + .45f * hump(t, 2.6f, 2.6f)), cutz = 1 - (1 - s_slim) * (.20f + .30f * hump(t, 2.6f, 2.6f));
    const float fat = s_girth * hump(t, 4.0f, 2.6f) - s_girth * 1.6f * smooth(3.45f, 2.9f, t);   /* (its waist is the narrowest ring; under the jeans' edge it goes in) */
    const float box = s_box * smooth(7.5f, 4.0f, t), bx = x + box * fmaxf(0, 2.02f - x), bz = z + box * fmaxf(0, (c0 > 0 ? 1.56f : 1.50f) - z);
    return (V3){s * bx * cut_ * (1 + fat), ring_at(3, t) * s0 * s0 + ring_at(c0 > 0 ? 4 : 5, t) * c0 * c0, c * bz * cutz * (1 + .7f * fat)};
}
static float neck_ring(float th) {                          /* how far up the cloth goes there: the open neck's V */
    if (s_open <= 0 || cosf(th) <= 0) return RINGS - 1;
    float a = 5.5f, b = RINGS - 1;
    const V3 top = body_at(th, b);
    if (top.y <= s_open + 1.75f * fabsf(top.x)) return b;
    for (int i = 0; i < 16; i++) {
        const float m = (a + b) / 2;
        const V3 p = body_at(th, m);
        if (p.y > s_open + 1.75f * fabsf(p.x)) b = m; else a = m;
    }
    return a;
}
static float s_body_v[2];                                   /* the picture's part for it */
static Spot shirt_body(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = s_hem + (neck_ring(th) - s_hem) * b;
    return (Spot){body_at(th, t), a, s_body_v[1] + (s_body_v[0] - s_body_v[1]) * t / (RINGS - 1)};
}
static Spot shirt_inside(float a, float b) {                /* what is seen of it from under the hem */
    const float th = 2 * PI * (a - .5f);
    const V3 p = body_at(th, s_hem + 1.6f * b);
    return (Spot){{p.x * .97f, p.y, p.z * .965f}, 0, 0};
}
static Spot neck_inside(float a, float b) {                  /* and into its neck, from above */
    const float th = 2 * PI * (a - .5f), t = neck_ring(th);
    const V3 p = body_at(th, t - (.02f + 2.6f * b));
    const float in = 1 - .05f * smooth(0, .2f, b);
    return (Spot){{p.x * in, p.y - .03f, p.z * in}, 0, 0};
}
static V3 body_out(float th, float t) {                     /* its normal */
    const V3 a = sub(body_at(th + .03f, t), body_at(th - .03f, t)), b = sub(body_at(th, t + (t > RINGS - 1.1f ? 0 : .06f)), body_at(th, t - .06f));
    return unit(cross(a, b));
}
static float s_collar_v;
/* the collar of an open neck: it stands behind and lies down over the cloth, wide at its points, a notch, then the lapels */
static Spot collar(float a, float b) {
    const float s = a * 2 - 1, q = PI * powf(1 - fabsf(s), 1.25f), th = s < 0 ? q : -q;                 /* q: 0 ahead to pi behind */
    const float t = neck_ring(th);
    const V3 e = body_at(th, t), n = body_out(th, t), d = unit(sub(body_at(th, t - .4f), e));
    const float point = .56f * hump(q, 1.12f, .28f), lapel = .50f * hump(q, .52f, .22f), wide = .10f * smooth(0, .15f, q) + (.36f * smooth(1.0f, 1.6f, q) > point ? .36f * smooth(1.0f, 1.6f, q) : point) + lapel;
    const float h = .19f * smooth(.75f, 1.5f, q), rise = b < .33f ? sinf(PI * 1.5f * b) : 1 - smooth(.33f, .95f, b);
    const V3 p = add(add(e, mul(d, wide * smooth(.18f, 1, b))), add(mul(n, .030f + .07f * sinf(PI * (.12f + .70f * b))), (V3){0, h * rise, 0}));
    return (Spot){p, .5f + (s < 0 ? q - PI : PI - q) / PI * .48f, s_collar_v + .024f * b};
}
static Spot under_shirt(float a, float b) {                 /* the white one in the V: its front, a round neck */
    const float x = (a * 2 - 1) * 1.15f, top = 4.16f + .34f * x * x, y = 2.75f + (top - 2.75f) * b, q = x / 2.3f;
    static const float z[8] = {1.70f, 1.73f, 1.72f, 1.67f, 1.58f, 1.46f, 1.34f, 1.24f};                 /* (from 2.75 up by .25) */
    float f = (y - 2.75f) * 4;
    f = f > 6.99f ? 6.99f : f;
    const int i = (int)f;
    return (Spot){{x, y, (z[i] + (z[i + 1] - z[i]) * (f - (float)i)) * sqrtf(1 - q * q) - .20f - (b > .9f ? (b - .9f) * .5f : 0)}, 0, 0};
}
static Spot neck_skin(float a, float b) {                    /* his own under it (the fourth has none there) */
    const float x = (a * 2 - 1) * 1.05f, y = 3.5f + 1.0f * b, q = x / 1.5f;
    return (Spot){{x, y, (y < 4.12f ? 1.18f - .16f * (y - 3.5f) / .62f : 1.02f - .42f * (y - 4.12f) / .38f) * sqrtf(1 - q * q)}, 0, 0};
}
static Spot under_neck(float a, float b) {                  /* its border */
    Spot s = under_shirt(a, 1);
    s.p.y += .02f - .12f * b;
    s.p.z += .05f + .02f * b;
    return s;
}
static Spot neck_band(float a, float b) {                   /* a tee's border around its round neck */
    const float th = 2 * PI * (a - .5f);
    const V3 e = body_at(th, RINGS - 1), n = body_out(th, RINGS - 1), d = unit(sub(e, body_at(th, RINGS - 1.5f)));
    return (Spot){add(e, add(mul(d, -.16f + .20f * b), mul(n, .035f))), 0, 0};
}
static Spot high_neck(float a, float b) {                   /* the neck of the one under a tee: up his own, a little loose */
    const float th = 2 * PI * (a - .5f), c = cosf(th), s = sinf(th), k = sinf(PI * b) * .03f, in = b * b * .16f;
    const V3 e = body_at(th, RINGS - 1);
    return (Spot){{s * (ring_at(0, RINGS - 1) + s_neck - .03f - in + k), e.y - .08f + .34f * b, c * ((c > 0 ? 1.20f : .84f + s_neck) - .03f - in * (c > 0 ? .75f : .4f) + k)}, 0, 0};
}
static void button_at(float t, int color) {                 /* on his middle */
    const V3 o = add(body_at(0, t), mul(body_out(0, t), .03f)), n = body_out(0, t), up = unit(sub(body_at(0, t + .1f), body_at(0, t - .1f))), x = cross(up, n);
    for (int r = 0; r < 2; r++) {
        Strip *s = strip_new(color, 18);
        for (int k = 0; k < 18; k++) {
            const float g = 2 * PI * (float)(k >> 1) / 8, w = r ? (k & 1 ? .085f : .10f) : (k & 1 ? 0 : .085f), h = r ? (k & 1 ? .05f : -.02f) : .05f;
            const V3 d = add(mul(x, cosf(g)), mul(up, sinf(g)));
            s->p[k] = add(o, add(mul(d, w), mul(n, h)));
            s->n[k] = r ? d : n;
            s->uv[k][0] = s->uv[k][1] = 0;
        }
        wind(s);
        sew(s, body_hang);
    }
}

/* ---- sleeves: how far out, then how far it goes up, down and to each side of the arm */
typedef struct { float out, up, down, wide; } Cuff;
static const Cuff k_short[7] = {
    {1.45f, .86f, .76f, .88f}, {1.95f, 1.00f, .88f, .98f}, {2.40f, .99f, .90f, .98f}, {2.80f, .89f, .90f, .98f}, {3.15f, .82f, .90f, .97f}, {3.45f, .80f, .91f, .96f}, {3.75f, .79f, .92f, .97f}};
static const Cuff k_long[11] = {
    {1.90f, .80f, .75f, .80f}, {2.60f, .80f, .77f, .85f}, {3.20f, .70f, .74f, .83f}, {3.80f, .67f, .74f, .82f}, {4.30f, .63f, .74f, .78f}, {4.80f, .65f, .72f, .79f}, {5.30f, .65f, .71f, .76f}, {5.75f, .64f, .71f, .71f}, {6.10f, .64f, .68f, .66f}, {6.24f, .57f, .57f, .58f}, {6.52f, .56f, .56f, .57f}};
static struct { const Cuff *c; int n; float way, u0, u1, v0, v1; } s_arm;
static Spot sleeve_at(float a, float b) {
    const float th = 2 * PI * a, f = b * (float)(s_arm.n - 1);
    const int i = f >= (float)(s_arm.n - 1) ? s_arm.n - 2 : (int)f;
    const float q = f - (float)i, k = q * q * (3 - 2 * q), c = cosf(th), s = sinf(th);
    const Cuff *g = s_arm.c + i;
    const float u = g->out + (g[1].out - g->out) * q;
#define M(x) (g->x + (g[1].x - g->x) * k)
    const float elbow = s_arm.n > 7 ? .055f * hump(u, 4.3f, .75f) * sinf(u * 11 + 1.5f * s) + .035f * hump(u, 5.8f, .5f) * sinf(u * 14 + c) : .035f * smooth(2.8f, 3.9f, u) * sinf(3 * th + 1);
    const float loose = s_girth > 0 ? .18f * smooth(1.8f, 2.6f, u) : 0, y = (c > 0 ? M(up) : M(down)) + loose, z = M(wide) + loose;      /* (his arm, bent, fills it) */
#undef M
    return (Spot){{s_arm.way * u, 3.95f + c * (y + elbow), s * (z + elbow)}, s_arm.u0 + (s_arm.u1 - s_arm.u0) * a, s_arm.v0 + (s_arm.v1 - s_arm.v0) * b};
}
static Spot sleeve_inside(float a, float b) {
    Spot s = sleeve_at(a, 1 - .30f * b);
    s.p.y = 3.95f + (s.p.y - 3.95f) * .95f;
    s.p.z *= .95f;
    return s;
}
static void sleeves_of(const Cuff *c, int n, int rows, int color, int inside, float u0, float u1, float v0, float v1) {
    for (int d = -1; d <= 1; d += 2) {
        s_arm.c = c, s_arm.n = n, s_arm.way = (float)d, s_arm.u0 = u0, s_arm.u1 = u1, s_arm.v0 = v0, s_arm.v1 = v1;
        sheets(sleeve_at, 1, rows, color, d > 0 ? 1.f : -1.f, sleeve_hang);
        sheets(sleeve_inside, 1, 2, inside, d > 0 ? 1.f : -1.f, sleeve_hang);
    }
}

/* ---- jeans: half of them, from the waist to the hem. A ring's middle, how far it goes out, in, ahead and behind */
typedef struct { float y, mid, out, in, ahead, behind; } Leg;
#define LEGS 18
static const Leg k_leg[LEGS] = {
    {.95f, .00f, 1.40f, .00f, 1.18f, 1.16f}, {.55f, .00f, 1.43f, .00f, 1.20f, 1.20f}, {-.10f, .00f, 1.50f, .00f, 1.21f, 1.32f}, {-.80f, .00f, 1.62f, .00f, 1.21f, 1.40f}, {-1.45f, .03f, 1.70f, .03f, 1.19f, 1.40f}, {-1.95f, .55f, 1.23f, .53f, 1.17f, 1.32f}, {-2.50f, .95f, .90f, .89f, 1.13f, 1.22f}, {-3.30f, 1.00f, .87f, .86f, 1.06f, 1.10f}, {-4.10f, 1.00f, .82f, .79f, 1.00f, 1.00f}, {-4.75f, 1.00f, .80f, .77f, .97f, .93f}, {-5.40f, 1.00f, .79f, .76f, .92f, .96f}, {-6.30f, 1.00f, .81f, .79f, .91f, 1.02f}, {-7.20f, 1.00f, .87f, .84f, .97f, 1.08f}, {-8.00f, 1.00f, .94f, .89f, 1.05f, 1.10f}, {-8.70f, 1.00f, .93f, .88f, 1.05f, 1.07f}, {-9.20f, 1.00f, .87f, .83f, 1.00f, .96f}, {-9.50f, 1.00f, .88f, .83f, 1.03f, .97f}, {-9.78f, 1.00f, .88f, .83f, 1.05f, .97f}};
static float s_way, s_jeans_v[2];                           /* 1 his left, -1 his right */
static float s_jeans_hem;                                       /* the hem of what goes over them: above it they are drawn in, not to show through */
static float leg_at(int field, float t) {
    int i = (int)t;
    i = i > LEGS - 2 ? LEGS - 2 : i;
    const float q = t - (float)i, *a = (const float *)&k_leg[i], *b = (const float *)&k_leg[i + 1];
    return a[field] + (b[field] - a[field]) * (field ? q * q * (3 - 2 * q) : q);
}
static Spot jeans_at(float a, float b) {                    /* a from ahead, out, behind and back within */
    const float th = 2 * PI * a, t = b * (LEGS - 1), c0 = cosf(th), s0 = sinf(th), c = spow(c0, .86f), s = spow(s0, .86f), y = leg_at(0, t);
    const float back = .5f - .5f * c0, top = smooth(-1.5f, -2.4f, y);
    float w = .060f * hump(y, -5.0f, .9f) * sinf(y * 8 + s0) * (.35f + .65f * back) + .055f * hump(y, -8.9f, .75f) * sinf(y * 9.5f + 1.3f * s0 + .8f * s_way);
    w += .040f * hump(y, -2.6f, .8f) * sinf(y * 6 + 3 * th) + .030f * hump(y, -6.8f, 1.2f) * sinf(3 * th + y * 2 + s_way);
    const float x = leg_at(1, t) + (s0 > 0 ? leg_at(2, t) + w : leg_at(3, t) + w * top) * s, z = (leg_at(c0 > 0 ? 4 : 5, t) + w) * c;
    const float fat = 4.5f * s_girth * smooth(-1.9f, .5f, y) - (s_jeans_hem < 0 ? .08f * smooth(s_jeans_hem, s_jeans_hem + .5f, y) : 0);     /* (as wide as the shirt in them) */
    return (Spot){{s_way * (x < .004f ? s_girth > 0 ? -.006f : .004f : x * (1 + fat)), y, z * (1 + .8f * fat)}, (.95f - y) / 10.73f * .996f + .002f, s_jeans_v[0] + (s_jeans_v[1] - s_jeans_v[0]) * (.01f + .98f * a)};
}
static Spot jeans_inside(float a, float b) {
    const Spot s = jeans_at(a, 1 - .10f * b);
    return (Spot){{s_way * 1.04f + (s.p.x - s_way * 1.04f) * .95f, s.p.y, s.p.z * .95f}, 0, 0};
}
static void jeans_of(float v0, float v1) {
    s_jeans_v[0] = v0, s_jeans_v[1] = v1;
    for (int d = -1; d <= 1; d += 2) {
        s_way = (float)d;
        sheets(jeans_at, 1, 30, P_WHOLE, (float)-d, jeans_hang);
        sheets(jeans_inside, 1, 2, SK_LIGHT1, (float)d, jeans_hang);
    }
}
