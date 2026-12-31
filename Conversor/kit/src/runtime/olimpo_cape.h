/* Ares's cloak, a cloth of its own (skins3d.c includes it): a net of points in the world, held at his shoulders, that falls,
   trails behind him and lies against his back and legs. Moved once for each new pose, whatever the passes that draw it. */
enum { NET_A = 9, NET_B = 12, FINE_A = 3 * SEG + 1, FINE_B = ARES_ROWS + 2 };
typedef struct {
    int on; uint32_t seq; uint64_t us;
    V3 root, ahead, p[NET_B][NET_A], was[NET_B][NET_A], held[NET_B][NET_A];
    V3 at[FINE_B][FINE_A], n[FINE_B][FINE_A];
} Net;
static Net s_net[2];
static const float (*net_place(void))[4] {                   /* where he stands (nowhere told, as in a picture of him alone: as he is) */
    static const float none[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    const float *m = s_con[0];
    return m[0] * m[0] + m[1] * m[1] + m[2] * m[2] > 1e-6f ? (const float (*)[4])s_con : none;
}
static V3 to_world(V3 p, int dir) {
    const float (*m)[4] = net_place();
    const V3 q = {p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0], p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1], p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2]};
    return dir ? q : add(q, (V3){m[3][0], m[3][1], m[3][2]});
}
static V3 from_world(V3 p, int dir) {
    const float (*m)[4] = net_place();
    if (!dir) p = sub(p, (V3){m[3][0], m[3][1], m[3][2]});
    V3 q = {0, 0, 0};
    float *o = &q.x;
    for (int i = 0; i < 3; i++) { const float l = m[i][0] * m[i][0] + m[i][1] * m[i][1] + m[i][2] * m[i][2]; o[i] = l > 0 ? (p.x * m[i][0] + p.y * m[i][1] + p.z * m[i][2]) / l : 0; }
    return q;
}
static V3 net_rest(int r, int c) { return ares_hung((float)c / (NET_A - 1), (float)r / (NET_B - 1)); }
static void net_held(Net *t, int set) {                     /* where each point would be, were the cloak stiff */
    static uint8_t b[NET_B][NET_A][4];
    static float w[NET_B][NET_A][4];
    static int made;
    if (!made)
        for (int r = 0; r < NET_B; r++)
            for (int c = 0; c < NET_A; c++) {
                float j[JOINTS] = {0};
                cape_hang(net_rest(r, c), j);
                for (int i = 0; i < 4; i++) {
                    int best = 0;
                    for (int k = 1; k < JOINTS; k++) if (j[k] > j[best]) best = k;
                    b[r][c][i] = (uint8_t)best, w[r][c][i] = j[best], j[best] = 0;
                }
            }
    made = 1;
    for (int r = 0; r < NET_B; r++)
        for (int c = 0; c < NET_A; c++) {
            V3 p, n;
            sewn(s_at.joint, s_at.chr, set >= SUIT_DEMONS ? s_at.form < 0 ? 0 : s_at.form : -1, b[r][c], w[r][c], net_rest(r, c), (V3){0, 1, 0}, &p, &n);
            t->held[r][c] = to_world(p, 0);
        }
}
static void net_out(V3 *p, V3 a, V3 b, float r, V3 back) {   /* out of a limb from a to b */
    const V3 l = sub(b, a);
    const float ll = dot(l, l);
    float k = ll > 0 ? dot(sub(*p, a), l) / ll : 0;
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    const V3 d = sub(*p, add(a, mul(l, k)));
    const float far = sqrtf(dot(d, d));
    if (far < r) *p = add(*p, mul(unit(add(d, mul(back, .35f * r))), r - far));
}
static void net_step(Net *t, const V3 from[2][NET_A], float k, float dt, float now, float unit_) {
    static const float pull[NET_B] = {1, 1, .45f, .25f, .13f, .07f, .03f, .01f};
    const Place *j = s_at.joint;
    const V3 hips = to_world(j[J_HIPS].o, 0), chest = to_world(j[J_CHEST].o, 0), ahead = unit(to_world(j[J_HIPS].z, 1)), side = unit(to_world(j[J_HIPS].x, 1)), back = mul(ahead, -1);
    V3 leg[2][3];
    for (int l = 0; l < 2; l++) leg[l][0] = to_world(j[J_THIGH + l * SIDE].o, 0), leg[l][1] = to_world(j[J_KNEE + l * SIDE].o, 0), leg[l][2] = to_world(j[J_ANKLE + l * SIDE].o, 0);
    const float floor_ = fminf(fminf(leg[0][2].y, leg[1][2].y), fminf(hips.y, chest.y)) - 1.0f * unit_;      /* (under the lowest of him) */
    for (int r = 0; r < NET_B; r++)
        for (int c = 0; c < NET_A; c++) {
            V3 *p = &t->p[r][c], *q = &t->was[r][c];
            if (r < 2) { *q = *p, *p = add(mul(from[r][c], 1 - k), mul(t->held[r][c], k)); continue; }
            V3 v = mul(sub(*p, *q), .978f);
            const float g = sinf(now * 1.7f + (float)c * .55f - (float)r * .45f) * 5 + sinf(now * 3.1f + (float)c * .9f) * 3;      /* (a little air) */
            v = add(v, mul((V3){back.x * g, -78, back.z * g}, unit_ * dt * dt));
            *q = *p, *p = add(add(*p, v), mul(sub(t->held[r][c], *p), pull[r]));
        }
    for (int it = 0; it < 4; it++) {
        for (int r = 1; r < NET_B; r++)
            for (int c = 0; c < NET_A; c++) {
                V3 *p = &t->p[r][c];
                for (int e = 0; e < 3 && r > 1; e++) {       /* its neighbours across and aslant: never farther, a little nearer */
                    const int r2 = e ? r - 1 : r, c2 = e == 1 ? c - 1 : c + 1;
                    if (c2 < 0 || c2 >= NET_A) continue;
                    const V3 a = net_rest(r, c), b = net_rest(r2, c2), d = sub(t->p[r2][c2], *p), z = sub(a, b);
                    const float l = sqrtf(dot(d, d)) + 1e-5f, most = sqrtf(dot(z, z)) * unit_, want = l > most ? most : l < most * .86f ? most * .86f : l;
                    const V3 m = mul(d, (l - want) / l * (r2 > 1 ? .5f : 1));
                    *p = add(*p, m);
                    if (r2 > 1) t->p[r2][c2] = sub(t->p[r2][c2], m);
                }
            }
        for (int r = 2; r < NET_B; r++)
            for (int c = 0; c < NET_A; c++) {
                V3 *p = &t->p[r][c];
                net_out(p, hips, chest, 1.80f * unit_, back);
                for (int l = 0; l < 2; l++) net_out(p, leg[l][0], leg[l][1], 1.42f * unit_, back), net_out(p, leg[l][1], leg[l][2], 1.25f * unit_, back);
                const V3 d = sub(*p, hips);
                const float x = fabsf(dot(d, side)) / unit_, z = dot(d, ahead) / unit_, most = -.75f + 1.1f * smooth(1.4f, 3.0f, x);
                if (z > most) *p = add(*p, mul(ahead, (most - z) * .5f * unit_));      /* (not through between his legs) */
                if (p->y < floor_) p->y = floor_, t->was[r][c] = add(t->was[r][c], mul(sub(*p, t->was[r][c]), .4f));
                const V3 a = net_rest(r, c), b = net_rest(r - 1, c), u = sub(*p, t->p[r - 1][c]), w = sub(a, b);
                const float l = sqrtf(dot(u, u)) + 1e-5f, len = sqrtf(dot(w, w)) * unit_;
                *p = add(t->p[r - 1][c], mul(u, (l > len ? len : l < .8f * len ? .8f * len : l) / l));      /* (it does not stretch) */
            }
    }
}
static float bent(float a, float b, float c, float d, float t) { return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); }
static V3 bent3(V3 a, V3 b, V3 c, V3 d, float t) { return (V3){bent(a.x, b.x, c.x, d.x, t), bent(a.y, b.y, c.y, d.y, t), bent(a.z, b.z, c.z, d.z, t)}; }
static V3 net_at(const Net *t, float a, float b) {
    float x = a * (NET_A - 1), y = b * (NET_B - 1);
    const int c = x >= NET_A - 1 ? NET_A - 2 : (int)x, r = y >= NET_B - 1 ? NET_B - 2 : (int)y;
    x -= (float)c, y -= (float)r;
    V3 q[4];
    for (int i = 0; i < 4; i++) {
        const int k = r + i - 1 < 0 ? 0 : r + i - 1 > NET_B - 1 ? NET_B - 1 : r + i - 1;
        const V3 *l = t->p[k];
        q[i] = bent3(c ? l[c - 1] : sub(mul(l[0], 2), l[1]), l[c], l[c + 1], c + 2 < NET_A ? l[c + 2] : sub(mul(l[c + 1], 2), l[c]), x);
    }
    return bent3(q[0], q[1], q[2], q[3], y);
}
static void net_lean(Net *t) {
    for (int r = 0; r < FINE_B; r++)
        for (int c = 0; c < FINE_A; c++)
            t->n[r][c] = unit(cross(sub(t->at[r][c < FINE_A - 1 ? c + 1 : c], t->at[r][c ? c - 1 : c]), sub(t->at[r < FINE_B - 1 ? r + 1 : r][c], t->at[r ? r - 1 : r][c])));
}
static void net_fine(Net *t, float unit_) {                  /* the cloth as it is drawn: its folds on the net */
    for (int r = 0; r < FINE_B; r++) for (int c = 0; c < FINE_A; c++) { const float a = (float)c / (FINE_A - 1); t->at[r][c] = net_at(t, a, ares_down(a, ares_row(r))); }
    net_lean(t);
    for (int r = 0; r < FINE_B; r++) for (int c = 0; c < FINE_A; c++) t->at[r][c] = add(t->at[r][c], mul(t->n[r][c], ares_fold((float)c / (FINE_A - 1), ares_row(r)) * unit_));
    net_lean(t);
}
static const Net *net_now(int set) {
    Net *t = &s_net[s_side > 0];
    const int32_t newer = (int32_t)(s_at.seq - t->seq);
    if (t->on && newer <= 0 && newer > -400) return t;
    const uint64_t us = rt_now_us();
    float dt = (float)(us - t->us) * 1e-6f;
    const float now = (float)(us % 628318531ull) * 1e-6f;
    const V3 root = to_world((V3){0, 0, 0}, 0), ahead = unit(to_world(s_at.joint[J_CHEST].z, 1)), step = sub(root, t->root);
    V3 from[2][NET_A];
    memcpy(from, t->held, sizeof from);
    net_held(t, set);
    const V3 wide = sub(t->held[0][0], t->held[0][NET_A - 1]), rest = sub(net_rest(0, 0), net_rest(0, NET_A - 1));
    const float unit_ = sqrtf(dot(wide, wide) / dot(rest, rest));
    int n;
    if (!t->on || newer < 0 || dt > .5f || dot(ahead, t->ahead) < -.3f || dot(step, step) > 900) {      /* (new, or he turned about, or is elsewhere all at once) */
        memcpy(t->p, t->held, sizeof t->p), memcpy(t->was, t->held, sizeof t->was), memcpy(from, t->held, sizeof from);
        n = 90, dt = .75f;
    } else {
        if (dt > .05f) dt = .05f;
        n = (int)(dt * 120 + .999f);
        if (n < 1) n = 1;
    }
    for (int i = 0; i < n; i++) net_step(t, (const V3 (*)[NET_A])from, (float)(i + 1) / (float)n, 1.f / 120, now, unit_);
    t->on = 1, t->seq = s_at.seq, t->us = us, t->root = root, t->ahead = ahead;
    net_fine(t, unit_);
    return t;
}
static void net_vertex(const Net *t, const float uv[2], float face, V3 *p, V3 *q) {
    const int c = (int)(uv[0] * (FINE_A - 1) + .5f), r = (int)(uv[1] + .5f);
    const V3 n = t->n[r][c];
    *p = from_world(add(t->at[r][c], mul(n, .025f * face)), 0), *q = mul(unit(from_world(n, 1)), face);
}
