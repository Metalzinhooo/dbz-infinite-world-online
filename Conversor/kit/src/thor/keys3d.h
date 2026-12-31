/* The chests' keys, each modelled for its collection and drawn here, by the processor: triangles, in the fighters' own manner
   (light in three steps and a dark line about them). (only ui.c includes it; of the UI it takes dot() and mix() alone) */
typedef struct { float x, y, z; } K3;
typedef struct { K3 p[3], n[3]; uint32_t c; int shine; } KTri;   /* shine: 0 dull, 1 metal, 2 gives light */
enum { KEYS_ = 11, KMOST = 9000, KBIG = 840 };
static KTri *s_ktri[KEYS_], *s_kto;
static int s_kn[KEYS_], s_kat;
static K3 k3(float x, float y, float z) { return (K3){x, y, z}; }
static K3 kadd(K3 a, K3 b) { return k3(a.x + b.x, a.y + b.y, a.z + b.z); }
static K3 kmul(K3 a, float s) { return k3(a.x * s, a.y * s, a.z * s); }
static K3 ksub(K3 a, K3 b) { return kadd(a, kmul(b, -1)); }
static float kdot(K3 a, K3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static K3 kcross(K3 a, K3 b) { return k3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static K3 kunit(K3 a) { const float l = sqrtf(kdot(a, a)); return l > 1e-6f ? kmul(a, 1 / l) : k3(0, 0, 1); }
#define KPI 3.14159265f
static void ktri(K3 a, K3 b, K3 c, K3 na, K3 nb, K3 nc, uint32_t col, int shine) {
    if (s_kat < KMOST) s_kto[s_kat++] = (KTri){{a, b, c}, {na, nb, nc}, col, shine};
}
/* o: what the face looks away from */
static void kflat(K3 a, K3 b, K3 c, K3 o, uint32_t col, int shine) {
    K3 n = kunit(kcross(ksub(b, a), ksub(c, a)));
    if (kdot(n, ksub(a, o)) < 0) n = kmul(n, -1);
    ktri(a, b, c, n, n, n, col, shine);
}
static void ktube(const K3 *c, const float *r, int n, int sides, uint32_t col, int shine, int closed) {
    K3 was[24], wn[24], first[24], fn[24];
    for (int i = 0; i < n; i++) {
        const K3 t = kunit(ksub(c[i + 1 < n ? i + 1 : closed ? 1 : i], c[i ? i - 1 : closed ? n - 2 : 0])), ref = fabsf(t.z) < .9f ? k3(0, 0, 1) : k3(1, 0, 0), a = kunit(kcross(ref, t)), b = kcross(t, a);
        for (int j = 0; j < sides; j++) {
            const float g = 2 * KPI * ((float)j + .5f) / (float)sides;
            const K3 o = kadd(kmul(a, cosf(g)), kmul(b, sinf(g))), p = kadd(c[i], kmul(o, r[i]));
            if (!i) was[j] = first[j] = p, wn[j] = fn[j] = o;
            else first[j] = p, fn[j] = o;
        }
        if (i) for (int j = 0; j < sides; j++) {
            const int k = (j + 1) % sides;
            if (sides <= 4) kflat(was[j], was[k], first[j], c[i], col, shine), kflat(was[k], first[k], first[j], c[i], col, shine);
            else ktri(was[j], was[k], first[j], wn[j], wn[k], fn[j], col, shine), ktri(was[k], first[k], first[j], wn[k], fn[k], fn[j], col, shine);
        }
        if (!closed && (!i || i == n - 1)) for (int j = 1; j + 1 < sides; j++) kflat(first[0], first[j], first[j + 1], ksub(c[i], kmul(t, i ? .1f : -.1f)), col, shine);
        memcpy(was, first, sizeof was), memcpy(wn, fn, sizeof wn);
    }
}
static void krod(K3 a, K3 b, float ra, float rb, int sides, uint32_t col, int shine) { ktube((K3[]){a, b}, (float[]){ra, rb}, 2, sides, col, shine, 0); }
/* a ring about o: a, b its two half axes */
static void kring(K3 o, K3 a, K3 b, float r, int sides, int seg, uint32_t col, int shine) {
    K3 c[49];
    float w[49];
    for (int i = 0; i <= seg; i++) { const float g = 2 * KPI * (float)i / (float)seg; c[i] = kadd(o, kadd(kmul(a, cosf(g)), kmul(b, sinf(g)))), w[i] = r; }
    ktube(c, w, seg + 1, sides, col, shine, 1);
}
static void kball(K3 o, float rx, float ry, float rz, uint32_t col, int shine) {
    enum { A = 16, B = 9 };
    for (int j = 0; j < B; j++) for (int i = 0; i < A; i++) {
        K3 p[4], n[4];
        for (int q = 0; q < 4; q++) {
            const float u = 2 * KPI * (float)(i + (q & 1)) / A, v = KPI * (float)(j + (q >> 1)) / B;
            const K3 d = k3(sinf(v) * cosf(u), cosf(v), sinf(v) * sinf(u));
            p[q] = kadd(o, k3(d.x * rx, d.y * ry, d.z * rz)), n[q] = kunit(k3(d.x / rx, d.y / ry, d.z / rz));
        }
        ktri(p[0], p[1], p[2], n[0], n[1], n[2], col, shine), ktri(p[1], p[3], p[2], n[1], n[3], n[2], col, shine);
    }
}
/* a cut stone: from o, up along d and down against it */
static void kgem(K3 o, K3 d, float up, float down, float r, int sides, uint32_t col, int shine) {
    d = kunit(d);
    const K3 a = kunit(kcross(fabsf(d.z) < .9f ? k3(0, 0, 1) : k3(1, 0, 0), d)), b = kcross(d, a), t = kadd(o, kmul(d, up)), u = kadd(o, kmul(d, -down));
    for (int i = 0; i < sides; i++) {
        const float g = 2 * KPI * (float)i / (float)sides, h = 2 * KPI * (float)(i + 1) / (float)sides;
        const K3 p = kadd(o, kadd(kmul(a, cosf(g) * r), kmul(b, sinf(g) * r))), q = kadd(o, kadd(kmul(a, cosf(h) * r), kmul(b, sinf(h) * r)));
        kflat(p, q, t, o, col, shine), kflat(p, q, u, o, i & 1 ? mix(col, 0xFF000000u, 40) : col, shine);
    }
}
static void kbox(K3 o, float x, float y, float z, uint32_t col, int shine) {
    for (int f = 0; f < 6; f++) {
        const float s = f & 1 ? 1.f : -1.f;
        const K3 n = f < 2 ? k3(s * x, 0, 0) : f < 4 ? k3(0, s * y, 0) : k3(0, 0, s * z), u = f < 2 ? k3(0, y, 0) : k3(x, 0, 0), v = f < 4 ? k3(0, 0, z) : k3(0, y, 0), c = kadd(o, n);
        const K3 p[4] = {kadd(c, kadd(u, v)), kadd(c, ksub(u, v)), kadd(c, ksub(v, u)), ksub(c, kadd(u, v))};
        kflat(p[0], p[1], p[2], o, col, shine), kflat(p[1], p[3], p[2], o, col, shine);
    }
}
/* an outline in x and y (seen whole from its middle), thick, its edges cut */
static void kcut(const float (*q)[2], int n, float cx, float cy, float z, float size, float turn, float thick, float bevel, uint32_t col, int shine) {
    const K3 o = k3(cx, cy, z);
    for (int i = 0; i < n; i++) {
        K3 r[2];
        for (int e = 0; e < 2; e++) { const float *p = q[(i + e) % n], c = cosf(turn), s = sinf(turn); r[e] = k3((p[0] * c - p[1] * s) * size, (p[0] * s + p[1] * c) * size, 0); }
        for (int s = -1; s <= 1; s += 2) {
            const float t = thick * (float)s;
            const K3 a = kadd(o, kadd(kmul(r[0], 1 - bevel), k3(0, 0, t))), b = kadd(o, kadd(kmul(r[1], 1 - bevel), k3(0, 0, t))), A = kadd(o, kadd(r[0], k3(0, 0, t * .35f))), B = kadd(o, kadd(r[1], k3(0, 0, t * .35f)));
            kflat(kadd(o, k3(0, 0, t)), a, b, o, col, shine), kflat(a, b, A, o, col, shine), kflat(b, B, A, o, col, shine);
        }
        const K3 a = kadd(o, kadd(r[0], k3(0, 0, thick * .35f))), b = kadd(o, kadd(r[1], k3(0, 0, thick * .35f))), A = kadd(a, k3(0, 0, -thick * .7f)), B = kadd(b, k3(0, 0, -thick * .7f));
        kflat(a, b, A, o, col, shine), kflat(b, B, A, o, col, shine);
    }
}
static void kstar(int points, float in, float cx, float cy, float z, float size, float turn, float thick, uint32_t col, int shine) {
    float q[24][2];
    for (int i = 0; i < 2 * points; i++) { const float g = KPI * (float)i / (float)points + KPI / 2, r = i & 1 ? in : 1; q[i][0] = cosf(g) * r, q[i][1] = sinf(g) * r; }
    kcut(q, 2 * points, cx, cy, z, size, turn, thick, .22f, col, shine);
}
/* a tongue of fire, a leaf: from its foot at x, y; bend: how far its tip leans */
static void ktongue(float x, float y, float z, float len, float wide, float turn, float bend, float thick, uint32_t col, int shine) {
    float q[14][2];
    for (int i = 0; i < 14; i++) {
        const int side = i < 7, k = side ? i : 13 - i;
        const float t = (float)k / 6.5f, w = wide * sinf(KPI * powf(.02f + t * .97f, .62f)) * .5f;
        q[i][0] = (side ? w : -w) + bend * t * t, q[i][1] = len * (t - .45f);
    }
    kcut(q, 14, x - sinf(turn) * len * .45f, y + cosf(turn) * len * .45f, z, 1, turn, thick, .25f, col, shine);
}
static void kshaft(uint32_t col, uint32_t rim, float r, int sides) {
    krod(k3(0, .42f, 0), k3(0, -1.80f, 0), r, r * .92f, sides, col, 1);
    for (int i = 0; i < 3; i++) { const float y = i == 0 ? .36f : i == 1 ? .20f : -.98f; krod(k3(0, y + .05f, 0), k3(0, y - .05f, 0), r * 1.75f, r * 1.75f, sides < 6 ? sides : 12, rim, 1); }
}
#define KC(h) RGB((h) >> 16 & 255, (h) >> 8 & 255, (h) & 255)
static void key_make(int theme) {
    const uint32_t gold = KC(0xf8c038), ivory = KC(0xf4ecd8), steel = KC(0xc8d4e8);
    switch (theme) {
    case 0: {                                               /* a sun, its worlds and their ways */
        const uint32_t night = KC(0x3446b8), light = KC(0x7ce8ff);
        kring(k3(0, 1.12f, 0), k3(.80f, 0, 0), k3(0, .80f, 0), .10f, 8, 32, gold, 1);
        kring(k3(0, 1.12f, 0), k3(1.02f, .20f, 0), k3(-.06f, .26f, .92f), .045f, 6, 36, light, 2);
        kstar(4, .34f, 0, 1.12f, 0, .56f, 0, .20f, KC(0xffe89c), 2), kstar(4, .30f, 0, 1.12f, 0, .34f, KPI / 4, .15f, KC(0xffa83c), 2);
        kball(k3(1.0f, 1.32f, .10f), .17f, .17f, .17f, KC(0xc060ff), 1), kball(k3(-.92f, .90f, .30f), .12f, .12f, .12f, KC(0xff7a4c), 1), kball(k3(0, 2.02f, 0), .13f, .13f, .13f, light, 2);
        kshaft(night, gold, .115f, 10);
        for (int i = 0; i < 3; i++) kstar(4, .35f, 0, -.02f - .30f * (float)i, .10f, .10f, 0, .05f, KC(0xffe89c), 2);
        { float q[16][2]; for (int i = 0; i < 16; i++) { const float g = i < 9 ? -KPI * .72f + KPI * 1.44f * (float)i / 8 : KPI * .60f - KPI * 1.2f * (float)(i - 8) / 8; q[i][0] = (i < 9 ? cosf(g) : cosf(g) * .72f - .30f) + .1f, q[i][1] = i < 9 ? sinf(g) : sinf(g) * .76f; }
          (void)q; kring(k3(.40f, -1.20f, 0), k3(.24f, 0, 0), k3(0, .24f, 0), .07f, 8, 20, gold, 1); }
        krod(k3(.05f, -1.20f, 0), k3(.22f, -1.20f, 0), .07f, .07f, 8, gold, 1), krod(k3(.05f, -1.62f, 0), k3(.30f, -1.62f, 0), .07f, .07f, 8, gold, 1), kstar(5, .45f, .46f, -1.62f, 0, .24f, 0, .10f, gold, 1);
        kball(k3(0, -1.88f, 0), .17f, .17f, .17f, light, 2);
        break;
    }
    case 1: {                                               /* a horned skull over a twist of iron, in flames */
        const uint32_t bone = KC(0xeadfc8), iron = KC(0x4a2630), fire = KC(0xff5a1c), hot_ = KC(0xffc83c);
        kball(k3(0, 1.16f, 0), .50f, .52f, .46f, bone, 0), kbox(k3(0, .72f, .10f), .26f, .17f, .26f, bone, 0);
        for (int d = -1; d <= 1; d += 2) {
            const float s = (float)d;
            K3 c[9]; float r[9];
            for (int i = 0; i < 9; i++) { const float t = (float)i / 8; c[i] = k3(s * (.36f + .72f * sinf(t * 2.0f)), 1.38f + .70f * t * t + .10f * t, -.05f), r[i] = .19f * (1 - t) + .015f; }
            ktube(c, r, 9, 9, iron, 1, 0);
            for (int i = 1; i < 5; i++) krod(c[i], kadd(c[i], kmul(ksub(c[i + 1], c[i]), .35f)), r[i] * 1.22f, r[i] * 1.18f, 9, KC(0x7c1c28), 1);
            kball(k3(s * .20f, 1.16f, .37f), .145f, .13f, .13f, KC(0x240c10), 0), kball(k3(s * .20f, 1.15f, .46f), .075f, .075f, .06f, fire, 2);
            ktongue(s * .46f, .84f, -.12f, .95f, .36f, -s * .95f, s * -.16f, .10f, fire, 2), ktongue(s * .46f, .84f, -.02f, .60f, .22f, -s * .95f, s * -.10f, .10f, hot_, 2);
        }
        for (int i = 0; i < 4; i++) kbox(k3(-.18f + .12f * (float)i, .74f, .35f), .035f, .09f, .03f, KC(0x3a2024), 0);
        for (int h = 0; h < 2; h++) { K3 c[25]; float r[25]; for (int i = 0; i < 25; i++) { const float t = (float)i / 24, g = t * 15 + KPI * (float)h; c[i] = k3(cosf(g) * .085f, .56f - 2.36f * t, sinf(g) * .085f), r[i] = .088f; } ktube(c, r, 25, 8, h ? iron : KC(0x8c1c28), 1, 0); }
        krod(k3(0, .52f, 0), k3(0, .40f, 0), .24f, .24f, 12, gold, 1);
        for (int i = 0; i < 3; i++) { const float y = -1.10f - .28f * (float)i, l = i == 1 ? .40f : .56f; ktube((K3[]){k3(.05f, y, 0), k3(.05f + l * .55f, y - .02f, 0), k3(.05f + l * .9f, y + .10f, 0), k3(.05f + l, y + .24f, 0)}, (float[]){.105f, .095f, .06f, .01f}, 4, 8, bone, 0, 0); }
        ktongue(0, -1.72f, 0, .50f, .30f, KPI, .05f, .10f, fire, 2);
        break;
    }
    case 2: {                                               /* a winged scarab that holds up the sun */
        const uint32_t blue = KC(0x1c5cb0), sea = KC(0x24c4b4);
        for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 5; i++) {
            const float a = 1.05f + .20f * (float)i, l = 1.16f - .11f * (float)i;
            ktongue((float)d * .22f, 1.00f - .05f * (float)i, -.03f * (float)i, l, .25f, -(float)d * a, 0, .075f, i & 1 ? gold : i ? sea : blue, i & 1);
        }
        kball(k3(0, .92f, .06f), .34f, .44f, .26f, blue, 1), krod(k3(0, 1.10f, .30f), k3(0, .56f, .26f), .03f, .03f, 6, gold, 1), kball(k3(0, 1.30f, .10f), .22f, .16f, .18f, gold, 1);
        for (int d = -1; d <= 1; d += 2) ktube((K3[]){k3((float)d * .12f, 1.34f, .06f), k3((float)d * .36f, 1.52f, .06f), k3((float)d * .34f, 1.78f, .06f)}, (float[]){.055f, .05f, .03f}, 3, 6, gold, 1, 0);
        kball(k3(0, 1.80f, .04f), .27f, .27f, .27f, KC(0xff7a2c), 2), kring(k3(0, 1.80f, .04f), k3(.31f, 0, 0), k3(0, .31f, 0), .05f, 6, 24, gold, 1);
        kshaft(gold, blue, .12f, 8);
        for (int i = 0; i < 4; i++) krod(k3(0, .02f - .22f * (float)i, 0), k3(0, -.06f - .22f * (float)i, 0), .135f, .135f, 8, i & 1 ? sea : blue, 1);
        for (int i = 0; i < 3; i++) kbox(k3(.24f + .02f * (float)i, -1.18f - .17f * (float)i, 0), .16f + .09f * (float)i, .085f, .09f, i == 1 ? blue : gold, 1);
        kgem(k3(0, -1.86f, 0), k3(0, -1, 0), .30f, .10f, .15f, 4, gold, 1);
        break;
    }
    case 3: {                                               /* a card of the city: a lit hexagon, a chip, blocks of data */
        const uint32_t dark = KC(0x1c2036), cyan = KC(0x1ef0ff), pink = KC(0xff3c9c);
        float q[6][2]; K3 c[7], c2[7]; float r[7], r2[7];
        for (int i = 0; i < 6; i++) q[i][0] = cosf(KPI / 3 * (float)i + KPI / 6), q[i][1] = sinf(KPI / 3 * (float)i + KPI / 6);
        kcut(q, 6, 0, 1.14f, 0, .84f, 0, .15f, .16f, dark, 1);
        for (int i = 0; i < 7; i++) c[i] = k3(q[i % 6][0] * .90f, 1.14f + q[i % 6][1] * .90f, 0), r[i] = .06f, c2[i] = k3(q[i % 6][0] * .56f, 1.14f + q[i % 6][1] * .56f, .16f), r2[i] = .03f;
        ktube(c, r, 7, 6, cyan, 2, 1), ktube(c2, r2, 7, 4, pink, 2, 1);
        kbox(k3(0, 1.14f, .17f), .24f, .24f, .06f, KC(0x343c60), 1), kbox(k3(0, 1.14f, .24f), .13f, .13f, .03f, cyan, 2), kbox(k3(0, 1.14f, -.17f), .24f, .24f, .06f, cyan, 2);
        for (int i = 0; i < 4; i++) { const float g = KPI / 2 * (float)i; krod(k3(cosf(g) * .24f, 1.14f + sinf(g) * .24f, .17f), k3(cosf(g) * .50f, 1.14f + sinf(g) * .50f, .17f), .022f, .022f, 4, cyan, 2); }
        kbox(k3(0, -.70f, 0), .13f, 1.14f, .13f, dark, 1);
        for (int d = -1; d <= 1; d += 2) kbox(k3(0, -.70f, (float)d * .125f), .035f, 1.06f, .02f, cyan, 2), kbox(k3((float)d * .125f, -.70f, 0), .02f, 1.06f, .035f, pink, 2);
        kbox(k3(0, .32f, 0), .24f, .09f, .20f, KC(0x343c60), 1);
        kbox(k3(.33f, -1.10f, 0), .22f, .085f, .10f, dark, 1), kbox(k3(.27f, -1.36f, 0), .16f, .085f, .10f, dark, 1), kbox(k3(.37f, -1.64f, 0), .26f, .085f, .10f, dark, 1);
        kbox(k3(.55f, -1.10f, 0), .035f, .09f, .105f, cyan, 2), kbox(k3(.43f, -1.36f, 0), .035f, .09f, .105f, pink, 2), kbox(k3(.63f, -1.64f, 0), .035f, .09f, .105f, cyan, 2);
        kbox(k3(1.08f, 1.62f, .1f), .09f, .09f, .09f, cyan, 2), kbox(k3(-1.10f, .78f, .1f), .07f, .07f, .07f, pink, 2), kbox(k3(-.98f, 1.82f, 0), .055f, .055f, .055f, cyan, 2);
        break;
    }
    case 4: {                                               /* a root that lives: it closes about a flower */
        const uint32_t wood = KC(0x7a4e2a), green = KC(0x58b03c), young = KC(0xa4dc50);
        for (int d = -1; d <= 1; d += 2) {
            K3 c[13]; float r[13];
            for (int i = 0; i < 13; i++) { const float t = (float)i / 12, g = -KPI / 2 + (float)d * t * 3.5f; c[i] = k3(cosf(g) * .78f, 1.14f + sinf(g) * .80f, (float)d * .10f * sinf(t * KPI)), r[i] = .125f * (1 - .72f * t); }
            ktube(c, r, 13, 8, d < 0 ? KC(0x68401f) : wood, 0, 0);
            for (int i = 3; i < 12; i += 3) { const float g = -KPI / 2 + (float)d * (float)i / 12 * 3.5f; ktongue(c[i].x, c[i].y, c[i].z, .46f, .24f, g - KPI / 2 + (float)d * .5f, 0, .05f, i % 2 ? green : young, 0); }
        }
        for (int i = 0; i < 6; i++) ktongue(0, 1.14f, .02f, .48f, .27f, KPI / 3 * (float)i, 0, .07f, KC(0xff8a3c), 0);
        for (int i = 0; i < 6; i++) ktongue(0, 1.14f, .10f, .30f, .17f, KPI / 3 * (float)i + KPI / 6, 0, .06f, KC(0xffd04c), 0);
        kball(k3(0, 1.14f, .12f), .13f, .13f, .13f, KC(0xfff6a8), 2), kball(k3(0, 1.14f, -.06f), .13f, .13f, .13f, KC(0xfff6a8), 2);
        { K3 c[12]; float r[12]; for (int i = 0; i < 12; i++) { const float t = (float)i / 11; c[i] = k3(.055f * sinf(t * 9), .40f - 2.22f * t, .04f * cosf(t * 8)), r[i] = .15f - .035f * t; } ktube(c, r, 12, 8, wood, 0, 0); }
        { K3 c[31]; float r[31]; for (int i = 0; i < 31; i++) { const float t = (float)i / 30, g = t * 17; c[i] = k3(cosf(g) * .18f, .38f - 1.95f * t, sinf(g) * .18f), r[i] = .038f; } ktube(c, r, 31, 6, green, 0, 0);
          for (int i = 4; i < 28; i += 6) ktongue(c[i].x, c[i].y, c[i].z, .24f, .14f, c[i].x > 0 ? -1.2f : 1.2f, 0, .04f, young, 0); }
        ktube((K3[]){k3(.05f, -1.14f, 0), k3(.34f, -1.16f, 0), k3(.56f, -1.02f, 0)}, (float[]){.095f, .075f, .03f}, 3, 7, wood, 0, 0), ktube((K3[]){k3(.05f, -1.54f, 0), k3(.38f, -1.56f, 0), k3(.66f, -1.42f, 0)}, (float[]){.10f, .08f, .03f}, 3, 7, wood, 0, 0);
        ktongue(.34f, -1.16f, .02f, .34f, .18f, -2.2f, 0, .05f, green, 0), ktongue(.44f, -1.54f, .02f, .32f, .18f, -2.3f, 0, .05f, young, 0);
        break;
    }
    case 5: {                                               /* a flake of ice on a stick of candy */
        const uint32_t ice = KC(0xa8e4ff), deep = KC(0x58b4f4), red = KC(0xe02c3c), white = KC(0xfcfcff);
        for (int i = 0; i < 6; i++) {
            const float g = KPI / 3 * (float)i + KPI / 6;
            const K3 u = k3(cosf(g), sinf(g), 0), v = k3(-sinf(g), cosf(g), 0), o = k3(0, 1.16f, 0);
            krod(o, kadd(o, kmul(u, .80f)), .085f, .06f, 6, ice, 2), kgem(kadd(o, kmul(u, .86f)), u, .20f, .12f, .10f, 6, white, 2);
            for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 2; k++) { const K3 p = kadd(o, kmul(u, .40f + .24f * (float)k)); krod(p, kadd(p, kmul(kadd(kmul(u, .72f), kmul(v, (float)e)), .28f - .08f * (float)k)), .055f, .025f, 6, k ? white : deep, 2); }
        }
        kgem(k3(0, 1.16f, 0), k3(0, 0, 1), .24f, .24f, .25f, 6, deep, 2), kstar(5, .45f, 0, 1.16f, .22f, .17f, 0, .06f, gold, 1), kstar(5, .45f, 0, 1.16f, -.22f, .17f, 0, .06f, gold, 1);
        for (int i = 0; i < 12; i++) krod(k3(0, .34f - .182f * (float)i, 0), k3(0, .34f - .182f * (float)(i + 1), 0), .125f, .125f, 10, i & 1 ? red : white, 1);
        krod(k3(0, .42f, 0), k3(0, .28f, 0), .20f, .20f, 12, gold, 1), kball(k3(0, -1.88f, 0), .17f, .17f, .17f, gold, 1);
        for (int d = -1; d <= 1; d += 2) ktongue((float)d * .04f, .10f, .10f, .46f, .30f, -(float)d * 1.25f, 0, .10f, KC(0x1f8a44), 0), ktongue((float)d * .03f, .06f, .10f, .42f, .16f, -(float)d * 2.5f, 0, .05f, KC(0x176a36), 0);
        for (int i = 0; i < 3; i++) kball(k3(-.09f + .09f * (float)i, i == 1 ? .17f : .06f, .20f), .075f, .075f, .075f, red, 1);
        for (int i = 0; i < 3; i++) kgem(k3(.12f, -1.12f - .25f * (float)i, 0), k3(1, 0, 0), i == 1 ? .30f : .48f, .10f, .105f, 6, i == 1 ? deep : ice, 2);
        break;
    }
    case 6: {                                               /* the ball of four stars, in a capsule's steel */
        const uint32_t ball_ = KC(0xff9a1c), red = KC(0xd82a1c), blue = KC(0x2c62d0);
        kball(k3(0, 1.14f, 0), .54f, .54f, .54f, ball_, 1);
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) { const float g = KPI / 2 * (float)i + KPI / 4; kstar(5, .45f, cosf(g) * .21f, 1.14f + sinf(g) * .21f, (float)s * .44f, .14f, 0, .06f, red, 0); }
        kring(k3(0, 1.14f, 0), k3(.76f, 0, 0), k3(0, .76f, 0), .11f, 10, 32, steel, 1);
        for (int i = 0; i < 4; i++) { const float g = KPI / 2 * (float)i + KPI / 4; krod(k3(cosf(g) * .50f, 1.14f + sinf(g) * .50f, 0), k3(cosf(g) * .72f, 1.14f + sinf(g) * .72f, 0), .07f, .07f, 6, steel, 1), kball(k3(cosf(g) * .78f, 1.14f + sinf(g) * .78f, 0), .145f, .145f, .145f, blue, 1); }
        krod(k3(0, .40f, 0), k3(0, -.55f, 0), .16f, .16f, 14, ivory, 1), krod(k3(0, -.55f, 0), k3(0, -1.72f, 0), .16f, .16f, 14, blue, 1), kball(k3(0, -1.72f, 0), .16f, .20f, .16f, blue, 1);
        krod(k3(0, -.49f, 0), k3(0, -.61f, 0), .20f, .20f, 14, steel, 1), krod(k3(0, .38f, 0), k3(0, .26f, 0), .22f, .22f, 14, steel, 1), kball(k3(0, -.18f, .15f), .065f, .065f, .05f, red, 2);
        kbox(k3(.32f, -1.14f, 0), .20f, .08f, .08f, steel, 1), kbox(k3(.26f, -1.36f, 0), .14f, .08f, .08f, steel, 1), kbox(k3(.36f, -1.58f, 0), .24f, .08f, .08f, steel, 1);
        break;
    }
    case 7: {                                               /* an aura shut in a key */
        static const float w[9][4] = {{0, 1.40f, .56f, 0}, {.26f, 1.10f, .46f, -.42f}, {-.26f, 1.10f, .46f, .42f}, {.40f, .84f, .38f, -.92f}, {-.40f, .84f, .38f, .92f}, {.36f, .60f, .30f, -1.5f}, {-.36f, .60f, .30f, 1.5f}, {.15f, 1.20f, .36f, -.20f}, {-.15f, 1.20f, .36f, .20f}};
        const uint32_t out = KC(0xffb41c), in = KC(0xfff08c), hot_ = KC(0xff6a14);
        for (int i = 0; i < 9; i++) ktongue(w[i][0], .74f, i < 7 ? -.10f + .02f * (float)i : -.02f, w[i][1], w[i][2], w[i][3], i ? (w[i][0] > 0 ? -.12f : .12f) : .10f, .09f, i < 7 && i ? (i < 3 ? out : hot_) : i ? KC(0xffd840) : out, 2);
        ktongue(0, .76f, .10f, .86f, .34f, 0, .06f, .10f, in, 2), kball(k3(0, .92f, .16f), .25f, .25f, .22f, KC(0xffffff), 2), kring(k3(0, .92f, .10f), k3(.36f, 0, 0), k3(0, .36f, 0), .06f, 8, 26, gold, 1);
        kshaft(gold, hot_, .12f, 12);
        { K3 c[31]; float r[31]; for (int i = 0; i < 31; i++) { const float t = (float)i / 30, g = t * 14; c[i] = k3(cosf(g) * .17f, .10f - 1.0f * t, sinf(g) * .17f), r[i] = .045f * sinf(KPI * (.08f + .84f * t)); } ktube(c, r, 31, 6, in, 2, 0); }
        ktongue(.06f, -1.16f, 0, .56f, .26f, -KPI / 2 - .1f, .10f, .09f, out, 2), ktongue(.06f, -1.40f, 0, .42f, .22f, -KPI / 2, .08f, .09f, hot_, 2), ktongue(.06f, -1.66f, 0, .62f, .28f, -KPI / 2 + .1f, .10f, .09f, out, 2);
        kball(k3(0, -1.86f, 0), .16f, .16f, .16f, gold, 1);
        break;
    }
    case 9: {                                               /* Shenlong about the ball of four stars */
        const uint32_t green = KC(0x35b04c), deep = KC(0x1f7f38), belly = KC(0xe6dc7c), ball = KC(0xff9a18), red = KC(0xd6202c);
        kball(k3(0, 1.16f, 0), .42f, .42f, .42f, ball, 2);
        for (int d = -1; d <= 1; d += 2) for (int i = 0; i < 4; i++) { const float g = KPI / 2 * (float)i + .5f; kstar(5, .45f, cosf(g) * .17f, 1.16f + sinf(g) * .17f, (float)d * .385f, .115f, .2f, .06f, red, 0); }
        {   /* his body: from the tail, once about it */
            K3 c[37]; float r[37];
            for (int i = 0; i < 37; i++) { const float t = (float)i / 36, g = -KPI * .40f - t * KPI * 1.86f, w = .74f + .045f * sinf(t * 30); c[i] = k3(cosf(g) * w, 1.16f + sinf(g) * w, .10f * sinf(t * 19)), r[i] = .035f + .095f * fminf(1, t * 1.8f); }
            ktube(c, r, 37, 10, green, 0, 0);
            for (int i = 4; i < 35; i += 3) { const K3 o = ksub(c[i], k3(0, 1.16f, 0)); const float l = hypotf(o.x, o.y); ktongue(c[i].x + o.x / l * r[i] * .7f, c[i].y + o.y / l * r[i] * .7f, c[i].z, .20f, .13f, atan2f(o.y, o.x) - KPI / 2, .02f, .05f, i & 1 ? gold : KC(0xffe07a), 0); }
            const K3 h = kadd(c[36], k3(.03f, .06f, .04f));
            kball(h, .22f, .18f, .19f, green, 0), kball(kadd(h, k3(.22f, -.02f, .04f)), .16f, .10f, .12f, green, 0), kball(kadd(h, k3(.20f, -.11f, .03f)), .14f, .05f, .10f, belly, 0);
            for (int d = -1; d <= 1; d += 2) {
                const float z = (float)d;
                kball(kadd(h, k3(.09f, .08f, .13f * z)), .055f, .055f, .055f, KC(0xff3a2c), 2), kball(kadd(h, k3(.33f, .03f, .06f * z)), .045f, .045f, .045f, deep, 0);
                krod(kadd(h, k3(-.04f, .12f, .09f * z)), kadd(h, k3(-.16f, .34f, .16f * z)), .045f, .035f, 7, KC(0xfbeec2), 1), krod(kadd(h, k3(-.16f, .34f, .16f * z)), kadd(h, k3(-.34f, .46f, .18f * z)), .035f, .008f, 7, KC(0xfbeec2), 1);
                krod(kadd(h, k3(.32f, 0, .08f * z)), kadd(h, k3(.46f, .16f, .20f * z)), .018f, .014f, 5, gold, 1), krod(kadd(h, k3(.46f, .16f, .20f * z)), kadd(h, k3(.60f, .08f, .26f * z)), .014f, .006f, 5, gold, 1);
            }
        }
        kshaft(gold, KC(0xffe07a), .12f, 12);
        { K3 c[25]; float r[25]; for (int i = 0; i < 25; i++) { const float t = (float)i / 24, g = t * 13; c[i] = k3(cosf(g) * .14f, .12f - 1.0f * t, sinf(g) * .14f), r[i] = .055f * (1 - .75f * t); } ktube(c, r, 25, 6, green, 0, 0); }
        kbox(k3(.27f, -1.16f, 0), .18f, .09f, .10f, gold, 1), kbox(k3(.37f, -1.38f, 0), .28f, .09f, .10f, gold, 1), kbox(k3(.22f, -1.60f, 0), .13f, .09f, .10f, gold, 1), kball(k3(.60f, -1.38f, 0), .10f, .10f, .10f, ball, 2);
        kball(k3(0, -1.87f, 0), .17f, .17f, .17f, ball, 2);
        break;
    }
    case 10: {                                              /* the bolt of Zeus in a laurel wreath, on a column; its teeth are the Greek key */
        static const float q[7][2] = {{-.13f, -.52f}, {.27f, .09f}, {.05f, .05f}, {.30f, .52f}, {-.08f, .52f}, {-.30f, -.09f}, {-.07f, -.05f}};
        const uint32_t marble = KC(0xfbf6ea), sea = KC(0x1f56b4), pale = KC(0xffe48c), light = KC(0x9cecff);
        kcut(q, 7, 0, 1.16f, 0, 1.08f, 0, .13f, .05f, light, 2);
        for (int d = -1; d <= 1; d += 2) {
            K3 c[13]; float r[13];
            for (int i = 0; i < 13; i++) { const float g = -KPI / 2 + (float)d * (.06f + 2.72f * (float)i / 12); c[i] = k3(cosf(g) * .78f, 1.16f + sinf(g) * .78f, 0), r[i] = .060f - .032f * (float)i / 12; }
            ktube(c, r, 13, 7, gold, 1, 0);
            for (int i = 1; i < 12; i++) {                 /* (its leaves: out, in, to the front) */
                const float g = -KPI / 2 + (float)d * (.06f + 2.72f * (float)i / 12), way = (float)d > 0 ? g : g + KPI, l = .40f - .012f * (float)i;
                ktongue(c[i].x, c[i].y, .03f, l, .17f, way - (float)d * .62f, 0, .06f, i & 1 ? gold : pale, 1);
                if (i & 1) ktongue(c[i].x, c[i].y, .03f, l * .72f, .14f, way + (float)d * .50f, 0, .05f, pale, 1);
            }
        }
        kball(k3(0, .38f, .05f), .13f, .13f, .13f, sea, 1), kring(k3(0, .38f, .05f), k3(.15f, 0, 0), k3(0, .15f, 0), .035f, 6, 18, gold, 1);
        kbox(k3(0, .16f, 0), .30f, .055f, .26f, marble, 1), kbox(k3(0, .06f, 0), .22f, .055f, .19f, gold, 1);
        krod(k3(0, .02f, 0), k3(0, -1.72f, 0), .125f, .150f, 12, marble, 1);
        for (int i = 0; i < 8; i++) { const float g = KPI / 4 * ((float)i + .5f); krod(k3(cosf(g) * .118f, -.06f, sinf(g) * .118f), k3(cosf(g) * .132f, -.98f, sinf(g) * .132f), .020f, .020f, 4, KC(0xb9bfd6), 0); }
        krod(k3(0, -.02f, 0), k3(0, -.08f, 0), .165f, .165f, 12, sea, 1), krod(k3(0, -.98f, 0), k3(0, -1.05f, 0), .185f, .185f, 12, gold, 1);
        kbox(k3(.38f, -1.17f, 0), .32f, .062f, .10f, gold, 1), kbox(k3(.64f, -1.42f, 0), .062f, .30f, .10f, gold, 1), kbox(k3(.45f, -1.66f, 0), .24f, .062f, .10f, gold, 1), kbox(k3(.27f, -1.53f, 0), .062f, .17f, .10f, gold, 1), kbox(k3(.38f, -1.42f, 0), .13f, .055f, .10f, gold, 1);
        kbox(k3(0, -1.76f, 0), .20f, .05f, .20f, gold, 1), kbox(k3(0, -1.86f, 0), .26f, .055f, .26f, marble, 1);
        break;
    }
    default: {                                              /* stones of every ki, about a white one */
        static const uint32_t hue[6] = {0xff4c5c, 0xffa82c, 0x6ee04c, 0x30d8f0, 0x5a7cff, 0xd860ff};
        for (int i = 0; i < 6; i++) { const float g = KPI / 3 * (float)i + KPI / 6; kgem(k3(cosf(g) * .58f, 1.16f + sinf(g) * .58f, 0), k3(cosf(g), sinf(g), 0), .46f, .22f, .20f, 6, KC(hue[i]), 2); }
        kring(k3(0, 1.16f, 0), k3(.54f, 0, 0), k3(0, .54f, 0), .07f, 8, 30, steel, 1), kgem(k3(0, 1.16f, 0), k3(0, 1, 0), .44f, .44f, .27f, 8, KC(0xf4f0ff), 2);
        kring(k3(0, 1.16f, 0), k3(.40f, .1f, .30f), k3(-.1f, .40f, .22f), .025f, 5, 26, KC(0xe8d8ff), 2);
        kshaft(steel, KC(0x8c5cf0), .11f, 6);
        for (int i = 0; i < 4; i++) kgem(k3(0, -.02f - .24f * (float)i, .10f), k3(0, 1, 0), .09f, .09f, .06f, 4, KC(hue[(i + 3) % 6]), 2);
        for (int i = 0; i < 3; i++) krod(k3(.05f, -1.14f - .26f * (float)i, 0), k3(.26f, -1.14f - .26f * (float)i, 0), .065f, .065f, 6, steel, 1), kgem(k3(i == 1 ? .30f : .40f, -1.14f - .26f * (float)i, 0), k3(1, 0, 0), .22f, .14f, .12f, 6, KC(hue[i * 2]), 2);
        kgem(k3(0, -1.84f, 0), k3(0, -1, 0), .30f, .12f, .15f, 6, KC(0xd860ff), 2);
    }
    }
}
/* those that sway in their places are made once for each of a few turns, and kept (only the box round what there is of
   them): the shelf's and the gifts' small ones, the cards of a chest */
