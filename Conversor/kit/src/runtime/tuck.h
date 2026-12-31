/* An epic's pieces go over the fighter's own clothes (skins3d.c includes this): where a piece goes round him, the cloth is drawn in
   until it is under it, as trousers go into boots. How wide each piece is inside is measured from its own strips. */
enum { T_SHIN, T_SHIN_L, T_KNEE, T_KNEE_L, T_CUFF, T_CUFF_L, T_HIPS, T_CHEST, TUCKS, T_ROWS = 36, T_TURN = 16 };
#define T_LOW (-3.f)
#define T_STEP .25f
#define T_FREE 99.f
typedef struct { int set, any[TUCKS]; float r[TUCKS][T_ROWS][T_TURN]; } Tuck;
static const uint8_t k_tuck_joint[TUCKS] = {J_SHIN, J_SHIN + SIDE, J_KNEE, J_KNEE + SIDE, J_CUFF, J_CUFF + SIDE, J_HIPS, J_CHEST};
/* a place about a piece: how far along, how far out, which way round (0 ahead) */
static void tuck_about(int k, V3 p, float *y, float *r, float *a) {
    float u = p.x, v = p.z;
    *y = p.y;
    if (k == T_CUFF || k == T_CUFF_L) *y = k == T_CUFF ? p.x : -p.x, u = p.y;
    *r = sqrtf(u * u + v * v), *a = atan2f(u, v) * (T_TURN / (2 * PI));
    if (*a < 0) *a += T_TURN;
}
static void tuck_make(Tuck *t, int set) {
    t->set = set;
    for (int k = 0; k < TUCKS; k++) {
        float (*g)[T_TURN] = t->r[k];
        const int limb = k <= T_CUFF_L && k != T_KNEE && k != T_KNEE_L, knee = k == T_KNEE || k == T_KNEE_L;
        for (int y = 0; y < T_ROWS; y++) for (int a = 0; a < T_TURN; a++) g[y][a] = T_FREE;
        t->any[k] = 0;
        for (int i = 0; i < s_suit[set].n; i++) {
            const Strip *s = &s_suit[set].at[i];
            if (s->bone != JOINTED + k_tuck_joint[k] || s->wave || s->glass) continue;
            float y, r, a, round = 0, was = 0;
            for (int v = 0; v < s->nv; v += 2) {              /* (what goes round him, and not what is fixed on it) */
                tuck_about(k, s->p[v], &y, &r, &a);
                float d = v ? a - was : 0;
                d -= d > T_TURN / 2 ? T_TURN : d < -T_TURN / 2 ? -T_TURN : 0;
                round += d, was = a;
            }
            if (!knee && fabsf(round) < T_TURN * .28f) continue;
            for (int v = 0; v + 2 < s->nv; v++)
                for (int q = 0; q <= 8; q++) {                /* (along both edges and across) */
                    const V3 p = add(mul(s->p[v], 1 - (float)q / 8), mul(s->p[v + 1], (float)q / 8));
                    tuck_about(k, p, &y, &r, &a);
                    if (knee && (p.z < .3f || fabsf(p.x) > .9f || fabsf(p.y) > .8f || r < .85f)) continue;
                    if (r < (limb ? .55f : knee ? .85f : 1.1f) || r > (limb ? 2.f : knee ? 2.2f : 2.6f)) continue;
                    const int row = (int)floorf((y - T_LOW) / T_STEP + .5f), at = (int)(a + .5f) % T_TURN;
                    if (row >= 0 && row < T_ROWS && r < g[row][at]) g[row][at] = r, t->any[k] = 1;
                }
        }
        if (!t->any[k]) continue;
        if (limb) for (int y = 0; y < T_ROWS; y++) {          /* (a leg goes into it whole, though it is open behind) */
            float least = T_FREE;
            for (int a = 0; a < T_TURN; a++) least = fminf(least, g[y][a]);
            for (int a = 0; a < T_TURN; a++) if (g[y][a] == T_FREE) g[y][a] = least;
        }
        float most = 0;                                       /* (well beyond its edges it says nothing) */
        for (int y = 0; y < T_ROWS; y++) for (int a = 0; a < T_TURN; a++) if (g[y][a] < T_FREE) most = fmaxf(most, g[y][a]);
        for (int a = 0; a < T_TURN; a++) {                    /* beyond its edges, wider and wider: down (the foot), at once */
            for (int y = 1; y < T_ROWS; y++) g[y][a] = fminf(g[y][a], g[y - 1][a] + T_STEP * (knee ? 2.f : 1.1f));
            for (int y = T_ROWS - 2; y >= 0; y--) g[y][a] = fminf(g[y][a], g[y + 1][a] + T_STEP * (limb ? 6.f : knee ? 2.f : 1.1f));
        }
        for (int y = 0; y < T_ROWS; y++)
            for (int turns = 0; turns < 2 * T_TURN; turns++) {
                const int a = turns % T_TURN, b = (a + 1) % T_TURN, c = T_TURN - 1 - a, d = (c + T_TURN - 1) % T_TURN;
                g[y][b] = fminf(g[y][b], g[y][a] + .28f), g[y][d] = fminf(g[y][d], g[y][c] + .28f);
            }
        for (int y = 0; y < T_ROWS; y++) for (int a = 0; a < T_TURN; a++) if (g[y][a] > most + .8f) g[y][a] = T_FREE;
    }
}
static const Tuck *tuck_of(int set) {
    static Tuck kept[6];
    static int next;
    for (int i = 0; i < 6; i++) if (kept[i].set == set + 1) return &kept[i];
    Tuck *t = &kept[next = (next + 1) % 6];
    tuck_make(t, set);
    t->set = set + 1;
    return t;
}
static float tuck_in(const Tuck *t, int k, const V3 size, V3 *p) {
    const Place *w = &s_at.joint[k_tuck_joint[k]];
    const V3 e = sub(*p, w->o);
    V3 l = {dot(e, w->x) / size.x, dot(e, w->y) / size.y, dot(e, w->z) / size.z};
    float y, r, a;
    tuck_about(k, l, &y, &r, &a);
    y = (y - T_LOW) / T_STEP;
    if (!t->any[k] || y < 0 || y >= T_ROWS - 1 || r < .3f) return 0;
    const int i = (int)y, j = (int)a % T_TURN, m = (j + 1) % T_TURN;
    const float f = y - (float)i, h = a - floorf(a), lim = (t->r[k][i][j] * (1 - h) + t->r[k][i][m] * h) * (1 - f) + (t->r[k][i + 1][j] * (1 - h) + t->r[k][i + 1][m] * h) * f;
    const float q = r / lim;
    /* (one with a tail wears nothing wide: what is far from his legs is that) */
    const float far = s_at.chr == 23 || s_at.chr == 28 || s_at.chr == 33 || s_at.chr == 40 ? 1.2f : k >= T_HIPS ? 1.45f : 1.7f;
    const float on = k == T_CHEST ? .97f : k == T_HIPS ? .92f : .84f, room = k == T_CHEST ? .02f : k == T_HIPS ? .05f : .10f;       /* (a plate on his chest stays close to it) */
    if (q <= on || q > far + .4f) return 0;
    float to = on + room * (1 - expf((on - q) / room));
    to += (q - to) * smooth(far, far + .4f, q);              /* (what stands well off him is not under it) */
    const float n = to / q;
    if (k == T_CUFF || k == T_CUFF_L) l.y *= n; else l.x *= n;
    l.z *= n;
    *p = add(w->o, turn(w, (V3){l.x * size.x, l.y * size.y, l.z * size.z}));
    return 1;
}
static float tuck_far(V3 p, V3 a, V3 b) {
    const V3 d = sub(b, a), e = sub(p, a);
    float q = dot(e, d) / (dot(d, d) + 1e-6f);
    q = q < 0 ? 0 : q > 1 ? 1 : q;
    const V3 o = sub(e, mul(d, q));
    return sqrtf(dot(o, o));
}
/* heads of another shape, his own reshaped (a cap over it would show its edge): the grey one's great skull and small chin, and the
   doctor's hat out of the way of what takes its place. in the skull's measure; fresh: the first strip of its mesh */
