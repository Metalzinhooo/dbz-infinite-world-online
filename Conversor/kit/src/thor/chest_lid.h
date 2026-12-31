/* A chest between shut and open: its lid turns on its hinge. There are only the two pictures of each (chest_art.h), but all were
   drawn by one camera and with one box: the lid is taken as planes (its front, its side, its top, its inside), and each plane
   is laid where the turned lid has it. Until its top is seen from the edge they come from the shut picture, after that from the
   open one. (only ui.c includes it) */
typedef struct { float x, y; } L2;
static const L2 k_lid_at = {80, 107}, k_lid_e = {135, 24}, k_lid_f = {-47, 31}, k_lid_u = {0, -91};      /* the hinge's left end; along it; the depth; the height as long as the depth */
#define LID_OPEN 1.222f                                    /* how far it is open in the open picture: 70 degrees */
#define LID_EDGE .328f                                     /* seen from the edge */
static L2 lid_v(float t) { return (L2){k_lid_f.x * cosf(t) + k_lid_u.x * sinf(t), k_lid_f.y * cosf(t) + k_lid_u.y * sinf(t)}; }      /* to its free edge */
static L2 lid_n(float t) { return (L2){k_lid_u.x * cosf(t) - k_lid_f.x * sinf(t), k_lid_u.y * cosf(t) - k_lid_f.y * sinf(t)}; }      /* out of its top */
/* a plane: from o, along p and q; where in the picture it is taken from, where it goes */
typedef struct { L2 o, p, q, to, tp, tq; float p0, p1, q0, q1; } LidPlane;
static uint32_t lid_take(const uint32_t *px, int w, int h, float x, float y) {
    const int xi = (int)floorf(x), yi = (int)floorf(y), fx = (int)((x - (float)xi) * 256), fy = (int)((y - (float)yi) * 256);
    uint32_t a = 0, c[3] = {0, 0, 0};
    for (int k = 0; k < 4; k++) {
        const int X = xi + (k & 1), Y = yi + (k >> 1);
        if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
        const uint32_t q = px[Y * w + X], m = (q >> 24) * (uint32_t)((k & 1 ? fx : 256 - fx) * (k >> 1 ? fy : 256 - fy)) >> 8;
        a += m;
        for (int i = 0; i < 3; i++) c[i] += (q >> 8 * i & 255) * m;
    }
    if (a < 128) return 0;
    return c[0] / a | c[1] / a << 8 | c[2] / a << 16 | (a >> 8 > 255 ? 255 : a >> 8) << 24;
}
static void lid_over(uint32_t *d, uint32_t s) {
    const uint32_t a = s >> 24, b = *d >> 24;
    if (!a) return;
    if (a > 252 || !b) { *d = s; return; }
    const uint32_t all = a * 255 + b * (255 - a);
    uint32_t o = (all / 255) << 24;
    for (int i = 0; i < 24; i += 8) o |= ((s >> i & 255) * a * 255 + (*d >> i & 255) * b * (255 - a)) / all << i;
    *d = o;
}
/* thick: of the lid, a part of its depth. to: as large as the pictures */
static void lid_turn(const uint32_t *shut, const uint32_t *open, int w, int h, float thick, float t, uint32_t *to) {
    const L2 at = k_lid_at, e = k_lid_e;
    const int late = t > LID_EDGE;
    const float t0 = late ? LID_OPEN : 0;
    const L2 v0 = lid_v(t0), n0 = lid_n(t0), v = lid_v(t), n = lid_n(t);
    const uint32_t *from = late ? open : shut;
#define SUM(a, b, k) ((L2){(a).x + (b).x * (k), (a).y + (b).y * (k)})
    LidPlane p[4]; int planes = 0;
    if (late) {                                            /* the inside; above its free edge the front; the side */
        p[planes++] = (LidPlane){SUM(at, e, 1), v0, n0, SUM(at, e, 1), v, n, 0, 1, 0, 9};
        p[planes++] = (LidPlane){at, e, v0, at, e, v, -.5f, 1, 0, 1};
        p[planes++] = (LidPlane){SUM(at, v0, 1), e, n0, SUM(at, v, 1), e, n, -.5f, 1.5f, 0, 9};
    } else {                                               /* what stands on it; its top; its side; its front */
        p[planes++] = (LidPlane){SUM(at, n0, thick), e, n0, SUM(at, n, thick), e, n, -.6f, 1.6f, 0, 9};
        p[planes++] = (LidPlane){SUM(at, n0, thick), e, v0, SUM(at, n, thick), e, v, -.6f, 1.6f, 0, 1};
        p[planes++] = (LidPlane){SUM(at, e, 1), v0, n0, SUM(at, e, 1), v, n, -.12f, 1, 0, thick};
        p[planes++] = (LidPlane){SUM(at, v0, 1), e, n0, SUM(at, v, 1), e, n, -.12f, 1, 0, thick};
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float X = (float)x + .5f, Y = (float)y + .5f, rim = X < at.x ? at.y + (X - at.x) * k_lid_f.y / k_lid_f.x : X < at.x + e.x ? at.y + (X - at.x) * e.y / e.x : at.y + e.y;
        uint32_t c = Y > rim ? open[y * w + x] : 0;
        if (c >> 24 && c >> 24 < 236) c = (c & 0xFFFFFFu) | (uint32_t)((float)(c >> 24) * (t < LID_OPEN ? t * t / (LID_OPEN * LID_OPEN) : 1)) << 24;      /* (its light comes with the lid) */
        for (int k = 0; k < planes; k++) {
            const LidPlane *l = &p[k];
            const float det = l->tp.x * l->tq.y - l->tp.y * l->tq.x, dx = X - l->to.x, dy = Y - l->to.y;
            if (fabsf(det) < 40) continue;                 /* (from the edge: nothing of it is seen) */
            const float a = (dx * l->tq.y - dy * l->tq.x) / det, b = (dy * l->tp.x - dx * l->tp.y) / det;
            if (a < l->p0 || a > l->p1 || b < l->q0 || b > l->q1) continue;
            const float sx = l->o.x + a * l->p.x + b * l->q.x, sy = l->o.y + a * l->p.y + b * l->q.y;
            lid_over(&c, lid_take(from, w, h, sx - .5f, sy - .5f));
        }
        to[y * w + x] = c;
    }
#undef SUM
}
