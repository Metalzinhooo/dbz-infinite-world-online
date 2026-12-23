/* Parts that several whole suits share (suit.h includes it; garment.h): mantles, a belt, skirts, bracers, linen sleeves,
   bosses, the cuffs of boots. */
static Spot ringed(const Ring *r, int n, float th, float t) {     /* between the rings of a table, as body_at */
    int i = (int)t;
    i = i > n - 2 ? n - 2 : i;
    const float q = t - (float)i, c0 = cosf(th), s0 = sinf(th), k = q * q * (3 - 2 * q);
    const float *a = (const float *)&r[i], *b = (const float *)&r[i + 1];
#define F(f, w) (a[f] + (b[f] - a[f]) * (w))
    const float x = F(0, q), z = c0 > 0 ? F(1, q) : F(2, q), y = F(3, k) * s0 * s0 + (c0 > 0 ? F(4, k) : F(5, k)) * c0 * c0;
#undef F
    return (Spot){{spow(s0, .92f) * x, y, spow(c0, .92f) * z}, 0, 0};
}
static float s_cape_v[2], s_skirt_v[2];
/* ---- the mantle over his shoulders */
static const Ring k_mantle[5] = {
    {.98f, 1.26f, .96f, 5.08f, 4.62f, 5.06f}, {1.62f, 1.62f, 1.36f, 5.06f, 4.28f, 4.74f}, {2.34f, 1.86f, 1.62f, 4.92f, 3.78f, 4.20f}, {2.82f, 1.95f, 1.76f, 4.42f, 3.24f, 3.62f}, {2.98f, 1.97f, 1.84f, 3.86f, 2.74f, 3.05f}};
