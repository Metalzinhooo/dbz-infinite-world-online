/* What streams off one who wears a supreme skin (suit.h includes it, the last): solid pieces, after the third Super Saiyan's
   astronaut, whose hair is the fire of his jets. Each collection its own: jets' fire and stars, a demon's flames, ribbons of
   silk, light in links, vines in flower, a comet of ice; the basalt's embers.
   Each has a shape of its own too, all from a mount on his back: twin jets; wings of fire; a sun with two long ribbons;
   four jointed arms of light; branches that grow; a crystal of snow with a comet's two tails; the basalt's, a volcano. What
   his pack's clothes have there and they would go through is left out. */
enum { SWORD = 126, SHEATH, STREAM = 128 };      /* Strip.wave from here on: which in 4 bits, how far it sways in 3, whether slowly, its axis in 2 */
typedef struct { V3 o, d, to; float h, r, t; int wave; } Stream;
static void stream_at(const Stream *s, float q, V3 *c, V3 *dir, V3 *up) {
    const float a = s->t * q, b = s->h / s->t;
    *c = add(add(s->o, mul(s->d, b * sinf(a))), mul(s->to, b * (1 - cosf(a))));
    *dir = add(mul(s->d, cosf(a)), mul(s->to, sinf(a))), *up = sub(mul(s->to, cosf(a)), mul(s->d, sinf(a)));
}
static Stream stream(V3 o, V3 d, V3 to, float h, float r, float t, int which, int slow) {
    d = unit(d);
    const float x = fabsf(d.x), y = fabsf(d.y), z = fabsf(d.z);
    const int axis = x > y && x > z ? 0 : y > z ? 1 : 2;
    int far_ = (int)(h * .8f + .5f);
    if (far_ > 7) far_ = 7;
    return (Stream){o, d, unit(sub(to, mul(d, dot(to, d)))), h, r, t, STREAM + (which & 15) + far_ * 16 + slow * 128 + axis * 256};
}
static V3 stream_move(int wave, V3 p, float l, float now) {
    wave -= STREAM;
    const float g = (float)(wave & 15) * 2.1f, far_ = (float)(wave >> 4 & 7) / 7, k = l * (.25f + .75f * l) * far_, s = wave & 128 ? .42f : 1;
    const float breath = .86f + .14f * sinf(now * 1.7f + g);      /* (slow and long waves: the short fast one had three points to a wave, and shook) */
    const float a = k * breath * (.78f * sinf(6 * l - now * 6.5f * s + g) + (s < 1 ? 0 : .14f * sinf(11 * l - now * 11 + g)));
    const float b = k * breath * (.82f * sinf(5 * l - now * 5.5f * s + g * 1.7f) + (s < 1 ? 0 : .18f * sinf(10 * l - now * 9.5f)));
    return wave >> 8 == 0 ? (V3){p.x, p.y + b, p.z + a} : wave >> 8 == 1 ? (V3){p.x + a, p.y, p.z + b} : (V3){p.x + a, p.y + b, p.z};
}
/* the strips made since first go as one with the place q along it */
static void rides(int first, float q, int wave) {
    for (int i = first; i < s_nstrip; i++) { s_strip[i].wave = wave; for (int k = 0; k < s_strip[i].nv; k++) s_strip[i].uv[k][1] = q; }
}
typedef struct { float at, wide; int color; } Knot;
/* a body of n knots along it, ridged; flat: how thick to how wide; big: its glow's, around it */
static void stream_body(const Stream *s, const Knot *k, int n, float flat, float ridge, float big, int glow) {
    s_glass = glow ? 0x26 : 0;
    for (int i = 0; i + 1 < n; i++) {
        V3 c[2], dir[2], up[2];
        for (int e = 0; e < 2; e++) stream_at(s, k[i + e].at, &c[e], &dir[e], &up[e]);
        const V3 w = cross(s->d, s->to);
        Strip *t = strip_new(glow ? glow : k[i].color, 18);
        for (int j = 0; j <= 8; j++) {
            const float g = 2 * PI * (float)j / 8, u = cosf(g), v = sinf(g), f = j & 1 ? ridge : 1;
            for (int e = 0; e < 2; e++) {
                const float p = k[i + e].wide * s->r * big * f;
                t->p[2 * j + e] = add(c[e], add(mul(w, u * p), mul(up[e], v * p * flat)));
                t->n[2 * j + e] = unit(add(add(mul(w, u * flat), mul(up[e], v)), mul(dir[e], e ? .25f : 0)));
                t->uv[2 * j + e][0] = 0, t->uv[2 * j + e][1] = k[i + e].at;
            }
        }
        t->wave = s->wave;
        wind(t);
    }
    s_glass = 0;
}
/* a star of four points */
static void spark(V3 at, V3 a, V3 b, float l, int color) {
    a = unit(a), b = unit(sub(b, mul(a, dot(a, b))));
    for (int m = 0; m < 2; m++) for (int s = -1; s <= 1; s += 2) horn(at, mul(m ? b : a, (float)s), m ? a : b, l, 0, l * .2f, l * .2f, 1, color);
}
static void stream_side(const Stream *s, float q, float turn_, float out, V3 *at, V3 *dir, V3 *n) {
    V3 up;
    stream_at(s, q, at, dir, &up);
    *n = add(mul(cross(s->d, s->to), cosf(turn_)), mul(up, sinf(turn_)));
    *at = add(*at, mul(*n, out));
}
static V3 ribbon_at(const void *arg, float a, float b) {
    const Stream *s = arg;
    V3 c, dir, up;
    stream_at(s, b < 0 ? 0 : b, &c, &dir, &up);
    const float x = a * 2 - 1, w = s->r * (.55f + .45f * sinf(PI * (b < 0 ? 0 : b > 1 ? 1 : b))), turn_ = .5f * sinf(b * 5 + s->t);
    return add(c, mul(add(mul(cross(s->d, s->to), cosf(turn_)), mul(up, sinf(turn_))), x * w));
}
/* one of them, from its mount to its end */
static void streaming(int pack, V3 o, V3 d, V3 to, float h, float r, float t, int which) {
    static const Knot jet[10] = {{0, .34f, SK_LIGHT2}, {.05f, .60f, SK_LIGHT2}, {.13f, .92f, SK_GLOW}, {.24f, 1, SK_GLOW}, {.38f, .74f, SK_LIGHT1}, {.42f, 1.0f, SK_LIGHT1}, {.60f, .52f, SK_TRIM}, {.64f, .74f, SK_TRIM}, {.84f, .22f, SK_TRIM}, {1, 0, 0}};
    static const Knot tongue[9] = {{0, .50f, SK_LIGHT2}, {.10f, .95f, SK_LIGHT2}, {.24f, 1, SK_LIGHT1}, {.36f, .70f, SK_LIGHT1}, {.42f, .88f, SK_LIGHT1}, {.60f, .46f, SK_ACCENT}, {.66f, .60f, SK_ACCENT}, {.86f, .16f, SK_ACCENT}, {1, 0, 0}};
    static const Knot ice[8] = {{0, .45f, SK_GLOW}, {.10f, .85f, SK_LIGHT2}, {.26f, 1, SK_LIGHT2}, {.44f, .82f, SK_ACCENT}, {.60f, .60f, SK_LIGHT1}, {.78f, .36f, SK_LIGHT1}, {.90f, .18f, SK_LIGHT1}, {1, 0, 0}};
    static const Knot vine[8] = {{0, .40f, SK_METAL}, {.14f, .34f, SK_METAL}, {.28f, .30f, SK_METAL}, {.42f, .26f, SK_METAL}, {.56f, .22f, SK_METAL}, {.70f, .18f, SK_METAL}, {.85f, .14f, SK_METAL}, {1, .10f, SK_METAL}};
    static const Knot wire[9] = {{0, .16f, SK_LIGHT1}, {.12f, .16f, SK_LIGHT1}, {.25f, .15f, SK_LIGHT1}, {.38f, .14f, SK_LIGHT1}, {.50f, .13f, SK_LIGHT1}, {.62f, .12f, SK_LIGHT1}, {.75f, .10f, SK_LIGHT1}, {.88f, .08f, SK_LIGHT1}, {1, 0, 0}};
    d = unit(d);
    const int slow = pack == PACK_DESERT || pack == PACK_DRUID || pack == PACK_CYBER || pack == PACK_NATAL;
    const Stream s = stream(add(o, mul(d, .25f * r)), d, to, h, r, t, which, slow);
    const float m = r * .62f;
    const int small = h < 4.2f;
    V3 at, dir, n;
    switch (pack) {
    case PACK_SPACE:
        disc(sub(o, mul(d, .3f * r)), d, m * .8f, m, m * .75f, SK_METAL, SK_LIGHT2);
        ring(o, d, 0, m * .4f, m * 1.05f, m * .2f, SK_TRIM);
        stream_body(&s, jet, 10, .62f, .74f, 1, 0);
        stream_body(&s, jet, 10, .62f, .74f, 1.45f, SK_LIGHT1);
        for (int i = 0; i < (small ? 2 : 4); i++) {
            const int first = s_nstrip;
            const float q = small ? .45f + .3f * (float)i : .3f + .17f * (float)i;
            stream_side(&s, q, (float)(which * 5 + i) * 2.4f, r * 1.35f, &at, &dir, &n);
            spark(at, dir, n, r * (.62f - .06f * (float)i), i & 1 ? SK_GLOW : SK_TRIM);
            rides(first, q, s.wave);
        }
        break;
    case PACK_DEMON:
    case PACK_BASALT:
        ring(o, d, -.1f, m * .4f, m * 1.0f, m * .25f, SK_METAL);
        stream_body(&s, tongue, 9, .60f, .66f, 1, 0);
        stream_body(&s, tongue, 9, .60f, .66f, 1.4f, SK_LIGHT1);
        for (int i = 0; i < (small ? 2 : 4); i++) {                     /* smaller tongues out of it, curling the way it goes */
            const int first = s_nstrip;
            const float q = small ? .22f + .2f * (float)i : .16f + .15f * (float)i;
            stream_side(&s, q, (float)i * PI + .5f * (float)(which % 3), r * .45f, &at, &dir, &n);
            horn(at, add(dir, mul(n, .75f)), dir, h * (.34f - .035f * (float)i), .8f, r * .24f, r * .34f, 4, i & 1 ? SK_LIGHT1 : SK_ACCENT);
            rides(first, q, s.wave);
        }
        break;
    case PACK_DESERT: {
        disc(sub(o, mul(d, .25f * r)), d, m * .9f, m * .7f, m * .8f, SK_TRIM, SK_ACCENT);
        ring(o, d, 0, m * .45f, m * 1.0f, m * .22f, SK_TRIM);
        const int first = s_nstrip;
        Stream silk = s, hem = s;
        leaf(ribbon_at, &silk, 2, which & 1 ? SK_LIGHT1 : SK_MAIN);
        hem.r *= 1.22f, hem.o = sub(hem.o, mul(hem.to, .06f));
        leaf(ribbon_at, &hem, 1, SK_TRIM);
        for (int i = first; i < s_nstrip; i++) s_strip[i].wave = s.wave;
        const int end = s_nstrip;                                       /* a drop of gold at its end */
        V3 up;
        stream_at(&s, 1, &at, &dir, &up);
        horn(at, dir, up, r * .9f, 0, r * .30f, r * .30f, 2, SK_TRIM);
        ball(at, dir, r * .30f, PI / 2, PI, 3, SK_TRIM, 0);
        ball(add(at, mul(up, r * .22f)), up, r * .14f, 0, PI / 2, 2, SK_LIGHT1, 0);
        rides(end, 1, s.wave);
        break;
    }
    case PACK_CYBER:
        disc(sub(o, mul(d, .3f * r)), d, m * .8f, m, m * .8f, SK_DARK, SK_LIGHT1);
        ring(o, d, .05f, m * .35f, m * 1.05f, m * .2f, SK_LIGHT2);
        stream_body(&s, wire, 9, 1, 1, 1, 0);
        for (int i = 0, links = small ? 4 : 7; i < links; i++) {        /* its links, each smaller; a blade of light the last */
            const int first = s_nstrip;
            const float q = ((float)i + .6f) / ((float)links + .2f), z = r * (.72f - .42f * q), l = h / (float)links * .62f;
            V3 up;
            stream_at(&s, q, &at, &dir, &up);
            const int seg = s_seg;
            s_seg = 4;
            band(sub(at, mul(dir, l * .5f)), dir, (float[]){0, z * .55f}, (float[]){l * .3f, z}, (float[]){-.6f, 1}, (float[]){0, 1}, SK_MAIN);
            band(sub(at, mul(dir, l * .5f)), dir, (float[]){l * .3f, z}, (float[]){l * .62f, z}, (float[]){0, 1}, (float[]){0, 1}, i & 1 ? SK_LIGHT1 : SK_LIGHT2);
            band(sub(at, mul(dir, l * .5f)), dir, (float[]){l * .62f, z}, (float[]){l, z * .5f}, (float[]){0, 1}, (float[]){.6f, 1}, SK_MAIN);
            s_seg = seg;
            rides(first, q, s.wave);
        }
        {
            const int first = s_nstrip;
            V3 up;
            stream_at(&s, .97f, &at, &dir, &up);
            horn(at, dir, up, r * 1.7f, .2f, r * .10f, r * .42f, 3, SK_LIGHT1);
            rides(first, 1, s.wave);
        }
        break;
    case PACK_DRUID: {
        ring(o, d, -.1f, m * .4f, m * .85f, m * .3f, SK_METAL);
        stream_body(&s, vine, 8, 1, .8f, 1, 0);
        for (int i = 0, n_ = small ? 5 : 10; i < n_; i++) {             /* its leaves, two and two */
            const int first = s_nstrip;
            const float q = .12f + .80f * (float)(i / 2 * 2) / (float)n_;
            stream_side(&s, q, i & 1 ? PI + .25f : -.25f, r * .2f, &at, &dir, &n);
            frond(at, add(mul(dir, .9f), n), sub(dir, n), r * (1.75f - .6f * q), r * .42f, .5f, i % 4 < 2 ? SK_MAIN : SK_TRIM);
            rides(first, q, s.wave);
        }
        const int first = s_nstrip;
        V3 up;
        stream_at(&s, 1, &at, &dir, &up);
        flower(at, dir, r * (small ? 1.0f : 1.25f), 6, SK_LIGHT1, SK_LIGHT2);
        rides(first, 1, s.wave);
        break;
    }
    case PACK_NATAL:
        for (int i = 0; i < 6; i++) {                                   /* crystals about where it starts */
            const float g = 2 * PI * (float)i / 6;
            V3 up;
            stream_at(&s, 0, &at, &dir, &up);
            const V3 q = add(mul(cross(s.d, s.to), cosf(g)), mul(up, sinf(g)));
            horn(add(sub(o, mul(d, .1f * r)), mul(q, r * .42f)), add(mul(d, .9f), q), d, r * (i & 1 ? 1.0f : 1.45f), .1f, r * .17f, r * .17f, 2, i & 1 ? SK_SILVER : SK_LIGHT2);
        }
        stream_body(&s, ice, 8, .42f, .84f, 1, 0);
        stream_body(&s, ice, 8, .50f, .84f, 1.4f, SK_LIGHT2);
        for (int i = 0; i < 2; i++) {
            const int first = s_nstrip;
            const float q = small ? .5f + .35f * (float)i : .42f + .34f * (float)i;
            stream_side(&s, q > .95f ? .95f : q, (float)(which * 3 + i) * 2.2f, r * 1.25f, &at, &dir, &n);
            flake(at, add(n, mul(dir, .3f)), r * (.72f - .06f * (float)i), SK_SILVER);
            rides(first, q, s.wave);
        }
        break;
    }
}
/* a place of a strip, about the chest's joint */
static V3 near_joint(const Strip *s, V3 p) {
    if (s->bone >= SEWN) p.y -= 2.75f;
    else if (s->bone == JOINTED + J_HIPS || s->bone == HIPS) p.y -= 3.7f;
    else if (s->bone == JOINTED + J_SPINE) p.y -= 1.9f;
    return p;
}
static int goes_through(const Strip *t, const Stream *s, int n) {
    for (int k = 0; k < n; k++)
        for (int i = 0; i <= 12; i++) {
            V3 c, dir, up;
            stream_at(&s[k], (float)i / 12, &c, &dir, &up);
            const float r = s[k].r * (i < 9 ? 1.25f : .8f);
            for (int v = 0; v + 1 < t->nv; v++)
                for (int half = 0; half < 2; half++) {
                    const V3 e = sub(near_joint(t, half ? mul(add(t->p[v], t->p[v + 1]), .5f) : t->p[v]), c);
                    if (dot(e, e) < r * r) return 1;
                }
        }
    return 0;
}
static int joined(const Strip *a, const Strip *b) {         /* (the pieces of one horn, one wing: made one after the other) */
    if (a->bone != b->bone || a->wave != b->wave) return 0;
    for (int i = 0; i < a->nv; i++) for (int k = 0; k < b->nv; k++) { const V3 e = sub(a->p[i], b->p[k]); if (dot(e, e) < 1e-3f) return 1; }
    return 0;
}
/* whose hair (or turban) hangs down his back, and in which forms */
static int hangs(int who, int form) { return who == 19 || who == 41 || (who == CHR_GOKU && form >= 4); }
/* where each collection's are, those of one side: from, towards, bending to; how long, how thick, how far they bend */
typedef struct { V3 o, d, to; float h, r, t; } Way;
static const Way k_way[PACKS][4] = {
    [PACK_SPACE] = {{{1.0f, .35f, -1.6f}, {.42f, -.30f, -1}, {0, -1, 0}, 8.8f, 1.35f, .95f}, {{1.35f, 1.25f, -1.5f}, {1, .30f, -.85f}, {0, -1, 0}, 4.6f, .72f, 1.0f}},
    [PACK_DEMON] = {{{.65f, 1.25f, -1.6f}, {.80f, .95f, -.75f}, {.5f, -1, 0}, 8.6f, .98f, .85f}, {{.75f, .85f, -1.6f}, {1, .50f, -.80f}, {.3f, -1, 0}, 7.8f, .92f, .80f},
        {{.75f, .40f, -1.6f}, {1, .08f, -.85f}, {.1f, -1, 0}, 6.4f, .84f, .75f}, {{.60f, 0, -1.6f}, {.75f, -.35f, -.85f}, {0, -1, 0}, 4.8f, .72f, .60f}},
    [PACK_DESERT] = {{{.80f, 1.0f, -1.9f}, {1, .85f, -.80f}, {.15f, -1, 0}, 12.5f, .95f, 2.05f}},
    [PACK_CYBER] = {{{.70f, 1.10f, -1.6f}, {.95f, .85f, -.80f}, {.6f, -1, 0}, 8.4f, .95f, 1.15f}, {{.70f, 0, -1.6f}, {1, -.10f, -.85f}, {0, -1, 0}, 7.0f, .88f, 1.0f}},
    [PACK_DRUID] = {{{.55f, 1.15f, -1.6f}, {.95f, .55f, -.95f}, {.1f, 1, 0}, 8.4f, .95f, .80f}, {{.70f, .60f, -1.6f}, {1, -.10f, -.85f}, {.1f, 1, 0}, 6.8f, .88f, .85f}, {{.50f, 0, -1.6f}, {.60f, -.50f, -.90f}, {0, -1, 0}, 5.0f, .80f, .60f}},
    [PACK_BASALT] = {{{.45f, 1.0f, -1.6f}, {.45f, .55f, -1}, {.1f, 1, 0}, 6.8f, 1.05f, .75f}, {{.75f, .45f, -1.6f}, {1, .10f, -.90f}, {.1f, 1, 0}, 5.2f, .85f, .75f}},
    [PACK_NATAL] = {{{.55f, -.10f, -1.8f}, {.45f, -.25f, -1}, {.1f, -1, 0}, 8.8f, 1.05f, 1.0f}}};
