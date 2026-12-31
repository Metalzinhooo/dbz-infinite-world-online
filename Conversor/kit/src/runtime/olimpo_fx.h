/* The Minotaur's effects (blows.h includes it), all of them solid pieces with a light side and a shaded one. Only while the
   fight says he attacks, and on the limb that does: his fists burn; his hooves throw burning stone. Each limb comes up and
   goes down on its own, softly. Only drawn. */
#ifdef PREVIEW_TEST
#define FX_NOW (getenv("IW_T") ? (float)atof(getenv("IW_T")) : (float)(rt_now_us() % 62831853ull) * 1e-6f)
#else
/* the fight's own time, smooth between its steps: where the game runs slow, or stands still, these do as he does */
extern volatile uint32_t g_task_steps;
static float fx_now(void) {
    static double t;
    static uint64_t then;
    const uint64_t us = rt_now_us();
    const double step = (double)g_task_steps / 60;
    t += then ? (double)(us - then) * 1e-6 : 0, then = us;
    if (t > step + 1. / 60) t = step + 1. / 60;
    if (t < step - 1. / 60) t = step - 1. / 60;
    return (float)fmod(t < 0 ? 0 : t, 628.31853);
}
#define FX_NOW fx_now()
#endif
/* a tongue of fire with a body: five sides of it, those turned to the light in `lit`, the others in `dim` */
static void mino_flame(V3 o, V3 lean, float tall, float wide, float phase, int lit, int dim, Emit emit) {
    enum { N = 6, S = 7 };
    V3 c[N], a, b;
    float r[N];
    const V3 up = unit(add((V3){0, 1, 0}, lean)), light = unit((V3){.6f, .7f, .4f});
    across(up, &a, &b);
    for (int i = 0; i < N; i++) {
        const float q = (float)i / (N - 1), sway = sinf(phase + q * 4.2f) * q * wide * .9f;
        c[i] = add(o, add(mul(up, q * tall), add(mul(a, sway), mul(b, cosf(phase * .7f + q * 3) * q * wide * .6f))));
        r[i] = wide * (i == 0 ? .45f : (1 - q) * (1 - q * q * .3f) * 1.2f);
    }
    for (int j = 0; j < S; j++) {
        V3 p[PER], nm[PER];
        int nv = 0;
        for (int i = 0; i < N; i++)
            for (int e = 1; e >= 0; e--) { const float g = 2 * PI * (float)(j + e) / S + phase * .15f; const V3 out = add(mul(a, cosf(g)), mul(b, sinf(g))); p[nv] = add(c[i], mul(out, r[i])), nm[nv++] = out; }
        const float g = 2 * PI * ((float)j + .5f) / S + phase * .15f;
        blow_strip(p, nm, nv, dot(add(mul(a, cosf(g)), mul(b, sinf(g))), light) > 0 ? lit : dim, .5f, .5f, emit);
    }
}
/* ---- Ares. His fist: the head of a spear, black iron with its edges alight, that stands out of it */
static void ares_point(V3 o, V3 v, V3 flat, float len, float wide, Emit emit) {
    enum { N = 7 };
    static const float at[N] = {0, .10f, .24f, .36f, .58f, .80f, 1}, w[N] = {.16f, .20f, .55f, 1, .74f, .40f, 0};
    v = unit(v);
    const V3 b = unit(sub(flat, mul(v, dot(flat, v)))), t = cross(v, b), light = unit((V3){.6f, .7f, .4f});
    for (int half_ = -1; half_ <= 1; half_ += 2)
        for (int face = -1; face <= 1; face += 2) {
            V3 p[PER], q[PER], e[PER], eq[PER];
            const V3 out = unit(add(mul(b, .45f * (float)half_), mul(t, (float)face)));
            int nv = 0;
            for (int i = 0; i < N; i++) {
                const V3 c = add(o, mul(v, len * at[i])), rim = add(c, mul(b, (float)half_ * wide * w[i])), top = add(c, mul(t, (float)face * wide * .30f * (i < 2 ? .8f : 1 - at[i])));
                const V3 in = add(rim, mul(sub(top, rim), .26f));
                const int swap = half_ * face > 0;
                p[nv] = swap ? in : top, p[nv + 1] = swap ? top : in, e[nv] = swap ? rim : in, e[nv + 1] = swap ? in : rim;
                q[nv] = q[nv + 1] = eq[nv] = eq[nv + 1] = out, nv += 2;
            }
            blow_strip(p, q, nv, dot(out, light) > 0 ? SK_MAIN : SK_DARK, .5f, .5f, emit);
            blow_strip(e, eq, nv, SK_LIGHT1, .5f, .5f, emit);
        }
}
/* his blood, hot: drops flung off the way it came, drawn out as they fly, that fall */
static void ares_blood(const V3 *way, int m, float k, int many, float phase, Emit emit) {
    enum { N = 6 };
    static const float w[N] = {0, .55f, 1, .80f, .35f, 0};
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    const V3 go = m > 1 ? unit(sub(way[0], way[m - 1])) : UP;
    for (int i = 0; i < many; i++) {
        const float life = now * 2.1f + (float)i * .618f + phase, t = fr1(life), seed = (float)i * 2.4f + floorf(life) * 1.7f, from = fr1(seed * .37f) * (float)(m - 1) * .8f;
        const int a = (int)from, b = a + 1 < m ? a + 1 : a;
        const V3 o = add(way[a], mul(sub(way[b], way[a]), from - (float)a));
        const V3 fly = add(mul(go, 1.5f + 2.5f * fr1(seed)), (V3){cosf(seed) * 3.0f, 2.6f + 1.6f * sinf(seed * 3), sinf(seed) * 3.0f});
        const V3 v = sub(fly, (V3){0, 11 * t, 0}), at = add(o, mul(sub(mul(fly, t), (V3){0, 5.5f * t * t, 0}), big)), u = unit(v);
        const float thick = big * (.20f + .13f * fr1(seed * 1.3f)) * (1 - t * t), len = thick * (3.2f + 2.5f * (1 - t));
        V3 c[N];
        float r[N];
        for (int j = 0; j < N; j++) c[j] = add(at, mul(u, len * (.5f - (float)j / (N - 1)))), r[j] = thick * w[j];
        blow_tube(c, r, N, 6, t < .35f ? SK_LIGHT1 : SK_ACCENT, emit);
    }
}
/* the chain he was bound with, broken: it runs after his fist, link through link, the first ones red hot */
static void ares_chain(const V3 *way, int m, float k, Emit emit) {
    enum { LINKS = 8, N = 9 };
    const float big = body_size(s_at.chr) * k, step = .92f * big, now = FX_NOW;
    V3 at = way[0];
    int leg = 0;
    V3 was = at;
    for (int i = 0; i < LINKS; i++) {
        float left = step;
        while (leg + 1 < m && left > 0) {                    /* along the way; past its end, down */
            const V3 d = sub(way[leg + 1], at);
            const float l = sqrtf(dot(d, d));
            if (l > left) { at = add(at, mul(d, left / l)), left = 0; } else at = way[leg + 1], left -= l, leg++;
        }
        if (left > 0) at = add(at, (V3){sinf(now * 9 + (float)i) * .25f * left, -left, cosf(now * 7 + (float)i) * .25f * left});
        const V3 v = unit(sub(at, was)), mid = mul(add(at, was), .5f);
        V3 a, b, c[N];
        float r[N];
        across(v, &a, &b);
        const V3 x = i & 1 ? a : b;
        for (int j = 0; j < N; j++) { const float g = 2 * PI * (float)j / (N - 1); c[j] = add(mid, add(mul(v, cosf(g) * step * .72f), mul(x, sinf(g) * step * .40f))), r[j] = .135f * big; }
        blow_tube(c, r, N, 5, i == 0 ? SK_GLOW : i < 3 ? SK_LIGHT1 : i < 4 ? SK_ACCENT : i & 1 ? SK_MAIN : SK_METAL, emit);
        was = at;
    }
}
static void ares_plumes(const V3 *way, int m, float k, float phase, Emit emit) {      /* iron feathers of his birds, shed */
    const float now = FX_NOW, big = body_size(s_at.chr) * k;
    for (int i = 0; i < 4; i++) {
        const float life = now * 1.6f + (float)i * .25f + phase, t = fr1(life), seed = (float)i * 2.1f + floorf(life) * 2.7f;
        const V3 o = add(way[m > 2 ? m / 2 : 0], (V3){cosf(seed) * big * (1.0f + 1.6f * t), big * (1.0f - 2.4f * t), sinf(seed) * big * (1.0f + 1.6f * t)});
        const V3 v = {cosf(now * 5 + seed), -.6f + .5f * sinf(now * 7 + seed), sinf(now * 5 + seed)}, x = {-v.z, .3f, v.x};
        ares_point(o, v, x, big * 1.5f * (1 - .6f * t), big * .24f * (1 - .5f * t), emit);
    }
}
static void ares_fist(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    const float big = body_size(s_at.chr);
    const V3 v = unit(sub(way[0], in[0])), up = fabsf(v.y) > .85f ? (V3){1, 0, 0} : (V3){0, 1, 0};
    ares_point(add(way[0], mul(v, big * .35f)), v, up, big * 4.6f * k, big * 1.05f * k, emit);
    ares_chain(way, m, k, emit);
    ares_blood(way, m, k, 9, (float)which * .3f, emit);
    ares_plumes(way, m, k, (float)which * .13f, emit);
}
/* his foot: the blade of an axe of war along the arc it has come, thick in its middle and alight at its edge */
static void ares_foot(const V3 *way, const V3 *in, int m, float k, int which, Emit emit) {
    enum { F = 9 };
    const float big = body_size(s_at.chr);
    float gone = 0;
    for (int i = 0; i + 1 < m; i++) { const V3 d = sub(way[i], way[i + 1]); gone += sqrtf(dot(d, d)); }
    const float wide = k * smooth(.8f, 3.5f, gone / big);
    if (wide > .05f && m > 2) {
        V3 rim[F], mid[F], low[F], n[F];
        for (int i = 0; i < F; i++) {
            const float y = (float)i / (F - 1) * (float)(m - 1), q = (float)i / (F - 1);
            const int a = (int)y < m - 1 ? (int)y : m - 2;
            const V3 o = bent3(way[a ? a - 1 : 0], way[a], way[a + 1], way[a + 2 < m ? a + 2 : m - 1], y - (float)a), j = add(in[a], mul(sub(in[a + 1], in[a]), y - (float)a));
            const V3 out = unit(sub(o, j)), go = sub(way[a], way[a + 1]);
            const float w = big * wide * powf(1 - q, .7f) * (i ? 1 : .55f);
            n[i] = unit(cross(go, out));
            rim[i] = add(o, mul(out, w * 2.5f)), mid[i] = add(o, mul(out, w * .9f)), low[i] = add(o, mul(out, -w * .5f));
        }
        for (int face = -1; face <= 1; face += 2) {
            V3 p[3][PER], q[PER];
            for (int i = 0; i < F; i++) {
                const V3 off = mul(n[i], (float)face * big * wide * .34f * (1 - (float)i / F)), top = add(mid[i], off), hot = add(rim[i], mul(sub(top, rim[i]), .30f));
                const int s0 = face > 0 ? 0 : 1;
                p[0][2 * i + s0] = hot, p[0][2 * i + 1 - s0] = rim[i], p[1][2 * i + s0] = top, p[1][2 * i + 1 - s0] = hot, p[2][2 * i + s0] = low[i], p[2][2 * i + 1 - s0] = top;
                q[2 * i] = q[2 * i + 1] = mul(n[i], (float)face);
            }
            blow_strip(p[0], q, 2 * F, SK_LIGHT1, .5f, .5f, emit), blow_strip(p[1], q, 2 * F, SK_MAIN, .5f, .5f, emit), blow_strip(p[2], q, 2 * F, SK_DARK, .5f, .5f, emit);
        }
    }
    ares_blood(way, m, k * 1.15f, 13, (float)which * .3f, emit);
    ares_plumes(way, m, k * 1.1f, (float)which * .13f, emit);
}
/* ---- his specials. What the fight has in the world, as he has it: from where he stands, the way he is turned */
static V3 his(V3 w) {
    const float (*m)[4] = (const float (*)[4])s_turned[s_at.side & 1];
    return (V3){w.x * m[0][0] + w.y * m[0][1] + w.z * m[0][2], w.x * m[1][0] + w.y * m[1][1] + w.z * m[1][2], w.x * m[2][0] + w.y * m[2][1] + w.z * m[2][2]};
}
/* his shots, as the pose being drawn has them */
static int ares_shots(Shot *out, int most) {
    const int side = s_at.side & 1;
    const uint32_t last = __atomic_load_n(&s_shots[side], __ATOMIC_ACQUIRE);
    int n = 0;
    uint32_t key = 0;
    for (uint32_t i = last; i-- && last - i < SHOTS - 8 && n < most;) {
        const Shot *k = &s_shot[side][i % SHOTS];
        const int late = (int)(s_from + 1 - k->key);
        if (late < 0) continue;
        if (late > 4 || (n && k->key != key)) break;
        key = k->key, out[n++] = *k;
    }
    return n;
}
/* his spear, black iron with embers in it: o where it is held; made: how much of it there is, from where it is held out */
static void ares_spear(V3 o, V3 v, float len, float fat, float made, float turned, Emit emit) {
    enum { N = 7, H = 13 };
    if (made < .04f) return;
    V3 a, b, c[N], e[H];
    float r[N], q[H];
    v = unit(v), across(v, &a, &b);
    const V3 foot = sub(o, mul(v, .46f * len * made));
    const float shaft = .74f * len * made;
    for (int i = 0; i < N; i++) c[i] = add(foot, mul(v, shaft * (float)i / (N - 1))), r[i] = fat * (.25f + .04f * (float)(i & 1));
    blow_tube(c, r, N, 6, SK_MAIN, emit);
    {                                                        /* (what glows in it, wound about it) */
        for (int i = 0; i < H; i++) { const float t = (float)i / (H - 1), g = turned + t * 11; e[i] = add(add(foot, mul(v, shaft * t)), mul(add(mul(a, cosf(g)), mul(b, sinf(g))), .27f * fat)), q[i] = .06f * fat; }
        blow_tube(e, q, H, 3, SK_LIGHT1, emit);
    }
    for (int i = 0; i < 4; i++) { const float t = i == 3 ? .98f : .18f + .22f * (float)i; if (t < made * 1.05f) blow_ring(add(foot, mul(v, shaft * t)), v, .27f * fat, (i == 3 ? .19f : .12f) * fat, 8, turned, SK_TRIM, emit); }
    ares_point(foot, mul(v, -1), a, .11f * len, .34f * fat, emit);
    const V3 flat = add(mul(a, cosf(turned)), mul(b, sinf(turned))), neck = add(foot, mul(v, shaft));
    const float k = smooth(.5f, 1, made);
    if (k < .05f) return;
    ares_point(neck, v, flat, .30f * len * k, 1.15f * fat * k, emit);
    for (int d = -1; d <= 1; d += 2) ares_point(add(neck, mul(v, .03f * len)), add(mul(flat, (float)d), mul(v, -.65f)), v, .10f * len * k, .30f * fat * k, emit);
}
/* splinters of iron: in > 0: they come together at o; else flung out of it. t: 0 to 1 */
static void ares_splinters(V3 o, float t, float reach, float size, int many, int in, Emit emit) {
    for (int i = 0; i < many; i++) {
        const float g = (float)i * 2.4f + (in ? t * 3 : 0), up = 1 - 2 * ((float)i + .5f) / (float)many, w = sqrtf(1 - up * up);
        const V3 d = {cosf(g) * w, up * .8f, sinf(g) * w};
        const float far_ = in ? reach * (1 - t) * (1 - t) : reach * (1 - (1 - t) * (1 - t)), s = size * (in ? smooth(0, .25f, t) * (1 - .6f * t) : 1 - t) * (.7f + .6f * fr1((float)i * .618f));
        if (s > .05f) ares_point(add(o, mul(d, far_)), in ? mul(d, -1) : d, (V3){d.z, .2f, -d.x}, s, s * .26f, emit);
    }
}
/* the round shield of the line, seen from before it: a bowl of iron, its rim of bronze, embers in a ring, a spike */
static void ares_aspis(V3 o, V3 v, float r, float turned, Emit emit) {
    enum { N = 14 };
    V3 a, b;
    v = unit(v), across(v, &a, &b);
    static const float at[4] = {.16f, .52f, .60f, .93f}, up[4] = {.42f, .33f, .29f, .06f};
    for (int z = 0; z < 3; z++)
        for (int face = 0; face < 2; face++) {
            V3 p[2 * N + 2], q[2 * N + 2];
            for (int i = 0; i <= N; i++) {
                const float g = turned + 2 * PI * (float)i / N;
                const V3 d = add(mul(a, cosf(g)), mul(b, sinf(g)));
                p[2 * i + face] = add(o, add(mul(d, r * at[z]), mul(v, r * up[z]))), p[2 * i + 1 - face] = add(o, add(mul(d, r * at[z + 1]), mul(v, r * up[z + 1])));
                q[2 * i] = q[2 * i + 1] = mul(unit(add(mul(d, .5f), v)), face ? -1.f : 1.f);
            }
            blow_strip(p, q, 2 * N + 2, z == 1 ? SK_LIGHT1 : z ? SK_MAIN : SK_DARK, .5f, .5f, emit);
        }
    blow_ring(add(o, mul(v, .06f * r)), v, .95f * r, .085f * r, 12, turned, SK_TRIM, emit);
    for (int i = 0; i < 6; i++) { const float g = turned + 2 * PI * (float)i / 6; const V3 d = add(mul(a, cosf(g)), mul(b, sinf(g))); ares_point(add(o, add(mul(d, .90f * r), mul(v, .06f * r))), add(d, mul(v, .25f)), cross(d, v), .36f * r, .10f * r, emit); }
    ares_point(add(o, mul(v, .34f * r)), v, a, .85f * r, .17f * r, emit);
}
enum { ARES_JAVELIN = 0x25d, ARES_PHALANX = 0x25e, ARES_SPIRIT = 0x259 };
/* 1: he is in one of them, and all there is about his limbs is here */
static int ares_specials(V3 at[4][WAY], V3 in[4][WAY], float dt, Emit emit) {
    static struct { int act, flew; float from, go, gone, held, blow, back; V3 last, way; } s[2];
    const int side = s_at.side & 1, was = s[side].act;
    const float now = FX_NOW, big = body_size(s_at.chr);
    const V3 fist = at[0][0];
    int act = s_at.atk ? s_at.act : -1;
    if (act == 0) act = was == ARES_SPIRIT ? ARES_SPIRIT : 0;      /* (its long part has no number of its own) */
    if (act != was) s[side].act = act, s[side].from = now, s[side].go = 0, s[side].flew = 0, s[side].held = 0, s[side].blow = 0, s[side].back = 0;
    const float t = now - s[side].from;
    /* what has left his hand */
    Shot shot[4];
    const int shots = ares_shots(shot, 4);
    for (int i = 0; i < shots; i++) {
        const V3 p = his(sub(shot[i].at, s_at.root)), v = unit(his(shot[i].v));
        V3 way[8], a, b;
        across(v, &a, &b);
        const float len = shot[i].beam ? 22 : 6.5f;
        for (int k = 0; k < 8; k++) { const float l = len * .45f + (float)k * 1.5f, g = now * 14 - (float)k * .8f; way[k] = add(sub(p, mul(v, l)), mul(add(mul(a, cosf(g)), mul(b, sinf(g))), .10f * (float)k)); }
        if (shot[i].beam) {
            ares_spear(p, v, len * big, 2.5f * big, 1, now * 11, emit);
            ares_chain(way, 8, 1.7f, emit);
            ares_blood(way, 8, 1.7f, 10, 0, emit);
            s[side].last = shot[i].at, s[side].flew = 1, s[side].gone = now;
        } else {
            ares_point(sub(p, mul(v, len * .4f)), v, add(mul(a, cosf(now * 16)), mul(b, sinf(now * 16))), len * big, 1.05f * big, emit);
            ares_blood(way, 6, .8f, 5, (float)i * .2f, emit);
        }
    }
    if (s[side].gone > 0 && now - s[side].gone > .03f && now >= s[side].gone && now - s[side].gone < .45f)      /* (it breaks where it ends) */
        ares_splinters(his(sub(s[side].last, s_at.root)), (now - s[side].gone) / .45f, 15 * big, 4.2f * big, 14, 0, emit);
    if (act == ARES_JAVELIN) {
        if (s[side].flew) return 1;
        const float made = smooth(.25f, .85f, t);
        const float aim = 1.75f + (.10f - 1.75f) * smooth(.74f, .97f, t);      /* (it stands in his hand; aimed as he throws) */
        ares_spear(fist, (V3){0, sinf(aim), cosf(aim)}, 16 * big, 1.9f * big, made, now * 5, emit);
        if (t < .95f) ares_splinters(fist, fr1(t * 2.1f), 7 * big, 2.4f * big, 9, 1, emit);
        ares_chain(&fist, 1, made, emit);
        return 1;
    }
    if (act == ARES_PHALANX) {
        /* the line behind him: its spears stand; as his fist goes they come down past him, thrust, and are lifted with it */
        const V3 sh = s_at.joint[J_ARM].o;
        const V3 hips = s_at.joint[J_HIPS].o;
        const float back = (fist.z - hips.z) / big;
        if (t > .45f && fist.z < sh.z - 1.2f * big) s[side].held = 1, s[side].back = fminf(s[side].back, back);      /* (drawn back, and from there on) */
        if (!s[side].go && (s[side].held > 0 || t > 1.5f) && (back > s[side].back + 1.0f || fist.y > sh.y + 1.2f * big)) s[side].go = now;
        const float a = s[side].go > 0 ? now - s[side].go : -1, up = a < 0 ? smooth(.05f, .55f, t) : 1, out = a < 0 ? 0 : smooth(0, .07f, a), k = a < 0 ? up : 1 - smooth(.55f, .85f, a);
        const float lean = a < 0 ? 1.50f : 1.50f + (.10f - 1.50f) * out + .75f * smooth(.22f, .50f, a);
        for (int i = -2; i <= 2; i++) {
            const float off = (float)(i < 0 ? -i : i), late = lean - (a < 0 ? .05f : .10f) * off;
            const V3 v = {(float)i * (.03f + .05f * out), sinf(late), cosf(late)};
            const V3 o = add((V3){hips.x, 0, hips.z}, (V3){(float)i * 2.9f * big, (a < 0 ? -9 + 15.5f * up : 7.6f + .5f * off * out + 4.5f * smooth(.18f, .45f, a)) * big, (-3.4f - 1.7f * off + 9.5f * out) * big});
            if (k > .04f) ares_spear(o, v, 15 * big * (a < 0 ? 1 : .35f + .65f * k), 1.5f * big * k, 1, (float)i, emit);
        }
        if (a >= 0 && k > .04f) {
            const V3 v = unit(sub(fist, in[0][0]));
            ares_aspis(add(fist, mul(v, .7f * big)), v, 3.5f * big * out * k, now * 4, emit);
            ares_blood(at[0], 6, 1.2f * k, 10, 0, emit);
        }
        return 1;
    }
    if (act == ARES_SPIRIT) {
        /* four points for the four that fell: about the fist he lifts; in the blow they are one */
        if (s_at.act == ARES_SPIRIT) return 0;                 /* (the rush: as his other blows) */
        const V3 sh = s_at.joint[J_ARM].o, d = sub(fist, sh), v = unit(sub(fist, in[0][0]));
        const float far_ = sqrtf(dot(d, d)) / big;
        const int lifted = t > 7 && d.y > 2.0f * big, hits = t > 11 && !lifted && far_ > 4.0f && d.z > 1.5f * big;
        s[side].held = fminf(1, fmaxf(0, s[side].held + dt * (lifted ? 2.5f : -5)));
        s[side].blow = fminf(1, fmaxf(0, s[side].blow + dt * (hits ? 9 : -5)));
        const float h = smooth(0, 1, s[side].held), b = smooth(0, 1, s[side].blow);
        if (h > .04f) {
            for (int i = 0; i < 4; i++) {
                const float g = now * 2.6f + (float)i * .5f * PI, r = (4.4f - 2.2f * h) * big;
                const V3 o = add(fist, (V3){cosf(g) * r, (-3.4f + .4f * sinf(now * 3 + (float)i)) * big, sinf(g) * r});
                ares_point(o, (V3){-cosf(g) * .22f, 1, -sinf(g) * .22f}, (V3){-sinf(g), 0, cosf(g)}, 3.6f * big * h, .60f * big * h, emit);
            }
            ares_chain(&fist, 1, h, emit);
        }
        if (b > .04f) {
            V3 x, y;
            across(v, &x, &y);
            ares_spear(add(fist, mul(v, 2.6f * b * big)), v, 9.5f * big * b, 1.9f * big * b, 1, now * 6, emit);
            for (int i = 0; i < 4; i++) {
                const float g = now * 9 + (float)i * .5f * PI;
                const V3 out = add(mul(x, cosf(g)), mul(y, sinf(g)));
                ares_point(add(add(fist, mul(v, 1.5f * big)), mul(out, 1.3f * big)), add(v, mul(out, .16f)), out, 3.6f * big * b, .45f * big * b, emit);
            }
            ares_blood(at[0], 6, .8f * b, 8, 0, emit);
        }
        return 1;
    }
    return 0;
}
enum { ARES_TURN = 0x20f };      /* (one foot, then the other) */
enum { MINO_KICK = 0x252, MINO_ROLL = 0x253 };      /* Dynamite Kick, Rolling Hercule Punch */
/* the limb whose end is where the blow is out: the game's place for it has his way ahead in x, up in y and across in z */
static int mino_struck(void) {
    const V3 h = sub(s_at.hit, s_at.root);
    float best_d = 1e9f;
    int best = 0;
    for (int k = 0; k < 4; k++) {
        const V3 j = s_at.joint[k > 1 ? J_ANKLE + (k - 2) * SIDE : J_WRIST + k * SIDE].o;
        const float x = fabsf(h.x) - fabsf(j.z), y = h.y - j.y, a = fabsf(h.z - j.x), b = fabsf(h.z + j.x), z = a < b ? a : b;
        const float d = x * x + y * y + z * z;
        if (d < best_d) best_d = d, best = k;
    }
    return best;
}
/* Ares's: a limb that goes past the place counts as there. And what each of his blows is given with, known or learnt: until
   it is, nothing before it lands */
