/* The "Classic" fight bars: as the arcade fighters of the nineties drew theirs, in big dots. The health yellow over red
   and draining to a K.O. between the two, the time under it, a thin gauge that fills as he tires; the ki in the bottom
   corners, its bars counted by a number. (only sfhud_draw.h includes it)
   All of it is drawn in dots of 3 x 3; across, dots are counted from the middle of the screen: -213 to 212. */
enum { SFC = 3, SFC_FW = 32, SFC_FH = 30 };                 /* a dot; his picture, in dots */
static void sfc_dot(int x, int y, uint32_t c) {
    x = UI_W / 2 + x * SFC, y *= SFC;
    if (x < 0 || y < 0 || x + SFC > UI_W || y + SFC > UI_H) return;
    for (int j = 0; j < SFC; j++) for (int i = 0; i < SFC; i++) U[(y + j) * UI_W + x + i] = c | 0xFF000000u;
}
/* u: dots from the middle outwards, on the side being drawn */
static void sfc_box(int u0, int u1, int v0, int v1, uint32_t c) {
    for (int v = v0; v < v1; v++) for (int u = u0; u < u1; u++) sfc_dot(s_sf_side ? u : -1 - u, v, c);
}
#define SFC_INK RGB(10, 8, 16)
/* the small letters: 8 x 7, a bit a dot */
static const struct { char c; uint8_t r[7]; } k_sfc[] = {
    {'0', {0x7c, 0xc6, 0xce, 0xd6, 0xe6, 0xc6, 0x7c}}, {'1', {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7e}}, {'2', {0x7c, 0xc6, 0x0e, 0x3c, 0x78, 0xe0, 0xfe}},
    {'3', {0x7e, 0x0c, 0x18, 0x3c, 0x06, 0xc6, 0x7c}}, {'4', {0x1c, 0x3c, 0x6c, 0xcc, 0xfe, 0x0c, 0x0c}}, {'5', {0xfc, 0xc0, 0xfc, 0x06, 0x06, 0xc6, 0x7c}},
    {'6', {0x3c, 0x60, 0xc0, 0xfc, 0xc6, 0xc6, 0x7c}}, {'7', {0xfe, 0xc6, 0x0c, 0x18, 0x30, 0x30, 0x30}}, {'8', {0x7c, 0xc6, 0xc6, 0x7c, 0xc6, 0xc6, 0x7c}},
    {'9', {0x7c, 0xc6, 0xc6, 0x7e, 0x06, 0x0c, 0x78}}, {'A', {0x38, 0x6c, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6}}, {'B', {0xfc, 0xc6, 0xc6, 0xfc, 0xc6, 0xc6, 0xfc}},
    {'C', {0x3c, 0x66, 0xc0, 0xc0, 0xc0, 0x66, 0x3c}}, {'D', {0xf8, 0xcc, 0xc6, 0xc6, 0xc6, 0xcc, 0xf8}}, {'E', {0xfe, 0xc0, 0xc0, 0xfc, 0xc0, 0xc0, 0xfe}},
    {'F', {0xfe, 0xc0, 0xc0, 0xfc, 0xc0, 0xc0, 0xc0}}, {'G', {0x3e, 0x60, 0xc0, 0xce, 0xc6, 0x66, 0x3e}}, {'H', {0xc6, 0xc6, 0xc6, 0xfe, 0xc6, 0xc6, 0xc6}},
    {'I', {0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e}}, {'J', {0x06, 0x06, 0x06, 0x06, 0x06, 0xc6, 0x7c}}, {'K', {0xc6, 0xcc, 0xd8, 0xf0, 0xf8, 0xdc, 0xce}},
    {'L', {0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xfe}}, {'M', {0xc6, 0xee, 0xfe, 0xfe, 0xd6, 0xc6, 0xc6}}, {'N', {0xc6, 0xe6, 0xf6, 0xfe, 0xde, 0xce, 0xc6}},
    {'O', {0x7c, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c}}, {'P', {0xfc, 0xc6, 0xc6, 0xc6, 0xfc, 0xc0, 0xc0}}, {'Q', {0x7c, 0xc6, 0xc6, 0xc6, 0xde, 0xcc, 0x7a}},
    {'R', {0xfc, 0xc6, 0xc6, 0xce, 0xf8, 0xdc, 0xce}}, {'S', {0x78, 0xcc, 0xc0, 0x7c, 0x06, 0xc6, 0x7c}}, {'T', {0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18}},
    {'U', {0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0xc6, 0x7c}}, {'V', {0xc6, 0xc6, 0xc6, 0xee, 0x7c, 0x38, 0x10}}, {'W', {0xc6, 0xc6, 0xd6, 0xfe, 0xfe, 0xee, 0xc6}},
    {'X', {0xc6, 0xee, 0x7c, 0x38, 0x7c, 0xee, 0xc6}}, {'Y', {0x66, 0x66, 0x66, 0x3c, 0x18, 0x18, 0x18}}, {'Z', {0xfe, 0x0e, 0x1c, 0x38, 0x70, 0xe0, 0xfe}},
    {'-', {0, 0, 0, 0x7e, 0, 0, 0}}, {'.', {0, 0, 0, 0, 0, 0x60, 0x60}}, {'_', {0, 0, 0, 0, 0, 0, 0xfe}}, {'!', {0x38, 0x38, 0x38, 0x30, 0x30, 0, 0x30}},
    {'\'', {0x30, 0x30, 0x60, 0, 0, 0, 0}}, {'/', {0x06, 0x0c, 0x18, 0x30, 0x60, 0xc0, 0x80}}, {'+', {0, 0x18, 0x18, 0x7e, 0x18, 0x18, 0}}};
