/* The buttons' pictures, as the player's own keyboard or controller has them (config.h: input_kind): Xbox, PlayStation, Switch
   and keys, all drawn here. in: IN_*; x: its left edge, y: its middle, r: half its height. (only ui.c includes it) */
static void line_to(float x0, float y0, float x1, float y1, float r, uint32_t c, uint32_t a) {      /* a thick line, round ends */
    const float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
    for (int y = (int)(fminf(y0, y1) - r - 1); y <= (int)(fmaxf(y0, y1) + r + 1); y++)
        for (int x = (int)(fminf(x0, x1) - r - 1); x <= (int)(fmaxf(x0, x1) + r + 1); x++) {
            const float px = (float)x + .5f - x0, py = (float)y + .5f - y0, t = l > 0 ? clamp01((px * dx + py * dy) / l) : 0;
            const float k = clamp01(r + .5f - hypotf(px - t * dx, py - t * dy));
            if (k > 0) dot(x, y, c, (uint32_t)((float)a * k));
        }
}
/* a leaning box: its top is moved lean to the right; one colour to another along it */
static void slab(int x, int y, int w, int h, float lean, uint32_t c0, uint32_t c1, uint32_t a0, uint32_t a1) {
    for (int j = 0; j < h; j++) {
        const float x0 = (float)x + lean * (1 - ((float)j + .5f) / (float)h), x1 = x0 + (float)w;
        for (int i = (int)x0; i <= (int)x1; i++) {
            const float cov = clamp01((float)i + 1 - x0) * clamp01(x1 - (float)i), t = clamp01(((float)i - x0) / (float)w);
            dot(i, y + j, mix(c0, c1, (uint32_t)(255 * t)), (uint32_t)(cov * ((float)a0 + ((float)a1 - (float)a0) * t)));
        }
    }
}
static void plain(float x, float y, const char *s, int size, uint32_t c, int at, int max) { s_plain = 1, text(x, y, s, size, c, at, max), s_plain = 0; }

