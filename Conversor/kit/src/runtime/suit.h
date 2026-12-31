/* The astronaut's pieces (skins3d.c), made once: strips, each in the space of the bone it is fixed to. The suits:
   the astronaut's, of his body as it is, Kaioken and the first two Super Saiyans (the same pieces, other colours);
   the third's, the same man's for a long way from home: wings of solar cells, a bigger engine, for hair the fire of seven jets at the helmet's nape;
   the fourth's, armoured for another world: a plated body, two arms of steel off his back, boosters;
   and two of a demon's (SKIN_DEMON, not sold yet): of gold plates with a sun at his back, and a beast's with fangs and claws. */
#define SEG 20
#define PER (2 * (SEG + 1))
#define PI 3.14159265f
typedef struct { V3 p[PER], n[PER]; float uv[PER][2]; int nv, color, bone, glass, wave; } Strip;   /* glass: how much of it shows, of 128; 0 solid. wave: it streams (uv's v: how far along), each with its own number */
enum { SUIT_SPACE, SUIT_STATION, SUIT_TITAN, SUIT_SUN, SUIT_BEAST, SUIT_DRIVER, SUIT_POSTBOY, SUIT_RANGER, SUIT_MONK, SUIT_NOMAD, SUIT_COAT_GOKU, SUIT_COAT_VEGETA, SUIT_RANGER_SUPER, SUIT_NONE, SUIT_GROWN, SUIT_DEMONS = SUIT_GROWN + 6 * 7, SUIT_SUPREME = SUIT_DEMONS + 6 * DEMONS * PACKS, SUITS = SUIT_SUPREME + 6 * DEMONS * (PACKS + 1) };
/* (a strip sewn: its places are those of his rest, and it goes with several joints: garment.h) */
enum { SEWN = 1000, MAX_SEWN = 65536 };
enum { STRIPS = 4800, PACK_STRIPS = 8000 };             /* (a fighter's of a pack are made when first worn, in a place of their own) */
static Strip s_own[STRIPS], *s_strip = s_own, *s_packed[PACKS][DEMONS];
static int s_most = STRIPS;
static struct { const Strip *at; int n; } s_suit[SUITS];
static int s_who, s_nstrip, s_bone, s_glass, s_wave, s_seg = SEG, s_shell = SK_MAIN;      /* (the helmet's colour) */
static struct { float x, y, pow; } s_shape = {1, 1, 1};   /* a band's section: its half sizes, 1 an ellipse, under 1 nearer a box */
static float spow(float v, float e) { return v < 0 ? -powf(-v, e) : powf(v, e); }
static void wind(Strip *s) {
    float way = 0;   /* (the game's winding: the first triangle's cross product along the normal) */
    for (int k = 0; k + 2 < s->nv; k += 2)
        way += dot(cross(sub(s->p[k + 1], s->p[k]), sub(s->p[k + 2], s->p[k])), add(s->n[k], s->n[k + 1]));
    if (way < 0)
        for (int k = 0; k < s->nv; k += 2) {
            V3 t = s->p[k]; s->p[k] = s->p[k + 1]; s->p[k + 1] = t;
            t = s->n[k]; s->n[k] = s->n[k + 1]; s->n[k + 1] = t;
            for (int i = 0; i < 2; i++) { float f = s->uv[k][i]; s->uv[k][i] = s->uv[k + 1][i]; s->uv[k + 1][i] = f; }
        }
}
static Strip *strip_new(int color, int nv) {
    static Strip none;
    Strip *s = s_nstrip < s_most ? &s_strip[s_nstrip++] : &none;
    s->color = color;
    s->bone = s_bone;
    s->glass = s_glass;
    s->wave = s_wave;
    s->nv = nv;
    return s;
}
/* a band around axis ax through o, from a (along the axis, radius) to b, its normals na and nb (along, outwards) */
static void band(V3 o, V3 ax, const float a[2], const float b[2], const float na[2], const float nb[2], int color) {
    ax = unit(ax);
    V3 u = unit(cross(fabsf(ax.y) > .9f ? (V3){0, 0, 1} : (V3){0, 1, 0}, ax)), v = cross(ax, u);
    Strip *s = strip_new(color, 2 * (s_seg + 1));
    for (int k = 0; k <= s_seg; k++) {
        float q = (float)k / (float)s_seg, t = 2 * PI * ((float)k + .5f) / (float)s_seg, c = cosf(t), w = sinf(t), e = s_shape.pow;
        float px = spow(c, e) * s_shape.x, py = spow(w, e) * s_shape.y;
        V3 d = add(mul(u, px), mul(v, py));
        V3 m = unit(add(mul(u, spow(c, 2 - e) / s_shape.x), mul(v, spow(w, 2 - e) / s_shape.y)));
        s->p[2 * k] = add(o, add(mul(ax, a[0]), mul(d, a[1])));
        s->p[2 * k + 1] = add(o, add(mul(ax, b[0]), mul(d, b[1])));
        s->n[2 * k] = unit(add(mul(ax, na[0]), mul(m, na[1])));
        s->n[2 * k + 1] = unit(add(mul(ax, nb[0]), mul(m, nb[1])));
        for (int i = 0; i < 2; i++) {       /* (a lid's picture lies flat on it; a wall's goes around twice) */
            const float r = i ? b[1] : a[1], full = a[1] > b[1] ? a[1] : b[1];
            if (b[1] == 0 && full > 0) {
                s->uv[2 * k + i][0] = .5f + .5f * px / s_shape.x * r / full;
                s->uv[2 * k + i][1] = .5f - .5f * py / s_shape.y * r / full;
            } else {
                const float g = q * 2 - (float)(int)(q * 2);
                s->uv[2 * k + i][0] = q >= 1 ? 1 : q == .5f ? 1 : g;
                s->uv[2 * k + i][1] = (float)i;
            }
        }
    }
    wind(s);
}
/* part of a sphere around axis ax, from angle a0 to a1 in n bands; in: seen from inside */
static void ball(V3 o, V3 ax, float r, float a0, float a1, int n, int color, int in) {
    for (int k = 0; k < n; k++) {
        float a = a0 + (a1 - a0) * (float)k / (float)n, b = a0 + (a1 - a0) * (float)(k + 1) / (float)n, s = in ? -1.f : 1.f;
        band(o, ax, (float[]){r * cosf(a), r * sinf(a)}, (float[]){r * cosf(b), r * sinf(b)}, (float[]){s * cosf(a), s * sinf(a)},
             (float[]){s * cosf(b), s * sinf(b)}, color);
    }
}
/* a gleam on that sphere: along the circle at angle a, from turn t0 to t1, w wide in the middle and pointed at the ends */
static void gleam(V3 o, V3 ax, float r, float a, float w, float t0, float t1, int color) {
    ax = unit(ax);
    V3 u = unit(cross((V3){0, 1, 0}, ax)), v = cross(ax, u);
    Strip *s = strip_new(color, PER);
    for (int k = 0; k <= SEG; k++) {
        const float q = (float)k / SEG, t = t0 + (t1 - t0) * q, h = w / 2 * sinf(PI * q);
        for (int i = 0; i < 2; i++) {
            const float e = a + (i ? h : -h);
            V3 n = add(mul(ax, cosf(e)), add(mul(u, sinf(e) * cosf(t)), mul(v, sinf(e) * sinf(t))));
            s->n[2 * k + i] = n;
            s->p[2 * k + i] = add(o, mul(n, r));
            s->uv[2 * k + i][0] = q;
            s->uv[2 * k + i][1] = (float)i;
        }
    }
    wind(s);
}
/* a solid of ax from o: h long, radii r0 and r1, its end closed */
static void disc(V3 o, V3 ax, float r0, float r1, float h, int side, int top) {
    float k = (r0 - r1) / h;
    band(o, ax, (float[]){0, r0}, (float[]){h, r1}, (float[]){k, 1}, (float[]){k, 1}, side);
    if (r1 > 0) band(o, ax, (float[]){h, r1}, (float[]){h, 0}, (float[]){1, 0}, (float[]){1, 0}, top);
}
/* a block of rounded corners, ahead of o along ax: half sizes x and y, h deep, its front edge bevelled */
static void block(V3 o, V3 ax, float x, float y, float h, int side, int top) {
    const float b = .12f / (x < y ? x : y);
    s_shape.x = x; s_shape.y = y; s_shape.pow = .35f;
    band(o, ax, (float[]){0, 1}, (float[]){h - .1f, 1}, (float[]){0, 1}, (float[]){0, 1}, side);
    band(o, ax, (float[]){h - .1f, 1}, (float[]){h, 1 - b}, (float[]){.6f, 1}, (float[]){1, .6f}, side);
    band(o, ax, (float[]){h, 1 - b}, (float[]){h, 0}, (float[]){1, 0}, (float[]){1, 0}, top);
    s_shape.x = s_shape.y = s_shape.pow = 1;
}
/* a thick ring around ax: from y0 to y1, radius r, t thick */
static void ring(V3 o, V3 ax, float y0, float y1, float r, float t, int color) {
    const float m = (y0 + y1) / 2;
    band(o, ax, (float[]){y0, r - t}, (float[]){y0, r}, (float[]){-1, 0}, (float[]){-.6f, 1}, color);
    band(o, ax, (float[]){y0, r}, (float[]){m, r + t * .5f}, (float[]){-.6f, 1}, (float[]){0, 1}, color);
    band(o, ax, (float[]){m, r + t * .5f}, (float[]){y1, r}, (float[]){0, 1}, (float[]){.6f, 1}, color);
    band(o, ax, (float[]){y1, r}, (float[]){y1, r - t}, (float[]){.6f, 1}, (float[]){1, 0}, color);
}
/* a horn (a blade when thin): from o along d, h long, bending towards to by the turn t at its end; rx across both, ry along
   to, at its root; its sides in n pieces */