static Spot mantle_at(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = b * 4;
    Spot s = ringed(k_mantle, 5, th, t);
    const float f = (.02f + .07f * b) * sinf(9 * th + 1.2f * b) + .03f * b * sinf(17 * th);
    s.p.x += sinf(th) * f, s.p.z += cosf(th) * f;
    s.p.y += b * b * .10f * cosf(9 * th + 1.2f);
    s.u = a, s.v = s_cape_v[0] + (s_cape_v[1] - s_cape_v[0]) * (.62f + .37f * b);
    return s;
}
static Spot mantle_inside(float a, float b) { Spot s = mantle_at(a, 1 - .30f * b); s.p.x *= .97f, s.p.z *= .96f, s.p.y -= .02f; return s; }
static void mantle_hang(V3 p, float w[JOINTS]) {
    const float a = smooth(1.2f, 2.9f, fabsf(p.x)) * .85f;
    const int l = p.x > 0 ? SIDE : 0;
    w[J_CHEST] += 1 - a;
    w[J_BLADE + l] += a * .45f;
    w[J_SHOULDER_HALF + l] += a * .55f;
}
/* ---- the hood, down: a soft roll around his neck, that hangs behind */
static Spot hood_at(float a, float b) {
    const float th = 2 * PI * (a - .5f), g = 2 * PI * b, c = cosf(th), s = sinf(th), back = smooth(-.15f, -.95f, c);
    const float r = .20f + .26f * back + .030f * sinf(7 * th + 2 * g) , out = cosf(g) * r * (1 + .25f * back), up = sinf(g) * r * (sinf(g) < 0 ? 1 + 1.75f * back : .85f);
    const float x = 1.13f + .10f * back, z = c > 0 ? 1.34f : 1.22f;
    return (Spot){{s * (x + out), 5.10f * s * s + (c > 0 ? 4.66f : 4.98f) * c * c + up, c * (z + out)}, a, s_cape_v[0] + (s_cape_v[1] - s_cape_v[0]) * (.04f + .30f * b)};
}
static void chest_hang(V3 p, float w[JOINTS]) { (void)p; w[J_CHEST] = 1; }
/* ---- the cape: from under the mantle to his calves, parted at its foot */
static Spot cape_at(float a, float b) {
    const float s = a * 2 - 1, A = 1.28f, t = s * A, open = smooth(0, 1, b);
    const float w = 1.98f + 1.05f * open, d = 1.46f + 1.05f * smooth(0, .55f, b) + .45f * b * b, f = (.03f + .17f * b) * sinf(s * 12 + .5f) + .06f * b * sinf(s * 23 + 2);
    const float part = expf(-s * s / (.010f + .012f * b)), hem = powf(b, 5) * (.95f * part + .28f * cosf(s * 14));
    return (Spot){{sinf(t) / sinf(A) * w * (1 + .02f * f), 4.45f - 11.7f * b + hem + .35f * s * s * (1 - b), -cosf(t * .94f) * d - f}, a, s_cape_v[0] + (s_cape_v[1] - s_cape_v[0]) * (.01f + .98f * b)};
}
static Spot cape_inside(float a, float b) { Spot s = cape_at(a, b); s.p.z += .05f; s.u = s.v = 0; return s; }
static void cape_hang(V3 p, float w[JOINTS]) {
    const float ch = smooth(1.2f, 3.2f, p.y), up = smooth(-1.4f, 1.4f, p.y), leg = .42f * smooth(-.6f, -4.5f, p.y), left = smooth(-1.1f, 1.1f, p.x);
    w[J_CHEST] += ch;
    w[J_SPINE] += (1 - ch) * up;
    w[J_HIPS] += (1 - ch) * (1 - up) * (1 - leg);
    w[J_THIGH_HALF] += (1 - ch) * (1 - up) * leg * (1 - left);
    w[J_THIGH_HALF + SIDE] += (1 - ch) * (1 - up) * leg * left;
}
/* ---- the jerkin's belt and skirt */
static Spot girdle(float a, float b) {
    const float th = 2 * PI * (a - .5f), t = 1.30f + .95f * b, e = .165f + .035f * sinf(PI * b) + .05f * sinf(th) * sinf(th);
    return (Spot){add(body_at(th, t), mul(body_out(th, t), e)), 0, 0};
}
static const Ring k_skirt[4] = {{1.92f, 1.50f, 1.60f, -.45f, -.45f, -.45f}, {2.20f, 1.64f, 1.76f, -1.30f, -1.35f, -1.35f}, {2.42f, 1.82f, 1.94f, -2.25f, -2.25f, -2.35f}, {2.56f, 1.92f, 2.06f, -3.15f, -3.05f, -3.35f}};
static Spot skirt_at(float a, float b) {
    const float th = 2 * PI * (a - .5f);
    Spot s = ringed(k_skirt, 4, th, b * 3);
    const float f = .10f * b * sinf(8 * th + .4f) + .03f * b * sinf(19 * th);
    s.p.x += sinf(th) * f, s.p.z += cosf(th) * f;
    s.u = a, s.v = s_skirt_v[0] + (s_skirt_v[1] - s_skirt_v[0]) * b;
    return s;
}
static Spot skirt_inside(float a, float b) { Spot s = skirt_at(a, 1 - .5f * b); s.p.x *= .965f, s.p.z *= .96f; s.u = s.v = 0; return s; }
static void skirt_hang(V3 p, float w[JOINTS]) {
    const float k = .92f * smooth(-.5f, -2.6f, p.y), left = smooth(-1.0f, 1.0f, p.x);
    w[J_HIPS] += 1 - k;
    w[J_THIGH_HALF] += k * (1 - left);
    w[J_THIGH_HALF + SIDE] += k * left;
}
/* ---- small things: a boss of n sides on a surface */
static void boss(V3 o, V3 n, V3 up, float r, float high, int sides, int color, int rim, Hang hang) {
    const V3 x = cross(up, n);
    for (int k = 0; k < 2; k++) {
        Strip *s = strip_new(k ? rim : color, 2 * (sides + 1));
        for (int i = 0; i < s->nv; i++) {
            const float g = 2 * PI * ((float)(i >> 1) + .5f) / (float)sides, w = k ? (i & 1 ? r : r * 1.18f) : (i & 1 ? 0 : r), h = k ? (i & 1 ? high : -.03f) : (i & 1 ? high * 1.25f : high);
            const V3 d = add(mul(x, cosf(g)), mul(up, sinf(g)));
            s->p[i] = add(o, add(mul(d, w), mul(n, h)));
            s->n[i] = k ? unit(add(d, mul(n, .5f))) : n;
            s->uv[i][0] = s->uv[i][1] = 0;
        }
        wind(s);
        sew(s, hang);
    }
}
static Spot boot_cuff(float a, float b) {
    const float th = 2 * PI * a, r = .78f + .17f * sinf(PI * (.15f + .70f * b)) - .04f * b, y = -7.90f - .60f * b + .10f * cosf(th);
    return (Spot){{s_way * (1.0f + sinf(th) * r), y, cosf(th) * r * 1.08f - .02f}, 0, 0};
}
static const Cuff k_linen[11] = {
    {1.90f, .86f, .78f, .88f}, {2.60f, .90f, .84f, .92f}, {3.20f, .84f, .86f, .92f}, {3.80f, .80f, .88f, .90f}, {4.30f, .76f, .88f, .86f}, {4.80f, .72f, .80f, .82f}, {5.30f, .64f, .70f, .74f}, {5.75f, .62f, .68f, .69f}, {6.10f, .60f, .64f, .64f}, {6.34f, .62f, .64f, .64f}, {6.62f, .60f, .60f, .61f}};
static const Cuff k_bracer[5] = {{4.72f, .80f, .88f, .90f}, {4.90f, .74f, .82f, .85f}, {5.40f, .72f, .78f, .80f}, {5.95f, .69f, .74f, .74f}, {6.24f, .72f, .75f, .75f}};