enum { KSMALL = 64, KCARD = 200, KKEPT = 640, KROOM = 24 << 20 };
typedef struct { uint32_t *px; short w, h, x, y, pw, ph; int8_t theme, turn; } KKept;
static KKept s_kkept[KKEPT];
static int s_kkept_n, s_kkept_at, s_kkept_all;            /* s_kkept_all: bytes in them */
static void kkeep(KKept q, const uint32_t *px) {          /* px: q.w x q.h, only a part of it with anything in it */
    int x0 = q.w, x1 = -1, y0 = q.h, y1 = -1;
    for (int j = 0; j < q.h; j++) for (int k = 0; k < q.w; k++) if (px[j * q.w + k]) { if (k < x0) x0 = k; if (k > x1) x1 = k; if (j < y0) y0 = j; y1 = j; }
    if (x1 < 0) return;
    q.x = (short)x0, q.y = (short)y0, q.pw = (short)(x1 - x0 + 1), q.ph = (short)(y1 - y0 + 1);
    const int size = q.pw * q.ph * 4;
    while (s_kkept_n && (s_kkept_n == KKEPT || s_kkept_all + size > KROOM)) {      /* (no room: the oldest goes) */
        KKept *o = &s_kkept[s_kkept_at %= s_kkept_n];
        s_kkept_all -= o->pw * o->ph * 4;
        free(o->px);
        *o = s_kkept[--s_kkept_n], s_kkept_at++;
    }
    if (!(q.px = malloc((size_t)size))) return;
    for (int j = 0; j < q.ph; j++) memcpy(q.px + j * q.pw, px + (y0 + j) * q.w + x0, (size_t)q.pw * 4);
    s_kkept_all += size, s_kkept[s_kkept_n++] = q;
}
/* one being made: its triangles as they are seen, then its dots, rows of them at a time */
typedef struct { float x[3], y[3], z[3]; K3 n[3]; uint32_t lit, mid, dark, hi; int x0, x1, y0, y1, kind; float area; } KSeen;
static struct { KSeen t[KMOST]; int n, W, H, w, h, e; float z[KBIG * KBIG]; uint32_t c[KBIG * KBIG]; uint32_t *out; } s_kv;
static void key_fill(int j0, int j1, const void *a_) {
    (void)a_;
    const int W = s_kv.W;
    const K3 sun = kunit(k3(-.42f, .66f, .62f)), half = kunit(k3(-.24f, .38f, .92f));
    for (int i = j0 * W; i < j1 * W; i++) s_kv.z[i] = -1e9f, s_kv.c[i] = 0;
    for (int i = 0; i < s_kv.n; i++) {
        const KSeen *t = &s_kv.t[i];
        if (t->y1 < j0 || t->y0 >= j1) continue;
        const float by = 1 / t->area, ax = (t->y[1] - t->y[2]) * by, bx = (t->y[2] - t->y[0]) * by;      /* (what a and b gain with each dot) */
        const float u0 = (float)t->x0 + .5f;
        for (int j = t->y0 < j0 ? j0 : t->y0, jn = t->y1 < j1 ? t->y1 : j1 - 1; j <= jn; j++) {
            const float v = (float)j + .5f;
            const float a0 = ((t->x[1] - u0) * (t->y[2] - v) - (t->x[2] - u0) * (t->y[1] - v)) * by, b0 = ((t->x[2] - u0) * (t->y[0] - v) - (t->x[0] - u0) * (t->y[2] - v)) * by;
            float *z = s_kv.z + j * W; uint32_t *c = s_kv.c + j * W;
            int in = 0;
            for (int k = t->x0; k <= t->x1; k++) {
                const float a = a0 + ax * (float)(k - t->x0), b = b0 + bx * (float)(k - t->x0), g = 1 - a - b;
                if (a < 0 || b < 0 || g < 0) { if (in) break; continue; }
                in = 1;
                const float d = t->z[0] * a + t->z[1] * b + t->z[2] * g;
                if (d <= z[k]) continue;
                K3 m = kunit(kadd(kmul(t->n[0], a), kadd(kmul(t->n[1], b), kmul(t->n[2], g))));
                if (m.z < 0) m = kmul(m, -1);
                const float l = kdot(m, sun);
                uint32_t o = l > .52f ? t->lit : l > .14f ? t->mid : t->dark;
                if (t->kind == 2 && l > .62f) o = t->hi;
                if (t->kind == 1 && kdot(m, half) > .955f) o = mix(o, C_WHITE, 190);
                z[k] = d, c[k] = o;
            }
        }
    }
}
static void key_edge(int j0, int j1, const void *a_) {    /* its line round it, four dots to one */
    (void)a_;
    const int W = s_kv.W, H = s_kv.H, e = s_kv.e, w = s_kv.w, h = s_kv.h;
    const float *z = s_kv.z; const uint32_t *c = s_kv.c;
    const uint32_t ink = RGB(20, 12, 30);
    for (int j = j0 * 2; j + 1 < H && j < j1 * 2; j += 2) for (int k = 0; k + 1 < W; k += 2) {
        uint32_t s[3] = {0}, on = 0;
        for (int q = 0; q < 4; q++) {
            const int X = k + (q & 1), Y = j + (q >> 1), at = Y * W + X;
            int line = 0;
            for (int f = 0; f < 4 && !line; f++) {
                const int A = X + (f == 0 ? e : f == 1 ? -e : 0), B = Y + (f == 2 ? e : f == 3 ? -e : 0);
                if (A >= 0 && B >= 0 && A < W && B < H) line = z[at] > -1e8f ? z[at] - z[B * W + A] < -.16f : z[B * W + A] > -1e8f;
            }
            if (z[at] < -1e8f && !line) continue;
            const uint32_t o = line ? ink : c[at];
            for (int f = 0; f < 3; f++) s[f] += o >> 8 * f & 255;
            on++;
        }
        if (!on) continue;
        const int X = (w - W / 2) / 2 + k / 2, Y = (h - H / 2) / 2 + j / 2;
        if (X >= 0 && Y >= 0 && X < w && Y < h) s_kv.out[Y * w + X] = (RGB(s[0] / on, s[1] / on, s[2] / on) & 0xFFFFFFu) | (on * 255 / 4) << 24;
    }
}
/* the key in w x h dots from x, y, its middle in the middle; turn: about itself */
static void key_picture(int theme, int x, int y, int w, int h, float turn) {
    static uint32_t out[KBIG / 2 * KBIG / 2];
    if (theme < 0 || theme >= KEYS_ || w < 1 || h < 1 || w > KBIG / 2 || h > KBIG / 2) return;
    const float each = w <= KSMALL && h <= KSMALL ? .1f : .04f;
    const int keep = w <= KCARD && h <= KCARD && fabsf(turn) < 1, step = (int)floorf(turn / each + .5f);
    if (keep) {
        turn = (float)step * each;
        for (int i = 0; i < s_kkept_n; i++) {
            const KKept *q = &s_kkept[i];
            if (q->theme != theme || q->w != w || q->h != h || q->turn != step) continue;
            for (int j = 0; j < q->ph; j++) for (int k = 0; k < q->pw; k++) { const uint32_t o = q->px[j * q->pw + k]; if (o >> 24) dot(x + q->x + k, y + q->y + j, o | 0xFF000000u, o >> 24); }
            return;
        }
    }
    if (!s_ktri[theme]) {
        if (!(s_ktri[theme] = s_kto = malloc(sizeof(KTri) * KMOST))) return;
        s_kat = 0, key_make(theme), s_kn[theme] = s_kat;
    }
    const int W = w * 2, H = h * 2;
    const float big = fminf((float)H / 4.75f, (float)W / 3.6f), ct = cosf(turn), st = sinf(turn), cr = cosf(-.42f), sr = sinf(-.42f), cp = cosf(.20f), sp = sinf(.20f);
    s_kv.n = 0, s_kv.W = W, s_kv.H = H, s_kv.w = w, s_kv.h = h, s_kv.e = W > 500 ? 3 : W > 240 ? 2 : 1, s_kv.out = out;
    for (int i = 0; i < s_kn[theme]; i++) {
        const KTri *t = &s_ktri[theme][i];
        KSeen *o = &s_kv.t[s_kv.n];
        for (int q = 0; q < 6; q++) {
            K3 v = q < 3 ? t->p[q] : t->n[q - 3];
            if (q < 3) v.y -= .22f;
            v = k3(v.x * ct + v.z * st, v.y, v.z * ct - v.x * st);
            v = k3(v.x * cr - v.y * sr, v.x * sr + v.y * cr, v.z);
            v = k3(v.x, v.y * cp - v.z * sp, v.y * sp + v.z * cp);
            if (q < 3) { const float k = big * 9 / (9 - v.z); o->x[q] = (float)W / 2 + v.x * k, o->y[q] = (float)H / 2 - v.y * k, o->z[q] = v.z; } else o->n[q - 3] = v;
        }
        o->area = (o->x[1] - o->x[0]) * (o->y[2] - o->y[0]) - (o->x[2] - o->x[0]) * (o->y[1] - o->y[0]);
        if (fabsf(o->area) < 1e-3f) continue;
        o->x0 = (int)floorf(fminf(o->x[0], fminf(o->x[1], o->x[2]))), o->x1 = (int)ceilf(fmaxf(o->x[0], fmaxf(o->x[1], o->x[2])));
        o->y0 = (int)floorf(fminf(o->y[0], fminf(o->y[1], o->y[2]))), o->y1 = (int)ceilf(fmaxf(o->y[0], fmaxf(o->y[1], o->y[2])));
        if (o->x0 < 0) o->x0 = 0;
        if (o->y0 < 0) o->y0 = 0;
        if (o->x1 >= W) o->x1 = W - 1;
        if (o->y1 >= H) o->y1 = H - 1;
        o->kind = t->shine, o->lit = t->c, o->hi = mix(t->c, C_WHITE, 96);
        o->dark = mix(t->c, RGB(26, 14, 52), t->shine == 2 ? 60 : 128), o->mid = mix(t->c, RGB(26, 14, 52), t->shine == 2 ? 0 : 54);
        s_kv.n++;
    }
    memset(out, 0, (size_t)(w * h) * 4);
    sl_share(key_fill, NULL, H, W * H), sl_share(key_edge, NULL, h, W * H);
    for (int j = 0; j < h; j++) for (int k = 0; k < w; k++) { const uint32_t o = out[j * w + k]; if (o >> 24) dot(x + k, y + j, o | 0xFF000000u, o >> 24); }
    if (keep) { const KKept q = {.w = (short)w, .h = (short)h, .theme = (int8_t)theme, .turn = (int8_t)step}; kkeep(q, out); }
}