static void horn(V3 o, V3 d, V3 to, float h, float t, float rx, float ry, int n, int color) {
    const int was = s_seg;
    d = unit(d);
    to = unit(sub(to, mul(d, dot(to, d))));
    const V3 w = cross(d, to);
    V3 c = o, pd = d, pt = to;
    float pr = 1;
    s_seg = 8;
    for (int k = 1; k <= n; k++) {
        const float q = (float)k / (float)n, a = t * q, r = k == n ? 0 : powf(1 - q, .8f);
        const V3 nd = add(mul(d, cosf(a)), mul(to, sinf(a))), nt = sub(mul(to, cosf(a)), mul(d, sinf(a)));
        const V3 e = add(c, mul(nd, h / (float)n));
        Strip *s = strip_new(color, 18);
        for (int i = 0; i <= 8; i++) {
            const float g = 2 * PI * (float)i / 8, x = cosf(g), y = sinf(g);
            s->p[2 * i] = add(c, add(mul(w, x * rx * pr), mul(pt, y * ry * pr)));
            s->p[2 * i + 1] = add(e, add(mul(w, x * rx * r), mul(nt, y * ry * r)));
            s->n[2 * i] = unit(add(mul(w, x / rx), mul(pt, y / ry)));
            s->n[2 * i + 1] = unit(add(add(mul(w, x / rx), mul(nt, y / ry)), mul(nd, .4f / (rx < ry ? rx : ry) * .3f)));
            s->uv[2 * i][0] = s->uv[2 * i + 1][0] = .5f + .5f * y;
            s->uv[2 * i][1] = (float)(k - 1) / (float)n;
            s->uv[2 * i + 1][1] = q;
        }
        wind(s);
        c = e; pd = nd; pt = nt; pr = r;
    }
    (void)pd;
    s_seg = was;
}
/* a curved plate, part of an ellipse's wall around y: turns t0 to t1 (0 ahead, 1.57 to the x side), from height y0, half sizes
   x0 z0, to y1, x1 z1; it and a lip of its edge */
static void plate(V3 o, float t0, float t1, float y0, float x0, float z0, float y1, float x1, float z1, int color) {
    Strip *s = strip_new(color, PER);
    for (int k = 0; k <= SEG; k++) {
        const float q = (float)k / SEG, t = t0 + (t1 - t0) * q, c = cosf(t), w = sinf(t);
        s->p[2 * k] = add(o, (V3){w * x0, y0, c * z0});
        s->p[2 * k + 1] = add(o, (V3){w * x1, y1, c * z1});
        const float k1 = ((x0 + z0) - (x1 + z1)) / 2 / (y1 - y0 + (y1 == y0 ? 1e-3f : 0));
        s->n[2 * k] = s->n[2 * k + 1] = unit((V3){w / ((x0 + x1) / 2), k1 / ((x0 + z0 + x1 + z1) / 4), c / ((z0 + z1) / 2)});
        s->uv[2 * k][0] = s->uv[2 * k + 1][0] = q;
        s->uv[2 * k][1] = 1;
        s->uv[2 * k + 1][1] = 0;
    }
    wind(s);
}
/* the same seen from behind too: with its lip, a plate standing off the body */
static void shell(V3 o, float t0, float t1, float y0, float x0, float z0, float y1, float x1, float z1, int color, int lip) {
    const float e = .12f;
    plate(o, t0, t1, y0, x0, z0, y1, x1, z1, color);
    plate(o, t0, t1, y1, x1, z1, y1 + .02f, x1 - e, z1 - e, lip);
    plate(o, t0, t1, y0 - .02f, x0 - e, z0 - e, y0, x0, z0, lip);
    const int first = s_nstrip;                                     /* (its inside) */
    plate(o, t0, t1, y0, x0 - e, z0 - e, y1, x1 - e, z1 - e, SK_DARK);
    Strip *s = &s_strip[first];
    if (s_nstrip == first + 1) {
        for (int k = 0; k < s->nv; k++) s->n[k] = mul(s->n[k], -1);
        wind(s);
    }
}

