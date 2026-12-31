/* The Minotaur's (olimpo_fx.h includes it): out of his fist come the horns he gores with, and his fire wraps them; his kick
   draws the Labyrinth along the way of the hoof, the Greeks' own key, in embers that go out behind it; his specials open it whole.
   All of it solid. Only drawn. */
/* one horn: out to its side, then ahead, the tip turned in; dark where it is rooted, alight at the point */
static void mino_horn(V3 o, V3 v, V3 side, V3 up, float len, float fat, Emit emit) {
    enum { N = 10 };
    V3 c[N];
    float r[N];
    for (int i = 0; i < N; i++) {
        const float q = (float)i / (N - 1);
        c[i] = add(o, add(mul(side, len * .46f * sinf(2.35f * q)), add(mul(v, len * (1.06f - cosf(1.55f * q) * 1.06f)), mul(up, len * .16f * q * q))));
        r[i] = i == N - 1 ? 0 : fat * powf(1 - q, .72f) * (i < 6 && i & 1 ? 1.10f : .94f);
    }
    blow_tube(c, r, 6, 7, SK_LIGHT2, emit), blow_tube(c + 5, r + 5, 3, 7, SK_ACCENT, emit), blow_tube(c + 7, r + 7, 3, 7, SK_GLOW, emit);
}
static void mino_embers(const V3 *way, int m, float k, int many, float phase, Emit emit) {
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    for (int i = 0; i < many; i++) {
        const float life = now * 1.7f + (float)i * .618f + phase, t = fr1(life), seed = (float)i * 2.4f + floorf(life) * 1.7f;
        const int a = (int)(fr1(seed * .37f) * (float)(m - 1));
        const V3 o = add(way[a], mul((V3){cosf(seed) * (.8f + 1.5f * t) + .4f * sinf(now * 9 + seed), -.3f + 4.2f * t, sinf(seed) * (.8f + 1.5f * t)}, big));
        mote(PACK_DEMON, o, UP, big * (.16f + .16f * fr1(seed * 1.3f)) * (1 - t * t), now * 5 + seed, t < .4f ? SK_GLOW : t < .75f ? SK_SILVER : SK_ACCENT, emit);
    }
}
/* the fire of a limb, blown back over it by its going */
static void mino_blaze(const V3 *way, const V3 *in, int m, float k, int many, float phase, Emit emit) {
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    const V3 back = unit(sub(in[0], way[0]));
    V3 a, b;
    across(back, &a, &b);
    for (int i = 0; i < many; i++) {
        const float life = now * 2.4f + (float)i * .618f + phase, t = fr1(life), seed = (float)i * 2.4f + floorf(life) * 1.7f, along = t * t * (float)(m - 1) * .7f;
        const int e = (int)along, f = e + 1 < m ? e + 1 : e;
        const V3 round = add(mul(a, cosf(seed)), mul(b, sinf(seed)));
        const V3 o = add(add(way[e], mul(sub(way[f], way[e]), along - (float)e)), add(mul(round, big * (.75f + .25f * t)), mul(back, big * (1.9f * t - .3f))));
        const float size = big * (1 - .65f * t) * (.8f + .2f * sinf(seed * 3 + now * 17));
        const int lit = t < .22f ? SK_GLOW : t < .58f ? SK_SILVER : SK_ACCENT, dim = t < .22f ? SK_SILVER : t < .58f ? SK_ACCENT : SK_DARK;
        mino_flame(o, add(mul(back, 1.1f + .5f * t), mul(round, .3f)), size * (3.9f + 1.9f * fr1(seed)), size * .80f, now * 13 + seed, lit, dim, emit);
    }
}
static void mino_fist(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    const float big = body_size(s_at.chr);
    const V3 v = unit(sub(way[0], in[0])), flat = fabsf(v.y) > .85f ? (V3){1, 0, 0} : (V3){0, 1, 0}, side = unit(cross(flat, v)), up = cross(v, side), o = add(way[0], mul(v, big * .35f));
    for (int e = -1; e <= 1; e += 2) mino_horn(add(o, mul(side, (float)e * .55f * big * k)), v, mul(side, (float)e), up, 4.7f * big * k, .62f * big * k, emit);
    mino_blaze(way, in, m, k, 13, (float)which * .3f, emit);
    mino_embers(way, m, k, 8, (float)which * .3f, emit);
}
/* the key along a way: c, the way; out, from it to its other rail, high wide; hot: how far on it still glows, 1 all of it */
static V3 mino_at(const V3 *c, const V3 *out, const float *high, int n, float s, float h) {
    const float y = fmaxf(0, fminf(1, s)) * (float)(n - 1);
    const int a = (int)y < n - 1 ? (int)y : n - 2;
    const float t = y - (float)a;
    return add(add(c[a], mul(sub(c[a + 1], c[a]), t)), mul(add(mul(out[a], 1 - t), mul(out[a + 1], t)), (high[a] + (high[a + 1] - high[a]) * t) * h));
}
static void mino_key(const V3 *c, const V3 *out, const float *high, int n, int cells, float hot, Emit emit) {
    static const float at[7][2] = {{0, 0}, {0, 1}, {.74f, 1}, {.74f, .42f}, {.37f, .42f}, {.37f, 0}, {1, 0}};
    static const int fire[4] = {SK_GLOW, SK_SILVER, SK_ACCENT, SK_DARK};
    for (int i = 0; i < cells; i++) {
        const float mid = ((float)i + .5f) / (float)cells, cool = (mid - (hot - .25f)) * 4 / 1.0f;
        const int color = fire[cool < 0 ? 0 : cool > 2.99f ? 3 : (int)cool + (hot < 1)];
        const int e = (int)(mid * (float)(n - 1));
        const float fat = .125f * high[e];
        if (fat < .015f) continue;
        for (int j = 0; j < 6; j++) {
            const int level = at[j][1] == at[j + 1][1], many = level ? 3 : 2;
            V3 p[3];
            float r[3];
            for (int g = 0; g < many; g++) {
                const float t = (float)g / (float)(many - 1);
                p[g] = mino_at(c, out, high, n, ((float)i + at[j][0] + (at[j + 1][0] - at[j][0]) * t) / (float)cells, at[j][1] + (at[j + 1][1] - at[j][1]) * t), r[g] = fat;
            }
            const V3 v = mul(unit(sub(p[many - 1], p[0])), fat * .7f);      /* (its corners closed) */
            p[0] = sub(p[0], v), p[many - 1] = add(p[many - 1], v);
            blow_tube(p, r, many, 4, color, emit);
        }
    }
    for (int e = 0; e < 2; e++) {                            /* its two rails */
        V3 p[FINE_];
        float r[FINE_];
        for (int i = 0; i < n; i++) p[i] = add(c[i], mul(out[i], high[i] * (e ? 1.30f : -.30f))), r[i] = .065f * high[i];
        blow_tube(p, r, n, 4, e ? SK_SILVER : SK_ACCENT, emit);
    }
}
static void mino_hoof(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    enum { F = 15 };
    const float big = body_size(s_at.chr), now = FX_NOW;
    V3 o[F], c[F], out[F];
    float h[F];
    const float gone = m > 1 ? cyc_round(way, m, 15 * big, o, F) : 0, wide = k * smooth(1.5f, 6, gone / big);
    if (wide > .05f) {
        for (int i = 0; i < F; i++) {
            const float q = (float)i / (F - 1);
            const V3 go = unit(sub(o[i ? i - 1 : 0], o[i < F - 1 ? i + 1 : F - 1]));
            out[i] = unit(sub(o[i], s_at.joint[J_HIPS].o)), out[i] = unit(sub(out[i], mul(go, dot(go, out[i]))));
            h[i] = big * wide * 2.5f * powf(1 - q, .6f), c[i] = sub(o[i], mul(out[i], big * .6f * wide));
        }
        mino_key(c, out, h, F, 6, .55f, emit);
        for (int i = 1; i < 7; i++) {                        /* (fire off its outer rail) */
            const int e = i * 2 - 1;
            const float flick = .8f + .2f * sinf(now * 17 + (float)i * 2.1f);
            mino_flame(add(c[e], mul(out[e], h[e] * 1.25f)), add(mul(out[e], .8f), mul(unit(sub(o[e + 1], o[e])), 1.6f)), h[e] * 1.15f * flick, h[e] * .24f, now * 13 + (float)i, i < 4 ? SK_SILVER : SK_ACCENT, i < 4 ? SK_ACCENT : SK_DARK, emit);
        }
    }
    mino_blaze(way, in, m, k * 1.15f, 10, (float)which * .3f, emit);
    mino_embers(way, m, k, 9, (float)which * .3f, emit);
}
/* the Labyrinth's round wall about v */
static void mino_maze(V3 o, V3 v, float r, float high, float turned, int cells, float hot, Emit emit) {
    enum { N = 25 };
    V3 a, b, c[N], out[N];
    float h[N];
    if (high < .05f) return;
    across(unit(v), &a, &b);
    for (int i = 0; i < N; i++) { const float g = 2 * PI * (float)i / (N - 1) + turned; out[i] = add(mul(a, cosf(g)), mul(b, sinf(g))), c[i] = add(o, mul(out[i], r)), h[i] = high; }
    mino_key(c, out, h, N, cells, hot, emit);
}
/* his foot is by the ground (limb: 2 or 3) */
static int mino_low(int limb) { return limb < 2 || s_at.joint[J_ANKLE + (limb - 2) * SIDE].o.y - s_at.root.y < 4 * body_size(s_at.chr); }
/* what his specials leave: at each kick of the three and each fist that lands the Labyrinth opens, and goes out; and in the
   show of his supreme, while he sits up there with the fuse, it turns behind him */
