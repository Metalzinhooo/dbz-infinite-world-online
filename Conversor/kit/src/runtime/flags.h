/* The languages' flags in the corner of the menu that asks who plays (who.c), part of ui.c: a square with the flag of the
   language in use; pressed, it opens upwards into the others'. The mouse, the finger and the pad all work it. */
#ifdef __ANDROID__
enum { FL_X = 812, FL_Y = 632, FL_S = 66 };              /* (the corners are the glass buttons') */
#else
enum { FL_X = 1186, FL_Y = 626, FL_S = 70 };
#endif
enum { FL_STEP = FL_S + 12, FL_TIME = 230, FL_LAG = 38, FL_ALL = FL_TIME + FL_LAG * (LANG_N - 2) };
static struct { volatile uint32_t at, turned; volatile int open, sel, over, want; int drawn, moving; } s_fl = {.sel = -1, .over = -1, .want = -1, .drawn = -1};
static uint32_t s_flag[LANG_N][FL_S * FL_S];

void ui_flags(void) { s_fl.at = now_ms() | 1; }
static int flags_on(void) { return s_fl.at && (int32_t)(now_ms() - s_fl.at) < 250 && !ui_up(); }
int ui_flags_lit(void) { return s_fl.sel >= 0; }
static void flags_turn(int open) { if (s_fl.open != open) s_fl.open = open, s_fl.turned = now_ms(); }
/* the i-th square from the corner: 0 the language in use, then the others as they come */
static int flag_of(int i) {
    if (!i) return g_lang;
    for (int l = 0; l < LANG_N; l++) if (l != g_lang && !--i) return l;
    return g_lang;
}
/* (the game's thread) a press of the pad's, UK_*: 0 it is not ours, 1 moved, 2 chosen, 3 back */
int ui_flags_pad(int k) {
    if (s_fl.sel < 0) {
        if (k == UK_RIGHT) { s_fl.sel = 0; return 1; }
        if (k == UK_BACK && s_fl.open) { flags_turn(0); return 3; }
        return 0;
    }
    if (s_fl.open) {
        if (k == UK_UP || k == UK_DOWN) s_fl.sel = (s_fl.sel + (k == UK_UP ? 1 : LANG_N - 1)) % LANG_N;
        else if (k == UK_OK) { if (s_fl.sel) s_fl.want = flag_of(s_fl.sel); s_fl.sel = 0, flags_turn(0); return 2; }
        else if (k == UK_BACK) { s_fl.sel = 0, flags_turn(0); return 3; }
        else if (k == UK_LEFT) s_fl.sel = -1, flags_turn(0);
        return 1;
    }
    if (k == UK_OK || k == UK_UP) { s_fl.sel = 1, flags_turn(1); return 2; }
    if (k == UK_LEFT || k == UK_BACK || k == UK_DOWN) { s_fl.sel = -1; return k == UK_BACK ? 3 : 1; }
    return 1;
}
/* the pointer, in 1280 x 720; 1: it is ours */
static int flags_mouse(float x, float y, int hit) {
    s_fl.over = -1;
    if (!g_cfg[CF_MOUSE] || !flags_on()) return 0;
    if (x >= FL_X - 6 && x < FL_X + FL_S + 6)
        for (int i = 0; i < (s_fl.open ? LANG_N : 1); i++) {
            const float top = (float)(FL_Y - i * FL_STEP);
            if (y >= top - 6 && y < top + FL_S + 6) s_fl.over = i;
        }
    const int on = s_fl.over;
    if (!hit) return on >= 0;
    s_fl.sel = -1;
    if (on < 0) { const int was = s_fl.open; flags_turn(0); return was; }     /* (beside them: closed, and nothing else) */
    if (on) s_fl.want = flag_of(on);
    flags_turn(!on && !s_fl.open);
#ifdef __ANDROID__
    s_fl.over = -1;
#endif
    return 1;
}