static const V3 AHEAD = {0, 0, 1}, UP = {0, 1, 0}, BACK = {0, 0, -1}, DOWN = {0, -1, 0};
/* a rod from a to b; and what holds up a thing at his back: a rod to it from between his shoulders (s_bone his chest) */
static void rod(V3 a, V3 b, float r, int color) {
    const V3 w = sub(b, a);
    const int seg = s_seg;
    s_seg = 6, band(a, w, (float[]){0, r}, (float[]){sqrtf(dot(w, w)), r}, (float[]){0, 1}, (float[]){0, 1}, color), s_seg = seg;
}
static void held(V3 o, float r, int color) { rod((V3){o.x < -.1f ? -.45f : o.x > .1f ? .45f : 0, .7f, -1.1f}, o, r, color); }
/* place i of n in a fan at his back */
static V3 fan(int i, int n, float wide, float rx, float ry, float y) {
    const float a = n > 1 ? -wide + 2 * wide * (float)i / (float)(n - 1) : .8f;
    return (V3){sinf(a) * rx, y + cosf(a) * ry, -2.0f};
}
/* a hoop behind him, open below, for what goes round it; two arms hold it */
static void arch(V3 c, float rx, float ry, float a0, float a1, int color) {
    V3 was = {0, 0, 0};
    for (int i = 0; i <= 16; i++) {
        const float a = a0 + (a1 - a0) * (float)i / 16;
        const V3 o = {c.x + cosf(a) * rx, c.y + sinf(a) * ry, c.z};
        if (i) rod(was, o, .09f, color);
        was = o;
    }
    for (int d = -1; d <= 1; d += 2) held((V3){(float)d * cosf(.45f) * rx, c.y + sinf(.45f) * ry, c.z}, .11f, color);
}
static void suit_closed(void) {
    const V3 c = {0, .95f, -.45f};
    const float r = 1.8f, open = 1.14f, ri = r - .22f;
    s_bone = HEAD;
    ball(c, AHEAD, r, open, PI, 8, s_shell, 0);
    /* the opening's rim: from the shell out, ahead and in */
    const float s = sinf(open), k = cosf(open);
    const float q0[2] = {r * k, r * s}, q1[2] = {(r + .12f) * k, (r + .12f) * s}, q2[2] = {(r + .12f) * k + .16f, (r + .12f) * s - .1f}, q3[2] = {ri * k, ri * s};
    band(c, AHEAD, q0, q1, (float[]){-1, .3f}, (float[]){-.3f, 1}, SK_TRIM);
    band(c, AHEAD, q1, q2, (float[]){0, 1}, (float[]){1, .4f}, SK_TRIM);
    band(c, AHEAD, q2, q3, (float[]){1, -.2f}, (float[]){.2f, -1}, SK_TRIM);
    ball(c, AHEAD, ri, open, 2.6f, 4, SK_DARK, 1);
    for (int d = -1; d <= 1; d += 2) {
        disc((V3){(float)d * (r - .12f), .9f, -.6f}, (V3){(float)d, 0, 0}, .62f, .5f, .22f, SK_METAL, P_CORE);
        disc((V3){(float)d * (r - .12f), .9f, -.6f}, (V3){(float)d, 0, 0}, .2f, .16f, .36f, SK_TRIM, SK_LIGHT1);
    }
    /* a stripe from the rim over the top to the nape, edged */
    gleam(c, (V3){1, 0, 0}, r + .03f, PI / 2, .62f, -.35f, 3.1f, SK_TRIM);
    gleam(c, (V3){1, 0, 0}, r + .06f, PI / 2, .42f, -.35f, 3.1f, SK_ACCENT);
    disc((V3){r + .05f, 1.2f, -.6f}, (V3){.15f, 1, 0}, .06f, .06f, 1.5f, SK_METAL, SK_METAL);     /* an antenna */
    ball((V3){r + .28f, 2.75f, -.6f}, UP, .16f, 0, PI, 4, SK_LIGHT1, 0);

    s_glass = 0x26;                                  /* the visor: the rest of the sphere, and the light on it */
    ball(c, AHEAD, r - .02f, 0, open + .02f, 5, SK_GLASS, 0);
    s_glass = 0x60;
    gleam(c, AHEAD, r, .86f, .2f, 1.75f, 2.9f, SK_GLOW);
    gleam(c, AHEAD, r, .6f, .09f, 1.95f, 2.6f, SK_GLOW);
    gleam(c, AHEAD, r, .9f, .1f, 5.1f, 5.75f, SK_GLOW);
    s_glass = 0;

    s_bone = CHEST;
    ring((V3){0, 1.2f, .15f}, (V3){0, 1, .12f}, 0, .3f, 1.3f, .22f, SK_SILVER);             /* the collar the helmet sits in */
    ring((V3){0, .98f, .15f}, (V3){0, 1, .12f}, 0, .2f, 1.42f, .22f, SK_TRIM);
    block((V3){0, -.15f, -1.1f}, BACK, 1.3f, 1.55f, 1.25f, SK_MAIN, P_PANEL);               /* the backpack, its sides' tanks */
    block((V3){0, .5f, -2.3f}, BACK, .85f, .5f, .16f, SK_METAL, P_VENT);
    block((V3){0, -.8f, -2.3f}, BACK, .85f, .34f, .14f, SK_METAL, P_STRIPE);
    for (int d = -1; d <= 1; d += 2) {
        const V3 t = {(float)d * 1.42f, -1.25f, -1.75f};
        ball(t, DOWN, .42f, 0, PI / 2, 3, SK_SILVER, 0);
        band(t, UP, (float[]){0, .42f}, (float[]){1.9f, .42f}, (float[]){0, 1}, (float[]){0, 1}, SK_SILVER);
        ring((V3){t.x, t.y + .5f, t.z}, UP, 0, .2f, .46f, .12f, SK_TRIM);
        ring((V3){t.x, t.y + 1.3f, t.z}, UP, 0, .2f, .46f, .12f, SK_TRIM);
        ball((V3){t.x, t.y + 1.9f, t.z}, UP, .42f, 0, PI / 2, 3, SK_ACCENT, 0);
        disc((V3){(float)d * .6f, -1.6f, -1.75f}, (V3){0, -1, -.2f}, .28f, .44f, .5f, SK_DARK, SK_LIGHT1);   /* its jets */
    }
    block((V3){0, -.75f, 1.6f}, AHEAD, .8f, .5f, .5f, SK_MAIN, SK_SILVER);                  /* the panel, its lights and screen */
    block((V3){.36f, -.62f, 2.05f}, AHEAD, .3f, .24f, .12f, SK_DARK, P_SCREEN);
    disc((V3){-.12f, -.6f, 2.05f}, AHEAD, .13f, .13f, .12f, SK_METAL, SK_LIGHT1);
    disc((V3){-.48f, -.6f, 2.05f}, AHEAD, .13f, .13f, .12f, SK_METAL, SK_TRIM);
    block((V3){-.2f, -1.02f, 2.05f}, AHEAD, .42f, .11f, .12f, SK_DARK, P_STRIPE);

    s_bone = HIPS;
    ring((V3){0, .15f, .05f}, UP, 0, .42f, 1.62f, .2f, SK_DARK);                            /* the belt, its buckle and pouches */
    block((V3){0, .36f, 1.55f}, AHEAD, .42f, .3f, .28f, SK_TRIM, P_STAR);
    for (int d = -1; d <= 1; d += 2)
        block((V3){(float)d * 1.5f, .25f, .5f}, (V3){(float)d, 0, .25f}, .42f, .4f, .34f, SK_MAIN, SK_ACCENT);

    for (int b = PAD_R; b <= PAD_L; b++) {       /* the shoulders */
        s_bone = b;
        ball((V3){-.1f, 0, 0}, (V3){.75f, 1, 0}, 1.26f, 0, 1.4f, 5, SK_MAIN, 0);
        ring((V3){-.1f, 0, 0}, (V3){.75f, 1, 0}, .06f, .3f, 1.3f, .2f, SK_ACCENT);
        disc((V3){.68f, .72f, 0}, (V3){.75f, 1, 0}, .42f, .36f, .26f, SK_METAL, P_STAR);
    }
    for (int b = WRIST_R; b <= WRIST_L; b++) {   /* the gloves' cuffs */
        s_bone = b;
        const V3 o = {0, 0, .03f};
        band(o, UP, (float[]){-.55f, .86f}, (float[]){.6f, .74f}, (float[]){.1f, 1}, (float[]){.1f, 1}, SK_MAIN);
        ring(o, UP, -.75f, -.5f, .92f, .25f, SK_LIGHT2);
        ring(o, UP, .55f, .8f, .8f, .25f, SK_SILVER);
        block((V3){0, 0, .72f}, AHEAD, .3f, .4f, .2f, SK_METAL, b == WRIST_L ? P_SCREEN : P_VENT);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {     /* the boots' tops, the knees */
        s_bone = b;
        ring((V3){0, 2.5f, 0}, UP, -.2f, .25f, 1.12f, .3f, SK_SILVER);
        ball((V3){0, .1f, .35f}, AHEAD, .82f, 0, 1.2f, 3, SK_MAIN, 0);
        ring((V3){0, .1f, .35f}, AHEAD, .22f, .38f, .78f, .16f, SK_ACCENT);
    }
}
static void suit_sun(void) {                     /* the third Super Saiyan's */
    s_bone = HEAD;
    const V3 c = {0, .78f, -.1f};
    for (int d = -1; d <= 1; d += 2) {           /* the open helmet: cheeks, ears with three swept fins */
        const float x = (float)d;
        disc((V3){x * 1.02f, .62f, -.35f}, (V3){x, 0, 0}, .62f, .46f, .34f, SK_TRIM, P_CORE);
        horn((V3){x * 1.15f, .2f, -.1f}, (V3){x * -.1f, -.45f, 1}, (V3){-x, 0, 0}, 1.25f, .55f, .16f, .34f, 4, P_BLADE);
        horn((V3){x * 1.2f, .95f, -.4f}, (V3){x * .75f, .9f, -.6f}, BACK, 2.1f, .7f, .1f, .34f, 5, P_BLADE);
        horn((V3){x * 1.2f, .65f, -.6f}, (V3){x * .9f, .25f, -.8f}, BACK, 1.7f, .5f, .1f, .28f, 5, P_BLADE);
        horn((V3){x * 1.2f, .35f, -.55f}, (V3){x * .8f, -.3f, -.8f}, BACK, 1.2f, .4f, .09f, .22f, 4, P_BLADE);
    }
    s_glass = 0x48;                              /* a visor over the eyes alone */
    plate((V3){0, 0, 0}, -1.25f, 1.25f, .42f, 1.14f, 1.2f, 1.0f, 1.16f, 1.22f, SK_GLASS);
    s_glass = 0x70;
    plate((V3){0, 0, 0}, -.9f, -.35f, .55f, 1.16f, 1.24f, .9f, 1.18f, 1.25f, SK_GLOW);
    s_glass = 0;
    shell((V3){0, 0, 0}, -1.3f, 1.3f, 1.0f, 1.18f, 1.26f, 1.22f, 1.2f, 1.22f, SK_TRIM, SK_TRIM);
    horn((V3){0, 1.1f, 1.18f}, (V3){0, 1, .25f}, BACK, 1.3f, .7f, .12f, .26f, 4, P_BLADE);
    (void)c;

    s_bone = CHEST;                              /* the cuirass */
    const V3 o = {0, 0, .16f};
    plate(o, -PI, PI, -1.6f, 1.62f, 1.46f, -.55f, 2.06f, 1.86f, P_PANEL);
    plate(o, -PI, PI, -.55f, 2.06f, 1.86f, .4f, 2.06f, 1.82f, SK_MAIN);
    plate(o, -PI, PI, .4f, 2.06f, 1.82f, 1.05f, 1.3f, 1.24f, SK_MAIN);
    for (int d = -1; d <= 1; d += 2) {           /* its breast plates, edged */
        const float x = (float)d;
        shell(o, x > 0 ? .14f : -1.2f, x > 0 ? 1.2f : -.14f, -.62f, 2.16f, 2.04f, .62f, 2.14f, 1.98f, SK_TRIM, SK_GLOW);
        horn((V3){x * .5f, .68f, 1.95f}, (V3){x, .22f, -.1f}, UP, 1.6f, .3f, .1f, .18f, 3, SK_ACCENT);
    }
    for (int i = 0; i < 3; i++)                  /* the belly's */
        shell(o, -.62f, .62f, -1.5f + .3f * (float)i, 1.76f + .1f * (float)i, 1.62f + .12f * (float)i, -1.24f + .3f * (float)i, 1.84f + .1f * (float)i, 1.72f + .12f * (float)i, SK_METAL, SK_TRIM);
    disc((V3){0, .05f, 1.98f}, AHEAD, .62f, .54f, .3f, SK_TRIM, P_CORE);                    /* its heart */
    for (int i = 0; i < 8; i++) {
        const float a = PI * 2 * (float)i / 8 + PI / 8;
        const V3 d = {cosf(a), sinf(a), 0};
        horn(add((V3){0, .05f, 2.12f}, mul(d, .55f)), d, AHEAD, .42f, -.2f, .09f, .07f, 2, P_RAY);
    }
    shell((V3){0, 1.0f, -.05f}, 1.0f, 2 * PI - 1.0f, -.1f, 1.45f, 1.4f, 1.25f, 1.95f, 1.75f, SK_MAIN, SK_TRIM);   /* the high collar */
    ring((V3){0, .95f, .1f}, (V3){0, 1, .12f}, 0, .24f, 1.36f, .2f, SK_TRIM);
    /* the sun at his back: its disc, and the rays of it as two wings, each in two rows */
    const V3 sun = {0, .1f, -1.35f};
    disc(sun, BACK, 1.15f, .95f, .5f, SK_TRIM, P_CORE);
    ring(sun, BACK, .1f, .42f, 1.3f, .2f, SK_MAIN);
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        for (int i = 0; i < 6; i++) {
            const float a = 1.25f - .46f * (float)i, long_ = i == 1 ? 9.4f : i == 0 ? 8.2f : i == 2 ? 8.0f : 6.2f - 1.0f * (float)(i - 3);
            const V3 to = {x * .95f, sinf(a), -cosf(a) * .75f};
            horn(add(sun, (V3){x * .75f, .55f * sinf(a), -.3f}), to, (V3){0, 1, .4f}, long_, .42f, .1f, .62f, 7, i & 1 ? P_RAY : SK_ACCENT);
            if (i < 5) {
                const V3 t2 = {x * .95f, sinf(a - .2f), -cosf(a - .2f) * .7f};
                horn(add(sun, (V3){x * .85f, .5f * sinf(a), -.15f}), t2, (V3){0, 1, .4f}, long_ * .55f, .35f, .08f, .36f, 4, P_RAY);
            }
        }
        horn(add(sun, (V3){x * .2f, 0, 0}), (V3){x, .1f, -.25f}, UP, 1.3f, 0, .3f, .3f, 2, SK_METAL);
    }

    s_bone = HIPS;
    ring((V3){0, .1f, .05f}, UP, 0, .5f, 1.66f, .22f, SK_TRIM);
    disc((V3){0, .36f, 1.62f}, AHEAD, .5f, .44f, .26f, SK_TRIM, P_STAR);
    shell((V3){0, 0, .1f}, -.42f, .42f, -2.4f, 1.5f, 2.15f, .1f, 1.55f, 1.75f, P_HEX, SK_TRIM);                    /* the loincloth of plates */
    shell((V3){0, 0, 0}, PI - .5f, PI + .5f, -2.6f, 1.6f, 2.3f, .1f, 1.55f, 1.7f, P_HEX, SK_TRIM);
    for (int b = THIGH_R; b <= THIGH_L; b++) {
        s_bone = b;
        const float t = b == THIGH_R ? -PI / 2 : PI / 2;
        (void)t;
        shell((V3){0, 0, 0}, -.95f, .95f, 2.5f, 1.62f, 1.62f, .5f, 1.55f, 1.5f, P_PANEL, SK_TRIM);
        shell((V3){0, 0, 0}, -.6f, .6f, 1.9f, 1.74f, 1.76f, .8f, 1.66f, 1.66f, SK_TRIM, SK_GLOW);
    }
    for (int b = PAD_R; b <= PAD_L; b++) {       /* three plates and a horn on each shoulder */
        s_bone = b;
        for (int i = 0; i < 3; i++) {
            const float k = (float)i;
            const V3 ax = {.9f + .25f * k, 1.0f - .3f * k, 0}, at = {-.15f + .28f * k, .1f - .26f * k, 0};
            s_shape.x = 1.12f; s_shape.y = .98f;
            ball(at, ax, 1.5f - .1f * k, .1f, 1.15f, 3, i ? SK_MAIN : P_PANEL, 0);
            s_shape.x = s_shape.y = 1;
            ring(at, ax, .5f - .04f * k, .66f - .04f * k, 1.45f - .1f * k, .14f, SK_TRIM);
        }
        horn((V3){.5f, 1.0f, 0}, (V3){.8f, .8f, 0}, UP, 2.0f, .8f, .3f, .42f, 5, P_BLADE);
        horn((V3){.45f, .9f, -.7f}, (V3){.8f, .6f, -.5f}, UP, 1.3f, .7f, .2f, .28f, 4, P_BLADE);
        horn((V3){.45f, .9f, .7f}, (V3){.8f, .6f, .5f}, UP, 1.3f, .7f, .2f, .28f, 4, P_BLADE);
    }
    for (int b = WRIST_R; b <= WRIST_L; b++) {   /* the gauntlets, a blade off each elbow */
        s_bone = b;
        band((V3){0, 0, 0}, UP, (float[]){-.95f, 1.02f}, (float[]){.6f, .74f}, (float[]){.15f, 1}, (float[]){.15f, 1}, SK_MAIN);
        ring((V3){0, 0, 0}, UP, -1.15f, -.85f, 1.06f, .26f, SK_TRIM);
        ring((V3){0, 0, 0}, UP, .5f, .8f, .8f, .22f, SK_TRIM);
        block((V3){0, -.15f, .8f}, AHEAD, .34f, .55f, .24f, SK_TRIM, P_CORE);
        horn((V3){0, -.1f, .9f}, (V3){0, -1, .5f}, AHEAD, 2.2f, .35f, .1f, .4f, 5, P_BLADE);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {     /* the greaves */
        s_bone = b;
        shell((V3){0, 0, 0}, -1.35f, 1.35f, 4.0f, 1.1f, 1.15f, 2.2f, 1.15f, 1.2f, SK_TRIM, SK_GLOW);
        shell((V3){0, 0, 0}, -1.2f, 1.2f, 2.5f, 1.22f, 1.28f, .6f, 1.3f, 1.3f, SK_MAIN, SK_TRIM);
        ball((V3){0, .05f, .42f}, AHEAD, .86f, 0, 1.2f, 3, SK_TRIM, 0);
        horn((V3){0, .2f, 1.15f}, (V3){0, -1, .65f}, BACK, 1.5f, .5f, .2f, .3f, 4, P_BLADE);
        for (int d = -1; d <= 1; d += 2)
            horn((V3){(float)d * 1.0f, 3.2f, -.1f}, (V3){(float)d * .8f, -.8f, -.5f}, BACK, 1.1f, .4f, .08f, .26f, 4, P_BLADE);
    }
}
static void suit_beast(void) {                   /* the fourth's */
    s_bone = CHEST;                              /* what is left of the helmet: its collar and the glass's shards */
    const V3 neck = {0, 1.0f, .12f}, lean = {0, 1, .1f};
    ring(neck, lean, 0, .34f, 1.48f, .26f, SK_METAL);
    ring(neck, lean, .3f, .46f, 1.4f, .16f, SK_LIGHT1);
    for (int i = 0; i < 11; i++) {
        static const float h[11] = {1.3f, .55f, .9f, 1.75f, .7f, 1.2f, 2.0f, .8f, 1.5f, .6f, 1.0f};
        const float a = PI * 2 * (float)i / 11 + 2.0f;
        if (cosf(a) > .55f) continue;            /* (open ahead) */
        const V3 d = {sinf(a), 0, cosf(a)};
        horn(add((V3){0, 1.4f, .12f}, mul(d, 1.42f)), (V3){d.x * .35f, 1, d.z * .35f}, mul(d, -1), h[i], .35f, .34f, .08f, 3, SK_GLASS);
    }
    for (int d = -1; d <= 1; d += 2) {           /* two straps to the core on his chest, ribs of bone */
        const float x = (float)d;
        horn((V3){x * 1.1f, .95f, 1.0f}, (V3){-x * .85f, -1, .5f}, BACK, 1.45f, .35f, .24f, .1f, 3, SK_DARK);
        for (int i = 0; i < 3; i++)
            horn((V3){x * (1.5f - .05f * (float)i), -.5f - .55f * (float)i, .1f}, (V3){x * .45f, .12f, 1}, (V3){-x, 0, 0}, 1.5f - .12f * (float)i, 1.25f, .12f, .16f, 5, P_HORN);
    }
    disc((V3){0, -.1f, 1.55f}, AHEAD, .52f, .44f, .3f, SK_METAL, P_CORE);
    for (int i = 0; i < 6; i++) {
        const float a = PI * 2 * (float)i / 6;
        const V3 d = {cosf(a), sinf(a), 0};
        horn(add((V3){0, -.1f, 1.7f}, mul(d, .42f)), d, AHEAD, .5f, .6f, .1f, .1f, 2, P_HORN);
    }
    for (int i = 0; i < 4; i++)                  /* spines down his back, through the hair */
        horn((V3){0, .7f - .8f * (float)i, -1.2f}, (V3){0, .55f, -1}, DOWN, 2.0f - .25f * (float)i, .75f, .16f, .4f, 5, P_HORN);

    s_bone = HEAD;                               /* a crown of three horns, a glass over one eye */
    shell((V3){0, 0, 0}, -1.45f, 1.45f, .98f, 1.2f, 1.2f, 1.25f, 1.22f, 1.18f, SK_TRIM, SK_METAL);
    disc((V3){0, 1.12f, 1.15f}, AHEAD, .2f, .14f, .2f, SK_METAL, SK_LIGHT1);
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        horn((V3){x * 1.1f, 1.1f, .3f}, (V3){x, .35f, .2f}, UP, 2.4f, 1.35f, .2f, .28f, 6, P_HORN);
        horn((V3){x * 1.12f, .95f, -.2f}, (V3){x, -.1f, -.3f}, UP, 1.3f, 1.0f, .14f, .18f, 4, P_HORN);
    }
    disc((V3){1.06f, .62f, .05f}, (V3){1, 0, 0}, .36f, .3f, .24f, SK_METAL, SK_LIGHT1);
    s_glass = 0x50;
    plate((V3){0, 0, 0}, .08f, 1.2f, .4f, 1.16f, 1.2f, .98f, 1.18f, 1.22f, SK_GLASS);
    s_glass = 0;

    s_bone = HIPS;
    ring((V3){0, .05f, .05f}, UP, 0, .46f, 1.6f, .24f, SK_DARK);
    block((V3){0, .28f, 1.55f}, AHEAD, .5f, .36f, .32f, SK_TRIM, P_STAR);
    for (int d = -1; d <= 1; d += 2) horn((V3){(float)d * .45f, .5f, 1.75f}, (V3){(float)d, .5f, .1f}, UP, .8f, .9f, .12f, .12f, 3, P_HORN);
    shell((V3){0, 0, .05f}, -.36f, .36f, -2.2f, 1.45f, 2.1f, 0, 1.6f, 1.72f, P_SCALE, SK_TRIM);
    horn((V3){0, .9f, -1.1f}, (V3){0, .3f, -1}, DOWN, 1.2f, .8f, .14f, .32f, 4, P_HORN);
    for (int b = THIGH_R; b <= THIGH_L; b++) {
        s_bone = b;
        shell((V3){0, 0, 0}, -.75f, .75f, 2.7f, 1.45f, 1.45f, .9f, 1.45f, 1.36f, P_SCALE, SK_TRIM);
    }
    for (int b = PAD_R; b <= PAD_L; b++) {       /* a beast's jaw on each shoulder: five fangs */
        s_bone = b;
        s_shape.x = 1.15f;
        ball((V3){-.05f, .05f, 0}, (V3){.8f, 1, 0}, 1.4f, 0, 1.25f, 4, P_SCALE, 0);
        s_shape.x = 1;
        ring((V3){-.05f, .05f, 0}, (V3){.8f, 1, 0}, .34f, .56f, 1.42f, .18f, SK_METAL);
        horn((V3){.6f, .95f, 0}, (V3){.7f, 1, 0}, UP, 2.6f, .6f, .34f, .34f, 6, P_HORN);
        for (int i = -1; i <= 1; i += 2) {
            horn((V3){.5f, .8f, (float)i * .75f}, (V3){.7f, .75f, (float)i * .6f}, UP, 1.7f, .6f, .24f, .24f, 5, P_HORN);
            horn((V3){1.1f, .1f, (float)i * .65f}, (V3){1, -.3f, (float)i * .3f}, DOWN, 1.0f, .8f, .15f, .15f, 3, P_HORN);
        }
    }
    for (int b = WRIST_R; b <= WRIST_L; b++) {   /* a bracer and three claws over the hand */
        s_bone = b;
        band((V3){0, 0, 0}, UP, (float[]){-.8f, .98f}, (float[]){.6f, .82f}, (float[]){.1f, 1}, (float[]){.1f, 1}, P_SCALE);
        ring((V3){0, 0, 0}, UP, -1.0f, -.7f, 1.0f, .22f, SK_TRIM);
        ring((V3){0, 0, 0}, UP, .5f, .78f, .86f, .22f, SK_TRIM);
        for (int i = -1; i <= 1; i++)
            horn((V3){(float)i * .42f, .5f, .72f}, (V3){(float)i * .14f, 1, .3f}, BACK, 2.3f, .45f, .07f, .17f, 5, P_BLADE);
        horn((V3){0, -.5f, .8f}, (V3){0, -.8f, .7f}, AHEAD, 1.5f, .3f, .16f, .26f, 4, P_HORN);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {
        s_bone = b;
        shell((V3){0, 0, 0}, -1.3f, 1.3f, 4.0f, 1.1f, 1.15f, 1.0f, 1.24f, 1.24f, SK_MAIN, SK_TRIM);
        shell((V3){0, 0, 0}, -.55f, .55f, 3.8f, 1.2f, 1.28f, 1.2f, 1.34f, 1.38f, P_SCALE, SK_METAL);
        horn((V3){0, .3f, 1.1f}, (V3){0, -1, .8f}, UP, 1.6f, -.5f, .22f, .26f, 4, P_HORN);
    }
}
/* a lock of his hair as a jet's fire: off the helmet (round c) at the side x and height y, h long, falling by the turn t. Blue at
   the nozzle, then white, gold and orange at its ragged end; a thin glow around it, and stars that go with it */
static void plume(V3 c, float x, float y, float h, float r, float t, int which) {
    static const struct { float at, wide; int color; } k[10] = {{0, .34f, SK_LIGHT1}, {.05f, .60f, SK_GLOW}, {.13f, .92f, SK_GLOW}, {.24f, 1, SK_MAIN}, {.38f, .74f, SK_MAIN}, {.42f, 1.0f, SK_MAIN}, {.60f, .52f, SK_ACCENT}, {.64f, .74f, SK_ACCENT}, {.84f, .22f, SK_ACCENT}, {1, 0, 0}};
    const V3 d = unit((V3){x, y, -1}), o = add(c, mul(d, 1.72f));
    disc(o, d, .52f, .44f, .34f, SK_METAL, SK_LIGHT1);
    ring(o, d, .2f, .42f, .5f, .12f, SK_ACCENT);
    const V3 to = unit(sub(DOWN, mul(d, dot(DOWN, d)))), w = cross(d, to);
    const int was = s_seg;
    s_seg = 8, s_wave = which + 1;
    for (int shell = 0; shell < 2; shell++) {
        V3 e[10], dir[10], up[10];
        for (int i = 0; i < 10; i++) {           /* (along an arc) */
            const float a = t * k[i].at, b = h / t;
            dir[i] = add(mul(d, cosf(a)), mul(to, sinf(a))), up[i] = sub(mul(to, cosf(a)), mul(d, sinf(a)));
            e[i] = add(add(o, mul(d, .3f + b * sinf(a))), mul(to, b * (1 - cosf(a))));
        }
        s_glass = shell ? 0x2a : 0;
        for (int i = 0; i < 9; i++) {
            const float big = shell ? 1.5f : 1, p = k[i].wide * r * big + (shell ? .08f : 0), q = k[i + 1].wide * r * big;
            Strip *s = strip_new(shell ? i < 2 ? SK_LIGHT1 : SK_GLASS : k[i].color, 18);
            for (int j = 0; j <= 8; j++) {
                const float g = 2 * PI * (float)j / 8, u = cosf(g), v = sinf(g), f = j & 1 ? .74f : 1;                 /* (ridged: a flame's folds) */
                s->p[2 * j] = add(e[i], add(mul(w, u * p * f), mul(up[i], v * p * f * .62f)));
                s->p[2 * j + 1] = add(e[i + 1], add(mul(w, u * q * f), mul(up[i + 1], v * q * f * .62f)));
                s->n[2 * j] = unit(add(mul(w, u), mul(up[i], v)));
                s->n[2 * j + 1] = unit(add(add(mul(w, u), mul(up[i + 1], v)), mul(dir[i], .3f)));
                s->uv[2 * j][0] = s->uv[2 * j + 1][0] = 0;
                s->uv[2 * j][1] = k[i].at, s->uv[2 * j + 1][1] = k[i + 1].at;
            }
            wind(s);
        }
        for (int i = 3; !shell && i < 9; i += 2) {                                          /* stars of four points, beside it */
            const float g = (float)(which * 5 + i) * 2.4f;
            const V3 at = add(e[i], add(mul(w, cosf(g) * r * 1.55f), mul(up[i], sinf(g) * r * 1.2f)));
            for (int m = 0; m < 2; m++) {
                const float z = .17f, l = .72f - .05f * (float)i;
                const V3 a1 = m ? up[i] : dir[i], a2 = m ? dir[i] : up[i];
                Strip *s = strip_new(i == 5 ? SK_LIGHT1 : SK_GLOW, 10);
                for (int j = 0; j < 5; j++) {
                    const float b = PI / 2 * (float)j;
                    const V3 side = add(mul(w, cosf(b) * z), mul(a2, sinf(b) * z));
                    s->p[2 * j] = add(at, mul(a1, l)), s->p[2 * j + 1] = add(at, side);
                    s->n[2 * j] = a1, s->n[2 * j + 1] = unit(side);
                    s->uv[2 * j][0] = s->uv[2 * j + 1][0] = 0, s->uv[2 * j][1] = s->uv[2 * j + 1][1] = k[i].at;
                }
                wind(s);
                s = strip_new(i == 5 ? SK_LIGHT1 : SK_GLOW, 10);
                for (int j = 0; j < 5; j++) {
                    const float b = PI / 2 * (float)j;
                    const V3 side = add(mul(w, cosf(b) * z), mul(a2, sinf(b) * z));
                    s->p[2 * j] = add(at, side), s->p[2 * j + 1] = add(at, mul(a1, -l));
                    s->n[2 * j] = unit(side), s->n[2 * j + 1] = mul(a1, -1);
                    s->uv[2 * j][0] = s->uv[2 * j + 1][0] = 0, s->uv[2 * j][1] = s->uv[2 * j + 1][1] = k[i].at;
                }
                wind(s);
            }
        }
    }
    s_seg = was, s_wave = s_glass = 0;
}
/* a wing of solar cells: from o outwards (x), n panels of a frame each, rising a little */
static void cells(V3 o, float x, int n, float w, float h, float rise) {
    const V3 ax = unit((V3){x * .28f, 0, -1});
    const V3 along = unit((V3){x, rise, x * x * -.28f});
    horn(sub(o, mul(along, .6f)), along, UP, 2.2f * w * (float)n + 1.6f, 0, .13f, .13f, 2, SK_METAL);
    for (int i = 0; i < n; i++) {
        const V3 at = add(o, mul(along, 1.1f + w + 2.15f * w * (float)i));
        block(sub(at, mul(ax, .1f)), ax, w, h, .26f, SK_SILVER, P_HEX);
        block(add(at, mul(ax, .02f)), mul(ax, -1), w * .97f, h * .97f, .24f, SK_SILVER, P_HEX);
        disc(add(at, mul(along, w * 1.05f)), along, .2f, .2f, .16f, SK_TRIM, SK_LIGHT1);
    }
}
static void suit_station(void) {                 /* the third Super Saiyan's */
    s_shell = SK_SILVER;
    suit_closed();
    s_shell = SK_MAIN;
    s_bone = HEAD;                               /* a second brow over the visor, lamps, two more antennas */
    const V3 c = {0, .95f, -.45f};
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        disc((V3){x * 1.35f, 2.05f, .35f}, (V3){x * .12f, 0, 1}, .34f, .4f, .55f, SK_SILVER, SK_GLOW);
        ball((V3){x * 1.86f, .9f, -.6f}, (V3){x, 0, 0}, .5f, 0, 1.3f, 3, SK_ACCENT, 0);
    }
    static const float jet[7][5] = {{0, .62f, 9.0f, 1.0f, 1.75f}, {.72f, .45f, 8.6f, .9f, 1.6f}, {-.72f, .45f, 8.6f, .9f, 1.6f}, {1.05f, -.05f, 7.0f, .75f, 1.35f}, {-1.05f, -.05f, 7.0f, .75f, 1.35f},
        {.40f, -.15f, 10.2f, .95f, 1.15f}, {-.40f, -.15f, 10.2f, .95f, 1.15f}};
    for (int i = 0; i < 7; i++) plume(c, sinf(jet[i][0]), jet[i][1], jet[i][2], jet[i][3], jet[i][4], i);
    gleam(c, (V3){0, 1, 0}, 1.9f, .78f, .3f, .35f, PI - .35f, SK_MAIN);
    s_bone = CHEST;
    ring((V3){0, 1.1f, .12f}, (V3){0, 1, .12f}, 0, .42f, 1.62f, .3f, SK_TRIM);
    disc((V3){0, .12f, 1.5f}, AHEAD, .62f, .52f, .42f, SK_TRIM, P_CORE);                    /* the reactor that feeds it all */
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        cells((V3){x * 1.5f, .9f, -2.1f}, x, 3, 1.15f, 1.0f, .30f);
        cells((V3){x * 1.5f, -.7f, -2.1f}, x, 2, 1.0f, .62f, -.12f);
        const V3 t = {x * .75f, -1.5f, -2.5f};                                              /* the engine's bells */
        band(t, (V3){0, -1, -.35f}, (float[]){0, .34f}, (float[]){1.1f, .72f}, (float[]){-.3f, 1}, (float[]){-.3f, 1}, SK_METAL);
        disc(add(t, (V3){0, -.55f, -.2f}), (V3){0, -1, -.35f}, .5f, .5f, .2f, SK_GLOW, SK_GLOW);
        horn((V3){x * .95f, -.5f, 1.5f}, (V3){x * .9f, .35f, .1f}, BACK, 1.5f, 1.3f, .12f, .12f, 5, SK_ACCENT);       /* hoses round to the pack */
    }
    for (int b = PAD_R; b <= PAD_L; b++) {
        s_bone = b;
        ring((V3){-.1f, 0, 0}, (V3){.75f, 1, 0}, .46f, .7f, 1.2f, .22f, SK_TRIM);
        block((V3){.2f, .95f, -.75f}, (V3){.4f, 1, -.5f}, .3f, .3f, .4f, SK_SILVER, SK_LIGHT1);
    }
    for (int b = ARM_R; b <= ARM_L; b++) {       /* sleeves, padded in rolls */
        s_bone = b;
        for (int i = 0; i < 3; i++) ring((V3){0, .6f + .46f * (float)i, 0}, UP, 0, .44f, .74f - .03f * (float)i, .34f, i & 1 ? SK_SILVER : SK_MAIN);
    }
    for (int b = THIGH_R; b <= THIGH_L; b++) {
        s_bone = b;
        ring((V3){0, 1.6f, 0}, UP, 0, .34f, 1.55f, .26f, SK_TRIM);
        block((V3){0, 1.8f, 1.42f}, AHEAD, .42f, .46f, .3f, SK_SILVER, P_VENT);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {
        s_bone = b;
        shell((V3){0, 0, 0}, -1.25f, 1.25f, 4.0f, 1.12f, 1.18f, 2.75f, 1.18f, 1.24f, SK_TRIM, SK_SILVER);
        for (int d = -1; d <= 1; d += 2) disc((V3){(float)d * 1.02f, 2.6f, -.2f}, DOWN, .26f, .4f, .9f, SK_METAL, SK_GLOW);
    }
}
/* an arm of steel off his back: two pieces and a grip of three */
static void crane(float x) {
    const V3 a = {x * 1.1f, 1.1f, -2.0f}, e = {x * 4.0f, 3.5f, -1.5f}, g = {x * 5.0f, .9f, 1.3f};
    ball(a, UP, .5f, 0, PI, 6, SK_METAL, 0);
    for (int k = 0; k < 2; k++) {
        const V3 p = k ? e : a, q = k ? g : e, d = sub(q, p);
        const float l = sqrtf(dot(d, d));
        band(p, d, (float[]){0, .34f}, (float[]){l, .26f}, (float[]){0, 1}, (float[]){0, 1}, SK_SILVER);
        band(p, d, (float[]){l * .2f, .46f}, (float[]){l * .75f, .4f}, (float[]){0, 1}, (float[]){0, 1}, k ? SK_MAIN : P_STRIPE);
        ring(add(p, mul(d, .2f)), d, -.08f, .12f, .46f, .12f, SK_TRIM);
        ring(add(p, mul(d, .75f)), d, -.08f, .12f, .42f, .12f, SK_TRIM);
    }
    ball(e, UP, .54f, 0, PI, 6, SK_TRIM, 0);
    disc(sub(e, (V3){0, 0, .4f}), AHEAD, .3f, .3f, 1.0f, SK_METAL, SK_LIGHT1);
    const V3 d = unit(sub(g, e));
    ball(g, UP, .44f, 0, PI, 6, SK_METAL, 0);
    for (int i = 0; i < 3; i++) {
        const float t = PI * 2 * (float)i / 3;
        const V3 u = unit(cross(UP, d)), v = cross(d, u), o = add(mul(u, cosf(t)), mul(v, sinf(t)));
        horn(add(g, mul(o, .25f)), add(mul(d, .6f), o), mul(o, -1), 1.5f, 1.5f, .2f, .16f, 5, SK_TRIM);
    }
}
static void suit_titan(void) {                   /* the fourth Super Saiyan's */
    suit_closed();
    s_bone = HEAD;                               /* a guard over the helmet: cheeks, brow, crest */
    const V3 c = {0, .95f, -.45f};
    gleam(c, (V3){0, 1, 0}, 1.94f, .80f, .42f, .25f, PI - .25f, SK_DARK);
    gleam(c, (V3){0, 1, 0}, 1.97f, .80f, .2f, .3f, PI - .3f, SK_LIGHT1);
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        horn((V3){x * 1.62f, .1f, -.1f}, (V3){x * -.2f, -.25f, 1}, (V3){-x, 0, 0}, 1.9f, .9f, .22f, .42f, 5, SK_METAL);
        horn((V3){x * 1.7f, 1.4f, -.5f}, (V3){x * .5f, 1, -.7f}, BACK, 1.9f, .5f, .16f, .42f, 4, SK_ACCENT);
    }
    s_bone = CHEST;                              /* the body of plates, over his bare chest */
    const V3 o = {0, 0, .16f};
    plate(o, -PI, PI, -1.9f, 1.6f, 1.45f, -.55f, 2.02f, 1.82f, P_PANEL);
    plate(o, -PI, PI, -.55f, 2.02f, 1.82f, .4f, 2.04f, 1.8f, SK_MAIN);
    plate(o, -PI, PI, .4f, 2.04f, 1.8f, 1.1f, 1.3f, 1.24f, SK_MAIN);
    for (int d = -1; d <= 1; d += 2) {
        const float x = (float)d;
        shell(o, x > 0 ? .2f : -1.25f, x > 0 ? 1.25f : -.2f, -.5f, 2.16f, 2.02f, .6f, 2.12f, 1.96f, SK_ACCENT, SK_METAL);
        crane(x);
        const V3 t = {x * 1.0f, -1.2f, -2.6f};                                              /* boosters */
        band(t, UP, (float[]){-.2f, .62f}, (float[]){2.6f, .62f}, (float[]){0, 1}, (float[]){0, 1}, SK_MAIN);
        ball(add(t, (V3){0, 2.6f, 0}), UP, .62f, 0, PI / 2, 4, SK_ACCENT, 0);
        ring(t, UP, .6f, .9f, .68f, .14f, SK_METAL);
        ring(t, UP, 1.7f, 2.0f, .68f, .14f, SK_METAL);
        band(t, DOWN, (float[]){.2f, .4f}, (float[]){1.2f, .78f}, (float[]){-.3f, 1}, (float[]){-.3f, 1}, SK_METAL);
        disc(add(t, (V3){0, -.8f, 0}), DOWN, .55f, .55f, .2f, SK_GLOW, SK_GLOW);
    }
    disc((V3){0, .1f, 1.9f}, AHEAD, .6f, .5f, .36f, SK_METAL, P_CORE);
    for (int i = 0; i < 3; i++)
        shell(o, -.6f, .6f, -1.75f + .36f * (float)i, 1.72f + .1f * (float)i, 1.6f + .1f * (float)i, -1.44f + .36f * (float)i, 1.8f + .1f * (float)i, 1.68f + .12f * (float)i, SK_METAL, SK_LIGHT1);
    s_bone = HIPS;
    for (int d = -1; d <= 1; d += 2)
        shell((V3){0, 0, .05f}, (float)d * .95f - .45f, (float)d * .95f + .45f, -1.5f, 2.0f, 1.95f, .1f, 1.72f, 1.72f, SK_MAIN, SK_METAL);
    for (int b = ARM_R; b <= ARM_L; b++) {       /* sleeves, padded in rolls */
        s_bone = b;
        for (int i = 0; i < 3; i++) ring((V3){0, .55f + .5f * (float)i, 0}, UP, 0, .5f, .8f - .03f * (float)i, .4f, i & 1 ? SK_DARK : SK_MAIN);
    }
    for (int b = WRIST_R; b <= WRIST_L; b++) {
        s_bone = b;
        band((V3){0, 0, .03f}, UP, (float[]){-1.5f, .82f}, (float[]){-.6f, .9f}, (float[]){0, 1}, (float[]){0, 1}, SK_DARK);
        block((V3){0, -.35f, .86f}, AHEAD, .44f, .7f, .36f, SK_ACCENT, P_CORE);
    }
    for (int b = PAD_R; b <= PAD_L; b++) {
        s_bone = b;
        for (int i = 0; i < 2; i++) {
            const V3 ax = {.9f + .3f * (float)i, 1.0f - .4f * (float)i, 0}, at = {-.05f + .34f * (float)i, .12f - .34f * (float)i, 0};
            ball(at, ax, 1.5f - .12f * (float)i, .1f, 1.1f, 3, i ? SK_ACCENT : SK_MAIN, 0);
            ring(at, ax, .56f, .72f, 1.42f - .12f * (float)i, .14f, SK_METAL);
        }
    }
    for (int b = THIGH_R; b <= THIGH_L; b++) {
        s_bone = b;
        shell((V3){0, 0, 0}, -.95f, .95f, 2.6f, 1.6f, 1.6f, .7f, 1.55f, 1.5f, SK_MAIN, SK_METAL);
        shell((V3){0, 0, 0}, -.45f, .45f, 2.2f, 1.72f, 1.74f, 1.0f, 1.66f, 1.66f, SK_ACCENT, SK_LIGHT1);
    }
    for (int b = SHIN_R; b <= SHIN_L; b++) {
        s_bone = b;
        shell((V3){0, 0, 0}, -1.4f, 1.4f, 4.1f, 1.2f, 1.28f, .9f, 1.3f, 1.32f, SK_MAIN, SK_METAL);
        block((V3){0, 2.6f, 1.2f}, AHEAD, .4f, .8f, .3f, SK_ACCENT, P_VENT);
        ring((V3){0, 3.9f, 0}, UP, 0, .4f, 1.36f, .34f, SK_DARK);
    }
}
#include "casual.h"
#include "wild.h"
#include "fox.h"
#include "robes.h"
#include "demons.h"
#include "packs.h"
#include "space.h"
#include "desert.h"
#include "cyber.h"
#include "druid.h"
#include "basalt.h"
#include "natal.h"
#include "strange.h"
#include "fiends.h"
#include "grown.h"
#include "supreme.h"
/* the sleeves of the suits that go over Goku's own clothes, cut for them (garment.h) as his bare arms are not drawn: full at the
   shoulder, gathered at the elbow and into the cuff; slim under the rolls, the plates and the horns. The cloth's folds are of its
   shape, for the light to find, and drawn as the game draws those of his trousers: a shade and a line in it */
