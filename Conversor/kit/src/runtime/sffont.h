/* The fight bars' own letters: heavy, leaning, their corners cut, drawn from their outlines at any size with ink round
   them. (only sfhud_draw.h includes it)
   A letter is a few closed shapes, two hexadecimal digits a corner (across, down), 14 tall; a shape inside another is
   its hole. */
static const struct { char c; uint8_t w; const char *d; } k_sff[] = {
    {'A', 11, "022090b2be7e7a4a4e0e 43737747"}, {'B', 11, "0090b2b5a7b9bc9e0e 43737545 48787b4b"},
    {'C', 11, "2090b2b57573434b7b79b9bc9e2e0c02"}, {'D', 11, "0080b3bb8e0e 4363757a6b4b"},
    {'E', 10, "00a0a343458588484babae0e"}, {'F', 10, "00a0a343468689494e0e"},
    {'G', 11, "2090b2b47473434b7b795956b6bc9e2e0c02"}, {'H', 11, "0040457570b0be7e78484e0e"},
    {'I', 4, "00404e0e"}, {'J', 11, "70b0bc9e2e0c08484b7b"}, {'K', 11, "00404570b077be7e494e0e"},
    {'L', 9, "00404b9b9e0e"}, {'M', 14, "004075a0e0eeaea77c474e0e"}, {'N', 12, "00408780c0ce8e474e0e"},
    {'O', 11, "2090b2bc9e2e0c02 43737b4b"}, {'P', 11, "0090b2b799494e0e 43737646"},
    {'Q', 12, "2090b2bbce8e2e0c02 43737b4b"}, {'R', 11, "0090b2b698be7e594a4e0e 43737646"},
    {'S', 11, "2090b2b47473434595b7bc9e2e0c0a4a4b7b78280602"}, {'T', 10, "00a0a3737e3e3303"},
    {'U', 11, "00404b7b70b0bc9e2e0c"}, {'V', 12, "00406980c08e4e"}, {'W', 15, "0040586494a8b0f0ce9e886e3e"},
    {'X', 12, "00406480c087ce8e6a4e0e47"}, {'Y', 12, "00406580c0888e4e48"}, {'Z', 11, "00b0b35bbbbe0e0b6303"},
    {'0', 11, "2090b2bc9e2e0c02 43737b4b"}, {'1', 7, "0330707e3e3506"}, {'2', 11, "022090b2b65bbbbe0e0b7573434505"},
    {'3', 11, "022090b2b5a7b9bc9e2e0c0a4a4b7b78484575734304"}, {'4', 11, "509098b8bb9b9e5e5b0b08 555838"},
    {'5', 11, "00b0b3434595b7bc9e2e0c0a4a4b7b7808"}, {'6', 11, "2090b2b47473434595b7bc9e2e0c02 48787b4b"},
    {'7', 11, "00b0b37e3e7303"}, {'8', 11, "2090b2b5a7b9bc9e2e0c09170502 43737545 48787b4b"},
    {'9', 11, "2090b2bc9e2e0c0a4a4b7b79290702 43737646"}, {'-', 7, "05757808"}, {'.', 4, "0a4a4e0e"}, {'_', 10, "0baaae0e"},
    {'!', 4, "00403919 0b4b4e0e"}, {'\'', 4, "00403515"}, {'/', 9, "50903e0e"}, {'+', 11, "427275b5b8787b4b48080545"},
};
enum { SF_ACUTE = 1, SF_GRAVE, SF_HAT, SF_TILDE, SF_DOTS, SF_CEDILLA };
static int sff_find(char c) { for (unsigned i = 0; i < sizeof k_sff / sizeof *k_sff; i++) if (k_sff[i].c == c) return (int)i; return -1; }
/* the next letter of a UTF-8 text, a capital, its accent apart; 0 at the end, -1 for one there is no shape for */
static int sff_next(const char **s, int *mark) {
    static const char base[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUY**";
    static const uint8_t over[] = {2, 1, 3, 4, 5, 0, 0, 6, 2, 1, 3, 5, 2, 1, 3, 5, 0, 4, 2, 1, 3, 4, 5, 0, 0, 2, 1, 3, 5, 1, 0, 0};
    const uint8_t *p = (const uint8_t *)*s;
    *mark = 0;
    if (!*p) return 0;
    if (*p < 0x80) { *s += 1; const int c = *p >= 'a' && *p <= 'z' ? *p - 32 : *p; return c == ' ' || sff_find((char)c) >= 0 ? c : -1; }
    if (*p != 0xC3 || (p[1] & 0xC0) != 0x80) return -1;
    *s += 2, *mark = over[p[1] & 31];
    return base[p[1] & 31] == '*' ? -1 : base[p[1] & 31];
}
static float sff_width(const char *s) {     /* in the letters' own units; -1: not all of them are here */
    float w = 0;
    int c, mark;
    while ((c = sff_next(&s, &mark))) { if (c < 0) return -1; w += c == ' ' ? 6 : (float)k_sff[sff_find((char)c)].w + 1.6f; }
    return w > 0 ? w - 1.6f : 0;
}
typedef struct { float e[80][4]; int n; } SffPath;
static void sff_add(SffPath *p, const char *d, float x, float y, float k, float kx) {
    static const char hex[] = "0123456789abcdef";
    float at[24][2];
    int n = 0;
    for (;; d++) {
        if (*d && *d != ' ' && n < 24) {
            const char *b = d + 1;
            while (*b == ' ') b++;
            if (!*b) break;
            const float u = (float)(strchr(hex, *d) - hex), v = (float)(strchr(hex, *b) - hex);
            at[n][0] = x + u * kx + (14 - v) * k * .2f, at[n][1] = y + v * k, n++, d = b;
            continue;
        }
        for (int i = 0, j = n - 1; i < n && p->n < 80; j = i++) p->e[p->n][0] = at[j][0], p->e[p->n][1] = at[j][1], p->e[p->n][2] = at[i][0], p->e[p->n][3] = at[i][1], p->n++;
        n = 0;
        if (!*d) return;
    }
}
/* x: its left, middle or right on the screen; y: its top; h: how tall; ink: how far the black goes round it. False: the
   text has something these letters do not */
static int sff_text(float x, float y, const char *s, float h, uint32_t top, uint32_t mid, uint32_t low, float ink, int at, float max) {
    const float units = sff_width(s), k = h / 14;
    if (units < 0) return 0;
    float kx = k;
    if (units * kx > max) kx = max / units;
    const float w = units * kx + 14 * k * .2f;
    x -= at == RIGHT ? w : at == MID ? w / 2 : 0;
    for (int pass = 0; pass < 2; pass++) {              /* all the ink first, so that none lies on a neighbour */
        const char *q = s;
        float px = x;
        int c, mark;
        while ((c = sff_next(&q, &mark)) > 0) {
            if (c == ' ') { px += 6 * kx; continue; }
            const int i = sff_find((char)c);
            SffPath p;
            p.n = 0;
            sff_add(&p, k_sff[i].d, px, y, k, kx);
            const float m = px + ((float)k_sff[i].w / 2 - 5.5f) * kx, u = y - 4.6f * k;
            if (mark == SF_ACUTE) sff_add(&p, "50906333", m, u, k, kx);
            else if (mark == SF_GRAVE) sff_add(&p, "20608353", m, u, k, kx);
            else if (mark == SF_HAT) sff_add(&p, "4070a373524213", m, u, k, kx);
            else if (mark == SF_TILDE) sff_add(&p, "21516271919374533323", m, u, k, kx);
            else if (mark == SF_DOTS) sff_add(&p, "10404313 70a0a373", m, u, k, kx);
            else if (mark == SF_CEDILLA) sff_add(&p, "40706333", m, y + 14.6f * k, k, kx);
            const float up = mark && mark != SF_CEDILLA ? 5 * k : 0, dn = mark == SF_CEDILLA ? 4 * k : 0;
            for (int Y = (int)(y - up - ink - 1); Y < (int)(y + h + dn + ink + 3); Y++)
                for (int X = (int)(px - ink - 1); X < (int)(px + (float)k_sff[i].w * kx + 14 * k * .2f + ink + 3); X++) {
                    const float cx = (float)X + .5f, cy = (float)Y + .5f;
                    float best = 1e9f;
                    int in = 0;
                    for (int j = 0; j < p.n; j++) {
                        const float *e = p.e[j], dx = e[2] - e[0], dy = e[3] - e[1], l = dx * dx + dy * dy;
                        const float t = l > 0 ? clamp01(((cx - e[0]) * dx + (cy - e[1]) * dy) / l) : 0, ax = cx - e[0] - dx * t, ay = cy - e[1] - dy * t;
                        best = fminf(best, ax * ax + ay * ay);
                        if ((e[1] > cy) != (e[3] > cy) && cx < e[0] + (cy - e[1]) * dx / dy) in = !in;
                    }
                    const float d = in ? -sqrtf(best) : sqrtf(best);
                    if (!pass) sf_px(X, Y, RGB(12, 14, 20), clamp01(ink + .5f - d));
                    else {
                        const float v = (cy - y) / h;       /* the drawings' flat tones: a light, the colour, its shade */
                        sf_px(X, Y, sf_mix(sf_mix(top, mid, (v - .30f) * h * .8f), low, (v - .62f) * h * .8f), clamp01(.5f - d));
                    }
                }
            px += ((float)k_sff[i].w + 1.6f) * kx;
        }
    }
    return 1;
}