/* the sun, the crystal of snow: flat behind his back */
static void emblem_(int pack, V3 o) {
    static const V3 up = {0, 1, 0}, side = {1, 0, 0};
    if (pack == PACK_DESERT) {
        disc(o, BACK, 1.7f, 1.45f, .35f, SK_TRIM, SK_ACCENT);
        ring(o, BACK, .05f, .45f, 1.72f, .22f, SK_TRIM);
        ball(add(o, mul(BACK, .3f)), BACK, .62f, 0, PI / 2, 3, SK_LIGHT1, 0);
        for (int i = 0; i < 14; i++) {
            const float g = 2 * PI * ((float)i + .5f) / 14;
            const V3 q = add(mul(side, cosf(g)), mul(up, sinf(g)));
            horn(add(add(o, mul(BACK, .15f)), mul(q, 1.75f)), add(q, mul(BACK, .12f)), BACK, i & 1 ? .95f : 1.6f, 0, .30f, .14f, 1, i & 1 ? SK_LIGHT1 : SK_TRIM);
        }
    } else if (pack == PACK_NATAL)
        for (int i = 0; i < 6; i++) {
            const float g = PI * (float)i / 3;
            const V3 q = add(mul(side, cosf(g)), mul(up, sinf(g))), w = add(mul(side, -sinf(g)), mul(up, cosf(g)));
            horn(add(o, mul(q, .3f)), add(q, mul(BACK, .16f)), BACK, 3.5f, 0, .26f, .20f, 2, SK_LIGHT2);
            for (int k = 0; k < 2; k++) for (int d = -1; d <= 1; d += 2)
                horn(add(add(o, mul(BACK, .16f * (1.3f + .9f * (float)k))), mul(q, 1.3f + .9f * (float)k)), add(q, mul(w, .95f * (float)d)), BACK, 1.15f - .4f * (float)k, 0, .15f, .12f, 1, k ? SK_SILVER : SK_ACCENT);
        }
}
/* what comes and goes about each of the legends: stars, embers, dust of gold, cubes of light, leaves, snow */
static void drifting(int pack) {
    enum { MANY = 16 };
    static const uint8_t c[PACKS][3] = {[PACK_SPACE] = {SK_TRIM, SK_GLOW, SK_LIGHT2}, [PACK_DEMON] = {SK_LIGHT1, SK_ACCENT, SK_LIGHT2}, [PACK_BASALT] = {SK_LIGHT1, SK_ACCENT, SK_LIGHT2}, [PACK_DESERT] = {SK_TRIM, SK_LIGHT1, SK_TRIM},
        [PACK_CYBER] = {SK_LIGHT1, SK_LIGHT2, SK_LIGHT1}, [PACK_DRUID] = {SK_MAIN, SK_TRIM, SK_LIGHT1}, [PACK_NATAL] = {SK_SILVER, SK_LIGHT2, SK_SILVER}};
    const int kind = pack == PACK_SPACE ? 2 : pack == PACK_DRUID || pack == PACK_NATAL ? 1 : 0;
    joint_(J_HIPS);
    for (int i = 0; i < MANY; i++) {
        const float turn_ = (float)i / MANY + .37f * (float)(i % 3), s = 1.35f + .55f * (float)(i * 7 % 4) / 3, r = 2.6f + 1.5f * (float)(i * 5 % MANY) / MANY;
        const V3 o = {r, kind > 1 ? -4.0f + 11.5f * (float)(i * 3 % MANY) / MANY : 0, 0};
        const int first = s_nstrip, col = c[pack][i % 3];
        switch (pack) {
        case PACK_SPACE: spark(o, UP, AHEAD, .46f * s, col); break;
        case PACK_DESERT: horn(o, UP, AHEAD, .42f * s, 0, .17f * s, .17f * s, 1, col), horn(o, DOWN, AHEAD, .42f * s, 0, .17f * s, .17f * s, 1, col); break;
        case PACK_CYBER: block(sub(o, (V3){0, 0, .17f * s}), AHEAD, .17f * s, .17f * s, .34f * s, col, col); break;
        case PACK_DRUID: frond(sub(o, (V3){0, .4f * s, 0}), UP, AHEAD, .85f * s, .24f * s, .7f, col); break;
        case PACK_NATAL: flake(o, unit((V3){.3f, .2f, 1}), .42f * s, col); break;
        default: horn(o, UP, AHEAD, .80f * s, .5f, .17f * s, .17f * s, 3, col), horn(o, DOWN, AHEAD, .20f * s, 0, .17f * s, .17f * s, 1, col); break;
        }
        for (int k = first; k < s_nstrip; k++) {
            Strip *t = &s_strip[k];
            t->wave = DRIFT;
            t->uv[0][0] = o.x, t->uv[0][1] = o.y, t->uv[1][0] = o.z, t->uv[1][1] = turn_, t->uv[2][0] = (float)kind, t->uv[2][1] = kind > 1 ? .22f + .03f * (float)(i % 4) : kind ? .16f + .02f * (float)(i % 4) : .34f + .05f * (float)(i % 4);
        }
    }
}
/* ---- the legends that are not streams at his back: each an idea of his own */
static void moves(int first, int wave) { for (int i = first; i < s_nstrip; i++) s_strip[i].wave = wave; }
static V3 round_(float a, float r, float z) { return (V3){sinf(a) * r, HUB + cosf(a) * r, z}; }
/* Frieza: a sun at his back and its worlds, that go round it */
static void legend_worlds(float more) {
    chest_();
    const V3 o = {0, HUB, -2.5f};
    disc((V3){0, HUB, -1.2f}, BACK, .55f, .40f, 1.0f, SK_METAL, SK_LIGHT2);
    ball(o, BACK, .80f, 0, PI, 7, SK_LIGHT2, 0);
    for (int i = 0; i < 10; i++) { const float a = 2 * PI * (float)i / 10; horn(add(o, (V3){sinf(a) * .7f, cosf(a) * .7f, 0}), (V3){sinf(a), cosf(a), 0}, BACK, i & 1 ? .45f : .8f, .3f, .16f, .16f, 2, SK_TRIM); }
    for (int k = 0; k < 2; k++) {
        const float r = (k ? 3.1f : 1.95f) * more;
        const int first = s_nstrip;
        ring(o, BACK, -.05f, .05f, r, .09f, k ? SK_TRIM : SK_SILVER);
        for (int i = 0, n = k ? 3 : 2; i < n; i++) {
            const V3 p = round_(2 * PI * (float)i / (float)n + (float)k, r, o.z);
            const float s = k ? .36f + .12f * (float)i : .30f + .08f * (float)i;
            ball(p, UP, s, 0, PI, 6, i == 0 ? SK_LIGHT1 : i == 1 ? SK_TRIM : SK_GLOW, 0);
            if (k && i == 2) ring(p, (V3){.4f, 1, -.5f}, -.04f, .04f, s * 1.75f, s * .45f, SK_LIGHT1);
            else if (k && !i) band(p, UP, (float[]){-.08f, s * 1.02f}, (float[]){.08f, s * 1.02f}, (float[]){0, 1}, (float[]){0, 1}, SK_SILVER);
        }
        moves(first, k ? SPIN : SPIN_BACK);
    }
}
/* Bardock: rockets at his elbows and calves */
static void legend_rockets(float more) {
    BOTH {
        side_(J_CUFF, d);
        streaming(PACK_SPACE, vx(-d, 1.35f, .95f, -.25f), vx(-d, 1, .42f, -.45f), UP, 4.3f * more, .62f, .5f, 2 + d);
        side_(J_SHIN, d);
        streaming(PACK_SPACE, (V3){(float)d * .15f, 2.2f, -1.25f}, (V3){(float)d * .25f, -.25f, -1}, UP, 4.0f * more, .66f, .7f, 8 + d);
    }
}
/* Broly: he burns: his shoulders, and two horns of flame */
static void legend_blaze(float more) {
    static const float k[3][5] = {{.35f, 1, .05f, 4.2f, .78f}, {.95f, .85f, -.35f, 3.4f, .66f}, {.70f, .55f, .70f, 2.4f, .52f}};
    BOTH {
        side_(J_SHOULDER_HALF, d);
        const V3 o = vx(d, .22f, .05f, 0);
        ball(o, vx(d, .55f, 1, 0), 1.36f, 0, 1.25f, 4, SK_DARK, 0);
        for (int i = 0; i < 3; i++) { const V3 v = unit(vx(d, k[i][0], k[i][1], k[i][2])); streaming(PACK_DEMON, add(o, mul(v, 1.15f)), v, BACK, k[i][3] * more, k[i][4], .7f, i * 2 + (d > 0)); }
        s_bone = SKULL;
        streaming(PACK_DEMON, vx(d, .95f, 1.55f, .1f), vx(d, 1, .35f, 0), UP, 3.0f * more, .42f, 1.2f, 6 + (d > 0));
    }
}
/* Janemba: long blades on his arms, and the cubes of a world that comes apart, about his back */
static void legend_cubes(float more) {
    BOTH {
        side_(J_CUFF, d);
        for (int i = 0; i < 3; i++) horn(vx(-d, .35f + .55f * (float)i, .80f, -.1f), vx(-d, 1, .75f + .1f * (float)i, -.35f), BACK, (3.4f - .8f * (float)i) * more, .45f, .10f, .40f, 5, i & 1 ? SK_LIGHT1 : P_BLADE);
    }
    chest_();
    for (int k = 0; k < 2; k++) {
        const int first = s_nstrip;
        for (int i = 0, n = k ? 7 : 4; i < n; i++) {
            const float a = 2 * PI * (float)i / (float)n, s = (k ? .46f : .34f) + .16f * (float)(i * 5 % 3);
            static const uint8_t c[4] = {SK_LIGHT1, SK_ACCENT, SK_LIGHT2, SK_METAL};
            const V3 ax = unit((V3){sinf(a * 2 + 1), cosf(a * 3), -.8f});
            block(sub(round_(a, (k ? 3.7f : 1.9f) * more, -2.7f - .25f * (float)(i % 2)), mul(ax, s)), ax, s, s, s * 2, c[(i + k) & 3], c[(i + k + 1) & 3]);
        }
        moves(first, k ? SPIN : SPIN_BACK);
    }
}
/* the desert's Gohan: a falcon's wings, of gold */
static void legend_falcon(float more) { plumes(1.22f * more, 1.10f, -.62f, 8); chest_(); disc((V3){0, .85f, -1.15f}, BACK, .85f, .62f, .45f, SK_TRIM, SK_ACCENT); }
/* 18: a peacock's fan */
static void legend_peacock(float more) {
    chest_();
    disc((V3){0, -.2f, -1.15f}, BACK, .95f, .70f, .5f, SK_TRIM, SK_LIGHT1);
    for (int row = 0; row < 2; row++) for (int i = 0, n = row ? 8 : 9; i < n; i++) {
        const float a = (row ? 1.12f : 1.32f) * (2 * (float)i / (float)(n - 1) - 1), h = (row ? 3.9f : 5.9f) * more;
        const V3 v = unit((V3){sinf(a), cosf(a), -.42f - .12f * (float)row}), o = add((V3){0, -.2f, -1.45f - .12f * (float)row}, mul(v, .3f));
        const Stream s = stream(o, v, BACK, h, .5f, .22f, i, 1);
        static const Knot stem[4] = {{0, .20f, SK_TRIM}, {.4f, .16f, SK_TRIM}, {.75f, .12f, SK_TRIM}, {1, .08f, SK_TRIM}};
        stream_body(&s, stem, 4, 1, 1, 1, 0);
        const int first = s_nstrip;
        V3 at, dir, up;
        stream_at(&s, .86f, &at, &dir, &up);
        const V3 side = cross(dir, up);
        for (int e = 0; e < 3; e++) {                                   /* its eye: three, one on another */
            static const float z[3] = {1, .66f, .36f};
            const int was = s_seg;
            s_seg = 10, s_shape.x = .72f;
            disc(add(at, mul(up, .07f * (float)(e + 1))), up, .80f * z[e], .74f * z[e], .07f, e == 0 ? SK_MAIN : e == 1 ? SK_LIGHT1 : SK_ACCENT, e == 0 ? SK_MAIN : e == 1 ? SK_LIGHT1 : SK_ACCENT);
            if (!e) disc(at, mul(up, -1), .80f, .74f, .07f, SK_MAIN, SK_TRIM);
            s_seg = was, s_shape.x = 1;
        }
        for (int q = -2; q <= 2; q++) horn(add(at, mul(dir, .45f)), add(mul(dir, 1), mul(side, .55f * (float)q)), up, .85f, 0, .10f, .05f, 1, q & 1 ? SK_LIGHT1 : SK_TRIM);
        rides(first, .9f, s.wave);
    }
}
/* Trunks: wings of edges, of light */
static void legend_edges(float more) {
    chest_();
    BOTH {
        disc(vx(d, .55f, .85f, -1.15f), unit(vx(d, .5f, 0, -1)), .56f, .42f, .6f, SK_METAL, SK_LIGHT1);
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        for (int i = 0; i < 4; i++) {
            const float a = .95f - .52f * (float)i, l = (6.4f - .95f * (float)i) * more;
            const V3 v = unit(vx(d, cosf(a), sinf(a), -.42f)), o = add(vx(d, .75f, .85f, -1.65f), mul(v, .35f)), e = add(o, mul(v, l * .30f));
            const V3 up = unit(cross(v, BACK));
            const int was = s_seg;
            s_seg = 4, s_shape.y = .18f;
            band(o, v, (float[]){0, .16f}, (float[]){l * .30f, .46f}, (float[]){0, 1}, (float[]){0, 1}, SK_MAIN);
            s_seg = was, s_shape.y = 1;
            horn(e, v, up, l * .72f, 0, .10f, .50f, 1, SK_LIGHT1);
            horn(add(e, mul(BACK, .10f)), v, up, l * .50f, 0, .10f, .20f, 1, SK_LIGHT2);
        }
        s_wave = 0;
    }
}
/* Cell: a reactor that turns, and rings about his arms */
static void legend_reactor(float more) {
    chest_();
    disc((V3){0, HUB, -1.1f}, BACK, 1.15f, .85f, 1.0f, SK_METAL, SK_DARK);
    ball((V3){0, HUB, -2.05f}, BACK, .55f, 0, PI / 2, 4, SK_LIGHT1, 0);
    for (int k = 0; k < 3; k++) {
        const int first = s_nstrip, n = k == 0 ? 8 : k == 1 ? 3 : 12;
        const float r = (k == 0 ? 1.35f : k == 1 ? 2.1f : 2.9f) * more, z = -2.0f - .12f * (float)k;
        const V3 o = {0, HUB, z};
        if (k != 1) ring(o, BACK, -.10f, .10f, r, .18f, k ? SK_MAIN : SK_LIGHT2);
        for (int i = 0; i < n; i++) {
            const float a = 2 * PI * (float)i / (float)n;
            const V3 v = {sinf(a), cosf(a), 0};
            if (k == 1) for (int j = 0; j < 9; j++) {                   /* (three arcs of light) */
                const float b = a + .16f * (float)j, c = b + .165f;
                const V3 p = round_(b, r, z), q = sub(round_(c, r, z), p);
                const int was = s_seg;
                s_seg = 6;
                band(p, q, (float[]){0, .16f}, (float[]){sqrtf(dot(q, q)), .16f}, (float[]){0, 1}, (float[]){0, 1}, SK_LIGHT1);
                s_seg = was;
            } else block(add(o, mul(v, r)), v, .20f, .16f, k ? .42f : .30f, k ? SK_METAL : SK_DARK, k ? SK_LIGHT1 : SK_LIGHT2);
        }
        moves(first, k == 1 ? SPIN_BACK : SPIN);
    }
    BOTH {
        side_(J_CUFF, d);
        const int first = s_nstrip;
        ring(vx(-d, .9f, 0, 0), vx(d, 1, 0, 0), -.08f, .08f, 1.62f, .12f, SK_LIGHT1);
        for (int i = 0; i < 4; i++) { const float a = PI / 2 * (float)i; block(vx(-d, .9f, cosf(a) * 1.55f, sinf(a) * 1.55f), (V3){0, cosf(a), sinf(a)}, .22f, .16f, .36f, SK_METAL, SK_LIGHT2); }
        moves(first, SPIN_ARM);
    }
}
/* 16: a small tree in flower on each shoulder, and the wood's birds' home on his back */
static void legend_grove(float more) {
    BOTH {
        side_(J_SHOULDER_HALF, d);
        const V3 ax = unit(vx(d, .45f, 1, 0)), o = vx(d, .22f, .05f, 0), root = add(o, mul(ax, .98f));
        ball(o, ax, 1.16f, 0, 1.15f, 5, SK_METAL, 0), ring(o, ax, .30f, .48f, 1.16f, .16f, SK_MAIN);
        for (int i = 0; i < 5; i++) { const float a = 2 * PI * (float)i / 5; horn(add(root, vx(d, .15f * cosf(a), 0, .15f * sinf(a))), vx(d, cosf(a), .35f, sinf(a)), DOWN, 1.15f, 1.0f, .16f, .16f, 3, SK_METAL); }
        const V3 v = unit(vx(d, -.42f, 1, -.12f));
        horn(root, v, vx(d, 1, 0, 0), 3.4f * more, .35f, .30f, .30f, 5, SK_METAL);
        for (int i = 0; i < 6; i++) {
            const float a = 2.4f * (float)i, q = .38f + .11f * (float)i;
            const V3 at = add(root, mul(v, 3.0f * more * q)), w = unit(vx(d, cosf(a), .55f, sinf(a)));
            const float l = (1.45f - .12f * (float)i) * more;
            horn(at, w, UP, l, .5f, .11f, .11f, 3, SK_METAL);
            const V3 e = add(at, mul(w, l * .9f));
            for (int j = 0; j < 4; j++) { const float b = a + PI / 2 * (float)j; frond(e, vx(d, cosf(b), .30f - .2f * (float)(j & 1), sinf(b)), DOWN, .95f, .30f, .7f, j & 1 ? SK_MAIN : SK_TRIM); }
            if (i & 1) flower(add(e, mul(w, .12f)), w, .52f, 5, SK_LIGHT1, SK_LIGHT2);
        }
        flower(add(root, mul(v, 3.35f * more)), v, .85f, 6, SK_LIGHT1, SK_LIGHT2);
    }
}
/* the small Buu: a butterfly of leaves */
static void legend_butterfly(float more) {
    chest_();
    BOTH {
        const V3 a = vx(d, .40f, .95f, -1.40f), b = vx(d, .40f, .45f, -1.45f), va = unit(vx(d, 1, .85f, -.42f)), vb = unit(vx(d, 1, -.62f, -.42f));
        s_wave = d > 0 ? FLAP_L : FLAP_R;
        frond(a, va, BACK, 6.0f * more, 1.75f * more, .30f, SK_MAIN), frond(add(a, (V3){0, 0, -.12f}), va, BACK, 4.6f * more, 1.10f * more, .30f, SK_LIGHT1);
        frond(b, vb, BACK, 4.4f * more, 1.35f * more, .30f, SK_ACCENT), frond(add(b, (V3){0, 0, -.12f}), vb, BACK, 3.2f * more, .80f * more, .30f, SK_LIGHT2);
        horn(a, va, UP, 4.0f * more, .1f, .12f, .12f, 4, SK_METAL), horn(b, vb, UP, 2.8f * more, .1f, .10f, .10f, 4, SK_METAL);
        s_wave = 0;
        s_bone = SKULL;
        horn(vx(d, .35f, 1.75f, .55f), vx(d, .5f, 1, .35f), vx(d, .7f, 0, .5f), 2.6f, 1.3f, .08f, .08f, 7, SK_METAL);
        ball(bough(vx(d, .35f, 1.75f, .55f), vx(d, .5f, 1, .35f), vx(d, .7f, 0, .5f), 2.6f, 1.3f, 1), UP, .20f, 0, PI, 4, SK_LIGHT1, 0);
        chest_();
    }
}
/* the ice prince: crystals that grew on his shoulders, arms and legs */
static void legend_ice(float more) {
    shoulders(3, 1.25f * more, 0);
    BOTH {
        side_(J_CUFF, d);
        band((V3){0, 0, 0}, vx(-d, 1, 0, 0), (float[]){.0f, .82f}, (float[]){1.8f, 1.08f}, (float[]){-.12f, 1}, (float[]){-.12f, 1}, SK_LIGHT2);
        for (int i = 0; i < 4; i++) horn(vx(-d, .45f + .45f * (float)i, .70f, -.15f + .18f * (float)(i & 1)), vx(-d, .85f, .9f, -.25f + .5f * (float)(i & 1)), UP, (i == 3 ? 2.9f : 1.2f + .35f * (float)i) * more, .1f, .22f, .22f, 2, i & 1 ? SK_LIGHT1 : SK_LIGHT2);
        side_(J_SHIN, d);
        for (int i = 0; i < 3; i++) horn(vx(d, .80f, 1.2f + .75f * (float)i, -.35f), vx(d, .7f, 1, -.5f), UP, (1.1f + .45f * (float)i) * more, .1f, .20f, .20f, 2, i & 1 ? SK_LIGHT1 : SK_LIGHT2);
    }
    chest_();
    BOTH for (int i = 0; i < 3; i++) { const float q = (float)i; horn(vx(d, .30f + .45f * q, 1.25f - .75f * q, -1.35f), vx(d, .35f + .45f * q, 1 - .35f * q, -.95f), UP, (4.0f - .8f * q) * more, .15f, .36f, .36f, 2, i & 1 ? SK_LIGHT1 : SK_LIGHT2); }
}
/* the round Buu: a wreath, its lights one after the other, a bow under it */
static void legend_wreath(float more) {
    chest_();
    const float r = 2.35f * more;
    ring((V3){0, HUB, -1.75f}, BACK, -.25f, .25f, r, .45f, SK_METAL);
    for (int i = 0; i < 26; i++) {
        const float a = 2 * PI * (float)i / 26, o = i & 1 ? .8f : -.45f;
        const V3 v = {sinf(a + .5f) * o + cosf(a) * .9f, cosf(a + .5f) * o - sinf(a) * .9f, -.55f};
        frond(round_(a, r, -1.85f), v, BACK, 1.25f, .34f, .6f, i % 3 ? SK_MAIN : SK_LIGHT1);
    }
    const int first = s_nstrip;
    for (int i = 0; i < 10; i++) ball(round_(2 * PI * (float)i / 10, r, -2.35f), BACK, .24f, 0, PI, 4, i % 3 == 0 ? SK_ACCENT : i % 3 == 1 ? SK_LIGHT2 : SK_TRIM, 0);
    moves(first, SPIN);
    const V3 b = {0, HUB - r, -2.3f};
    BOTH {
        frond(b, vx(d, 1, .45f, -.15f), BACK, 1.7f, .60f, .9f, SK_ACCENT);
        streaming(PACK_DESERT, add(b, vx(d, .12f, -.1f, 0)), vx(d, .35f, -1, -.35f), BACK, 3.4f * more, .42f, .5f, 3 + d);
    }
    ball(b, BACK, .36f, 0, PI, 5, SK_TRIM, 0);
}
#include "legend_wear.h"
/* back: what his pack has at his back makes room; pads: and on his shoulders */
/* seven balls of gold go round him, a star on each */
static void legend_seven(float more) {
    joint_(J_CHEST);
    for (int i = 0; i < 7; i++) {
        const int first = s_nstrip;
        const V3 o = {4.7f * more, -1.1f + .5f * (float)(i % 3), 0};
        ball(o, UP, .56f, 0, PI, 7, SK_LIGHT1, 0);
        BOTH star5(add(o, (V3){0, 0, (float)d * .54f}), (V3){0, 0, (float)d}, .27f, SK_ACCENT);
        for (int k = first; k < s_nstrip; k++) s_strip[k].wave = DRIFT, s_strip[k].uv[0][0] = o.x, s_strip[k].uv[0][1] = o.y, s_strip[k].uv[1][0] = o.z, s_strip[k].uv[1][1] = 2 * PI * (float)i / 7 / 33.3f, s_strip[k].uv[2][0] = 3, s_strip[k].uv[2][1] = .5f;
    }
}
static void legend_none(float m) { (void)m; }
typedef struct { int pack, who; void (*make)(float); int back, pads; } Legend;
static const Legend k_legends[] = {
    {PACK_SPACE, 23, legend_worlds, 1, 0}, {PACK_SPACE, 34, legend_rockets, 0, 0}, {PACK_TOP, 34, legend_none, 1, 1}, {PACK_DEMON, CHR_BROLY, legend_blaze, 0, 1}, {PACK_DEMON, 40, legend_cubes, 1, 0},
    {PACK_DESERT, CHR_GOHAN, legend_falcon, 1, 0}, {PACK_DESERT, 26, legend_peacock, 1, 0}, {PACK_CYBER, CHR_TRUNKS, legend_edges, 1, 0}, {PACK_CYBER, CHR_CELL, legend_reactor, 1, 0},
    {PACK_DRUID, 24, legend_grove, 1, 1}, {PACK_DRUID, 31, legend_butterfly, 1, 0}, {PACK_NATAL, 8, legend_ice, 1, 1}, {PACK_NATAL, 29, legend_wreath, 1, 0}, {PACK_DESERT, CHR_GOKU, legend_seven, 1, 0}, {PACK_TOP, 15, legend_none, 1, 1}, {PACK_TOP, 20, legend_none, 1, 1}};