static const Cuff k_suit_arm[10] = {
    {1.55f, .78f, .72f, .80f}, {2.10f, .93f, .86f, .93f}, {2.70f, .99f, .93f, .98f}, {3.30f, .95f, .93f, .95f}, {3.80f, .87f, .90f, .89f}, {4.30f, .82f, .90f, .85f}, {4.75f, .84f, .86f, .87f}, {5.10f, .74f, .74f, .76f}, {5.60f, .65f, .65f, .66f}, {6.20f, .58f, .58f, .59f}};
static float s_arm_thin, s_arm_way;                       /* (their own: s_slim is the whole clothes, garment.h) */
static V3 suit_arm(float th, float u) {
    int i = 0;
    while (i < 8 && u > k_suit_arm[i + 1].out) i++;
    const Cuff *g = &k_suit_arm[i];
    const float q = (u - g->out) / (g[1].out - g->out), k = q * q * (3 - 2 * q), c = cosf(th), s = sinf(th);
    const float up = g->up + (g[1].up - g->up) * k, down = g->down + (g[1].down - g->down) * k, wide = g->wide + (g[1].wide - g->wide) * k;
    const float fold = .070f * hump(u, 4.35f, .62f) * sinf(u * 10.5f + 1.6f * s) + .045f * hump(u, 3.05f, .75f) * sinf(3 * th + u * 4.5f) + .040f * hump(u, 4.85f, .28f) * sinf(5 * th);
    const float thin = 1 - s_arm_thin * (1 - smooth(4.6f, 5.2f, u));
    return (V3){s_arm_way * u, 3.95f + c * ((c > 0 ? up : down) * thin + fold), s * (wide * thin + fold)};
}
enum { SUIT_ROWS = 30 };
static Spot suit_sleeve(float a, float b) { return (Spot){suit_arm(2 * PI * a, 1.55f + 4.65f * b), 0, 0}; }
static V3 suit_cloth(float a, float u) {                    /* where the sleeve as made, of flat pieces, is there: what is drawn on it stays on it */
    float x = (a - floorf(a)) * SEG, y = (u - 1.55f) / 4.65f * SUIT_ROWS;
    const float i = floorf(x), j = floorf(y);
    x -= i, y -= j;
    V3 q[2];
    for (int k = 0; k < 2; k++) q[k] = add(mul(suit_sleeve(i / SEG, (j + (float)k) / SUIT_ROWS).p, 1 - x), mul(suit_sleeve((i + 1) / SEG, (j + (float)k) / SUIT_ROWS).p, x));
    return add(mul(q[0], 1 - y), mul(q[1], y));
}
/* a fold drawn: from the turn t0 (0 above, a quarter ahead, a half below) at u0 out to t1 at u1, w wide where it is widest */
static void crease(const float f[5], float w, float off, int color) {
    Strip *s = strip_new(color, PER);
    for (int k = 0; k < PER; k++) {
        const float q = (float)(k >> 1) / SEG, a = f[0] + (f[2] - f[0]) * q, th = 2 * PI * a, u = f[1] + (f[3] - f[1]) * q, e = .01f, wide = sinf(PI * powf(q, .7f));
        const V3 along = sub(suit_arm(th + 2 * PI * (f[2] - f[0]) * e, u + (f[3] - f[1]) * e), suit_arm(th, u)), at = suit_cloth(a, u);
        V3 n = unit(cross(sub(suit_arm(th + e, u), suit_arm(th - e, u)), sub(suit_arm(th, u + e), suit_arm(th, u - e))));
        if (dot(n, sub(at, (V3){at.x, 3.95f, 0})) < 0) n = mul(n, -1);
        s->p[k] = add(add(at, mul(n, off)), mul(unit(cross(n, along)), (k & 1 ? w : -w) * (wide > 0 ? powf(wide, .8f) : 0)));
        s->n[k] = n;
        s->uv[k][0] = s->uv[k][1] = 0;
    }
    wind(s);
    sew(s, sleeve_hang);
}
static void suit_sleeves(float slim, int color, int shade, int line) {
    static const float fold[14][5] = {      /* (the last: how wide) */
        {.25f, 4.28f, .02f, 3.86f, .050f}, {.25f, 4.34f, .01f, 4.62f, .050f}, {.26f, 4.26f, .47f, 3.92f, .045f}, {.26f, 4.36f, .46f, 4.70f, .045f},       /* within the elbow */
        {.62f, 4.12f, .88f, 4.22f, .045f}, {.65f, 4.46f, .86f, 4.40f, .040f},                                                                          /* behind it */
        {.06f, 2.75f, .17f, 3.55f, .055f}, {.34f, 2.70f, .27f, 3.45f, .050f}, {.94f, 2.80f, .82f, 3.60f, .055f}, {.60f, 2.75f, .69f, 3.40f, .050f},       /* down from the shoulder */
        {.12f, 5.12f, .09f, 4.72f, .040f}, {.38f, 5.12f, .40f, 4.78f, .040f}, {.70f, 5.12f, .73f, 4.70f, .040f}, {.93f, 5.12f, .97f, 4.76f, .040f}};      /* into the cuff */
    s_arm_thin = slim;
    for (int d = -1; d <= 1; d += 2) {
        s_arm_way = (float)d;
        sheets(suit_sleeve, 1, SUIT_ROWS, color, d > 0 ? 1.f : -1.f, sleeve_hang);
        for (int i = 0; i < 14; i++) crease(fold[i], fold[i][4] * 1.9f, .022f, shade), crease(fold[i], fold[i][4] * .55f, .038f, line);
    }
}
static void suits(void) {
    if (s_nstrip) return;
    static void (*const make[SUIT_GROWN])(void) = {suit_closed, suit_station, suit_titan, suit_sun, suit_beast, suit_driver, suit_postboy, suit_ranger, suit_monk, suit_nomad, suit_coat_goku, suit_coat_vegeta, suit_ranger_super, suit_none};
    for (int i = 0; i < SUIT_GROWN; i++) {
        const int first = s_nstrip;
        make[i]();
        if (i <= SUIT_BEAST) suit_sleeves(i == SUIT_SPACE ? 0 : .14f, i == SUIT_SUN ? SK_DARK : SK_MAIN, i == SUIT_SUN ? SK_MAIN : SK_SHADE, i == SUIT_SUN ? SK_MAIN : SK_FOLD);
        s_suit[i].at = &s_own[first], s_suit[i].n = s_nstrip - first;
    }
    rt_log("skins: %d strips, %d sewn", s_nstrip, s_nsewn);
}
static void pack_suits(int pack, int who) {
    static uint8_t tried[PACKS][DEMONS];
    if (tried[pack][who]) return;
    tried[pack][who] = 1;
    Strip *to = calloc(PACK_STRIPS, sizeof *to);
    if (!to || !k_make[pack][who]) { free(to); return; }
    const int was = s_nstrip, most = s_most, n = pack_forms(who, pack), i = SUIT_DEMONS + 6 * (DEMONS * pack + who);
    int first[7];
    s_strip = to, s_nstrip = 0, s_most = PACK_STRIPS, s_wave = s_glass = 0;
    for (int k = 0; k < n; k++) {
        first[k] = s_nstrip;
        s_knee = k_fit[k_fit_of[who][k]].knee;
        s_kit = pack, dressed(), s_hat = 0, s_who = who, s_form = k, s_round = pack == PACK_NATAL;
        void (*make)(int) = k_make[pack][who];
        for (unsigned q = 0; q < sizeof k_odd / sizeof *k_odd; q++) if (k_odd[q].pack == pack && k_odd[q].who == who) make = k_odd[q].make;
        s_slim = pack == PACK_NATAL ? who == 15 ? 1 : .88f : 1;
        make(k);
        s_slim = 1;
        if (pack == PACK_NATAL && who == CHR_GOKU && k == 5) ssj4_fur(SK_MAIN);
        if (pack == PACK_NATAL) s_hats[who][k] = (uint8_t)s_hat;
        s_wave = s_glass = 0;
    }
    first[n] = s_nstrip, s_knee = .72f, s_round = 0;
    if (s_nstrip >= PACK_STRIPS) rt_log("skins: pack %d, fighter %d: too many strips", pack, who);
    Strip *const fit = realloc(to, (size_t)(s_nstrip + 1) * sizeof *to);
    if (fit) to = fit;
    for (int k = 0; k < n; k++) s_suit[i + k].at = &to[first[k]], s_suit[i + k].n = first[k + 1] - first[k];
    s_packed[pack][who] = to;
    s_strip = s_own, s_nstrip = was, s_most = most;
}
