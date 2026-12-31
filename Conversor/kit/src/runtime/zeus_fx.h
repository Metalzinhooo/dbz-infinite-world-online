/* Zeus's effects (olimpo_fx.h includes it): his fists hold the keraunos, the thunderbolt as the vases have it, a bud of gold leaves
   and prongs of lightning that come together ahead; his feet open the wing of his eagle along the way they come. Become the
   storm he has clouds about the bolt, and more of it. Solid pieces, only while he attacks and on the limb that does. */
static float zf_size(void) { return s_at.form > 0 ? 1.95f : 1.65f; }      /* (he is a head and a half above the others: body_size does not say it) */
static float zf_rnd(float a, float b) { return fr1(sinf(a * 12.9898f + b * 78.233f) * 437.585f) * 2 - 1; }
static float zf_live(float a, float seed, float rate) {      /* -1 to 1: it goes from one place to the next, it does not jump */
    const float t = FX_NOW * rate + seed * 3.1f, w = floorf(t), f = smooth(0, .8f, t - w);
    return zf_rnd(a, w + seed) * (1 - f) + zf_rnd(a, w + 1 + seed) * f;
}
/* a tube with a lit side and a shaded one, all its edges sharp */
static void zf_shaft(const V3 *c, const float *r, int n, int lit, int dim, Emit emit) {
    enum { S = 4 };
    V3 a[FINE_], b[FINE_];
    const V3 light = unit((V3){.5f, .8f, .35f});
    if (n < 2 || n > FINE_) return;
    for (int i = 0; i < n; i++) across(unit(sub(c[i + 1 < n ? i + 1 : i], c[i ? i - 1 : 0])), &a[i], &b[i]);
    for (int j = 0; j < S; j++) {
        V3 p[PER], q[PER];
        int nv = 0;
        for (int i = 0; i < n && nv + 2 <= PER; i++)
            for (int e = 1; e >= 0; e--) { const float g = 2 * PI * (float)(j + e) / S; const V3 o = add(mul(a[i], cosf(g)), mul(b[i], sinf(g))); p[nv] = add(c[i], mul(o, r[i])), q[nv++] = o; }
        const float g = 2 * PI * ((float)j + .5f) / S;
        blow_strip(p, q, nv, dot(add(mul(a[n / 2], cosf(g)), mul(b[n / 2], sinf(g))), light) > .1f ? lit : dim, .5f, .5f, emit);
    }
}
/* lightning along a way of its own: from c[0] on, thrown to one side and the other of it; small ones leave it */
static void zf_bolt(const V3 *c, int n, float amp, float fat, float seed, int forks, int lit, int dim, Emit emit) {
    V3 p[FINE_];
    float r[FINE_];
    if (n < 3 || n > FINE_) return;
    for (int i = 0; i < n; i++) {
        const float q = (float)i / (float)(n - 1);
        V3 a, b;
        across(unit(sub(c[i + 1 < n ? i + 1 : i], c[i ? i - 1 : 0])), &a, &b);
        const float s = (i & 1 ? 1.f : -1.f) * amp * sinf(PI * fminf(1, .12f + q * 1.1f)), g = .6f * zf_live((float)i, seed, 9), w = (.65f + .35f * zf_live((float)i + 9, seed, 11));
        p[i] = i && i < n - 1 ? add(c[i], add(mul(a, s * w * cosf(g + seed)), mul(b, s * w * sinf(g + seed)))) : c[i];
        r[i] = i == n - 1 ? 0 : fat * (1 - .72f * q) * (i ? 1 : .6f);
    }
    zf_shaft(p, r, n, lit, dim, emit);
    for (int k = 0; k < forks; k++) {
        const int i = 1 + (k * 2 + 1) % (n - 2);
        const V3 v = unit(sub(p[i + 1], p[i - 1])), out = unit(sub(p[i], c[i])), go = unit(add(v, mul(out, 1.1f)));
        const float l = amp * (2.6f + 1.2f * zf_live((float)k, seed + 5, 7));
        const V3 f[4] = {p[i], add(p[i], add(mul(go, l * .38f), mul(out, l * .16f))), add(p[i], add(mul(go, l * .62f), mul(out, -l * .06f))), add(p[i], mul(go, l))};
        const float w[4] = {r[i] * .75f, r[i] * .55f, r[i] * .42f, 0};
        zf_shaft(f, w, 4, lit, dim, emit);
    }
}
/* a leaf of gold about the bud, its point turned out */
static void zf_leaf(V3 o, V3 v, V3 out, float l, float w, int color, Emit emit) {
    enum { N = 6 };
    static const float at[N] = {0, .22f, .45f, .68f, .86f, 1}, wide[N] = {.45f, .90f, 1, .70f, .34f, 0}, off[N] = {0, .30f, .38f, .34f, .42f, .66f};
    const V3 x = cross(v, out);
    for (int face = -1; face <= 1; face += 2) {
        V3 p[2][2 * N], q[2 * N];
        for (int i = 0; i < N; i++) {
            const V3 c = add(o, add(mul(v, l * at[i]), mul(out, l * .55f * off[i]))), top = add(c, mul(out, (float)face * w * .22f * wide[i]));
            for (int h = 0; h < 2; h++) { const V3 rim = add(c, mul(x, (h ? 1.f : -1.f) * w * wide[i])); const int s = (face > 0) == h; p[h][2 * i + s] = rim, p[h][2 * i + 1 - s] = top; }
            q[2 * i] = q[2 * i + 1] = mul(out, (float)face);
        }
        for (int h = 0; h < 2; h++) blow_strip(p[h], q, 2 * N, face > 0 ? color : SK_GLASS, .5f, .5f, emit);
    }
}
static void zf_puff(V3 o, float r, float seed, Emit emit) {      /* a small cloud: lit above, dark below */
    enum { R = 6, S = 9 };
    if (r < .04f) return;
    for (int z = 0; z < R; z++) {
        V3 p[2 * S + 2], q[2 * S + 2];
        for (int i = 0; i <= S; i++) for (int e = 0; e < 2; e++) {
            const float t = PI * (float)(z + e) / R, g = 2 * PI * (float)(i % S) / S + seed;
            const V3 d = {sinf(t) * cosf(g), cosf(t), sinf(t) * sinf(g)};
            p[2 * i + e] = add(o, mul(d, r * (1 + .07f * zf_rnd((float)(i % S) + seed, (float)(z + e))))), q[2 * i + e] = d;
        }
        blow_strip(p, q, 2 * S + 2, z < R / 2 ? SK_MAIN : SK_GLASS, .5f, .5f, emit);
    }
}
/* the keraunos at o, ahead along v: k how much of it is there */
static void zf_keraunos(V3 o, V3 v, float size, float k, int prongs, float seed, Emit emit) {
    V3 a, b;
    if (k < .04f) return;
    v = unit(v), across(v, &a, &b);
    const float turn = FX_NOW * 2.2f + seed;
    for (int i = 0; i < 6; i++) { const float g = 2 * PI * (float)i / 6 + seed; zf_leaf(sub(o, mul(v, .25f * size)), v, add(mul(a, cosf(g)), mul(b, sinf(g))), 2.0f * size * k, .42f * size * k, SK_TRIM, emit); }
    blow_ring(sub(o, mul(v, .20f * size)), v, .78f * size * k, .17f * size * k, 10, turn, SK_TRIM, emit);
    for (int i = 0; i <= prongs; i++) {                      /* the one amid them, the longest; the others about it, out and in again */
        enum { N = 7 };
        V3 c[N];
        const float g = turn + 2 * PI * (float)i / (float)prongs, l = size * k * (i ? 3.7f : 5.0f), out = i ? size * 1.25f * k : 0;
        const V3 d = add(mul(a, cosf(g)), mul(b, sinf(g)));
        for (int j = 0; j < N; j++) { const float q = (float)j / (N - 1); c[j] = add(o, add(mul(v, l * q), mul(d, out * sinf(PI * powf(q, .72f)) + (i ? .25f * size * (1 - q) : 0)))); }
        zf_bolt(c, N, (i ? .30f : .42f) * size, (i ? .30f : .46f) * size * (.4f + .6f * k), seed + (float)i * 1.7f, i ? 0 : 2, SK_LIGHT2, SK_LIGHT1, emit);
    }
}
static void zf_fist(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    const float big = zf_size();
    const int storm = s_at.form > 0;
    const V3 v = unit(sub(way[0], in[0]));
    V3 a, b, c[9];
    across(v, &a, &b);
    zf_keraunos(add(way[0], mul(v, .15f * big)), v, big, k, storm ? 4 : 3, (float)which, emit);
    for (int w = 0; w < (storm ? 3 : 2); w++) {              /* it runs up his forearm */
        for (int i = 0; i < 9; i++) { const float q = (float)i / 8, g = 2 * PI * (float)w / (storm ? 3 : 2) + 4.5f * q - FX_NOW * 7, r = big * (.72f + .22f * q); c[i] = add(add(way[0], mul(sub(in[0], way[0]), q * k)), add(mul(a, cosf(g) * r), mul(b, sinf(g) * r))); }
        zf_bolt(c, 9, .22f * big, .13f * big * k, 3.f + (float)w, 0, w & 1 ? SK_LIGHT2 : SK_GLOW, SK_LIGHT1, emit);
    }
    if (m > 2) {                                             /* and is left a moment along the way he has come */
        V3 t[WAY];
        float gone = 0;
        int far_ = 1;                                        /* (when he is carried off it is not his arm that has gone so far) */
        for (t[0] = way[0]; far_ < m && gone < 6 * big; far_++) { const V3 d = sub(way[far_], way[far_ - 1]); const float l = sqrtf(dot(d, d)); if (l > 4 * big) break; gone += l, t[far_] = way[far_]; }
        const float s = smooth(1.5f * big, 5 * big, gone);
        if (s > .1f) zf_bolt(t, far_, .42f * big * s, .24f * big * k * s, 7, 2, SK_LIGHT2, SK_LIGHT1, emit);
    }
    if (storm && s_at.act) for (int i = 0; i < 6; i++) { const float g = 2 * PI * (float)i / 6 + FX_NOW * 1.6f; zf_puff(add(sub(way[0], mul(v, .75f * big)), add(mul(a, cosf(g) * 1.05f * big), mul(b, sinf(g) * 1.05f * big))), big * (.50f + .14f * (float)(i & 1)) * k, (float)i, emit); }
}
/* a feather from o along v, its flat side to `up`: white, its edge alight, a quill of gold */
static void zf_feather(V3 o, V3 v, V3 up, float l, float w, int edge, Emit emit) {
    enum { N = 7 };
    static const float at[N] = {0, .12f, .35f, .60f, .80f, .93f, 1}, wide[N] = {.30f, .80f, 1, .92f, .66f, .34f, 0};
    v = unit(v);
    const V3 u = unit(sub(up, mul(v, dot(up, v)))), x = cross(v, u);
    V3 c[N];
    float r[N];
    for (int i = 0; i < N; i++) c[i] = add(o, add(mul(v, l * at[i]), mul(u, l * .10f * at[i] * at[i]))), r[i] = w * .11f * (1 - at[i]);
    for (int face = -1; face <= 1; face += 2) for (int h = 0; h < 2; h++) {
        V3 p[2 * N], q[2 * N], e[2 * N];
        const int s = (face > 0) == h;
        for (int i = 0; i < N; i++) {
            const V3 rim = add(c[i], mul(x, (h ? 1.f : -1.f) * w * wide[i])), top = add(c[i], mul(u, (float)face * w * .16f * wide[i])), in_ = add(rim, mul(sub(top, rim), .30f));
            p[2 * i + s] = in_, p[2 * i + 1 - s] = top, e[2 * i + s] = rim, e[2 * i + 1 - s] = in_, q[2 * i] = q[2 * i + 1] = mul(u, (float)face);
        }
        blow_strip(p, q, 2 * N, face > 0 ? SK_LIGHT2 : SK_MAIN, .5f, .5f, emit), blow_strip(e, q, 2 * N, edge, .5f, .5f, emit);
    }
    blow_tube(c, r, N, 4, SK_TRIM, emit);
}
static void zf_foot(const V3 *way, int m, float k, int which, Emit emit) {
    enum { F = 11, FEATHERS = 7 };
    const float big = zf_size();
    const int storm = s_at.form > 0;
    V3 o[F];
    const float gone = m > 1 ? cyc_round(way, m, 8 * big, o, F) : 0, open = k * smooth(1, 4, gone / big);
    if (open < .05f) return;
    for (int i = 0; i < FEATHERS; i++) {                     /* the longest at his foot, each the next one's edge over it */
        const float q = (float)i / FEATHERS, y = q * (F - 1);
        const int j = (int)y;
        const V3 at = add(o[j], mul(sub(o[j + 1], o[j]), y - (float)j)), go = unit(sub(o[j ? j - 1 : 0], o[j + 1]));
        V3 out = unit(sub(at, s_at.joint[J_HIPS].o));
        out = unit(sub(out, mul(go, dot(out, go))));
        const V3 flat = unit(cross(go, out));
        const float l = big * open * (4.6f - 2.9f * q), lean = .25f + .75f * q;
        zf_feather(add(sub(at, mul(out, .5f * big)), mul(flat, .05f * big * (float)i)), add(mul(out, cosf(lean)), mul(go, -sinf(lean))), flat, l, big * open * (.72f - .26f * q), storm ? SK_LIGHT1 : i & 1 ? SK_TRIM : SK_LIGHT1, emit);
    }
    zf_bolt(o, F, .30f * big, .30f * big * open, (float)which, storm ? 4 : 2, SK_LIGHT2, SK_LIGHT1, emit);
}
/* ---- his specials. The thunderbolt whole, as the Cyclopes gave it to him: a grip of gold, prongs at either end */
static void zf_whole(V3 o, V3 v, float size, float k, Emit emit) {
    v = unit(v);
    const V3 grip[5] = {sub(o, mul(v, 1.5f * size * k)), sub(o, mul(v, .7f * size * k)), o, add(o, mul(v, .7f * size * k)), add(o, mul(v, 1.5f * size * k))};
    const float r[5] = {.30f * size * k, .40f * size * k, .52f * size * k, .40f * size * k, .30f * size * k};
    if (k < .04f) return;
    blow_tube(grip, r, 5, 6, SK_TRIM, emit);
    for (int i = -1; i <= 1; i++) blow_ring(add(o, mul(v, .62f * (float)i * size * k)), v, .50f * size * k, .13f * size * k, 9, 0, i ? SK_ACCENT : SK_LIGHT1, emit);
    zf_keraunos(grip[4], v, size, k, 4, 1, emit), zf_keraunos(grip[0], mul(v, -1), size, k, 4, 2, emit);
}
/* clouds that gather about a place, in a ring that turns */
static void zf_clouds(V3 o, float ring_, float size, float k, int many, Emit emit) {
    for (int i = 0; i < many + many / 2; i++) {              /* (one bank of it: each well into the next; the lesser ones on top) */
        const int top = i >= many, n = top ? many / 2 : many;
        const float q = fr1((float)i * .618f), s = smooth(q * .4f, q * .4f + .6f, k), g = 2 * PI * (float)(i % many) / (float)n + FX_NOW * .5f, r = ring_ * (top ? .55f : 1) * (1.5f - .5f * s);
        zf_puff(add(o, (V3){cosf(g) * r, (top ? size * .75f : 0) + size * .15f * sinf(FX_NOW * 1.3f + (float)i * 2), sinf(g) * r}), size * (.85f + .35f * q) * s, (float)i, emit);
    }
}
/* lightning out of the sky onto o, and over the ground from there. a: 0 to 1, it comes and is gone */
static void zf_strike(V3 o, float tall, float fat, float a, float seed, int ground, Emit emit) {
    enum { N = 13 };
    V3 c[N];
    const float k = smooth(0, .12f, a) * (1 - smooth(.55f, 1, a));
    if (k < .04f) return;
    for (int i = 0; i < N; i++) { const float q = (float)i / (N - 1); c[i] = add(o, (V3){1.6f * fat * (1 - q) * zf_rnd((float)i, seed), tall * (1 - q), 1.6f * fat * (1 - q) * zf_rnd((float)i + 40, seed)}); }
    zf_bolt(c, N, 1.9f * fat, fat * k, seed, 4, SK_LIGHT2, SK_LIGHT1, emit);
    for (int i = 0; i < ground; i++) {
        V3 g[7];
        const float w = 2 * PI * ((float)i + .4f * zf_rnd((float)i, seed)) / (float)ground, l = tall * .34f * (.7f + .3f * zf_rnd((float)i + 7, seed)) * smooth(0, .30f, a);
        for (int j = 0; j < 7; j++) g[j] = add(o, (V3){cosf(w) * l * (float)j / 6, .25f * fat, sinf(w) * l * (float)j / 6});
        zf_bolt(g, 7, .8f * fat, .55f * fat * k, seed + (float)i, 1, SK_LIGHT2, SK_LIGHT1, emit);
    }
}
/* his eagle's wings at his own shoulders: open 0 to 1, swept back as he goes */
static void zf_wings(float open, float swept, Emit emit) {
    enum { N = 9 };
    const Place *c = &s_at.joint[J_CHEST];
    const float big = zf_size();
    if (open < .04f) return;
    for (int d = -1; d <= 1; d += 2) {
        const V3 side = mul(c->x, (float)d), root = add(c->o, add(mul(side, 1.0f * big), add(mul(c->y, 2.2f * big), mul(c->z, -.95f * big))));
        const V3 lead = unit(add(mul(side, 1 - .45f * swept), add(mul(c->y, .85f - .5f * swept), mul(c->z, -.25f - 1.1f * swept)))), back = mul(c->z, -1);
        const float arm = 3.4f * big * open;
        for (int row = 0; row < 2; row++) for (int i = 0; i < N - 2 * row; i++) {
            const float q = (float)i / (float)(N - 1 - 2 * row), a = (1.25f - 2.0f * q) * open - .35f * swept + .05f * sinf(FX_NOW * 6 + (float)i * .4f);
            const V3 at = add(root, mul(lead, arm * (1 - q))), out = add(mul(side, cosf(a) * (1 - .4f * swept)), add(mul(c->y, sinf(a)), mul(back, .25f + 1.0f * swept)));
            zf_feather(add(at, mul(back, .10f * big * (float)row)), out, back, big * open * (row ? 2.6f - .9f * q : 5.6f - 2.7f * q), big * open * (row ? .50f : .66f), row ? SK_TRIM : SK_LIGHT1, emit);
        }
        V3 l[7];
        for (int i = 0; i < 7; i++) l[i] = add(root, mul(lead, arm * 1.15f * (float)i / 6));
        zf_bolt(l, 7, .22f * big, .34f * big * open, 3 + (float)d, 1, SK_LIGHT2, SK_LIGHT1, emit);
    }
}
extern uint32_t g_zeus_step;      /* (tasks.c) */
enum { ZEUS_THROW = 0x253, ZEUS_RAM = 0x256, ZEUS_FALL = 0x25d, ZEUS_METEOR = 0x25a };
/* 1: he is in one of them, and all there is about his limbs is here */
static int zeus_specials(V3 at[4][WAY], V3 in[4][WAY], float dt, Emit emit) {
    static struct { int act, flew, waves; int show; float seen, began, from, gone, slam, held, arm[2], wings, top; V3 last, where, stand; } s[2];
    const int side = s_at.side & 1, was = s[side].act;
    const float now = FX_NOW, big = zf_size();
    const V3 fist = at[0][0], hips = s_at.joint[J_HIPS].o, chest = s_at.joint[J_CHEST].o;
    int act = s_at.atk ? s_at.act : -1;
    const int cut = act == 0 && was != ZEUS_METEOR && was != ZEUS_FALL && s[side].show && now - s[side].seen < 1.2f;
    if (act == 0 && (was == ZEUS_METEOR || was == ZEUS_FALL)) act = was;      /* (the long part has no number of its own) */
    if (cut) act = s[side].show;              /* (between the two he is for a moment in none: the picture is cut there) */
    if (act != was) { if (act >= 0) s[side].slam = 0, s[side].top = 0, s[side].flew = 0, s[side].held = 0, s[side].waves = act == ZEUS_FALL; s[side].act = act, s[side].from = now; }
    if (cut) s[side].from = s[side].began;
    if (act == ZEUS_METEOR || act == ZEUS_FALL) s[side].show = act, s[side].seen = now, s[side].began = s[side].from;
    else if (act > 0) s[side].show = 0;
    const float t = now - s[side].from;
#ifndef PREVIEW_TEST
    if (act == ZEUS_METEOR || act == ZEUS_FALL || act == ZEUS_RAM) g_zeus_step = g_task_steps;
#endif
    /* what has left his hand: the bolt itself, or, after his fall, lightning that walks over the ground */
    Shot shot[4];
    const int shots = ares_shots(shot, 4);
    float low = 1e9f;
    int first = -1;
    for (int i = 0; i < shots; i++) if (shot[i].at.y < low) low = shot[i].at.y, first = i;
    for (int i = 0; i < shots; i++) {
        const V3 p = his(sub(shot[i].at, s_at.root)), v = unit(his(shot[i].v));
        if (s[side].waves) {
            if (i != first) continue;
            const V3 foot = {p.x, .1f, p.z};
            for (int w = -1; w <= 1; w++) { const float q = now * 3.1f + (float)w * .37f; zf_strike(add(foot, (V3){1.7f * (float)w * big, 0, -1.6f * fabsf((float)w) * big}), (w ? 11 : 15) * big, (w ? .38f : .55f) * big, .13f + .40f * fr1(q), floorf(q) + (float)w * 5, w ? 0 : 5, emit); }
            for (int w = 0; w < 5; w++) zf_puff(add(foot, (V3){(float)(w - 2) * 1.25f * big, .5f * big, (.6f * sinf((float)w * 2 + now * 3) - 1.2f) * big}), (.85f + .25f * (float)(w & 1)) * big, (float)w, emit);
        } else if (shot[i].beam) {
            V3 trail[9];
            for (int k = 0; k < 9; k++) trail[k] = sub(p, mul(v, (4.5f + 1.9f * (float)k) * big));
            zf_whole(p, v, 1.45f * big, 1, emit), zf_bolt(trail, 9, .75f * big, .42f * big, 4, 3, SK_LIGHT2, SK_LIGHT1, emit);
            s[side].last = shot[i].at, s[side].gone = now, s[side].flew = 1;
        } else {
            zf_keraunos(p, v, .85f * big, 1, 3, (float)i, emit);
            s[side].last = shot[i].at, s[side].gone = 0;
        }
    }
    if (s[side].gone > 0 && now - s[side].gone > .03f && now >= s[side].gone && now - s[side].gone < .55f) {      /* (where it ends the sky answers) */
        V3 p = his(sub(s[side].last, s_at.root));
        p.y = .1f, zf_strike(p, 26 * big, .85f * big, (now - s[side].gone) / .55f, 3, 7, emit);
    }
    if (s[side].slam > 0 && now >= s[side].slam && now - s[side].slam < .7f) zf_strike(s[side].where, 30 * big, 1.1f * big, (now - s[side].slam) / .7f, 9, 9, emit);
    if (s[side].wings > 0 && act != ZEUS_RAM) s[side].wings = fmaxf(0, s[side].wings - dt * 5), zf_wings(smooth(0, 1, s[side].wings), 1, emit);
    if (act == ZEUS_THROW) {
        /* he lifts his hand and the bolt is made there; it turns to where it is thrown */
        if (s[side].flew) return 1;
        const float k = smooth(.12f, .75f, t), aim = 1.35f - 1.25f * smooth(.82f, 1.02f, t);
        const V3 o = add(fist, (V3){0, 1.1f * big, 0});
        zf_whole(o, (V3){0, sinf(aim), cosf(aim)}, 1.45f * big, k, emit);
        if (t < .85f) { const float q = t * 3.2f; zf_strike(add(o, (V3){0, 1.5f * big, 0}), 13 * big, .34f * big, fr1(q), floorf(q) + 2, 0, emit); }
        return 1;
    }
    if (act == ZEUS_RAM) {
        /* gathered, the eagle's wings open at his back; he goes, they are swept behind him, and he is the bolt */
        const float to = t < 1.9f ? 1 : 0;
        s[side].wings = to > s[side].wings ? fminf(1, s[side].wings + dt * 2.2f) : fmaxf(0, s[side].wings - dt * 4);
        const float go = smooth(1.12f, 1.28f, t);
        zf_wings(smooth(0, 1, s[side].wings), go, emit);
        const float k = go * (1 - smooth(1.40f, 1.62f, t));
        if (k > .05f) for (int w = 0; w < 4; w++) {
            V3 c[10];
            for (int i = 0; i < 10; i++) { const float q = (float)i / 9, g = now * 8 + 2 * PI * (float)w / 4 + 3 * q, r = 3.1f * big * sinf(PI * powf(.04f + .72f * q, .8f)); c[i] = add(chest, (V3){cosf(g) * r, sinf(g) * r - .5f * big, (5.0f - 11 * q) * big}); }
            zf_bolt(c, 10, .5f * big, .34f * big * k, (float)w, 1, SK_LIGHT2, SK_LIGHT1, emit);
        }
        return 1;
    }
    if (act == ZEUS_FALL) {
        /* the storm comes together over him and feeds the bolt in his fist; he goes up into it; and he comes down as it does */
        const float k = smooth(.7f, 2.0f, t);
        s[side].top = fmaxf(s[side].top, hips.y);
        if (!s[side].slam && s[side].top > 40 && fist.y < 6) s[side].slam = now, s[side].where = (V3){fist.x, .1f, fist.z};
        const float after = s[side].slam > 0 ? now - s[side].slam : 0;
        if (hips.y < 20 && !s[side].slam) {
            zf_clouds((V3){hips.x, 33, hips.z}, 4.6f * big, 2.3f * big, k, 9, emit);
            if (k > .1f) { const float q = t * 2.3f; zf_strike(fist, 32 - fist.y, .45f * big * (.5f + .5f * k), fr1(q), floorf(q), 0, emit); }
        }
        const float left = 1 - smooth(.25f, .6f, after);
        if (left > .04f) for (int h = 0; h < 2; h++) zf_keraunos(at[h][0], unit(sub(at[h][0], in[h][0])), 1.25f * big, smooth(.3f, 1.6f, t) * left, 4, (float)h, emit);
        return 1;
    }
    if (act == ZEUS_METEOR) {
        if (s_at.act == ZEUS_METEOR) return 0;                 /* (the rush: as his other blows) */
        /* the bolt is made over the hand he holds up; then, in the sky, each fist that reaches out has its own */
        const V3 jump = sub(hips, s[side].stand);
        const int cut = dot(jump, jump) > 900;
        s[side].stand = hips;
        if (!s[side].top) s[side].top = now;
        if (cut && now - s[side].top > 1.5f) s[side].flew = 1;
        const V3 sh = s_at.joint[J_ARM].o;
        const int up = !s[side].flew && fist.y > sh.y + .5f * big;
        s[side].held = up ? fminf(1, s[side].held + dt * .8f) : fmaxf(0, s[side].held - dt * 6);
        const float k = smooth(0, 1, s[side].held);
        if (k > .04f) {
            const V3 o = add(fist, (V3){0, 1.2f * big, 0});
            zf_whole(o, (V3){.25f, 1, .1f}, 1.0f * big, k, emit);
        }
        for (int h = 0; h < 2; h++) {
            const V3 d = sub(at[h][0], s_at.joint[J_ARM + h * SIDE].o), e = sub(at[h][0], in[h][0]), f = sub(in[h][0], s_at.joint[J_ARM + h * SIDE].o);
            const float whole = sqrtf(dot(e, e)) + sqrtf(dot(f, f)), reach = sqrtf(dot(d, d)) / (whole > .1f ? whole : 1);
            float *l = &s[side].arm[h];
            *l = cut ? 0 : s[side].flew && reach > .93f && dot(d, s_at.joint[J_CHEST].z) > .35f * whole ? fminf(1, *l + dt * 10) : fmaxf(0, *l - dt * 6);
            if (*l > .06f) zf_fist(at[h], in[h], 1, smooth(0, 1, *l), h, emit);
        }
        return 1;
    }
    return 0;
}
#ifdef PREVIEW_TEST
static void zeus_show(const char *what, Emit emit) {
    const float a = getenv("IW_P") ? (float)atof(getenv("IW_P")) : .3f, big = zf_size();
    const V3 f = s_at.joint[J_WRIST].o, o = add(f, (V3){0, 1.1f * big, 0}), h = s_at.joint[J_HIPS].o;
    if (*what == 't') zf_whole(o, (V3){0, 1, .25f}, 1.45f * big, a, emit);
    if (*what == 'w') zf_wings(1, a, emit);
    if (*what == 's') zf_strike((V3){0, .1f, 8 * big}, 26 * big, .85f * big, a, 3, 7, emit), zf_clouds((V3){h.x, 33, h.z}, 4.6f * big, 2.3f * big, 1, 9, emit);
}
#endif