static int ares_struck(void) {
    const V3 h = sub(s_at.hit, s_at.root);
    float best_d = 1e9f;
    int best = 0;
    for (int k = 0; k < 4; k++) {
        const V3 j = s_at.joint[k > 1 ? J_ANKLE + (k - 2) * SIDE : J_WRIST + k * SIDE].o;
        const float x = fmaxf(0, fabsf(h.x) - fabsf(j.z)), y = h.y - j.y, z = fminf(fabsf(h.z - j.x), fabsf(h.z + j.x)), d = x * x + y * y + z * z;
        if (d < best_d) best_d = d, best = k;
    }
    return best;
}
static uint8_t s_ares_limb[0x400] = {[0x200] = 2, [0x201] = 2, [0x202] = 1, [0x203] = 2, [0x20c] = 4, [0x20d] = 4, [0x20e] = 4, [0x20f] = 4};      /* (and one) */
static uint8_t s_zeus_limb[0x400];      /* (Zeus's: learnt as he fights) */
static uint8_t s_cyc_limb[0x400] = {[0x200] = 1, [0x201] = 2, [0x214] = 1, [0x22a] = 2, [0x20c] = 4, [0x20d] = 4, [0x20e] = 3, [0x20f] = 3, [0x220] = 4, [0x221] = 4, [0x231] = 4};      /* (the Cyclops's own) */
static uint8_t s_mino_limb[0x400] = {[0x200] = 1, [0x21c] = 1, [0x22f] = 1, [0x20e] = 4, [0x20f] = 4, [0x210] = 4, [0x226] = 4, [0x227] = 4, [0x236] = 4, [0x245] = 4};      /* (the Minotaur's) */
#include "ciclope_fx.h"
#include "zeus_fx.h"
#include "minotauro_fx.h"
static void mino_fire(Emit emit) {
    static struct { float level[4], then, hit; int act, limb, landed;  float ahead, high; int back; } s[2];
    V3 at[4][WAY], in[4][WAY];
    int act[WAY], n, since = 0;
    const int side = s_at.side & 1, bull = s_at.chr == CHR_HERCULE, cyc = s_at.chr == 20, zeus = s_at.chr == 35;
    uint8_t *limbs = bull ? s_mino_limb : cyc ? s_cyc_limb : zeus ? s_zeus_limb : s_ares_limb;
    const float now = FX_NOW;
    int attacking = s_at.atk && s_at.act != 0x20;             /* (0x20: he only gathers himself, no blow) */
#ifdef PREVIEW_TEST
    if (bull && getenv("IW_SP")) { mino_show(getenv("IW_SP"), emit); return; }
    if (zeus && getenv("IW_SP")) { zeus_show(getenv("IW_SP"), emit); return; }
    if (cyc && getenv("IW_SP")) { cyc_show(getenv("IW_SP"), emit); return; }
    const int fake = getenv("IW_FAKE") ? atoi(getenv("IW_FAKE")) : 0;
    attacking = 1;
    for (int k = 0; k < 4; k++) for (n = 0; n < 8; n++) at[k][n] = add(s_at.joint[k > 1 ? J_ANKLE + (k - 2) * SIDE : J_WRIST + k * SIDE].o, (V3){0, (float)n * .1f, -(float)n * .7f});
    n = 8, since = 8, s[side].limb = fake, s[side].level[fake] = 1;
    for (int k = 0; k < 4; k++) for (n = 0; n < 8; n++) {
        in[k][n] = s_at.joint[k > 1 ? J_KNEE + (k - 2) * SIDE : J_ELBOW + k * SIDE].o;
        if (k > 1) at[k][n] = add(at[k][0], (V3){-(float)n * .8f, .5f * (float)(n * n) * .12f, -(float)n * .3f});
    }
#else
    if (!s_from) return;
    n = way_back(at, in, act);
    if (n < 1) return;
    while (since < n && act[since] == s_at.act) since++;
#endif
    float dt = now - s[side].then;
    s[side].then = now;
    if (dt < 0 || dt > .25f) dt = .016f, memset(s[side].level, 0, sizeof s[side].level);
    int want = 0;                            /* (a bit a limb) */
#ifndef PREVIEW_TEST
    if (cyc ? cyc_specials(at, in, dt, emit) : zeus ? zeus_specials(at, in, dt, emit) : !bull && ares_specials(at, in, dt, emit)) attacking = 0, memset(s[side].level, 0, sizeof s[side].level);
#endif
    if (bull && !s_at.act) attacking = 0;     /* (the show of his supreme: mino_specials') */
    if (attacking) {
        if (s[side].act != s_at.act) s[side].act = s_at.act, s[side].limb = -1, s[side].hit = 0, s[side].landed = 0, s[side].ahead = 0, s[side].high = 0, s[side].back = 0;
        if (!cyc && !zeus && s_at.act == (bull ? MINO_KICK : ARES_TURN)) {         /* (the fight gives no place for it: the foot that is the farther from his hips) */
            float far_[2];
            for (int k = 0; k < 2; k++) { const V3 d = sub(s_at.joint[J_ANKLE + k * SIDE].o, s_at.joint[J_HIPS].o); far_[k] = sqrtf(d.x * d.x + d.z * d.z) + d.y * .6f; }
            int k = s[side].limb >= 2 ? s[side].limb - 2 : far_[1] > far_[0];
            if (far_[1 - k] > far_[k] + 1.5f) k = 1 - k;
            s[side].limb = 2 + k;
            if (!bull && s_at.box) s[side].hit = now;
        } else if (s_at.box) {
            const int first = !s[side].landed, known = limbs[s_at.act & 0x3ff];
            s[side].limb = known ? known - 1 : bull ? mino_struck() : ares_struck(), s[side].hit = now, s[side].landed = 1;
            if (first && (s_at.act & 0x3ff) < 0x240) limbs[s_at.act & 0x3ff] = (uint8_t)(1 + s[side].limb);
        } else if (!bull || limbs[s_at.act & 0x3ff]) {
            const int known = limbs[s_at.act & 0x3ff];
            if (!s[side].landed && since >= 2 && known) s[side].limb = known - 1;
            else if (!s[side].landed && since >= 3) {        /* (a blow the fight gives no place for: the limb thrown out from his body the fastest) */
                float most = 1.1f * body_size(s_at.chr);
                const int far_ = since < n ? since : n - 1, back = far_ < 4 ? far_ : 4;
                for (int k = 0; k < 4; k++) {
                    const V3 a = sub(at[k][0], in[k][0]), b = sub(at[k][back], in[k][back]), o = sub(at[k][0], s_at.joint[J_HIPS].o);
                    const float lift = k > 1 ? fmaxf(0, o.y + 5.5f) * .35f : 0, reach = sqrtf(o.x * o.x + o.z * o.z), turn = sqrtf(dot(sub(a, b), sub(a, b)));
                    const float got = k > 1 ? turn * smooth(.6f, 1.6f, lift) : turn * smooth(3.0f, 5.5f, reach);
                    if (got > most) most = got, s[side].limb = k;
                }
            }
        }
        else if (!s[side].landed && since >= 3) {          /* (before it lands: the one that moves and reaches the most) */
            float l[4], most = .9f;
            int best = -1;
            const int look = since < n ? (since < 8 ? since : 8) : n;
            for (int k = 0; k < 4; k++) {
                l[k] = 0;
                for (int i = 0; i + 1 < look; i++) { const V3 d = sub(sub(at[k][i], at[k][i + 1]), sub(in[k][i], in[k][i + 1])); l[k] += sqrtf(dot(d, d)); }
                const V3 out = sub(at[k][0], s_at.joint[J_HIPS].o);
                l[k] *= .25f + sqrtf(out.x * out.x + out.z * out.z) * .16f;
                if (l[k] > most) most = l[k], best = k;
            }
            if (best >= 0 && (s[side].limb < 0 || l[best] > 1.4f * l[s[side].limb])) s[side].limb = best;
        }
        if (bull && s_at.act == MINO_ROLL) want = 3;
        else if (bull && s_at.act == MINO_KICK && mino_low(s[side].limb)) want = 0;       /* (gathering himself, or down again) */
        else if (s[side].limb >= 0) want = 1 << s[side].limb;
    }
    if (attacking && s[side].limb >= 0 && s_at.act < 0x250) {     /* (it missed, or the fight told nothing: the arm drawn back, the foot down again) */
        const V3 o = sub(at[s[side].limb][0], s_at.joint[J_HIPS].o);
        const float big = body_size(s_at.chr), y = at[s[side].limb][0].y - s_at.root.y;
        s[side].ahead = fmaxf(s[side].ahead, o.z), s[side].high = fmaxf(s[side].high, y);
        if (s[side].limb < 2 ? s[side].ahead > 8 * big && o.z < .8f * s[side].ahead : s[side].high > 5 * big && y < 3 * big) s[side].back = 1;
    }
    const int done = (s[side].back && s_at.act < 0x250 && (s_at.act != ARES_TURN || zeus) && !s_at.box) || (!(bull && (s_at.act == MINO_KICK || (s_at.act == MINO_ROLL && now - s[side].hit < .3f))) && !(!bull && !cyc && !zeus && s_at.act == ARES_TURN && since < 14) && s[side].hit > 0 && now - s[side].hit > (bull ? .11f : .18f));           /* (it has landed and no other came: it goes out) */
    int lit[4] = {1, 1, 1, 1};
#ifdef PREVIEW_TEST
    if (getenv("IW_P")) s[side].level[fake] = (float)atof(getenv("IW_P")), lit[fake] = !getenv("IW_OFF");
#endif
    for (int k = 0; k < 4; k++) {
        float *l = &s[side].level[k];
#ifndef PREVIEW_TEST
        const int on = !done && (want >> k & 1);
        lit[k] = on;
        *l = on ? fminf(1, *l + dt * (bull ? 7 : 13)) : fmaxf(0, *l - dt * (attacking && !bull ? 6 : 9));
#endif
        if (*l < .06f) continue;
        const float grow = *l * *l * (3 - 2 * *l);
        const int m0 = since + 1 < n ? since + 1 : n, m = m0 > 6 ? 6 : m0 < 1 ? 1 : m0;
        const float boost = bull && s_at.act == MINO_KICK && k > 1 ? 1.2f : 1;
        if (cyc) { if (k < 2) cyc_fist(at[k], in[k], m, grow, lit[k], k, emit); else cyc_foot_sea(at[k], in[k], m, grow, k, emit); }
        else if (zeus) { if (k < 2) zf_fist(at[k], in[k], m, grow, k, emit); else zf_foot(at[k], m, grow, k, emit); }
        else if (!bull) { if (k < 2) ares_fist(at[k], in[k], m, grow, k, emit); else ares_foot(at[k], in[k], m, grow, k, emit); }
        else if (k < 2) mino_fist(at[k], in[k], m, grow, k, emit);
        else mino_hoof(at[k], in[k], m, grow * boost, k, emit);
        if (bull && s_at.act == MINO_ROLL && k < 2) mino_maze(at[k][0], unit(sub(at[k][0], in[k][0])), 1.9f * body_size(s_at.chr) * grow, .8f * body_size(s_at.chr) * grow, now * 9, 8, .8f, emit);
    }
#ifndef PREVIEW_TEST
    if (bull) mino_specials(at, s[side].level, emit);
#endif
}
static void minotaur_blow(const Blow *w, int glow, Emit emit) { (void)w, (void)glow, (void)emit; }      /* (no flat ribbons: all of it is mino_fire's) */
/* while he only stands: his eyes' embers lick up.
   (places: olimpo.h's bull_head, in his skull's own) */
static void minotaur_idle(Emit emit) {
    const float now = FX_NOW;
    const Place *h = &s_at.skull;
    const V3 size = demon_size(demon_of(s_at.chr), s_at.form, SKULL);
#define HEAD_AT(s_, t_, f_) add(h->o, add(add(mul(h->x, (s_) * size.x), mul(h->y, (t_) * size.y)), mul(h->z, (f_) * size.z)))
    for (int d = -1; d <= 1; d += 2) {
        const float f = 1.6f + .5f * sinf(now * 17 + (float)d);
        mote(PACK_DEMON, HEAD_AT((float)d * .72f, 1.25f, 1.75f), add(h->y, mul(h->x, .7f * (float)d)), .26f * f, now * 9, SK_LIGHT1, emit);
    }
#undef HEAD_AT
}
