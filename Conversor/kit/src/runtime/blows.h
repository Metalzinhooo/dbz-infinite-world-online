/* What a legend's blows leave in the air (skins3d.c includes it): solid pieces along the way his fist or his foot has just come,
   told from his last poses. The game has a number for each animation of a blow (0x200 and on, some hundred and sixty): it
   chooses the shape, how many, how wide, which way it turns, so each has one of its own. Only drawn: the fight knows nothing of it. */
enum { WAY = 15, SHAPES = 8, FINE_ = 2 * WAY - 1 };
typedef struct { V3 at[FINE_], in[FINE_]; int n; float power, age; int act, limb; } Blow;
static void blow_strip(const V3 *p, const V3 *q, int nv, int color, float u, float v, Emit emit) {
    static uint32_t b[4 + 4 + 12 * PER + 4] __attribute__((aligned(64)));
    if (nv < 3 || nv > PER) return;
    b[0] = b[1] = b[2] = 0;
    b[3] = 0x6C00C000u | (1u + 3u * (uint32_t)nv) << 16;
    b[4] = 1; b[5] = (uint32_t)nv; b[6] = b[7] = 0;
    for (int i = 0; i < nv; i++) {
        float f[12] = {p[i].x, p[i].y, p[i].z, 1, q[i].x, q[i].y, q[i].z, 1, 0, 0, 1, 0};
        colour_at(&f[8], color, u, v);
        memcpy(&b[8 + 12 * i], f, 48);
    }
    const uint32_t n = 8 + 12 * (uint32_t)nv;
    b[n] = 0x14000008u, b[n + 1] = b[n + 2] = b[n + 3] = 0;
    emit(b, n + 4);
}
static void across(V3 v, V3 *a, V3 *b) { *a = unit(cross(fabsf(v.y) > .85f ? (V3){1, 0, 0} : (V3){0, 1, 0}, v)); *b = cross(v, *a); }
/* a tube through n places, r wide at each; sides: 4 is square */
static void blow_tube(const V3 *c, const float *r, int n, int sides, int color, Emit emit) {
    V3 a[FINE_], b[FINE_];
    if (n < 2) return;
    for (int i = 0; i < n; i++) across(unit(sub(c[i + 1 < n ? i + 1 : i], c[i ? i - 1 : 0])), &a[i], &b[i]);
    for (int j = 0; j < sides; j++) {
        V3 p[PER], q[PER];
        int nv = 0;
        for (int i = 0; i < n && nv + 2 <= PER; i++)
            for (int e = 1; e >= 0; e--) { const float g = 2 * PI * (float)(j + e) / (float)sides; const V3 o = add(mul(a[i], cosf(g)), mul(b[i], sinf(g))); p[nv] = add(c[i], mul(o, r[i])), q[nv++] = o; }
        blow_strip(p, q, nv, color, .5f, .5f, emit);
    }
}
/* what each collection's are made of: a star, a flame, a prism of gold, a cube, a leaf, a crystal; about v */
static void mote(int pack, V3 o, V3 v, float s, float turned, int color, Emit emit) {
    V3 a, b;
    v = unit(v), across(v, &a, &b);
    const float c = cosf(turned), d = sinf(turned);
    const V3 x = add(mul(a, c), mul(b, d)), y = sub(mul(b, c), mul(a, d));
    const int cube = pack == PACK_CYBER, flat = pack == PACK_DRUID;
    const float up = cube ? .62f : pack == PACK_DEMON ? 1.7f : pack == PACK_NATAL ? 1.35f : pack == PACK_SPACE ? .35f : 1, down = pack == PACK_DEMON ? .45f : up, wide = cube ? .85f : flat ? .45f : pack == PACK_SPACE ? 1 : .42f, thin = flat ? .12f : wide;
    const int n = pack == PACK_SPACE ? 10 : cube ? 4 : 4;
    V3 rim[11];
    for (int i = 0; i <= n; i++) { const float g = 2 * PI * (float)i / (float)n, k = pack == PACK_SPACE && i & 1 ? .42f : 1; rim[i] = add(mul(x, cosf(g) * wide * k * s), mul(y, sinf(g) * thin * k * s)); }
    for (int e = -1; e <= 1; e += 2) {
        const V3 tip = add(o, mul(v, (float)e * (e > 0 ? up : down) * s));
        for (int i = 0; i < n; i += 2) {
            V3 p[5] = {add(o, rim[i]), tip, add(o, rim[i + 1]), tip, add(o, rim[i + 2])}, q[5];
            if (cube) for (int k = 0; k < 5; k += 2) p[k] = add(p[k], mul(v, (float)e * .05f * s));
            for (int k = 0; k < 5; k++) q[k] = unit(add(sub(p[k == 1 || k == 3 ? 2 : k], o), mul(v, (float)e * .5f * s)));
            if (e < 0) { const V3 t = p[0], w = p[4]; p[0] = w, p[4] = t; const V3 tn = q[0]; q[0] = q[4], q[4] = tn; }
            blow_strip(p, q, 5, color, .5f, .5f, emit);
        }
    }
}
static void blow_ring(V3 o, V3 v, float r, float fat, int sides, float turned, int color, Emit emit) {
    V3 a, b, c[13];
    float w[13];
    across(v, &a, &b);
    if (sides > 12) sides = 12;
    for (int i = 0; i <= sides; i++) { const float g = 2 * PI * (float)i / (float)sides + turned; c[i] = add(o, add(mul(a, cosf(g) * r), mul(b, sinf(g) * r))), w[i] = fat; }
    blow_tube(c, w, sides + 1, 4, color, emit);
}
/* the poses of one side, the newest first, from the one that is being drawn: where his fists and feet were, from where he stands now */
static int way_back(V3 at[4][WAY], V3 in[4][WAY], int act[WAY]) {
    static const uint8_t tip[4] = {J_WRIST, J_WRIST + SIDE, J_ANKLE, J_ANKLE + SIDE}, mid[4] = {J_ELBOW, J_ELBOW + SIDE, J_KNEE, J_KNEE + SIDE};
    int n = 0;
    for (uint32_t i = s_from; i-- && s_from - i < POSES - 8 && n < WAY;) {
        const Pose *p = &s_pose[i % POSES];
        const uint32_t q = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
        if (q & 1 || q != 2 * i + 2) break;
        if (p->side != s_at.side) continue;
        const V3 by = sub(p->root, s_at.root);
        const int whole = p->whole && dot(by, by) < 900;
        act[n] = p->act;
        for (int k = 0; k < 4 && whole; k++) {
            const V3 t = p->joint[tip[k]].o, m = p->joint[mid[k]].o;
            at[k][n] = add(by, add(t, mul(unit(sub(t, m)), k < 2 ? .75f : .35f))), in[k][n] = add(by, m);
        }
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (!whole || __atomic_load_n(&p->seq, __ATOMIC_RELAXED) != q) break;
        n++;
    }
    return n;
}
static V3 through(V3 a, V3 b, V3 c, V3 d) {                 /* half way from b to c */
    return sub(mul(add(b, c), .5625f), mul(add(a, d), .0625f));
}
#include "olimpo_fx.h"
static void blow_drawn(int pack, const Blow *w, int glow, Emit emit) {
    if ((s_at.chr == CHR_HERCULE || s_at.chr == 34 || s_at.chr == 20 || s_at.chr == 35) && pack == PACK_TOP) { if (skin_fx()) minotaur_blow(w, glow, emit); return; }
    if (pack == PACK_TOP && olimpo_epic(s_at.chr)) return;      /* (an epic has none) */
    if (!skin_fx()) return;
    const uint32_t id = ((uint32_t)w->act * 2654435761u) >> 8;
    const int shape = (w->act + (w->act >> 3) * 3) % SHAPES, many = 2 + (int)(id % 3), swap = id >> 4 & 1;
    const int c1 = swap ? SK_LIGHT2 : SK_LIGHT1, c2 = swap ? SK_LIGHT1 : SK_TRIM, sides = pack == PACK_CYBER ? 4 : pack == PACK_NATAL ? 5 : 7;
    const float big = 2.05f * body_size(s_at.chr) * (.85f + .10f * (float)(id >> 6 & 3)) * (1 + .06f * (float)(s_at.form > 0 ? s_at.form > 4 ? 4 : s_at.form : 0)), now = (float)(rt_now_us() % 62831853ull) * 1e-6f, spin_ = now * (id >> 9 & 1 ? 11.f : -11.f);
    const float P = w->power;
    const V3 tip = w->at[0], dir = unit(sub(w->at[0], w->at[w->n > 3 ? 3 : w->n - 1]));
    const int n = w->n;
    V3 c[FINE_], a, b;
    float r[FINE_];
    across(dir, &a, &b);
    if (glow) {                                             /* a light about what is there */
        for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1); c[i] = w->at[i], r[i] = big * P * 1.05f * (1 - q) * (1 - .25f * q); }
        blow_tube(c, r, n, 7, c1, emit);
        return;
    }
    for (int i = 2; i < n; i += 3) {                        /* a few small ones left along the way, smaller and smaller */
        const float q = (float)i / (float)(n - 1), g = (float)i * 2.4f + now * 5;
        mote(pack, add(w->at[i], mul(add(mul(a, cosf(g)), mul(b, sinf(g))), big * P * (.45f + .5f * q))), dir, big * P * .34f * (1 - q), g, SK_LIGHT2, emit);
    }
    switch (shape) {
    case 0:                                                 /* a comet */
        for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1), f = pack == PACK_DEMON ? 1 + .30f * sinf(9 * q - now * 22) : 1; c[i] = w->at[i], r[i] = big * P * .56f * (1 - q) * f; }
        blow_tube(c, r, n, sides, c1, emit);
        mote(pack, tip, dir, big * P * 1.15f, spin_, c2, emit);
        break;
    case 1:                                                 /* threads that wind about the way */
        for (int k = 0; k < many; k++) {
            for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1), g = 2 * PI * (float)k / (float)many + 9 * q + spin_ * .5f, f = big * P * (.35f + .95f * q); c[i] = add(w->at[i], add(mul(a, cosf(g) * f), mul(b, sinf(g) * f))), r[i] = big * P * .17f * (1 - q * q); }
            blow_tube(c, r, n, pack == PACK_CYBER ? 4 : 5, k & 1 ? c2 : c1, emit);
        }
        break;
    case 2:                                                 /* the edge of a blade, as wide as his forearm goes */
        for (int e = 0; e < 2; e++) {
            V3 p[PER], q_[PER];
            int nv = 0;
            for (int i = 0; i < n && nv + 2 <= PER; i++) {
                const float q = (float)i / (float)(n - 1), l = (1 - q) * P * (.55f + .15f * (float)many);
                const V3 out = add(w->at[i], mul(sub(w->at[i], w->in[i]), .20f * P)), low = add(out, mul(sub(w->in[i], w->at[i]), l));
                const V3 t = sub(w->at[i ? i - 1 : 0], w->at[i + 1 < n ? i + 1 : i]);
                V3 f = unit(cross(t, sub(w->at[i], w->in[i])));
                if (e) f = mul(f, -1);
                const V3 off = mul(f, .05f * big);
                p[nv] = add(e ? low : out, off), q_[nv++] = f, p[nv] = add(e ? out : low, off), q_[nv++] = f;
            }
            blow_strip(p, q_, nv, e ? c2 : c1, .5f, .5f, emit);
        }
        for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1); c[i] = add(w->at[i], mul(sub(w->at[i], w->in[i]), .20f * P)), r[i] = big * P * .15f * (1 - q); }
        blow_tube(c, r, n, 4, SK_LIGHT2, emit);
        break;
    case 3:                                                 /* claws */
        for (int k = 0; k <= many; k++) {
            const float at = ((float)k - .5f * (float)many) * .62f * big;
            for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1), z = q - .18f; const V3 f = unit(cross(dir, sub(w->at[i], w->in[i]))); c[i] = add(w->at[i], mul(f, at)), r[i] = big * P * .24f * fmaxf(0, 1 - (z < 0 ? z * z * 30 : z * 1.22f)); }
            blow_tube(c, r, n, 4, k & 1 ? c2 : c1, emit);
        }
        break;
    case 4:                                                 /* rings he has gone through */
        for (int k = 0; k <= many; k++) {
            const int i = k * (n - 1) / (many + 1);
            const float q = (float)i / (float)(n - 1);
            const V3 v = unit(sub(w->at[i ? i - 1 : 0], w->at[i + 1 < n ? i + 1 : i]));
            blow_ring(w->at[i], v, big * P * (.75f + 1.5f * q), big * P * .16f * (1 - .7f * q), pack == PACK_CYBER ? 4 : pack == PACK_NATAL ? 6 : pack == PACK_DESERT ? 8 : 12, spin_ * (k & 1 ? .3f : -.3f), k & 1 ? c2 : c1, emit);
        }
        break;
    case 5:                                                 /* what falls from his fist */
        for (int i = 0; i < n; i += 2) {
            const float q = (float)i / (float)(n - 1), g = (float)i * 2.4f + (float)(id & 7), f = big * (.25f + 1.3f * q);
            mote(pack, add(w->at[i], add(add(mul(a, cosf(g) * f), mul(b, sinf(g) * f)), (V3){0, (pack == PACK_DEMON ? 1.1f : -1.1f) * q * q, 0})), pack == PACK_DEMON ? (V3){0, 1, 0} : add(dir, mul(a, sinf(g + now * 6))), big * P * .62f * (1 - .75f * q), g + spin_, i & 2 ? c2 : c1, emit);
        }
        for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1); c[i] = w->at[i], r[i] = big * P * .20f * (1 - q); }
        blow_tube(c, r, n, 4, SK_LIGHT2, emit);
        break;
    case 6: {                                               /* a drill */
        for (int k = 0; k < 2; k++) {
            const float l = big * P * (k ? 1.7f : 2.7f);
            for (int i = 0; i < 6; i++) { const float q = (float)i / 5; c[i] = add(tip, mul(dir, l * (.62f - q))), r[i] = big * P * (k ? .98f : .50f) * powf(q, .8f) * (k ? 1 : 1.05f); }
            if (k) { for (int j = 0; j < many + 1; j++) { V3 h[6]; float t[6]; for (int i = 0; i < 6; i++) { const float q = (float)i / 5, g = 2 * PI * (float)j / (float)(many + 1) + 4 * q + spin_; h[i] = add(c[i], add(mul(a, cosf(g) * r[i]), mul(b, sinf(g) * r[i]))), t[i] = big * P * .15f * (1 - .5f * q); } blow_tube(h, t, 6, 4, c2, emit); } }
            else blow_tube(c, r, 6, sides, c1, emit);
        }
        break;
    }
    default: {                                              /* it opens as a flower, as a sun */
        const int petals = 5 + many;
        const float open = w->age < 1 ? w->age : 1;
        for (int k = 0; k < petals; k++) {
            const float g = 2 * PI * (float)k / (float)petals + spin_ * .35f;
            const V3 o = add(mul(a, cosf(g)), mul(b, sinf(g))), v = unit(add(mul(o, .35f + open), mul(dir, -.55f)));
            for (int i = 0; i < 5; i++) { const float q = (float)i / 4; c[i] = add(tip, add(mul(v, big * P * (.35f + 1.7f * q)), mul(dir, -.5f * q * q * big))), r[i] = big * P * .30f * sinf(PI * (.16f + .84f * q)) * (pack == PACK_DEMON ? 1 - .5f * q : 1); }
            blow_tube(c, r, 5, 4, k & 1 ? c2 : c1, emit);
        }
        mote(pack, tip, dir, big * P * .8f, spin_, SK_LIGHT2, emit);
        for (int i = 0; i < n; i++) { const float q = (float)i / (float)(n - 1); c[i] = w->at[i], r[i] = big * P * .22f * (1 - q); }
        blow_tube(c, r, n, 4, c1, emit);
    }
    }
}
/* the blow under way in the pose at hand; 0: none */
static int blow_of(Blow *w) {
    V3 at[4][WAY], in[4][WAY];
#ifdef PREVIEW_TEST
    if (getenv("IW_FAKE")) {                                 /* (a blow made up, to look at its effects) */
        const int limb = atoi(getenv("IW_FAKE")), j = limb > 1 ? J_ANKLE + (limb - 2) * SIDE : J_WRIST + limb * SIDE;
        const V3 t = s_at.joint[j].o;
        const float p = getenv("IW_P") ? (float)atof(getenv("IW_P")) : .7f, go = limb > 1 ? 0 : 3.0f * smooth(0, .6f, p);
        w->n = 11, w->limb = limb, w->act = 0x210, w->age = p, w->power = smooth(0, .22f, p) * (1 - smooth(.8f, 1, p));
        if (w->power < .05f) return 0;
        for (int i = 0; i < w->n; i++) { const float q = (float)i / 10; w->at[i] = add(add(t, (V3){0, 0, go}), (V3){q * q * 3.2f * (limb & 1 ? -1.f : 1.f), q * 1.1f, -7.0f * q}), w->in[i] = add(w->at[i], (V3){0, 1.4f, -1}); }
        return 1;
    }
#endif
    int act[WAY], n, best = -1, since = 0;
    if (s_at.act < 0x200 || s_at.act > 0x2ff || !s_from) return 0;
    n = way_back(at, in, act);
    while (since < n && act[since] == s_at.act) since++;
    if (n < 4) return 0;
    /* the limb that has gone the farthest from him since it began, against the rest of him */
    float most = 0, l[4];
    const int look = since < 4 ? 4 : since < 11 ? since : 11;
    for (int k = 0; k < 4; k++) {
        l[k] = 0;
        for (int i = 0; i + 1 < look; i++) { const V3 d = sub(sub(at[k][i], at[k][i + 1]), sub(in[k][i], in[k][i + 1])); l[k] += sqrtf(dot(d, d)) * (k < 2 ? 1.f : .92f); }
        const V3 out = sub(at[k][0], s_at.joint[J_HIPS].o);         /* (the one that reaches out is the one that hits, not the one drawn back) */
        l[k] *= .25f + sqrtf(out.x * out.x + out.z * out.z) * .16f;
        if (l[k] > most) most = l[k], best = k;
    }
    if (best < 0 || most < .9f) return 0;
    /* its way since then, shorter as it stops */
    float far_ = 0;
    int m = 1;
    while (m < n && m < since + 2) { const V3 d = sub(at[best][m], at[best][m - 1]); far_ += sqrtf(dot(d, d)); if (far_ > 11) break; m++; }
    if (m < 4) return 0;
    if (far_ < 1.0f) return 0;
    w->n = 0;
    for (int i = 0; i < m && w->n < FINE_; i++) {
        w->at[w->n] = at[best][i], w->in[w->n++] = in[best][i];
        if (i + 1 < m && w->n < FINE_) {
            const int a = i ? i - 1 : 0, d = i + 2 < m ? i + 2 : i + 1;
            w->at[w->n] = through(at[best][a], at[best][i], at[best][i + 1], at[best][d]), w->in[w->n++] = through(in[best][a], in[best][i], in[best][i + 1], in[best][d]);
        }
    }
    w->act = s_at.act, w->age = (float)since / 7, w->limb = best;
    { static int said; if (getenv("IW_BLOWS") && said != w->act) said = w->act, fprintf(stderr, "blow %x shape %d limb %d far %.2f\n", w->act, (w->act + (w->act >> 3) * 3) % SHAPES, best, far_); }
    w->power = smooth(.9f, 4.2f, far_) * smooth(0, 3, (float)since);
    return w->power > .12f;
}
