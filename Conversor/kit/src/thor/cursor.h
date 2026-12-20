/* The pointer's picture: a blade of blue steel, cut along its middle and rimmed in gold; ki at its point over a thing,
   and flaring as it presses. Drawn at any size, N x N bytes R G B A; the tip at CURSOR_HOT of it. (only app_sdl.c) */
#define CURSOR_HOT .17f
enum { CUR_PLAIN, CUR_OVER, CUR_PRESS, CUR_N };
/* how far inside the blade a place is (less than 0: outside); along it and across */
static float cur_blade(float x, float y, float *along, float *across) {
    static const float p[4][2] = {{0, 0}, {45, 15.5f}, {34.5f, 0}, {45, -15.5f}};
    const float u = x * .68f + y * .733f, v = -x * .733f + y * .68f;
    float d = 1e9f;
    int in = 0;
    for (int i = 0, j = 3; i < 4; j = i++) {
        const float ex = p[j][0] - p[i][0], ey = p[j][1] - p[i][1], wx = u - p[i][0], wy = v - p[i][1];
        float t = (wx * ex + wy * ey) / (ex * ex + ey * ey);
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float q = hypotf(wx - ex * t, wy - ey * t);
        if (q < d) d = q;
        if ((p[i][1] > v) != (p[j][1] > v) && u < ex * (v - p[i][1]) / ey + p[i][0]) in = !in;
    }
    *along = u, *across = v;
    return in ? d : -d;
}
static void cur_mix(float c[3], const float *to, float t) { for (int i = 0; i < 3; i++) c[i] += (to[i] - c[i]) * (t < 0 ? 0 : t > 1 ? 1 : t); }
static void cur_at(int kind, float x, float y, float c[4]) {          /* the tip at 0,0, the picture 64 wide */
    static const float ink[3] = {.02f, .03f, .08f}, gold[3] = {1, .80f, .36f}, bronze[3] = {.62f, .38f, .08f}, ice[3] = {.80f, .93f, 1},
        blue[3] = {.20f, .46f, .86f}, deep[3] = {.05f, .16f, .44f}, night[3] = {.03f, .08f, .25f}, ki[3] = {1, .86f, .42f}, white[3] = {1, 1, .94f};
    float u, v, a, b;
    const float d = cur_blade(x, y, &u, &v), s = cur_blade(x - 1.8f, y - 2.8f, &a, &b);
    memcpy(c, ink, sizeof ink);
    c[3] = .42f * (s > 0 ? 1 : s > -4.5f ? 1 + s / 4.5f : 0);         /* its shadow */
    if (kind != CUR_PLAIN) {                                          /* ki round the point */
        const float r = hypotf(x, y), big = kind == CUR_PRESS ? 10.8f : 8.5f, g = r < big ? (1 - r / big) * (kind == CUR_PRESS ? 1.5f : 1) : 0;
        const float all = c[3] + (1 - c[3]) * (g > 1 ? 1 : g);
        if (all > 0) cur_mix(c, ki, (g > 1 ? 1 : g) / all);
        c[3] = all;
    }
    if (d < -1.5f) return;
    c[3] = 1, memcpy(c, ink, sizeof ink);
    if (d < .1f) return;
    if (d < 1.9f) { memcpy(c, v > 0 ? gold : bronze, sizeof ink); cur_mix(c, v > 0 ? bronze : gold, v > 0 ? (u - 22) / 34 : .35f - u / 60); return; }
    if (d < 2.5f) return;
    if (v > 0) { memcpy(c, ice, sizeof ink); cur_mix(c, blue, u / 30); cur_mix(c, deep, (u - 30) / 22); }   /* the side the light is on */
    else { memcpy(c, blue, sizeof ink); cur_mix(c, deep, u / 22); cur_mix(c, night, (u - 22) / 18); }
    if (fabsf(v) < .55f) cur_mix(c, ice, .75f - u / 70);
    if (kind != CUR_PLAIN) cur_mix(c, kind == CUR_PRESS ? white : ki, (kind == CUR_PRESS ? .95f : .7f) - u / (kind == CUR_PRESS ? 26.f : 18.f));
}
static void cursor_draw(uint8_t *px, int n, int kind) {
    const float s = 64.f / (float)n;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++, px += 4) {
            float sum[4] = {0};
            for (int q = 0; q < 16; q++) {
                float c[4];
                cur_at(kind, ((float)x + (float)(q & 3) / 4 + .125f) * s - 64 * CURSOR_HOT, ((float)y + (float)(q >> 2) / 4 + .125f) * s - 64 * CURSOR_HOT, c);
                for (int i = 0; i < 3; i++) sum[i] += c[i] * c[3];
                sum[3] += c[3];
            }
            for (int i = 0; i < 3; i++) px[i] = (uint8_t)(sum[3] > 0 ? sum[i] / sum[3] * 255 + .5f : 0);
            px[3] = (uint8_t)(sum[3] / 16 * 255 + .5f);
        }
}
