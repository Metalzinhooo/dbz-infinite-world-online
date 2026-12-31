/* The Cyclops' hide, a cloth of its own (skins3d.c includes it after Ares's cloak, whose helpers it uses): a net closed about
   his hips, held under the belt, that falls by its weight, trails a little and is pushed by his thighs. Moved once for each new pose. */
enum { HIDE_A = 24, HIDE_B = 7, HIDE_FA = 3 * SEG, HIDE_FB = HIDE_ROWS + 1 };
typedef struct {
    int on; uint32_t seq; uint64_t us;
    V3 root, ahead, p[HIDE_B][HIDE_A], lag[HIDE_B][HIDE_A], rate[HIDE_B][HIDE_A], held[HIDE_B][HIDE_A];
    float lean[HIDE_B][HIDE_A];
    V3 at[HIDE_FB][HIDE_FA], n[HIDE_FB][HIDE_FA];
} HideNet;
static HideNet s_hide[2];
static V3 hide_rest(int r, int c) { return cyc_hung((float)c / HIDE_A, (float)r / (HIDE_B - 1)); }
static void hide_held(HideNet *t, int set) {
    static uint8_t b[HIDE_B][HIDE_A][4];
    static float w[HIDE_B][HIDE_A][4];
    static int made;
    if (!made)
        for (int r = 0; r < HIDE_B; r++)
            for (int c = 0; c < HIDE_A; c++) {
                float j[JOINTS] = {0}, sum = 0;
                long_hang(hide_rest(r, c), j);
                for (int i = 0; i < 4; i++) {
                    int best = 0;
                    for (int k = 1; k < JOINTS; k++) if (j[k] > j[best]) best = k;
                    b[r][c][i] = (uint8_t)best, sum += w[r][c][i] = j[best], j[best] = 0;
                }
                for (int i = 0; i < 4; i++) w[r][c][i] /= sum > 0 ? sum : 1;
            }
    made = 1;
    for (int r = 0; r < HIDE_B; r++)
        for (int c = 0; c < HIDE_A; c++) {
            V3 p, n;
            sewn(s_at.joint, s_at.chr, set >= SUIT_DEMONS ? s_at.form < 0 ? 0 : s_at.form : -1, b[r][c], w[r][c], hide_rest(r, c), (V3){0, 1, 0}, &p, &n);
            t->held[r][c] = to_world(p, 0);
        }
}
/* how far a point is out of his thighs and shins (less than nothing: inside) */
static float hide_clear(V3 p, const V3 leg[2][3], float r) {
    float best = 1e9f;
    for (int l = 0; l < 2; l++) for (int i = 0; i < 2; i++) {
        const V3 a = leg[l][i], s = sub(leg[l][i + 1], a);
        const float ll = dot(s, s), k = ll > 0 ? dot(sub(p, a), s) / ll : 0;
        const V3 d = sub(p, add(a, mul(s, k < 0 ? 0 : k > 1 ? 1 : k)));
        const float o = sqrtf(dot(d, d)) - r;
        if (o < best) best = o;
    }
    return best;
}
/* A heavy hide: every column falls from the belt at its whole length, and leans out only as far as the leg under it asks. */
static void hide_fall(HideNet *t, float dt, float now, float unit_, int fresh) {
    static const float wide[HIDE_B] = {0, .78f, .90f, .99f, 1.00f, 1.00f, 1.00f}, far[HIDE_B] = {0, .03f, .09f, .18f, .29f, .41f, .54f};
    const Place *j = s_at.joint;
    const V3 side = unit(to_world(j[J_HIPS].x, 1)), ahead = unit(to_world(j[J_HIPS].z, 1));
    const V3 down = unit(add(mul(unit(to_world(j[J_HIPS].y, 1)), -.6f), (V3){0, -.4f, 0}));
    V3 leg[2][3], outs[HIDE_A];
    float want[HIDE_B][HIDE_A], len[HIDE_B][HIDE_A];
    for (int l = 0; l < 2; l++) leg[l][0] = to_world(j[J_THIGH + l * SIDE].o, 0), leg[l][1] = to_world(j[J_KNEE + l * SIDE].o, 0), leg[l][2] = to_world(j[J_ANKLE + l * SIDE].o, 0);
    for (int c = 0; c < HIDE_A; c++) {
        const float th = 2 * PI * ((float)c / HIDE_A - .5f);
        const V3 o = add(mul(side, sinf(th)), mul(ahead, cosf(th))), out = outs[c] = unit(sub(o, mul(down, dot(o, down))));
        V3 p = t->held[0][c];
        for (int r = 1; r < HIDE_B; r++) {
            const V3 cut = sub(hide_rest(r, c), hide_rest(r - 1, c));
            const float at = atan2f(cut.x * sinf(th) + cut.z * cosf(th), -cut.y);
            float good = at, most = -1e9f;
            len[r][c] = sqrtf(dot(cut, cut)) * unit_ * .84f;      /* (as long as in the picture that was chosen) */
            for (float a = at; a < 1.30f; a += .05f) {
                const float o2 = hide_clear(add(p, mul(add(mul(down, cosf(a)), mul(out, sinf(a))), len[r][c])), leg, wide[r] * unit_);
                if (o2 > most) most = o2, good = a;
                if (o2 >= 0) break;
            }
            want[r][c] = good, p = add(p, mul(add(mul(down, cosf(good)), mul(out, sinf(good))), len[r][c]));
        }
    }
    for (int it = 0; it < 3; it++) {                         /* one cloth: what lifts a column lifts those beside it a little */
        float was[HIDE_B][HIDE_A];
        memcpy(was, want, sizeof was);
        for (int r = 1; r < HIDE_B; r++) for (int c = 0; c < HIDE_A; c++) {
            const float m = (was[r][(c + 1) % HIDE_A] + was[r][(c + HIDE_A - 1) % HIDE_A]) * .5f;
            want[r][c] = m > was[r][c] ? .48f * was[r][c] + .52f * m : .85f * was[r][c] + .15f * m;
        }
    }
    for (int c = 0; c < HIDE_A; c++) {
        t->p[0][c] = t->held[0][c];
        V3 hang = t->p[0][c];
        for (int r = 1; r < HIDE_B; r++) {                   /* a leg lifts it at once; it drops back by its weight */
            float *a = &t->lean[r][c];
            *a += (want[r][c] - *a) * (fresh ? 1 : 1 - expf(-dt * (want[r][c] > *a ? 50.f : 16.f)));
            hang = add(hang, mul(add(mul(down, cosf(*a)), mul(outs[c], sinf(*a))), len[r][c]));
            V3 o = sub(t->lag[r][c], t->held[0][c]);         /* what it trails by: sideways more than up, and hardly into him */
            const float up = -dot(o, down), in = dot(o, outs[c]);
            if (up > 0) o = add(o, mul(down, up * .85f));
            if (in < 0) o = sub(o, mul(outs[c], in * .8f));
            const float l = sqrtf(dot(o, o)) + 1e-5f, top = far[r] * unit_;
            o = mul(o, top / (l + top));
            const float air = (sinf(now * 1.5f + (float)c * .8f - (float)r * .5f) + .5f * sinf(now * 2.7f + (float)c * 1.3f)) * .06f * far[r] / far[HIDE_B - 1] * unit_;
            const V3 q = add(add(hang, o), mul(outs[c], air)), u = sub(q, t->p[r - 1][c]);
            t->p[r][c] = add(t->p[r - 1][c], mul(unit(u), len[r][c]));
        }
    }
}
/* what trails: each row after the belt, the lower the later */
static void hide_trail(HideNet *t, const V3 from[HIDE_A], float k, float dt) {
    for (int r = 1; r < HIDE_B; r++) {
        const float w = 26.f - 2.4f * (float)r;
        for (int c = 0; c < HIDE_A; c++) {
            const V3 to = add(mul(from[c], 1 - k), mul(t->held[0][c], k));
            t->rate[r][c] = add(t->rate[r][c], mul(sub(mul(sub(to, t->lag[r][c]), w * w), mul(t->rate[r][c], 1.3f * w)), dt));
            t->lag[r][c] = add(t->lag[r][c], mul(t->rate[r][c], dt));
        }
    }
}
static V3 hide_at(const HideNet *t, float a, float b) {
    float x = a * HIDE_A, y = b * (HIDE_B - 1);
    const int c = (int)x % HIDE_A, r = y >= HIDE_B - 1 ? HIDE_B - 2 : (int)y;
    x -= floorf(x), y -= (float)r;
    V3 q[4];
    for (int i = 0; i < 4; i++) {
        const int k = r + i - 1 < 0 ? 0 : r + i - 1 > HIDE_B - 1 ? HIDE_B - 1 : r + i - 1;
        const V3 *l = t->p[k];
        q[i] = bent3(l[(c + HIDE_A - 1) % HIDE_A], l[c], l[(c + 1) % HIDE_A], l[(c + 2) % HIDE_A], x);
    }
    return bent3(q[0], q[1], q[2], q[3], y);
}
static void hide_lean(HideNet *t) {
    for (int r = 0; r < HIDE_FB; r++)
        for (int c = 0; c < HIDE_FA; c++)
            t->n[r][c] = unit(cross(sub(t->at[r ? r - 1 : r][c], t->at[r < HIDE_FB - 1 ? r + 1 : r][c]), sub(t->at[r][(c + HIDE_FA - 1) % HIDE_FA], t->at[r][(c + 1) % HIDE_FA])));
}
static const HideNet *hide_now(int set) {
    HideNet *t = &s_hide[s_side > 0];
    const int32_t newer = (int32_t)(s_at.seq - t->seq);
    if (t->on && newer <= 0 && newer > -400) return t;
    const uint64_t us = rt_now_us();
    float dt = (float)(us - t->us) * 1e-6f;
    const float now = (float)(us % 628318531ull) * 1e-6f;
    const V3 root = to_world((V3){0, 0, 0}, 0), ahead = unit(to_world(s_at.joint[J_HIPS].z, 1)), step = sub(root, t->root);
    V3 from[HIDE_A];
    memcpy(from, t->held[0], sizeof from);
    hide_held(t, set);
    const V3 wide = sub(t->held[0][0], t->held[0][HIDE_A / 2]), rest = sub(hide_rest(0, 0), hide_rest(0, HIDE_A / 2));
    const float unit_ = sqrtf(dot(wide, wide) / dot(rest, rest));
    const int fresh = !t->on || newer < 0 || dt > .5f || dot(ahead, t->ahead) < -.3f || dot(step, step) > 900;
    if (dt > .05f) dt = .05f;
    if (fresh) {
        memset(t->rate, 0, sizeof t->rate);
        for (int r = 0; r < HIDE_B; r++) memcpy(t->lag[r], t->held[0], sizeof t->lag[r]);
    } else {
        const int n = dt * 120 < 1 ? 1 : (int)(dt * 120 + .999f);
        for (int i = 0; i < n; i++) hide_trail(t, from, (float)(i + 1) / (float)n, dt / (float)n);
    }
    hide_fall(t, dt, now, unit_, fresh);
    t->on = 1, t->seq = s_at.seq, t->us = us, t->root = root, t->ahead = ahead;
    for (int r = 0; r < HIDE_FB; r++) for (int c = 0; c < HIDE_FA; c++) { const float a = (float)c / HIDE_FA; t->at[r][c] = hide_at(t, a, cyc_down(a, (float)r / HIDE_ROWS)); }
    hide_lean(t);
    for (int r = 0; r < HIDE_FB; r++) for (int c = 0; c < HIDE_FA; c++) t->at[r][c] = add(t->at[r][c], mul(t->n[r][c], cyc_fold((float)c / HIDE_FA, (float)r / HIDE_ROWS) * unit_));
    hide_lean(t);
    return t;
}
static void hide_vertex(const HideNet *t, V3 where, float face, V3 *p, V3 *q) {      /* where: its column and its row (kept where a normal would be) */
    const int c = (int)(where.x * HIDE_FA + .5f) % HIDE_FA, r = (int)(where.y * HIDE_ROWS + .5f);
    const V3 n = t->n[r][c];
    *p = from_world(add(t->at[r][c], mul(n, face > 0 ? 0 : -.08f)), 0), *q = mul(unit(from_world(n, 1)), face);
}
