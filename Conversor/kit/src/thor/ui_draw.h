/* What thor/ui.c draws with: shapes and letters in plain memory, UI_W x UI_H, bytes R G B A. (only ui.c includes it) */
#define RGB(r, g, b) ((uint32_t)(0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r)))
enum { LEFT, MID, RIGHT };
#define C_WHITE RGB(255, 255, 255)
#define C_SOFT RGB(190, 204, 226)
#define C_DIM RGB(118, 136, 164)
#define C_INK RGB(13, 20, 30)
#define C_CELL RGB(17, 26, 38)
#define C_VALUE RGB(45, 62, 88)
#define C_PANEL RGB(30, 44, 62)
#define C_SKY RGB(64, 160, 255)
#define C_FRAME RGB(236, 92, 20)
#define C_GOLD RGB(255, 206, 60)
#define C_GREEN RGB(86, 214, 104)
#define C_RED RGB(255, 96, 84)

static uint32_t s_buf[2][UI_W * UI_H], *U = s_buf[0];

static inline uint32_t mix(uint32_t d, uint32_t s, uint32_t a) {
    uint32_t rb = ((s & 0xFF00FFu) * a + (d & 0xFF00FFu) * (255 - a) + 0x800080u) >> 8 & 0xFF00FFu;
    uint32_t g = ((s & 0xFF00u) * a + (d & 0xFF00u) * (255 - a) + 0x8000u) >> 8 & 0xFF00u;
    return 0xFF000000u | rb | g;
}
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void dot(int x, int y, uint32_t c, uint32_t a) { if (x >= 0 && y >= 0 && x < UI_W && y < UI_H && a) U[y * UI_W + x] = a >= 255 ? c | 0xFF000000u : mix(U[y * UI_W + x], c, a); }
/* round corners, one colour to another down it, and an edge of lw */
static void box(int x, int y, int w, int h, float r, uint32_t top, uint32_t low, uint32_t a, uint32_t line, float lw) {
    if (a == 255 && lw <= 0) line = 0;
    for (int j = 0; j < h; j++) {
        if (y + j < 0 || y + j >= UI_H) continue;
        uint32_t c = top == low ? top : mix(top, low, (uint32_t)(255 * j / (h > 1 ? h - 1 : 1))), *row = U + (y + j) * UI_W;
        int in = (float)j >= r + lw + 1 && (float)j < (float)h - r - lw - 1, e = (int)(in ? lw + 1 : r + lw + 1);
        for (int i = 0; i < w; i++) {
            if (x + i < 0 || x + i >= UI_W) continue;
            uint32_t *p = row + x + i;
            if (i >= e && i < w - e && (float)j >= lw + 1 && (float)j < (float)h - lw - 1) {
                if (!a) { i = w - e - 1; continue; }
                *p = a == 255 ? c : mix(*p, c, a);
                continue;
            }
            float qx = fabsf((float)i + .5f - (float)w / 2) - (float)w / 2 + r, qy = fabsf((float)j + .5f - (float)h / 2) - (float)h / 2 + r;
            float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, d = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - r, k = clamp01(.5f - d);
            if (k <= 0) continue;
            uint32_t q = mix(*p, c, a);
            if (lw > 0) q = mix(q, line, (uint32_t)(255 * clamp01(d + lw + .5f)));
            *p = mix(*p, q, (uint32_t)(255 * k));
        }
    }
}
static void disc(float cx, float cy, float r, uint32_t top, uint32_t low, uint32_t line, float lw) {
    for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
        for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy, d = sqrtf(dx * dx + dy * dy);
            if (d > r + .5f) continue;
            uint32_t c = mix(top, low, (uint32_t)(255 * clamp01((dy / r + 1) / 2)));
            if (lw > 0) c = mix(c, line, (uint32_t)(255 * clamp01(d - r + lw + .5f)));
            dot(x, y, c, (uint32_t)(255 * clamp01(r + .5f - d)));
        }
}
/* a shape of straight sides, its points round 0,0 to 1 */
static void poly(const float (*p)[2], int n, float cx, float cy, float k, uint32_t c) {
    for (int y = (int)(cy - k - 1); y <= (int)(cy + k + 1); y++)
        for (int x = (int)(cx - k - 1); x <= (int)(cx + k + 1); x++) {
            int in = 0;
            for (int q = 0; q < 16; q++) {
                float u = ((float)x + (float)(q & 3) / 4 + .125f - cx) / k, v = ((float)y + (float)(q >> 2) / 4 + .125f - cy) / k;
                int o = 0;
                for (int i = 0, j = n - 1; i < n; j = i++)
                    if ((p[i][1] > v) != (p[j][1] > v) && u < (p[j][0] - p[i][0]) * (v - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) o = !o;
                in += o;
            }
            dot(x, y, c, (uint32_t)(in * 255 / 16));
        }
}
static void star(float cx, float cy, float r, uint32_t c) {
    float p[10][2];
    for (int i = 0; i < 10; i++) { float a = (float)i * .6283185f - 1.5707963f, k = i & 1 ? .42f : 1; p[i][0] = cosf(a) * k, p[i][1] = sinf(a) * k; }
    poly((const float (*)[2])p, 10, cx, cy, r, c);
}
static void arrow(float cx, float cy, float r, int right, uint32_t c) {
    const float p[3][2] = {{right ? -.55f : .55f, -.85f}, {right ? .7f : -.7f, 0}, {right ? -.55f : .55f, .85f}};
    poly(p, 3, cx, cy, r, c);
}
static void ball(float cx, float cy, float r) {          /* a dragon ball */
    disc(cx, cy, r, RGB(255, 196, 70), RGB(236, 112, 14), RGB(120, 50, 0), 1.2f);
    star(cx, cy + .3f, r * .52f, RGB(206, 24, 20));
    disc(cx - r * .38f, cy - r * .42f, r * .2f, RGB(255, 246, 214), RGB(255, 240, 190), 0, 0);
}
static void img(const Img *m, int x, int y, uint32_t al) {
    for (int j = 0; m && j < m->h; j++)
        for (int i = 0; y + j >= 0 && y + j < UI_H && i < m->w; i++) {
            uint32_t s = m->px[j * m->w + i];
            if (s >> 24) dot(x + i, y + j, s, (s >> 24) * al / 255);
        }
}

/* ---- letters: the panel's font (font.bin: 95 of 48 x 60, 4 bits of fill and 4 of outline; the capitals from row 17 to 45),
   and the Latin-1 letters made of them with a mark drawn over. Each size is made once, by averages. */
extern const uint8_t k_thor_font[];
enum { FW = 48, FH = 60, SIZES = 16 };
typedef struct { int w, h; float adv; uint8_t *px; } Glyph;             /* px: fill, then outline */
static struct { int size; uint32_t used; Glyph g[224]; } s_font[SIZES];
static uint32_t s_draws;
static void mark_line(float *o, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
    for (int y = 0; y < FH; y++)
        for (int x = 0; x < FW; x++) {
            float px = (float)x + .5f - x0, py = (float)y + .5f - y0, t = l > 0 ? clamp01((px * dx + py * dy) / l) : 0, e = hypotf(px - t * dx, py - t * dy);
            float f = clamp01(2.6f - e), b = clamp01(6.2f - e);
            if (f > o[y * FW + x]) o[y * FW + x] = f;
            if (b > o[FW * FH + y * FW + x]) o[FW * FH + y * FW + x] = b;
        }
}
static void cell(int code, float *o, float *adv) {
    static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo-ouuuuypy", sign[] = "`'^~:o ,`'^:`'^: ~`'^~: /`'^:'  `'^~:o ,`'^:`'^: ~`'^~: /`'^:' :";
    int ch = code, m = 0, flip = 0;
    if (code >= 0xc0) ch = base[code - 0xc0], m = sign[code - 0xc0];
    else if (code == 0xa1) ch = '!', flip = 1;
    else if (code == 0xbf) ch = '?', flip = 1;
    else if (code >= 127) m = code == 0xba || code == 0xb0 ? 'o' : 0, ch = m ? ' ' : '\'';
    const uint8_t *g = k_thor_font + 95 + (ch - 32) * FW * FH;
    int low = ch >= 'a' && ch <= 'z', x0 = FW, x1 = 0;
    *adv = (float)k_thor_font[ch - 32] + (ch == ' ' && m ? 4 : 0);
    for (int y = 0; y < FH; y++)
        for (int x = 0; x < FW; x++) {
            int sy = flip ? 68 - y : y, sx = flip ? (int)*adv + 9 - x : x;
            uint8_t v = sy >= 0 && sy < FH && sx >= 0 && sx < FW && !(ch == 'i' && m && sy < 23) ? g[sy * FW + sx] : 0;
            o[y * FW + x] = (float)(v >> 4) / 15, o[FW * FH + y * FW + x] = (float)(v & 15) / 15;
            if (v >> 4 > 7) { if (x < x0) x0 = x; if (x > x1) x1 = x; }
        }
    if (!m || m == ' ' || m == '/') return;
    float c = x1 > x0 ? (float)(x0 + x1 + 1) / 2 : 13, b = low ? 20 : 12, t = b - 8;
    if (m == '\'') mark_line(o, c - 2, b, c + 4, t);
    else if (m == '`') mark_line(o, c + 2, b, c - 4, t);
    else if (m == '^') mark_line(o, c - 6, b, c, t + 1), mark_line(o, c, t + 1, c + 6, b);
    else if (m == ':') mark_line(o, c - 5.5f, b - 2, c - 5.5f, b - 2), mark_line(o, c + 5.5f, b - 2, c + 5.5f, b - 2);
    else if (m == '~') mark_line(o, c - 8, b - 1, c - 4, t + 3), mark_line(o, c - 4, t + 3, c + 3, b - 2), mark_line(o, c + 3, b - 2, c + 8, t + 2);
    else if (m == ',') mark_line(o, c + 1, 45, c - .5f, 50), mark_line(o, c - .5f, 50, c + 3, 53), mark_line(o, c + 3, 53, c - 3, 56);
    else if (m == 'o')
        for (int i = 0; i < 8; i++) {
            float a = (float)i * .7854f, q = a + .7854f, y = ch == ' ' ? 22 : b - 4;
            mark_line(o, c + 3.6f * cosf(a), y + 3.6f * sinf(a), c + 3.6f * cosf(q), y + 3.6f * sinf(q));
        }
}
static const Glyph *glyph(int size, int code) {           /* size: the capitals' height */
    int at = 0;
    for (int i = 0; i < SIZES; i++) { if (s_font[i].size == size) { at = i; break; } if (s_font[i].used < s_font[at].used) at = i; }
    if (s_font[at].size != size) {
        for (int i = 0; i < 224; i++) free(s_font[at].g[i].px);
        memset(&s_font[at], 0, sizeof s_font[at]);
        s_font[at].size = size;
    }
    s_font[at].used = s_draws;
    Glyph *g = &s_font[at].g[code - 32];
    if (g->px) return g;
    float k = (float)size / 29.0f;
    static float o[2 * FW * FH];
    cell(code, o, &g->adv);
    g->adv *= k, g->w = (int)ceilf(FW * k) + 1, g->h = (int)ceilf(FH * k) + 1;
    g->px = malloc((size_t)(2 * g->w * g->h));
    for (int l = 0; l < 2 && g->px; l++)
        for (int y = 0; y < g->h; y++)
            for (int x = 0; x < g->w; x++) {
                float a = (float)x / k, b = (float)(x + 1) / k, c = (float)y / k, d = (float)(y + 1) / k, sum = 0, all = (b - a) * (d - c);
                for (int j = (int)c; j < d && j < FH; j++)
                    for (int i = (int)a; i < b && i < FW; i++)
                        sum += o[l * FW * FH + j * FW + i] * (fminf(b, (float)i + 1) - fmaxf(a, (float)i)) * (fminf(d, (float)j + 1) - fmaxf(c, (float)j));
                g->px[(l * g->h + y) * g->w + x] = (uint8_t)(255 * clamp01(sum / all) + .5f);
            }
    return g;
}
static int code_of(char c) { uint8_t u = (uint8_t)c; return u < 32 || u == 127 ? 32 : u; }
static float text_w(const char *s, int size) {
    float w = 0;
    for (; *s; s++) w += glyph(size, code_of(*s))->adv;
    return w;
}
/* y: the middle of the capitals; max: closed up to this, 0 as it is */
static void text(float x, float y, const char *s, int size, uint32_t c, int at, int max) {
    s_draws++;
    while (max && size > 9 && text_w(s, size) > (float)max) size--;
    float k = (float)size / 29.0f, w = text_w(s, size);
    x -= at == MID ? w / 2 : at == RIGHT ? w : 0;
    int top = (int)(y - (float)size / 2 - 17 * k + .5f);
    for (int l = 1; l >= 0; l--) {
        float cx = x - 8 * k + 1;
        for (const char *p = s; *p; p++) {
            const Glyph *g = glyph(size, code_of(*p));
            int gx = (int)floorf(cx + .5f);
            for (int j = 0; j < g->h && g->px; j++)
                for (int i = 0; i < g->w; i++) {
                    int v = g->px[(l * g->h + j) * g->w + i];
                    if (v) dot(gx + i, top + j, l ? C_INK : c, (uint32_t)(l ? v * 3 / 4 : v));
                }
            cx += g->adv;
        }
    }
}
static int wrap(float x, float y, const char *s, int size, uint32_t c, int w, int lead, int at) {   /* lines cut at the spaces; how many */
    char l[160];
    int n = 0;
    while (*s && n < 12) {
        int end = 0, best = 0;
        for (; s[end] && s[end] != '\n' && end < 158; end++)
            if (s[end] == ' ') { snprintf(l, sizeof l, "%.*s", end, s); if (text_w(l, size) > (float)w && best) break; best = end; }
        if (!s[end] || s[end] == '\n') { snprintf(l, sizeof l, "%.*s", end, s); if (text_w(l, size) <= (float)w || !best) best = end; }
        snprintf(l, sizeof l, "%.*s", best, s);
        text(x, y + (float)(n++ * lead), l, size, c, at, w);
        s += best;
        while (*s == ' ' || *s == '\n') s++;
    }
    return n;
}
static const char *fmt(const char *f, ...) {
    static char t[16][160];
    static int k;
    char *o = t[k = (k + 1) & 15];
    va_list ap;
    va_start(ap, f);
    vsnprintf(o, sizeof t[0], f, ap);
    va_end(ap);
    return o;
}
static const char *money(int n) {                        /* 12.345 */
    char d[16], o[24];
    int l = snprintf(d, sizeof d, "%d", n), k = 0;
    for (int i = 0; i < l; i++) { o[k++] = d[i]; if (i < l - 1 && d[i] != '-' && (l - 1 - i) % 3 == 0) o[k++] = '.'; }
    o[k] = 0;
    return fmt("%s", o);
}