static int headed(uint32_t *v, uint32_t n, uint32_t per, uint64_t hash, int fresh) {
    static int whole;
    if (legend()) return 0;
    const int pack = pack_look(look_now()) / DEMONS, grey = s_at.chr == 11 && pack == PACK_SPACE, hat = s_at.chr == 27 && (pack == PACK_SPACE || pack == PACK_DESERT || pack == PACK_DRUID);
    if (!grey && !hat) return 0;
    const Place *h = &s_at.skull;
    const V3 z = demon_size(demon_of(s_at.chr), s_at.form, SKULL);
    V3 lo = {99, 99, 99}, hi = {-99, -99, -99}, q[256];
    if (n > 256) return 0;
    for (uint32_t i = 0; i < n; i++) {
        V3 p;
        memcpy(&p, &v[per * i], 12);
        const V3 e = sub(p, h->o);
        q[i] = p = (V3){dot(e, h->x) / z.x, dot(e, h->y) / z.y, dot(e, h->z) / z.z};
        lo = (V3){fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)}, hi = (V3){fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)};
    }
    if (fresh) whole = hash == 0x1b850deff59f6850ull || (lo.y > .2f && hi.y < 1.6f && lo.z > .5f && hi.z < 1.35f && lo.x > -1.0f && hi.x < 1.0f);     /* (his skull; his face, whatever it says) */
    if (grey ? !whole : lo.y < .9f || lo.x < -1.6f || hi.x > 1.6f || lo.z < -1.8f || hi.z > 1.8f || hi.y < 1.6f || hi.y > 3.6f) return 0;
    for (uint32_t i = 0; i < n; i++) {
        V3 p = q[i];
        if (hat) { if (p.y > 1.5f) p.y = 1.5f + (p.y - 1.5f) * .08f; }
        else {
            if (fabsf(p.x) > .97f) p.x *= (.97f + .06f * (fabsf(p.x) - .97f)) / fabsf(p.x);                                   /* (no ears) */
            const float t = smooth(.35f, 1.75f, p.y), s = smooth(-.9f, -.4f, p.y) * (1 - smooth(-.4f, .5f, p.y));
            p = (V3){p.x * (1 + .40f * t) * (1 - .14f * s), p.y + .34f * t, p.z * (1 + (p.z > 0 ? .14f : .48f) * t)};
        }
        p = add(h->o, turn(h, (V3){p.x * z.x, p.y * z.y, p.z * z.z}));
        memcpy(&v[per * i], &p, 12);
    }
    return 1;
}
/* a strip's places, drawn in: v its data, per words each; body: it is of what he wears. 0: none moved */
static int tuck(uint32_t *v, uint32_t n, uint32_t per, int body) {
    suits(), pack_suits(pack_look(look_now()) / DEMONS, pack_look(look_now()) % DEMONS);
    const Tuck *t = tuck_of(suit_now());
    const int who = demon_of(s_at.chr), form = s_at.form;
    const V3 leg = demon_size(who, form, JOINTED + J_KNEE), arm = demon_size(who, form, JOINTED + J_CUFF), waist = demon_size(who, form, JOINTED + J_HIPS), chest = demon_size(who, form, JOINTED + J_CHEST);
    const Place *j = s_at.joint;
    const V3 neck = add(j[J_CHEST].o, mul(j[J_CHEST].y, 1.6f * chest.y));
    const int plates = has_plates(s_at.chr);                 /* (those at the hips are not drawn at all; those over his shoulders go under the skin's) */
    const float pad = demon_size(who, form, JOINTED + J_SHOULDER_HALF).x;
    int did = 0;
    for (uint32_t i = 0; i < n; i++) {
        V3 p;
        memcpy(&p, &v[per * i], 12);
        float best = fminf(tuck_far(p, j[J_HIPS].o, j[J_CHEST].o), tuck_far(p, j[J_CHEST].o, neck)) - 1.3f * chest.x;
        int near = 0;
        for (int s = 0; s < 2; s++) {
            const Place *q = &j[s * SIDE];
            const float d[4] = {tuck_far(p, q[J_THIGH].o, q[J_KNEE].o) - .7f * leg.x, tuck_far(p, q[J_KNEE].o, q[J_SHIN].o) - .7f * leg.x, tuck_far(p, q[J_ARM].o, q[J_ELBOW].o) - .6f * arm.y, tuck_far(p, q[J_ELBOW].o, q[J_CUFF].o) - .6f * arm.y};
            for (int k = 0; k < 4; k++) if (d[k] < best) best = d[k], near = 1 + s + 2 * k;
        }
        float moved = 0;
        for (int s = 0; plates && body && s < 2; s++) {
            const Place *q = &j[s * SIDE];
            const V3 e = sub(p, q[J_SHOULDER_HALF].o);
            const float out = dot(e, j[J_CHEST].x) * (s ? 1.f : -1.f) / pad, r = sqrtf(dot(e, e)) / pad;
            const float off = fminf(tuck_far(p, q[J_ARM].o, q[J_ELBOW].o), tuck_far(p, q[J_ELBOW].o, q[J_CUFF].o)) / arm.y;
            const float k = smooth(-.7f, .1f, out) * smooth(.85f, 1.05f, off) * (1 - smooth(4.2f, 4.8f, r))
                          * smooth(-2.6f, -1.6f, dot(e, j[J_CHEST].y) / pad);      /* (shoulder plates only: lower, it drew his thighs up in a flap) */
            const float to = 1.12f;
            if (r <= to || k <= 0) continue;
            p = add(q[J_SHOULDER_HALF].o, mul(e, 1 + (to / r - 1) * k)), moved = 1;
        }
        if (!near) { if (body) moved += tuck_in(t, T_HIPS, waist, &p), moved += tuck_in(t, T_CHEST, chest, &p); }
        else if (near <= 4) moved += tuck_in(t, T_KNEE + (near - 1) % 2, leg, &p), moved += tuck_in(t, T_SHIN + (near - 1) % 2, leg, &p);
        else moved += tuck_in(t, T_CUFF + (near - 1) % 2, arm, &p);
        if (moved > 0) memcpy(&v[per * i], &p, 12), did = 1;
    }
    return did;
}