static uint32_t flag_at(int l, float u, float v) {       /* its colour there, 0 to 1 */
    if (l == LANG_FR) return u < 1 / 3.f ? RGB(0, 50, 150) : u < 2 / 3.f ? RGB(255, 255, 255) : RGB(226, 28, 46);
    if (l == LANG_IT) return u < 1 / 3.f ? RGB(0, 146, 70) : u < 2 / 3.f ? RGB(255, 255, 255) : RGB(206, 43, 55);
    if (l == LANG_DE) return v < 1 / 3.f ? RGB(24, 24, 26) : v < 2 / 3.f ? RGB(222, 10, 16) : RGB(255, 206, 0);
    if (l == LANG_ES) {
        if (v < .25f || v > .75f) return RGB(198, 11, 30);
        const float x = fabsf(u - .34f), y = v - .5f;     /* (its arms, as much as so few dots can say) */
        if (x < .085f && y > -.1f && y < .13f - x * .5f) return x > .06f || (fabsf(y) < .012f) || x < .012f ? RGB(246, 214, 120) : (u < .34f) == (y < 0) ? RGB(178, 20, 36) : RGB(220, 120, 40);
        if (x < .06f && y > -.16f && y <= -.115f) return RGB(178, 20, 36);
        return RGB(255, 196, 0);
    }
    if (l == LANG_PT) {                                   /* Brazil's: the words are its */
        const float x = u - .5f, y = v - .5f, d = hypotf(x, y);
        if (d < .2f) {
            const float b = hypotf(u - .43f, v - .93f);
            if (b > .405f && b < .455f) return RGB(255, 255, 255);
            static const float st[7][2] = {{.44f, .57f}, {.52f, .6f}, {.58f, .57f}, {.5f, .655f}, {.41f, .51f}, {.62f, .53f}, {.55f, .41f}};
            for (int i = 0; i < 7; i++) if (hypotf(u - st[i][0], v - st[i][1]) < .014f) return RGB(255, 255, 255);
            return RGB(0, 39, 118);
        }
        return fabsf(x) / .44f + fabsf(y) / .37f < 1 ? RGB(254, 221, 0) : RGB(0, 151, 57);
    }
    if (u < .52f && v < 7 / 13.f) {                       /* the United States' */
        const float gx = u / .52f * 4, gy = v / (7 / 13.f) * 4, x = gx - floorf(gx) - .5f, y = gy - floorf(gy) - .5f;
        return hypotf(x, y) < .25f ? RGB(255, 255, 255) : RGB(48, 56, 112);
    }
    return (int)(v * 13) % 2 ? RGB(255, 255, 255) : RGB(188, 28, 50);
}
/* how far out of its round corners a place is, in dots: below 0 it is inside */
static float flag_edge(float x, float y) {
    const float r = 13, h = FL_S / 2.f, ax = fabsf(x - h) - h + r, ay = fabsf(y - h) - h + r;
    return hypotf(ax > 0 ? ax : 0, ay > 0 ? ay : 0) + fminf(fmaxf(ax, ay), 0) - r;
}
static void flags_make(void) {
    for (int l = 0; l < LANG_N; l++)
        for (int y = 0; y < FL_S; y++)
            for (int x = 0; x < FL_S; x++) {
                float c[3] = {0};
                for (int q = 0; q < 16; q++) {
                    const float u = ((float)x + (float)(q & 3) / 4 + .125f - 3) / (FL_S - 6), v = ((float)y + (float)(q >> 2) / 4 + .125f - 3) / (FL_S - 6);
                    const uint32_t p = flag_at(l, clamp01(u), fminf(clamp01(v), .999f));
                    for (int i = 0; i < 3; i++) c[i] += (float)(p >> 8 * i & 255);
                }
                const float shine = 1.06f - .16f * (float)y / FL_S;
                for (int i = 0; i < 3; i++) c[i] = fminf(c[i] / 16 * shine, 255);
                s_flag[l][y * FL_S + x] = RGB(c[0], c[1], c[2]);
            }
}
/* over what is there, that may be clear */
static void flag_dot(int x, int y, uint32_t c, float a) {
    if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0) return;
    uint32_t *p = &U[y * UI_W + x], o = 0;
    const float b = (float)(*p >> 24) / 255 * (1 - a), n = a + b;
    for (int i = 0; i < 24; i += 8) o |= (uint32_t)(((float)(c >> i & 255) * a + (float)(*p >> i & 255) * b) / n + .5f) << i;
    *p = o | (uint32_t)(n * 255 + .5f) << 24;
}
static void flag_draw(int l, float top, float al, int lit) {
    const int y0 = (int)floorf(top + .5f);
    const uint32_t edge = lit ? C_GOLD : C_WHITE;
    const float lw = lit ? 4.f : 2.6f;
    for (int y = -5; y < FL_S + 9; y++)
        for (int x = -7; x < FL_S + 7; x++) {
            const float d = flag_edge((float)x + .5f, (float)y + .5f), s = flag_edge((float)x + .5f, (float)y - 2.5f);
            if (d > -.5f && s < 5) flag_dot(FL_X + x, y0 + y, RGB(6, 12, 24), al * .42f * clamp01((5 - s) / 6));      /* its shadow */
            const float in = clamp01(.5f - d);
            if (in <= 0) continue;
            const uint32_t c = x >= 0 && y >= 0 && x < FL_S && y < FL_S ? s_flag[l][y * FL_S + x] : edge;
            flag_dot(FL_X + x, y0 + y, mix(c, edge, (uint32_t)(255 * clamp01(d + lw + .5f))), al * in);
        }
}
static int flags_tick(void) {
    if (s_fl.want >= 0) {
        const int l = s_fl.want;
        s_fl.want = -1;
        config_set(CF_LANG, l), config_flush();
    }
    if (!flags_on()) {
        s_fl.open = 0, s_fl.sel = s_fl.over = -1, s_fl.drawn = -1, s_fl.moving = 0;
        return 0;
    }
    const uint32_t t = now_ms() - s_fl.turned;
    const int moving = s_fl.turned && t < FL_ALL, on = s_fl.over >= 0 ? s_fl.over : s_fl.sel, now = g_lang | s_fl.open << 4 | (on + 1) << 8;
    if (!moving && !s_fl.moving && now == s_fl.drawn) return 0;
    if (s_fl.drawn < 0) flags_make();
    s_fl.moving = moving, s_fl.drawn = now;
    memset(U, 0, UI_W * UI_H * 4);
    float top_on = FL_Y;
    for (int i = LANG_N - 1; i > 0; i--) {                /* each from behind the corner's, one a little after the other */
        const int late = (s_fl.open ? i - 1 : LANG_N - 1 - i) * FL_LAG;
        float k = s_fl.turned ? clamp01((float)((int)t - late) / FL_TIME) : 1;
        k = 1 - (1 - k) * (1 - k) * (1 - k);
        if (!s_fl.open) k = 1 - k;
        if (k <= .01f) continue;
        const float top = FL_Y - (float)(i * FL_STEP) * k;
        if (on == i) top_on = top;
        flag_draw(flag_of(i), top, clamp01(k * 1.4f), on == i);
    }
    flag_draw(g_lang, FL_Y, 1, on == 0);
    if (on >= 0 && (!on || (s_fl.open && !moving))) {      /* its name, beside it */
        const char *name = k_lang_name[flag_of(on)];
        const int w = (int)text_w(name, 18) + 28;
        box(FL_X - 14 - w, (int)top_on + FL_S / 2 - 19, w, 38, 9, RGB(24, 34, 52), RGB(14, 22, 36), 255, RGB(70, 90, 122), 1.4f);
        text((float)(FL_X - 14 - w / 2), top_on + FL_S / 2.f, name, 18, C_WHITE, MID, 0);
    }
    return 1;
}