/* the way a stick or the D-pad points: 1 up, 2 right, 4 down, 8 left */
static void way_sign(float cx, float cy, float r, int way, uint32_t c) {
    static const float p[7][2] = {{-.86f, -.3f}, {.02f, -.3f}, {.02f, -.8f}, {.92f, 0}, {.02f, .8f}, {.02f, .3f}, {-.86f, .3f}};
    const float dx = (float)(!!(way & 2) - !!(way & 8)), dy = (float)(!!(way & 4) - !!(way & 1));
    if (dx == 0 && dy == 0) { text(cx, cy, "N", (int)(r * 1.05f), c, MID, 0); return; }
    const float a = atan2f(dy, dx), ca = cosf(a), sa = sinf(a);
    float q[7][2];
    for (int i = 0; i < 7; i++) q[i][0] = p[i][0] * ca - p[i][1] * sa, q[i][1] = p[i][0] * sa + p[i][1] * ca;
    poly((const float (*)[2])q, 7, cx, cy, r + 2.2f, C_INK), poly((const float (*)[2])q, 7, cx, cy, r, c);
}
static const char *key_say(int sc) {
    if (sc >= 79 && sc <= 82) return "";                 /* (the arrows, drawn) */
    if (sc == 40) return "Enter";                        /* (SDL says Return) */
    const char *s = sc ? plat_key_name(sc) : "?";
    return *s ? s : "?";
}
static int sign_wide(int in) { return in >= IN_L1 && in <= IN_R2; }
static int s_sign_typing;                                /* (a line is being written: the letters are letters, Enter and Esc do it) */
static int sign_key(int in) { return s_sign_typing && in == IN_CROSS ? 40 : s_sign_typing && in == IN_TRIANGLE ? 41 : input_key(in); }
static float sign_w(int in, float r) {
    const int k = input_kind();
    if (k == IK_KEYS) {
        const char *s = key_say(sign_key(in));
        const float w = text_w(s, (int)(r * .95f)) + r * 1.1f;
        return w < 2 * r ? 2 * r : w > 6.4f * r ? 6.4f * r : w;
    }
    if (in <= IN_LEFT || in >= IN_SUP) return 2 * r;
    const int b = k == IK_SONY ? -1 : input_button(in);
    if (b >= 0 ? b >= PB_LB && b <= PB_RT : sign_wide(in)) return 2.7f * r;
    return k == IK_SONY && in >= IN_START ? 3.6f * r : 2 * r;
}
static void cap(float cx, float cy, float r) {
    disc(cx, cy, r + 1.6f, C_INK, C_INK, 0, 0);
    disc(cx, cy, r, RGB(66, 71, 84), RGB(24, 27, 35), RGB(150, 156, 170), r * .11f);
}
static void shoulder(float x, float cy, float r, int trigger, const char *s) {
    const int w = (int)(2.7f * r + .5f), h = (int)((trigger ? 2 : 1.6f) * r + .5f), X = (int)(x + .5f), Y = (int)(cy - (float)h / 2 + .5f);
    const float round = trigger ? r * .72f : r * .5f;
    box(X - 2, Y - 2, w + 4, h + 4, round + 2, C_INK, C_INK, 255, 0, 0);
    box(X, Y, w, h, round, RGB(92, 98, 112), RGB(36, 40, 50), 255, RGB(172, 178, 192), 1.3f);
    plain((float)X + (float)w / 2, cy, s, (int)(r * .95f), C_WHITE, MID, w - 6);
}
static void sign(int in, float x, float y, float r) {
    static const float tri[3][2] = {{0, -.85f}, {.85f, .65f}, {-.85f, .65f}}, hole[3][2] = {{0, -.35f}, {.45f, .4f}, {-.45f, .4f}};
    static const float cross[12][2] = {{-.8f, -.55f}, {-.55f, -.8f}, {0, -.25f}, {.55f, -.8f}, {.8f, -.55f}, {.25f, 0}, {.8f, .55f}, {.55f, .8f}, {0, .25f}, {-.55f, .8f}, {-.8f, .55f}, {-.25f, 0}};
    const uint32_t dark = RGB(38, 42, 52);
    const int k = input_kind(), w = (int)(sign_w(in, r) + .5f);
    const float cx = x + (float)w / 2;
    if (k == IK_KEYS) {                                  /* a key: its sides, then its lighter face */
        const int sc = sign_key(in), X = (int)(x + .5f), Y = (int)(y - r + .5f), h = (int)(2 * r + .5f), lip = r > 11 ? 4 : 3;
        box(X - 1, Y - 1, w + 2, h + 2, r * .34f + 1, C_INK, C_INK, 255, 0, 0);
        box(X, Y, w, h, r * .34f, RGB(152, 158, 172), RGB(104, 110, 126), 255, 0, 0);
        box(X + 2, Y + 1, w - 4, h - lip - 1, r * .26f, C_WHITE, RGB(222, 226, 234), 255, 0, 0);
        if (sc >= 79 && sc <= 82) {
            static const float way[4][3][2] = {{{-.6f, -.8f}, {.8f, 0}, {-.6f, .8f}}, {{.6f, -.8f}, {-.8f, 0}, {.6f, .8f}}, {{-.8f, -.6f}, {.8f, -.6f}, {0, .8f}}, {{-.8f, .6f}, {.8f, .6f}, {0, -.8f}}};
            poly(way[sc - 79], 3, cx, y - (float)lip / 2, r * .5f, C_INK);
        } else plain(cx, y - (float)lip / 2, key_say(sc), (int)(r * .95f), C_INK, MID, w - 7);
        return;
    }
    if (in <= IN_LEFT || in >= IN_SUP) {                 /* the D-pad, the way in white; the stick */
        const int d = in <= IN_LEFT ? in : in - IN_SUP;
        if (in >= IN_SUP) {
            cap(cx, y, r);
            disc(cx + (d == 1 ? 1.f : d == 3 ? -1.f : 0) * r * .3f, y + (d == 2 ? 1.f : d == 0 ? -1.f : 0) * r * .3f, r * .52f, RGB(214, 220, 232), RGB(140, 148, 166), C_INK, 1);
            return;
        }
        const int a = (int)(r * .36f + .5f), l = (int)(r + .5f), X = (int)(cx + .5f), Y = (int)(y + .5f);
        box(X - a - 2, Y - l - 1, 2 * a + 4, 2 * l + 2, 3, C_INK, C_INK, 255, 0, 0), box(X - l - 1, Y - a - 2, 2 * l + 2, 2 * a + 4, 3, C_INK, C_INK, 255, 0, 0);
        box(X - a, Y - l + 1, 2 * a, 2 * l - 2, 2, RGB(92, 98, 112), RGB(92, 98, 112), 255, 0, 0), box(X - l + 1, Y - a, 2 * l - 2, 2 * a, 2, RGB(92, 98, 112), RGB(92, 98, 112), 255, 0, 0);
        const int lw = l - a;
        box(d == 1 ? X + a : d == 3 ? X - l + 1 : X - a, d == 0 ? Y - l + 1 : d == 2 ? Y + a : Y - a, d & 1 ? lw - 1 : 2 * a, d & 1 ? 2 * a : lw - 1, 2, C_WHITE, C_WHITE, 255, 0, 0);
        return;
    }
    if (k == IK_SONY) {
        if (sign_wide(in)) { shoulder(x, y, r, in >= IN_L2, k_in_say[in]); return; }
        if (in >= IN_START) {
            const int h = (int)(r * 1.35f), X = (int)(x + .5f), Y = (int)(y - (float)h / 2 + .5f);
            box(X - 2, Y - 2, w + 4, h + 4, (float)h / 2 + 2, C_INK, C_INK, 255, 0, 0), box(X, Y, w, h, (float)h / 2, RGB(92, 98, 112), RGB(36, 40, 50), 255, RGB(172, 178, 192), 1.2f);
            plain(cx, y, k_in_say[in], (int)(r * .72f), C_WHITE, MID, w - 8);
            return;
        }
        cap(cx, y, r);
        const float q = r * .6f;
        if (in == IN_TRIANGLE) poly(tri, 3, cx, y, q, RGB(70, 220, 160)), poly(hole, 3, cx, y, q, dark);
        else if (in == IN_CIRCLE) disc(cx, y, q * .92f, dark, dark, RGB(255, 96, 96), r * .17f);
        else if (in == IN_CROSS) poly(cross, 12, cx, y, q, RGB(120, 160, 255));
        else box((int)(cx - q * .8f + .5f), (int)(y - q * .8f + .5f), (int)(q * 1.6f + .5f), (int)(q * 1.6f + .5f), 1, dark, dark, 255, RGB(240, 130, 220), r * .17f);
        return;
    }
    static const char *const xbox[16] = {"", "", "", "", "Y", "B", "A", "X", "LB", "RB", "LT", "RT", "", "", "LS", "RS"};
    static const char *const ns[16] = {"", "", "", "", "X", "A", "B", "Y", "L", "R", "ZL", "ZR", "", "", "LS", "RS"};
    static const uint32_t colour[4] = {RGB(255, 200, 44), RGB(255, 84, 76), RGB(112, 214, 84), RGB(72, 156, 255)};
    const int b = input_button(in);
    const char *s = b < 0 ? "?" : (k == IK_XBOX ? xbox : ns)[b];
    if (b >= PB_LB && b <= PB_RT) { shoulder(x, y, r, b >= PB_LT, s); return; }
    cap(cx, y, r);
    if (b == PB_START || b == PB_BACK) {
        const int l = (int)(r * .52f + .5f), t = r > 12 ? 3 : 2, X = (int)(cx + .5f), Y = (int)(y + .5f);
        if (k == IK_SWITCH) {
            box(X - l, Y - t / 2, 2 * l, t, 0, C_WHITE, C_WHITE, 255, 0, 0);
            if (b == PB_START) box(X - t / 2, Y - l, t, 2 * l, 0, C_WHITE, C_WHITE, 255, 0, 0);
        } else if (b == PB_START) for (int i = -1; i <= 1; i++) box(X - l, Y - 1 + i * (l - 1), 2 * l, 2, 0, C_WHITE, C_WHITE, 255, 0, 0);
        else box(X - l, Y - l + 1, l + 3, l + 1, 0, dark, dark, 255, C_WHITE, 1.4f), box(X - 2, Y - 2, l + 3, l + 1, 0, dark, dark, 255, C_WHITE, 1.4f);
        return;
    }
    plain(cx, y + .5f, s, (int)(r * (s[0] && s[1] ? .85f : 1.12f)), k == IK_XBOX && b >= PB_Y && b <= PB_X ? colour[b - PB_Y] : C_WHITE, MID, w - 4);
}
/* a button and what it does; the next one's place */
static float hint(float x, float y, int in, int in2, const char *s) {
    sign(in, x, y, 13), x += sign_w(in, 13) + 4;
    if (in2 >= 0) sign(in2, x, y, 13), x += sign_w(in2, 13) + 4;
    text(x + 4, y, s, 14, C_WHITE, LEFT, 0);
    return x + 4 + text_w(s, 14) + 28;
}
static float hint_w(int in, int in2, const char *s) { return sign_w(in, 13) + 8 + (in2 >= 0 ? sign_w(in2, 13) + 4 : 0) + text_w(s, 14); }
