/* The Cyclops' effects (blows.h includes it): what a son of the sea and a thrower of mountains strikes with. His fists shut
   themselves in rock, its cracks alight, that breaks as the blow is over; his feet bring the sea up, a dark wave with claws
   of foam. Solid pieces, only while he attacks and on the limb that does. Only drawn. */
static const V3 k_ico[12] = {{0, .526f, .851f}, {0, .526f, -.851f}, {0, -.526f, .851f}, {0, -.526f, -.851f}, {.526f, .851f, 0}, {-.526f, .851f, 0}, {.526f, -.851f, 0}, {-.526f, -.851f, 0}, {.851f, 0, .526f}, {-.851f, 0, .526f}, {.851f, 0, -.526f}, {-.851f, 0, -.526f}};
static const uint8_t k_ico_f[20][3] = {{0, 8, 4}, {0, 4, 5}, {0, 5, 9}, {0, 9, 2}, {0, 2, 8}, {3, 1, 10}, {3, 11, 1}, {3, 7, 11}, {3, 6, 7}, {3, 10, 6}, {8, 10, 4}, {4, 1, 5}, {5, 11, 9}, {9, 7, 2}, {2, 6, 8}, {1, 4, 10}, {11, 5, 1}, {7, 9, 11}, {6, 2, 7}, {10, 8, 6}};
static V3 cyc_turn(V3 p, float a, float b) {                 /* about y, then about x */
    const float c = cosf(a), s = sinf(a), d = cosf(b), e = sinf(b);
    const V3 q = {p.x * c + p.z * s, p.y, p.z * c - p.x * s};
    return (V3){q.x, q.y * d - q.z * e, q.y * e + q.z * d};
}
static void cyc_facet(V3 a, V3 b, V3 c, V3 out, int color, Emit emit) {      /* one flat side, seen from out */
    V3 n = cross(sub(b, a), sub(c, a));
    if (dot(n, out) < 0) { const V3 t = b; b = c, c = t; }
    const V3 p[3] = {a, b, c}, u = unit(out), q[3] = {u, u, u};
    blow_strip(p, q, 3, color, .5f, .5f, emit);
}
static int cyc_shade(V3 n) { const float l = dot(unit(n), unit((V3){.5f, .8f, .35f})); return l > -.25f ? SK_MAIN : SK_GLASS; }
/* a stone, rough: no two alike */
static void cyc_rock(V3 o, float size, float seed, float a, float b, Emit emit) {
    V3 p[6];
    static const V3 d[6] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
    for (int i = 0; i < 6; i++) p[i] = add(o, mul(cyc_turn(d[i], a, b), size * (.62f + .55f * fr1(seed * 3.7f + (float)i * .618f))));
    for (int e = 4; e < 6; e++) for (int i = 0; i < 4; i++) { const V3 m = sub(mul(add(add(p[i], p[(i + 1) & 3]), p[e]), 1 / 3.f), o); cyc_facet(p[i], p[(i + 1) & 3], p[e], m, cyc_shade(m), emit); }
}
/* the rock about a thing at o: r how big; k: 0 to 1, how much of it has come together; burst: 0 to 1, how far it has broken */
static void cyc_shell(V3 o, V3 ahead, float r, float k, float burst, float seed, Emit emit) {
    V3 w[12], a, b;
    ahead = unit(ahead), across(ahead, &a, &b);
    for (int i = 0; i < 12; i++) {
        const V3 v = k_ico[i];
        const float j = .74f + .48f * fr1(sinf((float)i * 7.3f + seed) * 43.7f);
        w[i] = mul(add(add(mul(a, v.x), mul(b, v.y)), mul(ahead, v.z * 1.12f)), r * j);
    }
    const float in = r * .90f * smooth(.4f, .9f, k) * (1 - smooth(0, .5f, burst));
    for (int f = 0; f < 20; f++) {
        const V3 p[3] = {w[k_ico_f[f][0]], w[k_ico_f[f][1]], w[k_ico_f[f][2]]}, m = mul(add(add(p[0], p[1]), p[2]), 1 / 3.f), n = unit(m);
        if (in > .05f) cyc_facet(add(o, mul(p[0], in / r)), add(o, mul(p[1], in / r)), add(o, mul(p[2], in / r)), n, (f & 3) == 1 ? SK_GLOW : SK_LIGHT1, emit);      /* (what burns within) */
        const float q = fr1((float)f * .618f + seed), come = smooth(q * .45f, q * .45f + .55f, k);
        if (come < .04f) continue;
        const float away = (1 - come) * 2.2f + burst * (1.6f + 2.2f * q), s = .82f * (.35f + .65f * come) * (1 - burst * burst);
        const V3 c = add(add(o, mul(n, r * away)), (V3){0, -r * (3.0f * (1 - come) * (1 - come) + 3.2f * burst * burst), 0});
        const float g = burst * (3 + 5 * q) + (1 - come) * 4;
        V3 t[3], u[3];
        const V3 mt = cyc_turn(m, g, g * .7f), nt = cyc_turn(n, g, g * .7f);
        for (int i = 0; i < 3; i++) { const V3 e = cyc_turn(mul(sub(p[i], m), s), g, g * .7f); t[i] = add(c, add(mt, e)), u[i] = add(c, add(mul(mt, .74f), mul(e, .82f))); }
        const V3 peak = add(add(c, mt), mul(nt, r * (.10f + (q > .66f ? .55f : .12f * q)) * s));      /* (some of them stand up) */
        for (int i = 0; i < 3; i++) {
            const int i2 = (i + 1) % 3;
            const V3 side = sub(mul(add(t[i], t[i2]), .5f), add(c, mt)), top = add(nt, mul(unit(side), .45f));
            cyc_facet(t[i], t[i2], peak, top, cyc_shade(top), emit);
            cyc_facet(t[i], t[i2], u[i], side, SK_GLASS, emit), cyc_facet(t[i2], u[i2], u[i], side, SK_GLASS, emit);
        }
    }
}
/* stones shed along a way, that fall */
static void cyc_rubble(const V3 *way, int m, float k, int many, float phase, Emit emit) {
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    for (int i = 0; i < many; i++) {
        const float life = now * 1.9f + (float)i * .618f + phase, t = fr1(life), seed = (float)i * 2.4f + floorf(life) * 1.7f, from = fr1(seed * .37f) * (float)(m - 1);
        const int a = (int)from, b = a + 1 < m ? a + 1 : a;
        const V3 o = add(way[a], mul(sub(way[b], way[a]), from - (float)a));
        const V3 at = add(o, mul((V3){cosf(seed) * (1.1f + 1.3f * t), .9f + 1.6f * t - 6.0f * t * t, sinf(seed) * (1.1f + 1.3f * t)}, big));
        cyc_rock(at, big * (.22f + .26f * fr1(seed * 1.3f)) * (1 - t * t), seed, now * 6 + seed, now * 4, emit);
    }
}
static void cyc_fist(const V3 *way, const V3 *in, int m, float k, int on, int which, Emit emit) {
    const float big = body_size(s_at.chr);
    const V3 v = unit(sub(way[0], in[0]));
    cyc_shell(add(way[0], mul(v, big * 1.05f)), v, big * 2.15f, on ? k : 1, on ? 0 : 1 - k, (float)which * 1.7f, emit);
    cyc_rubble(way, m, on ? k : k * k, 9, (float)which * .3f, emit);
}
/* drops thrown off it, long as they fly, round as they fall */
static void cyc_spray(const V3 *way, int m, V3 go, float k, int many, float phase, Emit emit) {
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    for (int i = 0; i < many; i++) {
        const float life = now * 2.0f + (float)i * .618f + phase, t = fr1(life), seed = (float)i * 2.4f + floorf(life) * 1.7f;
        const int a = (int)(fr1(seed * .37f) * (float)(m - 1));
        const V3 fly = add(mul(go, 2.2f + 2.0f * fr1(seed)), (V3){cosf(seed) * 1.8f, 3.2f + 1.5f * sinf(seed * 3), sinf(seed) * 1.8f}), v = sub(fly, (V3){0, 12 * t, 0});
        const V3 at = add(way[a], mul(sub(mul(fly, t), (V3){0, 6 * t * t, 0}), big)), u = unit(v);
        const float r = big * (.10f + .15f * fr1(seed * 1.3f)) * (1 - t * t), l = r * 1.8f;
        const V3 c[4] = {add(at, mul(u, l)), add(at, mul(u, l * .15f)), add(at, mul(u, -l * .5f)), add(at, mul(u, -l * 1.9f))};
        const float w[4] = {0, r, r * .8f, 0};
        blow_tube(c, w, 4, 5, i % 3 == 0 ? SK_GLOW : i & 1 ? SK_LIGHT1 : SK_GLASS, emit);
    }
}
/* a wave: its foot runs through c[n] (the newest first), out: which way it stands, go: which way it breaks, h how high */
static void cyc_wave(const V3 *c, const V3 *out, const V3 *go, const float *h, int n, float phase, Emit emit) {
    enum { P = 7, MOST = 12 };
    static const int back[P - 1] = {SK_GLASS, SK_GLASS, SK_MAIN, SK_GLASS, SK_LIGHT1, SK_GLOW}, belly[P - 1] = {SK_GLASS, SK_MAIN, SK_LIGHT1, SK_LIGHT1, SK_LIGHT1, SK_GLOW};
    const float now = FX_NOW;
    V3 p[MOST][P], nm[MOST][P];
    if (n > MOST) n = MOST;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < P; j++) {                        /* up, over, and down at its lip */
            const float a = (float)j / (P - 1) * 3.5f, w = h[i] * (1 + .07f * sinf(now * 13 + (float)i * 1.9f + phase) * (float)j / (P - 1)), r = 1 - .11f * a;
            const float up = a < .9f ? a / .9f * .55f : .55f + sinf(a - .9f) * .45f * r, over = a < .9f ? -.10f * sinf(a * 3.4f) : (1 - cosf(a - .9f)) * .46f * r;
            p[i][j] = add(c[i], add(mul(out[i], w * up), mul(go[i], w * over)));
            nm[i][j] = unit(add(mul(out[i], .5f + .5f * cosf(a)), mul(go[i], -cosf(a * .5f))));
        }
    for (int side = 0; side < 2; side++)
        for (int j = 0; j + 1 < P; j++) {
            V3 s[2 * MOST], q[2 * MOST];
            for (int i = 0; i < n; i++) {
                const V3 thick = mul(nm[i][j], side ? -.02f * h[i] : .02f * h[i]);
                s[2 * i + side] = add(p[i][j], thick), s[2 * i + 1 - side] = add(p[i][j + 1], thick), q[2 * i] = q[2 * i + 1] = mul(nm[i][j], side ? -1.f : 1.f);
            }
            blow_strip(s, q, 2 * n, side ? belly[j] : back[j], .5f, .5f, emit);
        }
    for (int i = 0; i < n; i++) {                            /* the claws of its foam */
        if (h[i] < .1f) continue;
        const float w = h[i] * (i & 1 ? .24f : .34f) * (1 + .25f * sinf(now * 11 + (float)i * 2.3f + phase));
        const V3 lip = p[i][P - 1], d = unit(sub(p[i][P - 1], p[i][P - 2]));
        const V3 k[4] = {sub(lip, mul(d, .25f * w)), add(lip, mul(d, .30f * w)), add(lip, add(mul(d, .60f * w), mul(go[i], -.22f * w))), add(lip, add(mul(d, .72f * w), mul(go[i], -.60f * w)))};
        const float r[4] = {.24f * w, .20f * w, .12f * w, 0};
        blow_tube(k, r, 4, 5, SK_GLOW, emit);
    }
}
/* the way of his foot, `len` of it at most: few places are known of a quick kick, so it goes round his hips from one to the next */
static float cyc_round(const V3 *way, int m, float len, V3 *c, int n) {
    enum { STEPS = 8, MOST = 6 * STEPS + 1 };
    const V3 hub = s_at.joint[J_HIPS].o;
    V3 p[MOST];
    float at[MOST], got = 0;
    int k = 1;
    p[0] = way[0], at[0] = 0;
    for (int i = 0; i + 1 < m && got < len; i++) {
        const V3 a = sub(way[i], hub), b = sub(way[i + 1], hub);
        const float la = sqrtf(dot(a, a)), lb = sqrtf(dot(b, b));
        const V3 ua = unit(a), ub = unit(b);
        const float cosine = fmaxf(-1, fminf(1, dot(ua, ub))), angle = acosf(cosine), s = sinf(angle);
        if (angle > 2.6f) break;                              /* (either way round: not known) */
        for (int j = 1; j <= STEPS && k < MOST && got < len; j++, k++) {
            const float t = (float)j / STEPS;
            const V3 u = s < .02f ? unit(add(mul(ua, 1 - t), mul(ub, t))) : add(mul(ua, sinf((1 - t) * angle) / s), mul(ub, sinf(t * angle) / s));
            p[k] = add(hub, mul(u, la + (lb - la) * t));
            const V3 d = sub(p[k], p[k - 1]);
            got += sqrtf(dot(d, d)), at[k] = got;
        }
    }
    const float all = got < len ? got : len;
    for (int i = 0, j = 0; i < n; i++) {
        const float want = all * (float)i / (float)(n - 1);
        while (j + 2 < k && at[j + 1] < want) j++;
        if (k < 2) { c[i] = p[0]; continue; }
        const float span = at[j + 1] - at[j];
        c[i] = add(p[j], mul(sub(p[j + 1], p[j]), span > 1e-4f ? fmaxf(0, fminf(1, (want - at[j]) / span)) : 0));
    }
    return all;
}
static void cyc_foot_sea(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    enum { F = 12 };
    const float big = body_size(s_at.chr);
    V3 o[F], c[F], out[F], go[F];
    float h[F];
    (void)in;
    const float gone = m > 1 ? cyc_round(way, m, 13 * big, o, F) : 0, wide = k * smooth(1.5f, 6, gone / big);
    if (wide > .05f) {
        for (int i = 0; i < F; i++) {
            const float q = (float)i / (F - 1);
            go[i] = unit(sub(o[i ? i - 1 : 0], o[i < F - 1 ? i + 1 : F - 1]));
            out[i] = unit(sub(o[i], s_at.joint[J_HIPS].o));
            out[i] = unit(sub(out[i], mul(go[i], dot(go[i], out[i]))));
            h[i] = big * wide * 4.6f * sinf(PI * powf(.20f + .80f * (1 - q), 1.0f)) * (1 - .55f * q);
            if (h[i] < .02f) h[i] = .02f;
            c[i] = sub(o[i], mul(out[i], big * .55f * wide));
        }
        cyc_wave(c, out, go, h, F, (float)which, emit);
    }
    cyc_spray(way, m, m > 1 ? unit(sub(way[0], way[m - 1])) : UP, k * 1.15f, 14, (float)which * .3f, emit);
}
/* ---- his specials. A spire the Earth-Shaker's son calls out of the ground at o: k how far it is up; its veins alight */
static void cyc_spire(V3 o, V3 lean, float tall, float wide, float k, float seed, Emit emit) {
    enum { R = 4, N = 5 };
    static const float at[R] = {-.05f, .34f, .70f, 1}, w[R] = {1, .72f, .40f, 0};
    V3 p[R][N];
    if (k < .03f) return;
    const V3 up = unit(add(UP, lean)), foot = sub(o, mul(up, tall * (1 - k)));
    V3 a, b;
    across(up, &a, &b);
    for (int r = 0; r < R; r++) for (int i = 0; i < N; i++) {
        const float j = fr1(sinf((float)(i * 7 + r * 13) + seed * 9.7f) * 43.7f), g = 2 * PI * ((float)i + .35f * j + .5f * (float)(r & 1)) / N + seed;
        p[r][i] = add(foot, add(mul(up, tall * (at[r] + .06f * j)), mul(add(mul(a, cosf(g)), mul(b, sinf(g))), wide * w[r] * (.75f + .5f * j))));
    }
    for (int r = 0; r + 1 < R; r++) for (int i = 0; i < N; i++) {
        const int i2 = (i + 1) % N;
        const V3 m = sub(mul(add(p[r][i], p[r][i2]), .5f), add(foot, mul(up, tall * at[r])));
        const V3 e = sub(mul(add(p[r + 1][i], p[r][i2]), .5f), add(foot, mul(up, tall * (at[r] + at[r + 1]) * .5f)));
        cyc_facet(p[r][i], p[r][i2], p[r + 1][i], m, cyc_shade(m), emit);
        if (r + 2 < R) cyc_facet(p[r][i2], p[r + 1][i2], p[r + 1][i], e, cyc_shade(e), emit);
    }
    for (int i = 0; i < 2; i++) {                            /* a vein up two of its edges */
        const int e = i * 2 + (int)(fr1(seed) * 3);
        V3 c[R]; float t[R];
        for (int r = 0; r < R; r++) { const V3 q = p[r][(e + (r > 1)) % N], x = add(foot, mul(up, tall * at[r])); c[r] = add(q, mul(sub(q, x), .02f)), t[r] = wide * .085f * (1 - .75f * at[r]); }
        blow_tube(c, t, R, 4, i ? SK_LIGHT1 : SK_GLOW, emit);
    }
}
/* stones flung out from o, that fall. t: 0 to 1 */
static void cyc_burst(V3 o, float t, float reach, float size, int many, float seed, Emit emit) {
    for (int i = 0; i < many; i++) {
        const float g = (float)i * 2.4f + seed, q = fr1((float)i * .618f + seed), out = reach * (1 - (1 - t) * (1 - t)) * (.45f + .55f * q);
        cyc_rock(add(o, (V3){cosf(g) * out, reach * ((.9f + .5f * q) * t - 1.7f * t * t), sinf(g) * out}), size * (.5f + .7f * q) * (1 - t * t), (float)i + seed, g + t * 9, t * 7 + q, emit);
    }
}
/* stones that hang about a thing and go round it, as the earth lets go of them; k how many are there */
static void cyc_orbit(V3 o, float r, float size, float k, int many, float speed, Emit emit) {
    const float now = FX_NOW;
    for (int i = 0; i < many; i++) {
        const float q = fr1((float)i * .618f), s = smooth(q * .6f, q * .6f + .4f, k), g = 2 * PI * (float)i / (float)many + now * speed;
        if (s > .05f) cyc_rock(add(o, (V3){cosf(g) * r, r * .16f * sinf(now * 3 + (float)i * 1.7f) - r * 1.4f * (1 - s), sinf(g) * r}), size * (.6f + .7f * q) * s, (float)i, g * 2, now * 2 + q, emit);
    }
}
/* water thrown up in a ring about o, that opens: t 0 to 1 */
static void cyc_surge(V3 o, float t, float reach, float tall, Emit emit) {
    enum { N = 6, TONGUES = 5 };
    for (int w = 0; w < TONGUES; w++) {                      /* (claws of it, not a bowl) */
        V3 c[N], out[N], go[N];
        float h[N];
        const float q = fr1((float)w * .618f + .2f), own = smooth(q * .22f, 1, t);
        for (int i = 0; i < N; i++) {
            const float a = (float)i / (N - 1), g = 2 * PI * ((float)w + .15f + .66f * a) / TONGUES + .5f;
            const V3 d = {cosf(g), 0, sinf(g)};
            go[i] = d, out[i] = unit((V3){d.x * .45f, 1, d.z * .45f});
            c[i] = add(o, mul(d, reach * (.30f + .70f * (1 - (1 - own) * (1 - own))) * (.85f + .3f * q)));
            h[i] = tall * (.7f + .6f * q) * sinf(PI * fminf(1, .10f + .90f * own)) * powf(sinf(PI * (.06f + .88f * a)), .7f);
        }
        cyc_wave(c, out, go, h, N, t * 5 + (float)w, emit);
    }
}
/* the ground answers him, from o on, the way he looks */
static void cyc_answer(V3 o, V3 ahead, float a, float big, float grow, int stay, Emit emit) {
    const V3 side = cross(UP, ahead);
    for (int i = 0; i < 6; i++) {
        const float late = .045f * (float)i, k = smooth(late, late + .10f, a) * (stay ? 1 : 1 - smooth(.62f + late * .5f, 1.05f, a));
        const float x = ((i & 1) ? 1.f : -1.f) * (.5f + .38f * (float)i) * grow, z = (1.2f + 2.15f * (float)i) * (.4f + .6f * grow);
        cyc_spire(add(o, add(mul(side, x * big), mul(ahead, z * big))), add(mul(side, x * .10f / grow), mul(ahead, .30f)), (4.2f + 1.05f * (float)i) * big * grow, (1.25f + .12f * (float)i) * big * (.3f + .7f * grow), k, (float)i * 1.37f + .4f, emit);
    }
    if (a > 0 && a < .7f) cyc_burst(add(o, add((V3){0, .3f * big, 0}, mul(ahead, 5 * big * grow))), a / .7f, 9 * big * grow, .75f * big * grow, 14, 1.3f, emit);
    if (a > 0 && a < .55f) cyc_surge(add(o, mul(ahead, big)), a / .55f, 6.5f * big * grow, 3.2f * big * grow, emit);
}
enum { CYC_BLAST = 0x253, CYC_BOMBER = 0x24d, CYC_GRAB = 0x24f, CYC_STORM = 0x259 };
#ifndef PREVIEW_TEST
#include <stdio.h>
#endif
static int cyc_specials(V3 at[4][WAY], V3 in[4][WAY], float dt, Emit emit) {
    static struct { int act, grab, butts; int stage; float from, slam, hit, head, crown, left, gone, raised, end; V3 where, hitat, last, stand; float blow, last_z; } s[2];
    const int side = s_at.side & 1, was = s[side].act;
    const float now = FX_NOW, big = body_size(s_at.chr);
    const V3 fist = at[0][0], head = s_at.skull.o;
    int act = s_at.atk ? s_at.act : -1;
#ifndef PREVIEW_TEST
#endif
    /* what he throws: a crag, alight in its cracks, with stones after it; it breaks where it ends */
    Shot shot[4];
    const int shots = ares_shots(shot, 4);
    for (int i = 0; i < shots; i++) {
        const V3 p = his(sub(shot[i].at, s_at.root)), v = unit(his(shot[i].v)), way = sub(p, mul(v, 2.2f * big));
        cyc_shell(p, v, (shot[i].beam ? 3.6f : 2.9f) * big, 1, 0, now * 1.0f, emit);
        for (int k = 0; k < 7; k++) {
            const float g = now * 9 + (float)k * 2.4f, l = (1.6f + 1.5f * (float)k) * big;
            V3 a, b;
            across(v, &a, &b);
            cyc_rock(add(sub(way, mul(v, l)), mul(add(mul(a, cosf(g)), mul(b, sinf(g))), (1.1f + .12f * (float)k) * big)), .62f * big * (1 - .11f * (float)k), (float)k, g, g * .7f, emit);
        }
        s[side].last = shot[i].at, s[side].gone = now;
    }
    if (s[side].gone > 0 && now - s[side].gone > .03f && now >= s[side].gone && now - s[side].gone < .5f) cyc_burst(his(sub(s[side].last, s_at.root)), (now - s[side].gone) / .5f, 7 * big, 1.0f * big, 14, 2, emit);
    if (act == 0 && was == CYC_STORM) act = CYC_STORM;
    if (act == 0 && was == CYC_GRAB) act = CYC_GRAB, s[side].grab = 1;      /* (he has him: that part has no number of its own) */
    if (act != was) {
        if (act >= 0) s[side].slam = 0, s[side].hit = 0, s[side].grab = 0, s[side].butts = 0, s[side].stage = 0, s[side].raised = 0, s[side].end = 0, s[side].blow = 0, s[side].last_z = 99;
        s[side].act = act, s[side].from = now, s[side].head = head.y, s[side].left = 0;
    }
    const float t = now - s[side].from;
    /* what goes on after his part is over: the spires stand a moment and sink */
    if (s[side].slam > 0 && now >= s[side].slam && now - s[side].slam < 1.15f) {
        const float a = now - s[side].slam;
        const V3 o = s[side].where;
        cyc_answer(o, (V3){0, 0, 1}, a, big, 1, 0, emit);
    } else if (now < s[side].slam) s[side].slam = 0;
    if (s[side].hit > 0 && now >= s[side].hit && now - s[side].hit < .45f) cyc_burst(s[side].hitat, (now - s[side].hit) / .45f, 6 * big, .7f * big, 12, (float)s[side].butts, emit);
    if (act == CYC_BLAST || act == CYC_BOMBER) {
        /* a crag comes together over his hand, and goes with the throw; for the great one the earth goes too */
        const int great = act == CYC_BOMBER;
        const float chest = s_at.joint[J_CHEST].o.z;
        if (!s[side].blow && t > (great ? .70f : .12f) && fist.z > chest + 2.0f * big && fist.z > s[side].last_z + .25f * big) {
            s[side].blow = now;
            if (great) s[side].slam = now, s[side].where = (V3){0, .1f, s_at.joint[J_HIPS].o.z + 6 * big};
        }
        s[side].last_z = fist.z;
        const V3 v = unit(sub(fist, in[0][0]));
        const float a = s[side].blow > 0 ? now - s[side].blow : 0, k = great ? smooth(.05f, .62f, t) : smooth(0, .22f, t), r = (great ? 3.4f : 2.7f) * big;
        if (a < .30f) cyc_shell(add(fist, mul(v, r * .5f)), v, r, s[side].blow > 0 ? 1 : k, s[side].blow > 0 ? a / .30f : 0, 2.1f, emit);
        if (great && !s[side].blow) cyc_orbit(fist, 4.8f * big, .5f * big, k, 9, 9, emit);
        return 1;
    }
    if (act == CYC_STORM) {
        /* the rush is as his other blows. Then he stands before them: the stones of the place rise about him; the fist he
           lifts is a mountain; and where it was aimed the earth and the sea stand up */
        if (s_at.act == CYC_STORM) return 0;
        const V3 hips = s_at.joint[J_HIPS].o, across_ = sub(s_at.joint[J_ARM + SIDE].o, s_at.joint[J_ARM].o);
        V3 ahead = cross(across_, UP);
        ahead.y = 0, ahead = unit(ahead);
        const float stood = hips.y > 3 && hips.y < 14 && t > 6.3f;
        if (!stood) { s[side].crown = 0; return 1; }
        const V3 jump = sub(hips, s[side].stand);
        const int cut = s[side].stage > 0 && dot(jump, jump) > 64 * big * big;
        s[side].stand = hips;
        if (s[side].stage == 0) s[side].stage = 1, s[side].end = now;
        if (s[side].stage == 1 && now - s[side].end > 4.5f && fist.y > s_at.joint[J_ARM].o.y - .5f * big) s[side].stage = 2, s[side].raised = now;
        if (s[side].stage == 2 && cut) s[side].stage = 3, s[side].slam = 0, s[side].raised = now;
        s[side].crown = fminf(1, s[side].crown + dt * 1.4f);
        const float k = smooth(0, 1, s[side].crown), a = now - s[side].raised;
        const V3 v = unit(sub(fist, in[0][0])), ground = {hips.x, .1f, hips.z};
        if (s[side].stage < 3) {
            cyc_orbit(add(hips, (V3){0, 1.5f * big, 0}), 7.5f * big, .8f * big, k, 11, 1.6f, emit);
            cyc_orbit(add(hips, (V3){0, 5.5f * big, 0}), 6.2f * big, .55f * big, k, 8, -2.2f, emit);
        } else {                                             /* (his shoulders are turned by the arm he lifts: that much less) */
            const V3 left = cross(UP, ahead), to = add(mul(ahead, .64f), mul(left, -.77f)), by = cross(UP, to);
            for (int i = -1; i <= 1; i += 2) cyc_answer(add(ground, add(mul(to, 8 * big), mul(by, (float)i * 9 * big))), unit(add(to, mul(by, (float)i * .55f))), a - (i > 0 ? .08f : 0), big, 1.9f, 1, emit);
        }

        if (s[side].stage >= 2) cyc_shell(add(fist, mul(v, .9f * big)), v, 1.75f * big, s[side].stage == 2 ? smooth(0, .3f, a) : 1, 0, .3f, emit);
        return 1;
    }
    if (act == CYC_GRAB) {
        /* as he took two men in the cave: his hand is a rock that shuts; stones ring his brow and each blow of it breaks some */
        const V3 v = unit(sub(fist, in[0][0])), v2 = unit(sub(at[1][0], in[1][0]));
        s[side].crown = fminf(1, s[side].crown + dt * 6);
        const float k = smooth(0, 1, s[side].crown), up = (head.y - s[side].head) / (dt > .004f ? dt : .004f) / big;
        s[side].head = head.y;
        if (s[side].grab && up > 22 && head.z < 2.0f * big && now - s[side].hit > .22f) s[side].hit = now, s[side].butts++, s[side].hitat = add(head, (V3){-1.2f * big, 2.6f * big, .8f * big});
        cyc_shell(add(fist, mul(v, 1.25f * big)), v, 2.6f * big, k, 0, .3f, emit);
        const V3 sh = s_at.joint[J_ARM + SIDE].o, d = sub(at[1][0], sh);
        s[side].left = fminf(1, fmaxf(0, s[side].left + dt * (!s[side].grab || (d.y > 1.5f * big && d.z > 1.5f * big) ? 9 : -5)));
        if (s[side].left > .05f) cyc_shell(add(at[1][0], mul(v2, 1.25f * big)), v2, 2.6f * big, s[side].left, 0, 1.9f, emit);
        if (s[side].grab) cyc_orbit(add(head, (V3){0, 1.4f * big, 0}), 3.0f * big, .55f * big, k, 8, 5, emit);
        cyc_rubble(at[0], 5, k, 6, 0, emit);
        return 1;
    }
    if (s[side].crown > 0) {                                 /* (it falls off him) */
        s[side].crown = fmaxf(0, s[side].crown - dt * 4);
        const V3 v = unit(sub(fist, in[0][0]));
        if (s[side].crown > .03f) cyc_shell(add(fist, mul(v, 1.25f * big)), v, 2.6f * big, 1, 1 - s[side].crown, .3f, emit);
    }
    return 0;
}
#ifdef PREVIEW_TEST
static void cyc_show(const char *what, Emit emit) {
    const float a = getenv("IW_P") ? (float)atof(getenv("IW_P")) : .3f, big = body_size(s_at.chr);
    const V3 f = s_at.joint[J_WRIST].o, h = s_at.skull.o, v = unit(sub(f, s_at.joint[J_ELBOW].o));
    if (*what == 'b') cyc_answer((V3){f.x, .1f, f.z}, (V3){0, 0, 1}, a, big, 1, 0, emit);
    if (*what == 'u') cyc_shell(add(f, mul(v, 1.6f * big)), v, 3.1f * big, a, 0, 2.1f, emit), cyc_orbit(f, 4.4f * big, .5f * big, a, 9, 9, emit);
    if (*what == 'h') cyc_shell(add(f, mul(v, 1.25f * big)), v, 2.6f * big, 1, 0, .3f, emit), cyc_orbit(add(h, (V3){0, 1.4f * big, 0}), 3.0f * big, .55f * big, 1, 8, 5, emit), cyc_burst(add(h, (V3){-1.2f * big, 2.6f * big, .8f * big}), a, 6 * big, .7f * big, 12, 1, emit);
}
#endif
