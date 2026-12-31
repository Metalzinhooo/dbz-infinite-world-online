/* Trunks' sword as a Spartan's. The game poses its own, on his back or in his hand: where its hilt is says where ours goes, blade and all, and
   its own is gathered out of sight with the rest of his clothes. In the sword's space: o at the guard, y to the pommel, x along the guard, -z out of
   his back. Kept as a place on the joint that holds it, so that it is never a frame behind. */
#define HILT 0x29e2faf6b9cab181ull
#define DRAWN 0x57f626a3fa13d890ull                          /* the hilt of the one he has in his hand: another model */
typedef struct { int parent, on; uint32_t seq; Place at; } Sword;       /* parent: a joint, or -1 - a bone past his hands (Pose.tip) */
static Sword s_sword[2], s_drawn[2];
static const Place k_sheathed = {{-1.4925f, 2.451f, -1.4965f}, {.7457f, .6544f, -.1296f}, {-.6601f, .7511f, -.0016f}, {.0963f, .0868f, .9920f}};      /* on J_CHEST */
static V3 sword_in(const Place *w, V3 v) { return (V3){dot(v, w->x) / dot(w->x, w->x), dot(v, w->y) / dot(w->y, w->y), dot(v, w->z) / dot(w->z, w->z)}; }
/* the one on his back is out there: ours is always in its own place on it */
static void sword_seen(const V3 p[3], const Pose *at, int side, uint32_t seq) {
    const V3 o = p[0], wide = sub(p[2], o);
    if (dot(wide, wide) < 1e-4f) return;
    (void)at;
    Sword *t = &s_sword[side > 0];
    t->at = k_sheathed, t->parent = J_CHEST, t->seq = seq, t->on = 1;
}
static void hilt_marks(const uint32_t *d, V3 q[3]) {         /* of the one on his back */
    V3 p[48];
    memset(p, 0, sizeof p);
    for (int i = 0; i < 48; i++) memcpy(&p[i], &d[4 + 12 * i], 12);
    q[0] = mul(add(add(p[25], p[26]), add(p[31], p[37])), .25f), q[1] = mul(add(add(p[1], p[2]), add(p[7], p[13])), .25f), q[2] = add(q[0], sub(p[26], p[25]));
}
/* the game has it as a part of its own, not of his body: whose pose it goes by is told by where the hilt is then, at his back or in a hand */
static int sword_part(const uint32_t *d, uint32_t n, uint32_t per, int side) {      /* 1: a piece of his own sword or its sheath */
    static const uint64_t own[22] = {HILT, DRAWN, 0xa3d3c6bf091f1c93ull, 0xf7f9bdfaea6ab47bull, 0x1d97876d5f304c28ull, 0xfee17dd1c6596a65ull, 0xe3703741e8c0d2a3ull, 0x169711c91856cbd8ull, 0x143f086d06b70cafull, 0xec5eca2346b33b69ull, 0x72812c2247ee320full, 0x67816d82cf9a119eull, 0x6baf99118e66b39full, 0x9d9a2435f2c13fe1ull,
        0x76597f1a3cfcd00cull, 0xa8b5a470e852bd87ull, 0x5effc81669db15fcull, 0x6e567a1e438a5d28ull, 0xa6c65db7eccefa8bull, 0x6ccb3ee03c6d1e63ull, 0xbdb138fbcaec4dd1ull, 0xc85c8e897d1a9999ull};
    if (per != 12) return 0;
    const uint64_t hash = st_hash(d, n, 12);
    int is = 0;
    for (int i = 0; i < 22; i++) is |= hash == own[i];
    const int drawn = hash == DRAWN;
    if ((hash != HILT && !drawn) || n != 48) return is;
    V3 mark[3] = {{.60f, .025f, .90f}, {.60f, .025f, -1.90f}, {1.071f, .025f, .90f}};
    if (!drawn) hilt_marks(d, mark);
    const float (*m)[4] = (const float (*)[4])s_turned[side & 1];
    const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
    V3 best_p[3] = {{0}};
    static Pose best_at;
    float least = 1e9f;
    int tip = 0, best_tip = 0;
    for (uint32_t i = last; i-- && last - i <= 12;) {
        static Pose t;
        const Pose *q = &s_pose[i % POSES];
        const uint32_t was = __atomic_load_n(&q->seq, __ATOMIC_ACQUIRE);
        if (was & 1 || !was) continue;
        t = *q;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&q->seq, __ATOMIC_RELAXED) != was || (t.side & 1) != (side & 1) || t.chr != 9) continue;
        V3 p[3];
        for (int v = 0; v < 3; v++) {
            const V3 a = mark[v];
            const V3 g = {a.x * s_con[0][0] + a.y * s_con[1][0] + a.z * s_con[2][0] + s_con[3][0] - t.root.x, a.x * s_con[0][1] + a.y * s_con[1][1] + a.z * s_con[2][1] + s_con[3][1] - t.root.y, a.x * s_con[0][2] + a.y * s_con[1][2] + a.z * s_con[2][2] + s_con[3][2] - t.root.z};
            float r[3];
            for (int k = 0; k < 3; k++) { const V3 ax = {m[k][0], m[k][1], m[k][2]}; const float s = dot(ax, ax); r[k] = s > 1e-6f ? dot(g, ax) / s : 0; }
            p[v] = (V3){r[0], r[1], r[2]};
        }
        const V3 o = p[0], h = sub(sword_in(&t.joint[J_CHEST], sub(o, t.joint[J_CHEST].o)), k_sheathed.o);
        float far = dot(h, h);
        if (drawn) {                                         /* (which of the bones past his hands it goes by) */
            const V3 at0 = p[0], y = unit(sub(p[1], p[0])), x = unit(sub(p[2], p[0]));
            far = 1e9f;
            for (int k = 0; k < 8; k++) {
                const Place *w = &t.tip[k >> 2][k & 3];
                const V3 d0 = sub(at0, add(w->o, turn(w, mark[0]))), dy = sub(y, mul(unit(w->z), -1)), dx = sub(x, unit(w->x));
                const float e = dot(d0, d0) + dot(dy, dy) + dot(dx, dx);
                if (e < far) far = e, tip = k;
            }
        }
        if (far < least) least = far, best_tip = tip, best_at = t, memcpy(best_p, p, sizeof p);
    }
    if (least < 9 && !drawn) sword_seen(best_p, &best_at, side, best_at.seq);
    if (drawn && least < .5f) s_drawn[side > 0] = (Sword){-1 - best_tip, 1, best_at.seq, {mark[0], {1, 0, 0}, {0, 0, -1}, {0, 1, 0}}};
    return 1;
}
/* where it is now; none while the game draws none */
static const Place *sword_place(int sheath) {
    static Place out;
    const Sword *t = &s_drawn[s_side > 0];
    int32_t age = (int32_t)(s_at.seq - t->seq);
    if (!t->on || age >= 14 || age < -400) t = &s_sword[s_side > 0], age = (int32_t)(s_at.seq - t->seq);
    int on = t->on && age < 24 && age > -400;
#ifdef PREVIEW_TEST
    on = 1;
#endif
    if (!on) return NULL;
    const Place *r = sheath || !t->on ? &k_sheathed : &t->at, *w = sheath || !t->on ? &s_at.joint[J_CHEST] : t->parent < 0 ? &s_at.tip[(-1 - t->parent) >> 2][(-1 - t->parent) & 3] : &s_at.joint[t->parent];
    out.o = add(w->o, turn(w, r->o)), out.x = turn(w, r->x), out.y = turn(w, r->y), out.z = turn(w, r->z);
    return &out;
}