static const Legend *legend_of(int pack, int who) { static const Legend epic = {PACK_TOP, 0, legend_none, 1, 1}; if (pack == PACK_TOP && olimpo_epic(who)) return &epic; for (unsigned i = 0; i < sizeof k_legends / sizeof *k_legends; i++) if (k_legends[i].pack == pack && k_legends[i].who == who) return &k_legends[i]; return NULL; }
/* Goku's fourth, in clothes that leave nothing of his own to see: the tail and the fur at his forearms, over them */
static void ssj4_fur(int color) {
    joint_(J_HIPS);
    horn((V3){0, .35f, -1.75f}, unit((V3){.95f, -.55f, -.75f}), UP, 6.6f, 2.9f, .42f, .42f, 14, color);
    for (int d = -1; d <= 1; d += 2) {
        side_(J_CUFF, d);
        for (int i = 0; i < 8; i++) {
            const float a = 2 * PI * (float)i / 8, c = cosf(a), s = sinf(a);
            horn(vx(-d, 1.35f + .3f * (float)(i & 1), .95f * c, .95f * s), unit(vx(-d, 1, .7f * c, .7f * s)), UP, 1.6f, .25f, .30f, .30f, 3, color);
        }
    }
}
/* his pack's pieces but those on his back that would be in the way, and what streams from a mount there */
static void supreme_make(int pack, int who, int form, const Strip *of, int n) {
    const Legend *const own = legend_of(pack, who);
    const int hair = !own && hangs(who, form), grown = form > 3 ? 3 : form, flat = own ? own->back : !hair && (pack == PACK_DESERT || pack == PACK_NATAL);
    const float more = 1 + .06f * (float)grown;
    Stream s[8];
    int streams = 0;
    if (hair && !(pack == PACK_SPACE && who == CHR_GOKU && form == 4))    /* (one off each hip, clear of the hair; the astronaut's hair is such a thing already) */
        for (int d = -1; d <= 1; d += 2) s[streams++] = stream(vx(d, 1.75f, -1.9f, -.45f), unit(vx(d, 1, .12f, -.55f)), DOWN, 6.2f * more, .85f, 1.25f, 1 + (d > 0), 0);
    for (int i = 0; !own && !hair && i < 4 && k_way[pack][i].h > 0; i++)
        for (int d = -1; d <= 1; d += 2) {
            const Way *w = &k_way[pack][i];
            s[streams++] = stream(vx(d, w->o.x, w->o.y, w->o.z), vx(d, w->d.x, w->d.y, w->d.z), vx(d, w->to.x, w->to.y, w->to.z), w->h * more, w->r, w->t, i * 2 + (d > 0), 0);
        }
    const int gold = pack == PACK_DESERT && who == CHR_GOKU, clad_ = gold || (legend_is(pack, who) && wear_of(pack, who));      /* (the black and gold one goes with the desert's: no other of Goku's is there) */
    if (clad_) {                                             /* (clothes of his own: nothing of his pack's) */
        s_kit = pack_row(pack), dressed(), s_who = who, s_form = form, s_hat = 0, s_round = 1, s_knee = k_fit[k_fit_of[who][form]].knee;
        static const char k_neck[DEMONS + 1] = "0c0k0000000000000000000c00000000000f00000000";      /* (what hangs at his neck: Goku GT, teen Gohan, Frieza, Broly) */
        s_slim = who == 15 ? 1.08f : who == 23 || who == 28 || who == 31 ? .95f : .91f;      /* (a body with plates of its own) */
        if (gold) w_gold(form); else if (pack == PACK_TOP && olimpo_epic(who)) s_slim = 1, wear_of(pack, who)(form); else wear_of(pack, who)(form), neckwear(k_neck[who]), ascended(pack, who, form);
        s_slim = 1;
        s_hats_l[HATS(pack, who)][form] = (uint8_t)s_hat, s_round = 0, s_knee = .72f, s_wave = s_glass = 0;
    }
    for (int i = 0; i < n && !clad_;) {
        int end = i + 1, in_way = 0, ahead = 0, loose = 0;
        while (end < n && joined(&of[end - 1], &of[end])) end++;
        const int b = of[i].bone;
        if (b == CHEST || b == HIPS || b == JOINTED + J_CHEST || b == JOINTED + J_HIPS || b == JOINTED + J_SPINE)
            for (int k = i; k < end; k++) {
                if (of[k].wave == FLOAT) in_way = 1, loose = 1;         /* (nothing loose in the air) */
                for (int v = 0; own && flat && v < of[k].nv; v++) if (of[k].p[v].z < -1.6f) in_way = 1;
                for (int v = 0; v < of[k].nv; v++) if (of[k].p[v].z > -.35f) ahead = 1;
                if (flat && (b == CHEST || b == JOINTED + J_CHEST) && of[k].nv && of[k].p[0].z < -1.3f) in_way = 1;
                if (!in_way) in_way = goes_through(&of[k], s, streams);
            }
        if (loose) ahead = 0;
        if (own && own->pads && (b == JOINTED + J_SHOULDER_HALF || b == JOINTED + J_SHOULDER_HALF + SIDE)) in_way = 1, ahead = 0;
        for (; i < end; i++) if (!in_way || ahead) { Strip *t = strip_new(0, 0); if (s_nstrip < s_most) *t = of[i]; }
    }
    if (pack != PACK_TOP) drifting(pack);
    if (who == CHR_GOKU && form == 5) ssj4_fur(SK_ACCENT);
    joint_(J_CHEST);
    if (own) { own->make(more); return; }
    joint_(J_CHEST);
    if (!hair && flat) emblem_(pack, (V3){0, .75f, -1.65f});
    else if (!hair) {                                                   /* the mount: a round plate, its rim, its heart */
        const V3 at = {0, .55f, -1.15f};
        disc(at, BACK, 1.45f, 1.15f, .55f, pack == PACK_DRUID ? SK_METAL : SK_MAIN, SK_DARK);
        ring(at, BACK, .05f, .35f, 1.5f, .2f, SK_TRIM);
    }
    for (int i = 0; i < streams; i++) streaming(pack, s[i].o, s[i].d, s[i].to, s[i].h, s[i].r, s[i].t, s[i].wave & 15);
}
/* the set of one who wears it: made once, his pack's in another place */
static int supreme_suit(int pack, int who, int form, int set) {
    enum { MOST = 8000 };
    static uint8_t tried[PACKS + 1][DEMONS][6];             /* (the last: PACK_TOP) */
    const int row = pack == PACK_TOP ? PACKS : pack;
    form = form < 0 ? 0 : form > 5 ? 5 : form;
    const int i = SUIT_SUPREME + 6 * (DEMONS * row + who) + form;
    if (tried[row][who][form]) return s_suit[i].at ? i : set;
    tried[row][who][form] = 1;
    Strip *to = calloc(MOST, sizeof *to);
    if (!to) return set;
    const int was = s_nstrip, most = s_most;
    s_strip = to, s_nstrip = 0, s_most = MOST, s_wave = s_glass = 0;
    supreme_make(pack, who, form, s_suit[set].at, s_suit[set].n);
    if (s_nstrip >= MOST) rt_log("skins: supreme %d, fighter %d: too many strips", pack, who);
#ifdef PREVIEW_TEST
    printf("supreme: pack %d fighter %d form %d: %d strips of %d\n", pack, who, form, s_nstrip, s_suit[set].n);
#endif
    Strip *const fit = realloc(to, (size_t)(s_nstrip + 1) * sizeof *to);
    if (fit) to = fit;
    s_suit[i].at = to, s_suit[i].n = s_nstrip;
    s_strip = s_own, s_nstrip = was, s_most = most, s_wave = s_glass = 0;
    return i;
}