static void mino_specials(V3 at[4][WAY], const float *level, Emit emit) {
    static struct { int act, box, ahead, limb; float hit, sat, then; V3 v, face; } s[2];
    const int side = s_at.side & 1, act = s_at.atk ? s_at.act : 0, was = s[side].act;
    const float now = FX_NOW, big = body_size(s_at.chr);
    float dt = now - s[side].then;
    int k = -1;
    s[side].then = now;
    if (dt < 0 || dt > .25f) dt = .016f;
    if (act != was) s[side].ahead = 0;
    if (act == MINO_KICK) {
        const V3 r = s_at.joint[J_ANKLE].o, l = s_at.joint[J_ANKLE + SIDE].o, f = sub(r, l);
        const V3 mid = sub(mul(add(r, l), .5f), s_at.joint[J_HIPS].o);
        const float d = (f.x * mid.x + f.z * mid.z > 0 ? 1.f : -1.f) * sqrtf(f.x * f.x + f.z * f.z);
        const int foot = d > 0 ? 2 : 3;
        if (fabsf(d) > 6 * big && !mino_low(foot) && s[side].ahead != foot) s[side].ahead = k = foot;
    } else if (act == MINO_ROLL && s_at.box && (!s[side].box || act != was)) k = level[1] > level[0] ? 1 : 0;
    if (k >= 0) s[side].hit = now, s[side].limb = k, s[side].v = unit(sub(at[k][0], s_at.joint[J_HIPS].o)), s[side].v.y *= .3f;
    s[side].act = act, s[side].box = s_at.box;
    const float a = now - s[side].hit;
    if (s[side].hit > 0 && a >= 0 && a < .36f) {
        const float t = a / .36f, open = 1 - (1 - t) * (1 - t), gone = 1 - smooth(.45f, 1, t);
        mino_maze(at[s[side].limb][0], s[side].v, big * (1.2f + 4.2f * open), 1.5f * big * gone, now * 2.5f, 12, t < .3f ? 2 : .55f, emit);
    }
    const V3 rf = sub(s_at.joint[J_ANKLE].o, s_at.root), lf = sub(s_at.joint[J_ANKLE + SIDE].o, s_at.root);
    const int sits = s_at.atk && !s_at.act && fabsf(rf.y - 14.3f) < .9f && fabsf(lf.y - 14.8f) < .9f && fabsf(rf.x - 7.1f) < 1.2f && fabsf(lf.x - 1.7f) < 1.2f;
    s[side].sat = sits ? fminf(1, s[side].sat + dt * 1.6f) : fmaxf(0, s[side].sat - dt * 5);
    if (s[side].sat > .03f) {
        const float g = s[side].sat * s[side].sat * (3 - 2 * s[side].sat);
        V3 face = s_at.skull.z;
        face.y = 0, face = unit(face);
        s[side].face = s[side].sat < .1f ? face : unit(add(s[side].face, mul(sub(face, s[side].face), fminf(1, dt * 1.5f))));
        const V3 o = add(add(s_at.joint[J_HIPS].o, (V3){0, 7.5f * big, 0}), mul(s[side].face, -4.5f * big));
        mino_maze(o, s[side].face, 7.2f * big * (.6f + .4f * g), 1.7f * big * g, now * .5f, 14, 2, emit);
        mino_maze(o, s[side].face, 10.6f * big * (.6f + .4f * g), 1.7f * big * g, -now * .35f, 20, .6f, emit);
    }
}
#ifdef PREVIEW_TEST
static void mino_show(const char *what, Emit emit) {
    const float p = getenv("IW_P") ? (float)atof(getenv("IW_P")) : .5f, big = body_size(s_at.chr);
    if (*what == 'm') mino_maze(add(s_at.joint[J_WRIST + SIDE].o, (V3){0, 0, 1}), (V3){0, 0, 1}, big * (1.2f + 4.2f * p), 1.5f * big, 1, 12, p < .3f ? 2 : .55f, emit);
}
#endif
