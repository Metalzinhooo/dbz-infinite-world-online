/* The pointer's picture: a dragon ball drawn out to a point, one star on it, in big dots like the consoles' own art, with
   dots of half a colour round it so that its edge is soft. Over a thing it turns the gold of a chosen row, pressed it
   lights up. (only app_sdl.c) */
#define CURSOR_HOT .15f
enum { CUR_PLAIN, CUR_OVER, CUR_PRESS, CUR_N };
static float cur_unit(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static void cur_mix(float c[3], const float *to, float t) { for (int i = 0; i < 3; i++) c[i] += (to[i] - c[i]) * cur_unit(t); }
/* out of the drop, in dots (less than 0: in it): a ball of R, its middle D from the tip, and the two lines from the tip to it */
static float cur_drop(float x, float y) {
    const float D = 14.142f, R = 5.7f, s = R / D, c = sqrtf(1 - s * s), u = (x + y) * .70711f, v = fabsf(y - x) * .70711f, along = u * c + v * s;
    return along < 0 ? hypotf(u, v) : along > D * c ? hypotf(u - D, v) - R : v * c - u * s;
}
static float cur_shade(float x, float y) {                            /* 0 its shade, 1 its light: a ball lit from above left */
    const float nx = (x - 10) / 5.7f, ny = (y - 10) / 5.7f, z = 1 - nx * nx - ny * ny, ball = .44f - .24f * nx - .36f * ny + .14f * (z > 0 ? sqrtf(z) : 0),
        tail = .62f - (y - x) * .06f, t = cur_unit(((x + y) * .70711f - 5) / 5);
    return cur_unit(tail + (ball - tail) * t);
}
/* N x N bytes R G B A: every dot of it the same whole number of the screen's, so that none is wider than its neighbour */
static void cursor_draw(uint8_t *px, int n, int kind) {
    static const float ramp[CUR_N][4][3] = {                          /* shade, middle, light, brightest */
        {{186, 56, 14}, {248, 118, 18}, {255, 170, 44}, {255, 214, 112}},
        {{206, 116, 14}, {252, 184, 30}, {255, 216, 72}, {255, 240, 150}},
        {{232, 166, 66}, {255, 220, 118}, {255, 240, 172}, {255, 252, 222}}};
    static const float edge[CUR_N][3] = {{84, 22, 14}, {98, 46, 10}, {120, 66, 20}}, red[2][3] = {{216, 26, 22}, {170, 14, 22}}, white[3] = {255, 252, 232};
    static const char star[7][8] = {"...8...", "..494..", "8999998", ".59995.", "..999..", ".79597.", ".5...5."};      /* how much of a dot is star, 9 all */
    const int dot = n / 25 > 0 ? n / 25 : 1, hot = (int)((float)n * CURSOR_HOT);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++, px += 4) {
            const int a = x < hot ? -9 : (x - hot) / dot, b = y < hot ? -9 : (y - hot) / dot;
            const float i = (float)a, j = (float)b, d = cur_drop(i, j), all = cur_unit(1.35f - d), dark = .34f * cur_unit((2.4f - cur_drop(i - 1, j - 1.4f)) / 2);
            float c[3], in[3], l = floorf(cur_shade(i, j) * 9 + .5f) / 3;                      /* ten shades */
            const int k = l >= 3 ? 2 : (int)l;
            memcpy(in, ramp[kind][k], sizeof in), cur_mix(in, ramp[kind][k + 1], l - (float)k);
            if (a >= 7 && a < 14 && b >= 7 && b < 14 && star[b - 7][a - 7] != '.') cur_mix(in, red[b > 10], (float)(star[b - 7][a - 7] - '0') / 9);
            if ((a == 7 && b == 6) || (a == 6 && b == 7)) cur_mix(in, white, .55f);
            if (a == 6 && b == 6) cur_mix(in, white, .95f);                                      /* the light on it */
            memcpy(c, edge[kind], sizeof c), cur_mix(c, in, .25f - d * .9f);                   /* its edge, let into it by halves */
            const float sum = all + dark * (1 - all);
            for (int q = 0; q < 3; q++) px[q] = (uint8_t)(sum > 0 ? c[q] * all / sum + .5f : 0);
            px[3] = (uint8_t)(sum * 255 + .5f);
        }
}