static const uint8_t k_sfc_mark[7][2] = {{0, 0}, {0x0c, 0x18}, {0x60, 0x30}, {0x38, 0x6c}, {0x76, 0xdc}, {0x6c, 0x6c}, {0x18, 0x30}};   /* sffont.h's accents */
/* at: which end of it x is. Two colours, the upper half's and the lower's */
static void sfc_word(int x, int y, const char *s, uint32_t top, uint32_t low, int at) {
    if (sff_width(s) < 0) { text((float)(UI_W / 2 + x * SFC), (float)(y * SFC + 11), s, 20, low, at, 360); return; }   /* (letters there are no dots for) */
    int n = 0, c, mark;
    for (const char *q = s; sff_next(&q, &mark); ) n++;
    x -= at == RIGHT ? n * 8 - 1 : at == MID ? n * 4 : 0;
    for (int pass = 0; pass < 2; pass++) {
        const char *q = s;
        for (int i = 0; (c = sff_next(&q, &mark)); i++) {
            uint8_t r[12] = {0};
            for (unsigned g = 0; g < sizeof k_sfc / sizeof *k_sfc; g++) if (k_sfc[g].c == c) memcpy(r + 3, k_sfc[g].r, 7);
            if (mark == SF_CEDILLA) r[10] = k_sfc_mark[6][0], r[11] = k_sfc_mark[6][1]; else r[0] = k_sfc_mark[mark][0], r[1] = k_sfc_mark[mark][1];
            for (int v = 0; v < 12; v++) for (int u = 0; u < 8; u++) if (r[v] >> (7 - u) & 1) {
                if (pass) sfc_dot(x + i * 8 + u, y + v - 3, v < 6 ? top : low);
                else for (int j = -1; j < 2; j++) for (int k = -1; k < 2; k++) sfc_dot(x + i * 8 + u + k, y + v - 3 + j, SFC_INK);
            }
        }
    }
}
/* the big ones: sffont.h's outlines taken a dot a unit, 14 tall. rim: a colour between them and the ink, 0 none */
static int sfc_in(const char *d, float x, float y) {
    static const char hex[] = "0123456789abcdef";
    float p[24][2];
    int in = 0, n = 0;
    for (;; d++) {
        if (*d && *d != ' ' && n < 24) { p[n][0] = (float)(strchr(hex, d[0]) - hex), p[n][1] = (float)(strchr(hex, d[1]) - hex), n++, d++; continue; }
        for (int i = 0, j = n - 1; i < n; j = i++)
            if ((p[i][1] > y) != (p[j][1] > y) && x < p[i][0] + (y - p[i][1]) * (p[j][0] - p[i][0]) / (p[j][1] - p[i][1])) in = !in;
        n = 0;
        if (!*d) return in;
    }
}
static void sfc_big(int x, int y, const char *s, uint32_t top, uint32_t mid, uint32_t low, uint32_t rim) {
    int w = -1;
    for (const char *q = s; *q; q++) w += k_sff[sff_find(*q)].w + 1;
    x -= w / 2;
    for (int pass = rim ? 0 : 1; pass < 3; pass++) {
        int at = x;
        for (const char *q = s; *q; q++) {
            const int g = sff_find(*q), r = pass == 2 ? 0 : pass == 0 ? 2 : 1;
            for (int v = 0; v < 14; v++) for (int u = 0; u < k_sff[g].w; u++) if (sfc_in(k_sff[g].d, (float)u + .5f, (float)v + .5f)) {
                for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (abs(i) + abs(j) < 2 * r || !r)
                    sfc_dot(at + u + i, y + v + j, pass == 2 ? v < 5 ? top : v < 10 ? mid : low : pass == 0 || !rim ? SFC_INK : rim);
            }
            at += k_sff[g].w + 1;
        }
    }
}
/* his portrait (preview.h's preview_pixel, made once from the player's own disc), in dots of 2 x 2, over a glow of his side's
   colour; x, y: its corner on the screen. Drawn looking right: the second player's mirrored. Until it is there, the glow */
static struct { int who, ready; uint32_t px[PREVIEW_W * PREVIEW_H]; } s_sfc_face[2];
static int sfc_faces(const SfHud *h) {                    /* to be called for each picture; how many are there */
    int n = 0;
    for (int i = 0; i < 2; i++) {
        const int who = h->s[i].chr + 1;
        if (s_sfc_face[i].who != who) s_sfc_face[i].who = who, s_sfc_face[i].ready = 0;
        if (!s_sfc_face[i].ready) s_sfc_face[i].ready = preview_pixel(who - 1, s_sfc_face[i].px);
        n += s_sfc_face[i].ready > 0 ? 1 << i : 0;
    }
    return n;
}
static void sfc_face(int x, int y, int side) {
    enum { FACE_W = SFC_FW * SFC / 2, FACE_H = SFC_FH * SFC / 2, FACE_X = (PIXEL_W - FACE_W) / 2, FACE_Y = 17 };   /* (the face, out of the whole portrait) */
    for (int v = 0; v < FACE_H; v++) for (int u = 0; u < FACE_W; u++) {
        const float far = sqrtf((float)((u - 32) * (u - 32) + (v - 30) * (v - 30))) / 46, step = floorf(far * 6 + .5f) / 6;
        uint32_t q = side ? sf_mix(RGB(92, 176, 255), RGB(28, 60, 168), fminf(1, step)) : sf_mix(RGB(255, 176, 64), RGB(200, 60, 16), fminf(1, step));
        const uint32_t p = s_sfc_face[side].ready > 0 ? s_sfc_face[side].px[(v + FACE_Y) * PIXEL_W + u + FACE_X] : 0;
        if (p >> 24) q = p;
        const int X = x + 2 * (side ? FACE_W - 1 - u : u), Y = y + 2 * v;
        for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) U[(Y + j) * UI_W + X + i] = q | 0xFF000000u;
    }
}
static void sfc_side(const SfHud *h, int side, int blink) {
    const SfSide *p = &h->s[side];
    char t[48];
    s_sf_side = side;
    /* health: a white frame with its shade, yellow over red */
    enum { A = 18, B = 206, TOP = 9 };
    static const uint32_t red[8] = {RGB(112, 0, 8), RGB(150, 8, 12), RGB(178, 16, 16), RGB(190, 20, 18), RGB(190, 20, 18), RGB(178, 16, 16), RGB(150, 8, 12), RGB(120, 0, 8)};
    const SfBars b = sf_bars(p, s_sf_trail[side]);
    const int left = (int)ceilf((B - A) * b.in), was = (int)ceilf((B - A) * b.was), low = sf_low(p);
    sfc_box(A - 2, B + 2, TOP, TOP + 12, SFC_INK), sfc_box(A - 1, B + 1, TOP - 1, TOP + 13, SFC_INK);
    sfc_box(A - 1, B + 1, TOP + 1, TOP + 6, RGB(255, 255, 255)), sfc_box(A - 1, B + 1, TOP + 6, TOP + 11, RGB(176, 184, 206));
    for (int v = 0; v < 8; v++) {
        uint32_t two[2];                                 /* the bar being emptied, and the one under it */
        for (int i = 0; i < 2; i++) {
            const int n = b.top - 1 - i;
            const uint32_t *k = k_sf_bar[n < 0 ? 0 : n];
            two[i] = n < 0 ? red[v] : v == 0 ? sf_mix(k[0], C_WHITE, .5f) : v == 1 ? k[0] : v < 4 ? k[1] : v < 6 ? sf_mix(k[1], k[2], .4f) : v == 6 ? k[2] : sf_mix(k[2], SFC_INK, .25f);
        }
        if (low && blink && b.top) two[0] = sf_mix(two[0], C_WHITE, .55f);
        sfc_box(A, B, TOP + 2 + v, TOP + 3 + v, two[1]);
        sfc_box(A, A + was, TOP + 2 + v, TOP + 3 + v, v ? RGB(255, 232, 214) : RGB(255, 255, 255));
        sfc_box(A, A + left, TOP + 2 + v, TOP + 3 + v, two[0]);
        if (left && left < B - A) sfc_box(A + left, A + left + 1, TOP + 2 + v, TOP + 3 + v, SFC_INK);
    }
    for (int i = 0; i < 7; i++) if (i < b.max || i < b.top) {      /* a light for each bar he has */
        const int u = 54 + 5 * i;
        sfc_box(u - 1, u + 5, TOP + 14, TOP + 20, SFC_INK);
    }
    for (int i = 0; i < 7; i++) if (i < b.max || i < b.top) {
        const int u = 54 + 5 * i, on = i < b.top;
        sfc_box(u, u + 4, TOP + 15, TOP + 19, on ? RGB(30, 220, 50) : RGB(48, 56, 60));
        if (on) sfc_box(u, u + 4, TOP + 15, TOP + 16, RGB(190, 255, 170)), sfc_box(u, u + 4, TOP + 18, TOP + 19, RGB(0, 140, 40));
    }
    /* his picture, under the end of it */
    enum { FU = B - SFC_FW, FV = 25 };
    sfc_box(FU - 2, FU + SFC_FW + 2, FV - 1, FV + SFC_FH + 1, SFC_INK), sfc_box(FU - 1, FU + SFC_FW + 1, FV - 2, FV + SFC_FH + 2, SFC_INK);
    sfc_box(FU - 1, FU + SFC_FW + 1, FV - 1, FV + SFC_FH / 2, RGB(255, 255, 255)), sfc_box(FU - 1, FU + SFC_FW + 1, FV + SFC_FH / 2, FV + SFC_FH + 1, RGB(176, 184, 206));
    sfc_face(UI_W / 2 + SFC * (side ? FU : -FU - SFC_FW), SFC * FV, side);
    /* how tired he is: it fills from the middle, and flashes when it is full */
    enum { SB = 50 };
    const float tired = clamp01(p->tired / 1000);
    const int full = tired >= .99f, n = (int)((SB - A) * tired + .5f);
    sfc_box(A - 1, SB + 1, TOP + 14, TOP + 20, SFC_INK);
    sfc_box(A, SB, TOP + 15, TOP + 19, RGB(44, 44, 66));
    if (n) {
        const uint32_t c = full && blink ? RGB(255, 255, 255) : tired > .7f ? RGB(255, 60, 40) : tired > .4f ? RGB(255, 170, 30) : RGB(90, 214, 90);
        sfc_box(A, A + n, TOP + 15, TOP + 19, c), sfc_box(A, A + n, TOP + 18, TOP + 19, sf_mix(c, SFC_INK, .35f));
    }
    if (full) sfc_word(side ? A : -A, TOP + 22, tr("TIRED"), blink ? RGB(255, 255, 255) : RGB(255, 150, 90), blink ? RGB(255, 214, 90) : RGB(240, 40, 30), side ? LEFT : RIGHT);
    /* who plays */
    if (h->name[side][0] && strcmp(h->name[side], "PLAYER")) snprintf(t, sizeof t, "%s", h->name[side]);
    else snprintf(t, sizeof t, tr("Player %d"), side + 1);
    enum { NAME = FU - 5 };                               /* beside his picture; a long one goes under the gauge, a longer one under "TIRED" */
    const int len = sff_width(t) >= 0 ? (int)strlen(t) * 8 : 0, down = len > NAME - 68 ? 34 : len > NAME - 92 ? 23 : 17;
    sfc_word(side ? NAME : -NAME, TOP + down, t, RGB(255, 255, 255), side ? RGB(130, 200, 255) : RGB(255, 206, 60), side ? RIGHT : LEFT);
    /* ki: seven bars of 1000, those of his form's level tall; how many he has, in figures */
    enum { FOOT = 233, EDGE = 205 };
    const int big = sf_big(p), most = p->ki >= 6999.5f;
    for (int i = 0; i < 7; i++) {
        const int o = EDGE - 9 * i, tall = i < big ? 12 : 8;
        const float q = clamp01((p->ki - (float)i * 1000) / 1000);
        sfc_box(o - 10, o + 1, FOOT - tall - 1, FOOT + 3, SFC_INK);
    }
    sfc_box(EDGE - 63, EDGE, FOOT + 1, FOOT + 2, RGB(196, 204, 222));
    for (int i = 0; i < 7; i++) {
        const int o = EDGE - 9 * i, tall = i < big ? 12 : 8;
        const float q = clamp01((p->ki - (float)i * 1000) / 1000);
        sfc_box(o - 8, o, FOOT - tall, FOOT, RGB(48, 46, 70));
        const int got = q >= .999f ? tall : (int)((float)tall * q);
        for (int v = 0; v < got; v++) {
            const float at = (float)v / (float)tall;       /* from its foot */
            sfc_box(o - 8, o, FOOT - 1 - v, FOOT - v, got < tall ? v == got - 1 ? RGB(255, 200, 110) : RGB(255, 124, 0) : most && blink ? RGB(255, 255, 255) : at > .85f ? RGB(255, 255, 190) : at > .4f ? RGB(255, 228, 0) : RGB(244, 160, 0));
        }
    }
    snprintf(t, sizeof t, "%d", p->ki > 0 ? (int)((p->ki + .5f) / 1000) : 0);
    const int nx = side ? EDGE - 6 : 6 - EDGE;
    sfc_big(nx, FOOT - 30, t, RGB(255, 255, 200), RGB(255, 222, 40), RGB(255, 140, 0), 0);
    sfc_word(side ? nx - 10 : nx + 10, FOOT - 23, most ? "MAX!" : "KI", RGB(255, 255, 255), most ? blink ? RGB(255, 255, 255) : RGB(255, 90, 30) : RGB(255, 206, 60), side ? RIGHT : LEFT);
}
static void sfc_draw(const SfHud *h, int blink) {
    sfc_side(h, 0, blink), sfc_side(h, 1, blink);
    s_sf_side = 0;
    const int low = sf_low(&h->s[0]) || sf_low(&h->s[1]), last = h->time >= 0 && h->time <= 10;
    if (low && blink) sfc_big(0, 8, "KO", RGB(255, 255, 255), RGB(255, 240, 160), RGB(255, 200, 40), RGB(200, 16, 16));
    else sfc_big(0, 8, "KO", RGB(255, 110, 80), RGB(240, 30, 24), RGB(170, 0, 12), RGB(255, 255, 255));
    if (h->time < 0) {                                   /* no limit */
        static const uint16_t r[7] = {0x3c78, 0x7efc, 0xe7ce, 0xc386, 0xe7ce, 0x7efc, 0x3c78};
        for (int pass = 0; pass < 2; pass++) for (int v = 0; v < 7; v++) for (int u = 0; u < 16; u++) if (r[v] >> (15 - u) & 1) {
            if (pass) sfc_dot(u - 7, 30 + v, v < 3 ? RGB(255, 255, 255) : RGB(255, 214, 70));
            else for (int j = -1; j < 2; j++) for (int k = -1; k < 2; k++) sfc_dot(u - 7 + k, 30 + v + j, SFC_INK);
        }
        return;
    }
    char t[8];
    snprintf(t, sizeof t, "%02d", (int)ceilf(h->time) > 99 ? 99 : (int)ceilf(h->time));
    if (last) sfc_big(0, 28, t, RGB(255, 240, 200), blink ? RGB(255, 200, 60) : RGB(255, 90, 60), RGB(226, 20, 20), 0);
    else sfc_big(0, 28, t, RGB(255, 255, 255), RGB(255, 232, 120), RGB(255, 168, 20), 0);
}
