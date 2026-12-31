/* The ONLINE menu's pages in the port's own style: the way in, the ranked mode, the search for a rival, what a ranked fight
   changed, and all the others as a list. What they do is runtime/online_menu.c's, that tells here what there is to be seen
   (OlView) and is told where each row lies. (only ui.c includes it, after the hunt) */
static struct { OlView v; uint32_t from, at, serial, moved; int row, first, kind; float gx, gy, gw, gh, top; SelView who; int drawn; } s_ol;
static SesBlock s_ol_me, s_ol_season;
static struct { int n; struct { short i, x, y, w, h; } r[24]; } s_ol_hot, s_ol_hot_;
static pthread_mutex_t s_ol_mx = PTHREAD_MUTEX_INITIALIZER;
int ui_ol_row(float x, float y) {                         /* the row there, OL_LESS and OL_MORE the list's ends, -1 nothing */
    int at = -1;
    x *= UI_W, y *= UI_H;
    pthread_mutex_lock(&s_ol_mx);
    for (int k = 0; k < s_ol_hot.n; k++) if (x >= s_ol_hot.r[k].x && y >= s_ol_hot.r[k].y && x < s_ol_hot.r[k].x + s_ol_hot.r[k].w && y < s_ol_hot.r[k].y + s_ol_hot.r[k].h) at = s_ol_hot.r[k].i;
    pthread_mutex_unlock(&s_ol_mx);
    return at;
}
static float ozx(float x), ozy(float y);
static int ozi(float v);
static void ol_hot(int i, int x, int y, int w, int h) {
    w = ozi(ozx((float)(x + w))), h = ozi(ozy((float)(y + h))), x = ozi(ozx((float)x)), y = ozi(ozy((float)y)), w -= x, h -= y;
    if (s_ol_hot_.n < 24) s_ol_hot_.r[s_ol_hot_.n].i = (short)i, s_ol_hot_.r[s_ol_hot_.n].x = (short)x, s_ol_hot_.r[s_ol_hot_.n].y = (short)y, s_ol_hot_.r[s_ol_hot_.n].w = (short)w, s_ol_hot_.r[s_ol_hot_.n++].h = (short)h;
}
static uint32_t ol_tint(int t) { const uint32_t c[6] = {C_WHITE, C_GOLD, C_SOFT, C_GREEN, RGB(255, 130, 112), C_SKY}; return c[t < 0 || t > 5 ? 0 : t]; }
static void ol_flat(char *o, size_t n, const char *s) { snprintf(o, n, "%s", s); for (; *o; o++) if (*o == '\n') *o = ' '; }

/* the pages are laid out for the whole screen and drawn smaller: each part draws near to a point of its own. (the letters are
   made at their size, so nothing gets blurred) */
static float oz_k = 1, oz_x, oz_y;
static void oz_at(float x, float y, float k) { oz_x = x, oz_y = y, oz_k = k; }
static float ozx(float x) { return oz_x + (x - oz_x) * oz_k; }
static float ozy(float y) { return oz_y + (y - oz_y) * oz_k; }
static int ozi(float v) { return (int)floorf(v + .5f); }
static int ozs(int size) { const int n = ozi((float)size * oz_k); return n < 12 ? size < 12 ? size : 12 : n; }
static void oz_box(int x, int y, int w, int h, float r, uint32_t a, uint32_t b, uint32_t al, uint32_t line, float lw) { const int x0 = ozi(ozx((float)x)), y0 = ozi(ozy((float)y)); box(x0, y0, ozi(ozx((float)(x + w))) - x0, ozi(ozy((float)(y + h))) - y0, r * oz_k, a, b, al, line, lw); }
static void oz_side(int x, int y, int w, int h, int r, int s) { const int x0 = ozi(ozx((float)x)), y0 = ozi(ozy((float)y)); sl_side(x0, y0, ozi(ozx((float)(x + w))) - x0, ozi(ozy((float)(y + h))) - y0, r, s); }
static void oz_panel(int x, int y, int w, int h) { const int x0 = ozi(ozx((float)x)), y0 = ozi(ozy((float)y)); sl_panel(x0, y0, ozi(ozx((float)(x + w))) - x0, ozi(ozy((float)(y + h))) - y0); }
static void oz_text(float x, float y, const char *s, int size, uint32_t c, int at, int max) { text(ozx(x), ozy(y), s, ozs(size), c, at, ozi((float)max * oz_k)); }
static void oz_wrap(float x, float y, const char *s, int size, uint32_t c, int w, int dy, int at) { wrap(ozx(x), ozy(y), s, ozs(size), c, ozi((float)w * oz_k), ozi((float)dy * oz_k), at); }
static void oz_disc(float x, float y, float r, uint32_t a, uint32_t b, uint32_t line, float lw) { disc(ozx(x), ozy(y), r * oz_k, a, b, line, lw); }
static void oz_poly(const float (*p)[2], int n, float x, float y, float k, uint32_t c) { poly(p, n, ozx(x), ozy(y), k * oz_k, c); }
static void oz_line(float a, float b, float x, float y, float r, uint32_t c, uint32_t al) { line_to(ozx(a), ozy(b), ozx(x), ozy(y), r * oz_k, c, al); }
#define box(...) oz_box(__VA_ARGS__)
#define sl_side(...) oz_side(__VA_ARGS__)
#define sl_panel(...) oz_panel(__VA_ARGS__)
#define text(...) oz_text(__VA_ARGS__)
#define wrap(...) oz_wrap(__VA_ARGS__)
#define disc(...) oz_disc(__VA_ARGS__)
#define poly(...) oz_poly(__VA_ARGS__)
#define line_to(...) oz_line(__VA_ARGS__)
#define star(x, y, r, c) star(ozx(x), ozy(y), (r) * oz_k, c)
#define ball(x, y, r) ball(ozx(x), ozy(y), (r) * oz_k)
#define item_ball(x, y, r, n) item_ball(ozx(x), ozy(y), (r) * oz_k, n)
#define coin(x, y, r) coin(ozx(x), ozy(y), (r) * oz_k)
#define arrow(x, y, r, d, c) arrow(ozx(x), ozy(y), (r) * oz_k, d, c)
#define sl_who(x, y, r, s) sl_who(ozx(x), ozy(y), (r) * oz_k, s)
#define emblem(k, x, y, e) emblem(k, ozi(ozx((float)(x))), ozi(ozy((float)(y))), ozi((float)(e) * oz_k))

/* ---- what goes before a row's words: a picture for each, all of one family. Each is a shape (below 0 inside it) and what is cut
   in it, in a square from -1 to 1; they share the gold, the light from above, the dark edge and its width */
static float ic_box(float x, float y, float cx, float cy, float w, float h, float r) { const float a = fabsf(x - cx) - w + r, b = fabsf(y - cy) - h + r, p = a > 0 ? a : 0, q = b > 0 ? b : 0; return sqrtf(p * p + q * q) + fminf(a > b ? a : b, 0) - r; }
static float ic_disc(float x, float y, float cx, float cy, float r) { return sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) - r; }
static float ic_poly(float x, float y, const float (*p)[2], int n) {
    float d = 9; int in = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        d = fminf(d, sl_line(x, y, p[j][0], p[j][1], p[i][0], p[i][1]));
        if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    }
    return in ? -d : d;
}
static float ic_star(float x, float y, float cx, float cy, float r) {
    float p[10][2];
    for (int i = 0; i < 10; i++) { const float a = (float)i * .6283185f - 1.5707963f, q = i & 1 ? r * .46f : r; p[i][0] = cx + q * cosf(a), p[i][1] = cy + q * sinf(a); }
    return ic_poly(x, y, (const float (*)[2])p, 10);
}
static float ic_man(float x, float y, float cx, float k) {      /* head and shoulders */
    const float a = (x - cx) / k, b = y / k, body = fmaxf(ic_disc(a, b, 0, .98f, .84f), b - .86f);
    return fminf(ic_disc(a, b, 0, -.42f, .44f), body) * k;
}
static float ic_shape(int k, float x, float y, float *cut) {
    float c = 9, d;
    switch (k) {
    case OI_RANKED: {                                     /* a cup */
        static const float cup[6][2] = {{-.58f, -.86f}, {.58f, -.86f}, {.5f, -.1f}, {.2f, .26f}, {-.2f, .26f}, {-.5f, -.1f}};
        d = fminf(ic_poly(x, y, cup, 6), fminf(ic_box(x, y, 0, .4f, .13f, .3f, .02f), ic_box(x, y, 0, .76f, .5f, .15f, .05f)));
        d = fminf(d, fabsf(ic_disc(fabsf(x), y, .6f, -.46f, .27f)) - .1f), c = ic_star(x, y, 0, -.38f, .34f);
        break; }
    case OI_FIGHT: case OI_QUICK: { static const float p[6][2] = {{.3f, -.98f}, {-.68f, .16f}, {-.08f, .16f}, {-.3f, .98f}, {.68f, -.2f}, {.08f, -.2f}}; d = ic_poly(x, y, p, 6); break; }
    case OI_ROOMS: { const float a = ic_man(x, y, -.46f, .82f), b = ic_man(x, y, .42f, .98f); d = fminf(a, b), c = a < 0 ? fabsf(b) - .07f : 9; break; }
    case OI_HUNT: d = ic_disc(x, y, 0, 0, .92f), c = ic_star(x, y, 0, .02f, .56f); break;
    case OI_SHOP: {                                       /* a bag */
        static const float p[4][2] = {{-.68f, -.36f}, {.68f, -.36f}, {.82f, .9f}, {-.82f, .9f}};
        d = fminf(ic_poly(x, y, p, 4), fmaxf(fabsf(ic_disc(x, y, 0, -.42f, .4f)) - .1f, y + .3f));
        c = fminf(sl_line(x, y, -.26f, .04f, .26f, .04f), fminf(sl_line(x, y, .26f, .04f, -.26f, .56f), sl_line(x, y, -.26f, .56f, .26f, .56f))) - .085f;
        break; }
    case OI_BAG: {                                        /* a capsule */
        const float a = (x + y) * .7071f, b = (y - x) * .7071f;
        d = ic_box(a, b, 0, 0, 1.02f, .52f, .5f), c = fminf(fabsf(a) - .08f, ic_box(a, b, -.52f, -.2f, .24f, .07f, .06f));
        break; }
    case OI_MAIL:                                         /* a present */
        d = fminf(ic_box(x, y, 0, -.18f, .9f, .22f, .06f), ic_box(x, y, 0, .42f, .76f, .5f, .06f));
        d = fminf(d, fminf(fabsf(ic_disc(x, y, -.32f, -.62f, .24f)), fabsf(ic_disc(x, y, .32f, -.62f, .24f))) - .1f);
        c = y > -.4f ? fminf(fabsf(x) - .09f, fabsf(y - .05f) - .05f) : 9;
        break;
    case OI_ME: d = ic_man(x, y, 0, 1.06f); break;
    case OI_TOP:                                          /* the three steps */
        d = fminf(ic_box(x, y, 0, .12f, .3f, .76f, .04f), fminf(ic_box(x, y, -.62f, .4f, .32f, .48f, .04f), ic_box(x, y, .62f, .54f, .32f, .34f, .04f)));
        d = fminf(d, ic_star(x, y, 0, -.98f, .3f)), c = y > -.5f ? fabsf(fabsf(x) - .3f) - .05f : 9;
        break;
    case OI_PAST: d = ic_disc(x, y, 0, 0, .92f), c = fminf(fminf(sl_line(x, y, 0, -.5f, 0, .04f), sl_line(x, y, 0, .04f, .36f, .26f)) - .1f, fabsf(ic_disc(x, y, 0, 0, .74f)) - .035f); break;
    case OI_SEASON:                                       /* a leaf of the calendar */
        d = fminf(ic_box(x, y, 0, .1f, .84f, .8f, .12f), fminf(ic_box(x, y, -.42f, -.78f, .11f, .2f, .06f), ic_box(x, y, .42f, -.78f, .11f, .2f, .06f)));
        c = fminf(ic_box(x, y, 0, -.3f, .84f, .055f, 0), ic_star(x, y, 0, .34f, .4f));
        break;
    case OI_BACK: { static const float p[7][2] = {{-.94f, 0}, {-.1f, -.8f}, {-.1f, -.32f}, {.86f, -.32f}, {.86f, .32f}, {-.1f, .32f}, {-.1f, .8f}}; d = ic_poly(x, y, p, 7); break; }
    case OI_NO: d = fminf(sl_line(x, y, -.6f, -.6f, .6f, .6f), sl_line(x, y, .6f, -.6f, -.6f, .6f)) - .26f; break;
    default: d = ic_star(x, y, 0, .06f, .98f);
    }
    *cut = c;
    return d;
}
static void ol_icon(int k, float x, float y, float r, int rank) {
    if (k == OI_RANKED && rank >= 0) { emblem(rank, (int)x, (int)y, (int)(r * 2.9f)); return; }
    const float edge = 1.9f;
    x = ozx(x), y = ozy(y), r *= oz_k;
    for (int b = (int)(y - r * 1.4f) - 2; b <= (int)(y + r * 1.2f) + 4; b++) for (int a = (int)(x - r * 1.2f) - 3; a <= (int)(x + r * 1.2f) + 3; a++) {
        float sh = 0, in = 0, cut = 0, lit = 0;
        for (int q = 0; q < 9; q++) {                     /* (nine looks for each dot: they are small) */
            const float px = ((float)a + .1667f + (float)(q % 3) / 3 - x) / r, py = ((float)b + .1667f + (float)(q / 3) / 3 - y) / r; float c, z;
            const float d = ic_shape(k, px, py, &c) * r, e = ic_shape(k, px, py - 1.6f / r, &z) * r;
            sh += d < edge || e < edge, in += d < 0, cut += d < 0 && c < 0, lit += d < 0 && ic_shape(k, px, py - 1.5f / r, &z) * r >= 0;
        }
        if (sh <= 0) continue;
        dot(a, b, C_INK, (uint32_t)(sh * 255 / 9));
        if (in <= 0) continue;
        const uint32_t g = mix(RGB(255, 232, 112), RGB(250, 136, 20), (uint32_t)(clamp01(((float)b - y) / r * .55f + .5f) * 255));
        dot(a, b, mix(g, C_WHITE, (uint32_t)(lit * 170 / 9)), (uint32_t)(in * 255 / 9));
        if (cut > 0) dot(a, b, RGB(120, 36, 8), (uint32_t)(cut * 255 / 9));
    }
}
/* a row: its picture, its words; "NAME  value" is cut in two, and "< value >" gets its arrows */
static void ol_row(int i, int x, int y, int w, int h, int size) {
    const OlRow *r = &s_ol.v.r[i];
    const int on = i == s_ol.v.row && !r->dim, go = r->icon == OI_FIGHT;
    char a[64], *b; float m = (float)y + (float)h / 2 + 1, tx = (float)x + (float)h * .5f + (h > 70 ? 46 : 34);
    snprintf(a, sizeof a, "%s", r->text);
    ol_hot(i, x, y, w, h);
    if (go) sl_side(x, y, w, h, 10, 0);
    else box(x, y, w, h, 8, on ? RGB(58, 92, 146) : C_VALUE, on ? RGB(30, 52, 92) : C_CELL, r->dim ? 150 : 255, on ? C_SKY : RGB(74, 92, 122), 1.4f);
    ol_icon(r->icon, (float)x + (float)h * .5f + 6, (float)y + (float)h / 2, h > 70 ? 25 : h > 48 ? 17 : 14, s_ol.v.rank);
    const uint32_t c = r->dim ? C_DIM : C_WHITE;
    b = strstr(a, "  ");
    if (!b && a[0] == '<') b = a, tx = (float)x + 40;
    if (!b) { text(tx, m, a, size, c, LEFT, x + w - (int)tx - 14); return; }
    char *v = b; while (*v == ' ') v++;
    if (b != a) *b = 0, text(tx, m, a, size, r->sel ? C_WHITE : C_SOFT, LEFT, w * 45 / 100);
    if (*v == '<') {
        char *e = strrchr(v, '>'); if (e) *e = 0;
        for (v++; *v == ' '; v++) ;
        for (int n = (int)strlen(v); n > 0 && v[n - 1] == ' ';) v[--n] = 0;
        const int x0 = b == a ? x + 70 : x + w * 56 / 100;
        arrow((float)x0, m, 9, 0, on ? C_GOLD : C_DIM), arrow((float)(x + w) - 22, m, 9, 1, on ? C_GOLD : C_DIM), text((float)(x0 + x + w - 22) / 2, m, v, size, C_WHITE, MID, x + w - x0 - 60);
    } else text((float)(x + w) - 16, m, v, size, r->sel ? C_GOLD : C_WHITE, RIGHT, w * 50 / 100);
}
static void ol_bar(int x, int y, int w, int h, float u, uint32_t c, uint32_t d) {
    box(x, y, w, h, (float)h / 2, RGB(14, 19, 30), RGB(24, 32, 48), 255, RGB(74, 92, 122), 1.6f);
    const int n = (int)((float)(w - 6) * clamp01(u)); if (n > 0) box(x + 3, y + 3, n < h - 6 ? h - 6 : n, h - 6, (float)(h - 6) / 2, c, d, 255, 0, 0);
}
static void ol_chip(int x, int y, int w, int h, const char *name, const char *value, uint32_t c) {
    box(x, y, w, h, 8, C_VALUE, C_CELL, 255, RGB(74, 92, 122), 1.2f);
    text((float)x + (float)w / 2, (float)y + 21, name, 12, C_SOFT, MID, w - 10), text((float)x + (float)w / 2, (float)y + (float)h * .64f, value, 21, c, MID, w - 12);
}
static void ol_title(int x, int y, int w, const char *a, const char *b, int s) {
    sl_side(x, y, w, 34, 7, s), text((float)x + 14, (float)y + 18, a, 17, C_WHITE, LEFT, b && *b ? w - 150 : w - 28);
    if (b && *b) text((float)(x + w) - 12, (float)y + 18, b, 13, C_WHITE, RIGHT, w / 2);
}
/* the season: how long it still has */
static const char *ol_season(void) { const int s = s_ol_season.head[0] ? ses_int(s_ol_season.head, 1) : 0; return s > 0 ? fmt(T("%s left"), span(s)) : ""; }
static int ol_known(void) { return s_ol_me.head[0] && !strncmp(s_ol_me.head, om_me(), strlen(om_me())) && om_me()[0]; }
/* his rank: the emblem, the name, and how far the next one is */
static void ol_standing(int cx, int y, int w, int big) {
    const char *h = s_ol_me.head;
    if (!ol_known()) { text((float)cx, (float)y + 90, T(ses_state() < 0 ? "The server could not be reached." : "Loading..."), 17, C_SOFT, MID, w); return; }
    const int k = ses_int(h, 4), rp = ses_int(h, 6), lo = ses_int(h, 7), nx = ses_int(h, 8), n = ses_int(h, 18), need = ses_int(h, 19), e = big ? 192 : 96;
    if (k >= 0) emblem(k, cx, y + e / 2, e); else disc((float)cx, (float)(y + e / 2), (float)e * .4f, RGB(46, 74, 122), RGB(18, 28, 46), C_SKY, 2.4f), text((float)cx, (float)(y + e / 2), "?", e * 43 / 100, C_GOLD, MID, 0);
    y += e + 18;
    text((float)cx, (float)y, k >= 0 ? om_rank(k, ses_int(h, 5)) : T("No rank yet"), 23, C_GOLD, MID, w);
    if (k < 0) {
        text((float)cx, (float)y + 32, fmt(T("Placement %d/%d"), n, need), 16, C_WHITE, MID, w);
        for (int i = 0; i < need && i < 12; i++) { const float px = (float)cx + ((float)i - (float)(need - 1) / 2) * 32; if (i < n) ball(px, (float)y + 64, 12); else disc(px, (float)y + 64, 11, RGB(26, 34, 50), RGB(16, 22, 34), C_DIM, 1.6f); }
        return;
    }
    text((float)cx, (float)y + 34, fmt("%d RP", rp), 26, C_WHITE, MID, w);
    ol_bar(cx - w / 2, y + 56, w, 20, nx > lo ? (float)(rp - lo) / (float)(nx - lo) : 1, RGB(255, 226, 90), RGB(244, 140, 16));
    text((float)(cx - w / 2), (float)y + 92, fmt("%d", lo), 13, C_DIM, LEFT, 0);
    if (nx > lo) text((float)(cx + w / 2), (float)y + 92, fmt("%d", nx), 13, C_DIM, RIGHT, 0);
    text((float)cx, (float)y + 92, nx > lo ? fmt(T("%d RP to the next level"), nx - rp) : T("The very top!"), 14, C_SOFT, MID, w - 100);
}

/* ---- the way in */
static void ol_home(void) {
    const OlView *v = &s_ol.v;
    int y = 88;
    sl_head(v->title, ol_known() ? fmt(T("Season %d"), ses_int(s_ol_me.head, 26)) : "Online");
    oz_at(22, 76, .74f), sl_panel(22, 76, 508, 584);
    const int big = 88, each = v->n > 1 ? (560 - big - (v->n - 1) * 6) / (v->n - 1) : 60, h = each > 58 ? 58 : each;
    for (int i = 0; i < v->n && i < 14; i++) {
        const int hh = i ? h : big;
        ol_row(i, 34, y, 484, hh, i ? 19 : 25);
        if (!i && ol_known() && !v->r[0].dim) { const int k = ses_int(s_ol_me.head, 4); text(504, (float)y + 73, k >= 0 ? fmt("%d RP", ses_int(s_ol_me.head, 6)) : fmt(T("Placement %d/%d"), ses_int(s_ol_me.head, 18), ses_int(s_ol_me.head, 19)), 14, C_GOLD, RIGHT, 200); }
        if (v->r[i].icon == OI_MAIL) {                    /* (how many wait) */
            int gifts = 0;
            for (int k = 0; k < s_got[SES_BOX].n; k++) if (!strncmp(s_got[SES_BOX].line[k], "M|", 2) && box_state(s_got[SES_BOX].line[k]) == 1) gifts++;
            if (gifts) disc(490, (float)y + (float)hh / 2, 15, RGB(255, 110, 90), RGB(190, 24, 20), C_WHITE, 1.8f), text(490, (float)y + (float)hh / 2 + 1, gifts > 99 ? "99" : fmt("%d", gifts), 14, C_WHITE, MID, 0);
        }
        y += hh + 6;
    }
    /* who plays */
    oz_at(1258, 656, .72f), sl_panel(550, 446, 708, 214);
    char name[16] = "", title[24] = "", reg[4] = "";
    const char *m = s_ol_me.head; int region = 0;
    if (ol_known()) ses_field(m, 1, name, sizeof name), ses_field(m, 2, title, sizeof title), ses_field(m, 3, reg, sizeof reg); else om_name(name);
    for (int i = 0; i < 7; i++) if (!strcmp(reg, k_regs[i])) region = i;
    sl_side(562, 458, 684, 46, 7, 0), text(580, 482, name, 25, C_WHITE, LEFT, 300);
    text(1230, 481, title[0] ? title : region ? T(om_region(region)) : "", 15, C_WHITE, RIGHT, 330);
    if (v->local) { text(904, 580, T("No account: only rooms of your own network."), 18, C_SOFT, MID, 640); return; }
    if (!ol_known()) { char e[128]; ol_flat(e, sizeof e, ses_state() < 0 ? tr(ses_error()) : T("Loading...")); text(904, 580, e, 18, ses_state() < 0 ? RGB(255, 130, 112) : C_SOFT, MID, 640); return; }
    const int k = ses_int(m, 4), rp = ses_int(m, 6), lo = ses_int(m, 7), nx = ses_int(m, 8);
    if (k >= 0) emblem(k, 618, 572, 96); else disc(618, 572, 38, RGB(46, 74, 122), RGB(18, 28, 46), C_SKY, 2), text(618, 572, "?", 36, C_GOLD, MID, 0);
    text(680, 532, k >= 0 ? om_rank(k, ses_int(m, 5)) : T("No rank yet"), 20, C_GOLD, LEFT, 380);
    text(1236, 532, k >= 0 ? fmt("%d RP", rp) : "", 20, C_WHITE, RIGHT, 170);
    ol_bar(680, 548, 556, 18, k < 0 ? (float)ses_int(m, 18) / (float)(ses_int(m, 19) ? ses_int(m, 19) : 1) : nx > lo ? (float)(rp - lo) / (float)(nx - lo) : 1, RGB(255, 226, 90), RGB(244, 140, 16));
    const char *n[4] = {T("Wins"), T("Losses"), T("Streak"), "Zeni"}, *q[4] = {fmt("%d", ses_int(m, 13)), fmt("%d", ses_int(m, 14)), fmt("%d", ses_int(m, 16)), money(ses_int(m, 28) > 0 ? ses_int(m, 28) : 0)};
    const uint32_t c[4] = {C_GREEN, RGB(255, 130, 112), C_WHITE, C_GOLD};
    for (int i = 0; i < 4; i++) ol_chip(680 + i * 141, 578, 133, 66, n[i], q[i], c[i]);
}
/* what he is told, on the picture over the plate */
static void ol_bubble(int x, int y, int w, const char *help) {
    char t[112]; ol_flat(t, sizeof t, help);
    if (!t[0] || !strcmp(t, " ")) return;
    oz_at(550, 84, .8f), box(x, y, w, 78, 14, RGB(250, 252, 255), RGB(214, 226, 244), 240, C_FRAME, 3);
    const int two = text_w(t, ozs(17)) > (float)(w - 24) * oz_k;
    s_plain = 1, wrap((float)x + (float)w / 2, (float)y + (two ? 28 : 40), t, 17, C_INK, w - 24, 24, MID), s_plain = 0;
}

/* ---- the ranked mode */
static void ol_ranked(void) {
    const OlView *v = &s_ol.v; const char *m = s_ol_me.head; const int known = ol_known();
    sl_head(v->title, known ? fmt(T("Season %d"), ses_int(m, 26)) : "Online");
    oz_at(640, 366, .8f), sl_panel(22, 76, 480, 584), ol_title(34, 88, 456, T("Your rank"), ol_season(), 0);
    ol_standing(262, 126, 420, 1);
    if (known) {
        const int w = ses_int(m, 13), l = ses_int(m, 14), d = ses_int(m, 15), pos = ses_int(m, 11), best = ses_int(m, 9);
        const char *n[6] = {T("Wins"), T("Losses"), T("Win rate"), T("Streak"), T("World position"), T("Best rank")};
        const char *q[6] = {fmt("%d", w), fmt("%d", l), w + l + d ? fmt("%d%%", w * 100 / (w + l + d)) : "-", fmt("%d", ses_int(m, 16)), pos > 0 ? fmt("#%d", pos) : "-", best >= 0 ? "" : "-"};
        const uint32_t c[6] = {C_GREEN, RGB(255, 130, 112), C_WHITE, C_WHITE, C_GOLD, C_WHITE};
        for (int i = 0; i < 6; i++) ol_chip(34 + i % 3 * 154, 462 + i / 3 * 94, 148, 88, n[i], q[i], c[i]);
        if (best >= 0) emblem(best, 416, 612, 48);
    }
    sl_panel(518, 76, 740, 584);
    ol_row(0, 530, 88, 344, 92, 23);
    for (int i = 1; i < v->n && i < 9; i++) ol_row(i, 530, 188 + (i - 1) * 62, 344, 54, 18);
    char t[112]; ol_flat(t, sizeof t, v->help);
    box(530, 448, 344, 200, 9, C_CELL, RGB(12, 18, 28), 255, 0, 0), ball(702, 482, 15), wrap(702, 526, t, 17, C_WHITE, 310, 27, MID);
    ol_title(886, 88, 360, T("Last ranked fights"), "", 1);
    int n = 0;
    for (int i = 0; known && i < s_ol_me.n && n < 6; i++) {
        const char *q = s_ol_me.line[i] + 2; char kind[4], res[4], who[16];
        ses_field(q, 0, kind, sizeof kind), ses_field(q, 1, res, sizeof res), ses_field(q, 6, who, sizeof who);
        if (kind[0] != 'R') continue;
        const int y = 130 + n++ * 46, d = ses_int(q, 2); const uint32_t c = res[0] == 'W' ? C_GREEN : res[0] == 'L' ? C_RED : C_SOFT;
        box(886, y, 360, 40, 6, C_VALUE, C_CELL, 255, 0, 0), box(886, y, 80, 40, 6, mix(C_CELL, c, 110), mix(C_CELL, c, 60), 255, 0, 0);
        text(926, (float)y + 21, T(res[0] == 'W' ? "Win" : res[0] == 'L' ? "Loss" : "Draw"), 14, C_WHITE, MID, 74);
        text(978, (float)y + 21, who, 16, C_WHITE, LEFT, 150), text(1234, (float)y + 21, fmt("%+d RP", d), 16, d > 0 ? C_GOLD : d < 0 ? RGB(255, 140, 120) : C_WHITE, RIGHT, 100);
    }
    if (!n) box(886, 130, 360, 270, 9, C_CELL, RGB(12, 18, 28), 255, 0, 0), text(1066, 265, T(known ? "No ranked fights yet." : "Loading..."), 16, C_DIM, MID, 330);
    ol_title(886, 414, 360, T("How the points work"), "", 0);
    static const char *const how[5] = {"Beat who is stronger: more points.", "The rematch won is worth 50% more.", "Three wins in a row: a bonus.", "Only who lost changes fighter.", "Leaving the fight is losing it."};
    for (int i = 0; i < 5; i++) ball(902, 470 + (float)i * 40, 8), text(920, 471 + (float)i * 40, T(how[i]), 14, C_WHITE, LEFT, 322);
}

/* ---- the search */
static void ol_wait(void) {
    const OlView *v = &s_ol.v; const int there = v->state == 1;
    sl_head(v->title, T(v->queue == 2 ? "Ranked match" : "Quick match"));
    char me[12]; om_name(me);
    for (int s = 0; s < 2; s++) {
        const int x = s ? 898 : 22, y = 540;
        oz_at(s ? 1258 : 22, 656, .76f), sl_panel(x, y, 360, 118), sl_side(x + 12, y + 12, 336, 46, 7, s), sl_who((float)x + 38, (float)y + 35, 15, s);
        text((float)x + 64, (float)y + 36, s ? there ? v->peer : "?" : me, 23, C_WHITE, LEFT, 270);
        box(x + 12, y + 66, 336, 38, 6, C_VALUE, C_CELL, 255, 0, 0);
        const int k = !s && ol_known() ? ses_int(s_ol_me.head, 4) : -1;
        if (k >= 0) emblem(k, x + 34, y + 85, 34), text((float)x + 190, (float)y + 86, om_rank(k, ses_int(s_ol_me.head, 5)), 15, C_WHITE, MID, 280);
        else text((float)x + 180, (float)y + 86, !s ? T("Ready to fight!") : T(there ? "Rival found!" : "Who will it be?"), 16, there && s ? C_GOLD : C_SOFT, MID, 310);
    }
    oz_at(640, 656, .78f), sl_panel(404, 330, 472, 328), ol_title(416, 342, 448, there ? T("Rival found!") : T("Looking for a rival"), "", there ? 0 : 1);
    if (there) {
        text(640, 420, fmt(T("%s is here!"), v->peer), 28, C_GOLD, MID, 430), text(640, 466, T("Get ready!"), 22, C_WHITE, MID, 430);
        text(640, 512, T(v->queue == 2 ? "This fight counts for your rank." : "Server rules: 5 health bars each"), 15, C_SOFT, MID, 430);
    } else {
        text(640, 418, fmt("%d:%02d", v->secs / 60, v->secs % 60), 46, C_GOLD, MID, 0);
        ol_chip(416, 462, 220, 66, T("In the queue"), fmt("%d", v->others), C_WHITE), ol_chip(644, 462, 220, 66, T("Rivals"), T(v->nearby ? "Near me" : "From anywhere"), C_WHITE);
        text(640, 552, T(v->secs > 20 ? "The search is wider now." : "The nearest and most even rival first."), 14, C_SOFT, MID, 430);
    }
    for (int i = 0; i < v->n; i++) if (v->r[i].icon == OI_NO) ol_row(i, 500, 580, 280, 54, 20);
}
/* the beam that goes round while nobody came */
static void ol_seek(uint32_t t) {
    oz_at(640, 214, 1);
    const float cx = 640, cy = 214, r = 86; const int there = s_ol.v.state == 1;
    if (!there) { hu_radar(cx, cy, r, 0); return; }
    const float k = 1 + .06f * sinf((float)(t % 6283u) / 1000 * 8);
    s_plain = 1, text(cx + 3, cy + 6, "VS", (int)(120 * k), C_INK, MID, 0), s_plain = 0, text(cx, cy, "VS", (int)(120 * k), C_GOLD, MID, 0);
}

/* ---- what a ranked fight changed */
static void ol_result(void) {
    const OlView *v = &s_ol.v; const OlResult *q = &v->res; const char o = q->out;
    sl_head(v->title, q->foe[0] ? fmt("VS %s", q->foe) : "Online");
    const int x = 540, w = 718;
    oz_at(1258, 368, .78f), sl_panel(x, 76, w, 584);
    box(x + 12, 88, w - 24, 74, 9, o == 'W' ? RGB(44, 150, 74) : o == 'L' ? RGB(176, 50, 44) : RGB(60, 80, 116), o == 'W' ? RGB(16, 82, 40) : o == 'L' ? RGB(96, 18, 22) : RGB(30, 42, 66), 255, o == 'W' ? C_GREEN : o == 'L' ? C_RED : C_SKY, 1.6f);
    text(x + w / 2, 126, T(q->state < 1 ? "Counting the points..." : o == 'W' ? "VICTORY!" : o == 'L' ? "DEFEAT" : o == 'D' ? "DRAW" : "No result"), 38, o == 'W' ? C_GOLD : C_WHITE, MID, w - 40);
    if (q->state == 1 || q->state == 2) text(x + w / 2, 270, T(q->state == 1 ? "This fight did not count." : "The fight was cut short."), 22, C_WHITE, MID, w - 60), text(x + w / 2, 310, T("Your points are the same."), 17, C_SOFT, MID, w - 60);
    else if (q->state == 3) {
        text(x + w / 2, 214, T("Placement fights"), 20, C_SOFT, MID, w - 60), text(x + w / 2, 262, fmt("%d / %d", q->games, q->need), 40, C_GOLD, MID, 0);
        for (int i = 0; i < q->need && i < 12; i++) { const float px = x + w / 2 + ((float)i - (float)(q->need - 1) / 2) * 44; if (i < q->games) ball(px, 322, 16); else disc(px, 322, 15, RGB(26, 34, 50), RGB(16, 22, 34), C_DIM, 1.8f); }
        text(x + w / 2, 372, fmt(T("%d more and you get your first rank!"), q->need - q->games), 17, C_WHITE, MID, w - 60);
    } else if (q->state == 4) {
        text(x + 260, 200, q->rank >= 0 ? om_rank(q->rank, q->level) : T("Placements done!"), 26, C_GOLD, LEFT, w - 290);
        text(x + 260, 250, fmt("%d RP", q->rp), 38, C_WHITE, LEFT, 240);
        text(x + w - 28, 250, fmt("%+d", q->delta), 38, q->delta > 0 ? C_GREEN : q->delta < 0 ? RGB(255, 130, 112) : C_WHITE, RIGHT, 180);
        ol_bar(x + 260, 282, w - 288, 24, (float)v->bar / 40, RGB(255, 226, 90), RGB(244, 140, 16));
        text(x + 260, 326, q->done && q->next > 0 ? fmt(T("%d RP to the next level"), q->next - q->rp) : "", 15, C_SOFT, LEFT, w - 300);
        if (q->done && q->moved) { sl_side(x + 260, 344, w - 288, 40, 8, q->moved < 0), text(x + 260 + (w - 288) / 2, 365, T(q->moved == 3 ? "Your first rank!" : q->moved == 2 ? "Promotion! A new rank!" : q->moved == 1 ? "Promotion!" : "Demotion..."), 19, C_WHITE, MID, w - 310); }
        else if (q->streak > 1) text(x + 260, 364, fmt(T("%d wins in a row!"), q->streak), 18, C_GOLD, LEFT, w - 300);
    }
    char t[112]; ol_flat(t, sizeof t, v->help);
    if (q->state) text(x + w / 2, 418, t, 16, C_SOFT, MID, w - 40);
    for (int i = 0; i < v->n; i++) ol_row(i, x + 12, i ? 512 + (i - 1) * 68 : 440, w - 24, i ? 60 : 64, i ? 19 : 23);
}

/* ---- all the others: what there is on the left, what it is about on the right */
static void ol_list(void) {
    const OlView *v = &s_ol.v;
    enum { ROWS_ = 8, H = 58, DY = 64 };
    sl_head(v->title, "Online"), oz_at(640, 366, .82f), sl_panel(22, 76, 640, 536);
    static int top; static uint32_t of;
    if (of != v->since) of = v->since, top = 0;
    if (top > v->row) top = v->row;
    if (top < v->row - (ROWS_ - 1)) top = v->row - (ROWS_ - 1);
    if (top > v->n - ROWS_) top = v->n - ROWS_;
    if (top < 0) top = 0;
    for (int i = top; i < v->n && i < top + ROWS_; i++) ol_row(i, 34, 88 + (i - top) * DY, v->n > ROWS_ ? 590 : 616, H, 18);
    if (v->n > ROWS_) {                                   /* how far down the list it is */
        const int all = ROWS_ * DY - 6, h = all * ROWS_ / v->n < 40 ? 40 : all * ROWS_ / v->n;
        box(634, 88, 14, all, 7, RGB(14, 19, 30), RGB(24, 32, 48), 255, 0, 0), box(634, 88 + (all - h) * top / (v->n - ROWS_), 14, h, 7, C_GOLD, C_FRAME, 255, 0, 0);
        ol_hot(OL_LESS, 626, 76, 34, 268), ol_hot(OL_MORE, 626, 344, 34, 268);
    }
    sl_panel(678, 76, 580, 536);
    int y = 104;
    if (v->emblem >= 0) emblem(v->emblem, 758, 150, 112), y = 116;
    if (!v->sides) for (int i = 0; i < 7; i++) item_ball(968 + 118 * cosf((float)i * .8976f - 1.57f), 330 + 118 * sinf((float)i * .8976f - 1.57f), 32, i + 1);
    for (int i = 0; i < v->sides; i++, y += v->sides > 9 ? 38 : 44) {
        const int x = v->emblem >= 0 && y < 200 ? 830 : 700;
        if (v->emblem < 0 || y >= 200) box(690, y - 19, 556, v->sides > 9 ? 34 : 39, 6, C_CELL, RGB(12, 18, 28), 255, 0, 0);
        text((float)x, (float)y + 1, v->side[i].l, i ? 17 : 21, ol_tint(v->side[i].tint), LEFT, v->side[i].r[0] ? 1000 - x : 1236 - x), text(1234, (float)y + 1, v->side[i].r, 17, ol_tint(v->side[i].tint), RIGHT, 226);
        if (v->bar >= 0 && i == (v->emblem >= 0 ? 2 : 1)) y += 24, ol_bar(x, y, 1234 - x, 14, (float)v->bar / 40, RGB(255, 226, 90), RGB(244, 140, 16)), y += 14;
    }
    char t[112]; ol_flat(t, sizeof t, v->help);
    box(22, 620, 1236, 40, 9, C_CELL, RGB(12, 18, 28), 245, C_FRAME, 1.6f), ball(46, 640, 11), text(66, 641, t, 17, C_WHITE, LEFT, 1170);
}

#undef box
#undef sl_side
#undef sl_panel
#undef text
#undef wrap
#undef disc
#undef poly
#undef line_to
#undef star
#undef ball
#undef item_ball
#undef coin
#undef arrow
#undef sl_who
#undef emblem

static int ol_fighter(void) {                             /* the one he shows; the profile's page chooses it */
    const char *h = s_ol_me.head; char have[8] = "";
    if (!ol_known()) return 0;
    const int can = ses_field(h, 29, have, sizeof have), f = can ? atoi(have) : -1;
    if (f >= 0 && f < 42) return s_ol.who.skin[0] = ses_int(h, 30), f;
    for (int i = 0; i < s_ol_me.n; i++) { const int c = ses_int(s_ol_me.line[i] + 2, 3); if (c >= 0 && c < 42) return c; }
    return 0;
}
enum { OL_OUT = 260, OL_DARK = 110, OL_IN = 280 };      /* ms: the menu there was darkens, then this one lights up; and the same back */
static uint32_t s_ol_out, s_sc_from, s_sc_at;
static int ol_leaving(void) { const uint32_t t = now_ms(); return (s_ol_out && t - s_ol_out < OL_OUT + 200) || (s_ol.from && t - s_ol.at < 200) || (s_sc_from && t - s_sc_at < 200); }
static volatile int s_ol_cover;
int ol_covers(void) { return s_ol_cover; }
/* a page opened from the main menu (the options, a new version) comes as the ONLINE one: the whole screen, by way of the dark */

static int ol_place(void) { return oy_place(s_ol.v.kind == OL_HOME ? 0 : s_ol.v.kind == OL_RESULT ? 1 : 2); }
static int sc_on(void) { return s_page && s_main && !ol_on(); }
static int sc_moving(uint32_t t) { return sc_on() && (!s_sc_from || t - s_sc_from < OL_IN + 60); }
static void s_ol_keep(uint32_t t) { s_ol.from |= 1, s_ol.at = t; }
static void ol_under_rows(int y0, int y1, const void *a_) {
    const uint32_t t = *(const uint32_t *)a_;
    for (int i = y0 * UI_W; i < y1 * UI_W; i++) { const uint32_t a = U[i] >> 24; if (a < 255) U[i] = mix(mix(oy_dot(i, t), RGB(8, 12, 28), 120), U[i], a) | 0xFF000000u; }
}
static void ol_under(void) { const uint32_t t = oy_turn(); if (s_oy.at[s_oy.k].far_) sl_rows(ol_under_rows, &t, UI_H), s_ol_cover = 1; }      /* (the shop, the profile...: the same place behind them, not the game's old menu) */
static void ol_dark_rows(int y0, int y1, const void *a) { const uint32_t k = *(const uint32_t *)a; for (int i = y0 * UI_W; i < y1 * UI_W; i++) U[i] = mix(0xFF000000u, U[i], k) | 0xFF000000u; }
static void ol_black(uint32_t a) { for (int i = 0; i < SL_ALL; i++) U[i] = a << 24; }
static void sc_show(uint32_t t) {
    if (!s_sc_from || t - s_sc_at > 1000) ol_place(), s_sc_from = (t = now_ms()) | 1;
    s_sc_at = t;
    const uint32_t old = t - s_sc_from;
    if (old < OL_DARK) { ol_black(old * 255 / OL_DARK); return; }
    ol_place(), ol_under();
    if (old < OL_IN) { const uint32_t k = (old - OL_DARK) * 255 / (OL_IN - OL_DARK); sl_rows(ol_dark_rows, &k, UI_H); }
}
static int ol_tick(void) {                                /* as sl_tick */
    static OlView was; static char dots;
    if (!ol_view(&s_ol.v)) {
        const uint32_t t = now_ms();
        if (s_ol.from) s_ol_cover = 0, s_ol_out = t - s_ol.at < 300 ? t | 1 : 0, s_ol.from = 0, pthread_mutex_lock(&s_ol_mx), s_ol_hot.n = 0, pthread_mutex_unlock(&s_ol_mx);
        if (s_sc_from) s_ol_cover = 0, s_ol_out = t - s_sc_at < 300 ? t | 1 : 0, s_ol.at = t - 20, s_sc_from = 0;
        if (!s_ol_out) return 0;
        if (t - s_ol.at < 15) return -1;                  /* (it goes away as it came) */
        const uint32_t gone = t - s_ol_out;
        s_ol.at = t;
        if (gone >= OL_OUT) { s_ol_out = 0; return 0; }
        if (gone < OL_DARK) { const uint32_t k = 255 - gone * 100 / OL_DARK; sl_rows(ol_dark_rows, &k, UI_H); } else ol_black((OL_OUT - gone) * 255 / (OL_OUT - OL_DARK));
        return 1;
    }
    const uint32_t t = now_ms();
    const OlView *v = &s_ol.v;
    s_ol_out = 0;
    if (!sl_ready()) return 0;
    s_sc_from = 0;
    if (s_ol.from && t - s_ol.at < (t - s_ol.moved < 320 ? 15u : 30u)) return -1;
    const uint64_t t0 = rt_now_us();
    if (s_ol.from && t - s_ol.at > 700) s_ol.from = (t - OL_DARK) | 1, s_ol.gw = 0;      /* (back from a fight: from the dark) */
    if (!ol_place()) return 0;
    if (!s_ol.from) s_ol.from = t | 1, s_ol.gw = 0, s_sl_top_is = 0, memset(&was, 0, sizeof was), s_ol.moved = t, disc_ready();
    if (was.since != v->since || was.kind != v->kind) s_ol.moved = t, s_ol.gw = 0, s_ol.serial = t;
    if (was.row != v->row) s_ol.moved = t;
    s_ol.at = t;
    static uint32_t me_at;
    if (t - me_at > 200) me_at = t, ses_copy(SES_PROF, &s_ol_me), ses_copy(SES_SEASON, &s_ol_season), ses_copy(SES_BOX, &s_got[SES_BOX]);
    s_ol.v.rank = ol_known() ? ses_int(s_ol_me.head, 4) : -1;
    s_ol.who.online = 1, s_ol.who.hidden = -1, s_ol.who.chr[0] = s_ol.who.chr[1] = ol_fighter(), s_ol.who.skin[1] = s_ol.who.skin[0];
    const int lone = v->kind == OL_LIST, right = v->kind == OL_HOME;
    const uint32_t turn = oy_turn();
    sl_rows(oy_rows, &turn, UI_H);
    if (lone) for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], RGB(8, 12, 28), 120) | 0xFF000000u;
    else if (v->kind != OL_RANKED && sl_ask(right, &s_ol.who, -1, -1, WW, WH, 0, .14f)) {
        const float in = clamp01((float)(t - s_ol.serial) / 300), off = (1 - in) * (1 - in) * (1 - in) * 260;
        if (right) sl_pic(s_sl_pic[1].px, WW, WH, WW / 2, WH, 1004 + off, 700, 1, 532, 0, UI_W, 664);
        else sl_pic(s_sl_pic[0].px, WW, WH, WW / 2, WH, (v->kind == OL_RESULT ? 270 : 202) - off, 700, 1, 0, 0, 640, 664);
    }
    if (v->kind == OL_WAIT) sl_secret(1078, 300, 1, t), ol_seek(t);
    /* what does not move is kept, and made again when it changes */
    const char say = (char)(s_note[0] && t - s_note_at < 3800 ? 1 + s_note_bad : 0);
    static uint32_t me_was, se_was, box_was;
    if (memcmp(&was, v, sizeof was) || say != dots || me_was != s_ol_me.serial || se_was != s_ol_season.serial || box_was != s_got[SES_BOX].serial) {
        static const SlDo k[] = {{IN_UP, IN_DOWN, "Choose"}, {IN_CROSS, -1, "Confirm"}, {IN_TRIANGLE, -1, "Back"}}, e[] = {{IN_UP, IN_DOWN, "Letter"}, {IN_LEFT, IN_RIGHT, "Place"}, {IN_CROSS, -1, "Done"}, {IN_TRIANGLE, -1, "Never mind"}}, z[] = {{IN_CROSS, -1, "Cancel"}};
        uint32_t *const u = U;
        was = *v, dots = say, me_was = s_ol_me.serial, se_was = s_ol_season.serial, box_was = s_got[SES_BOX].serial, s_sl_top_is = 0;
        U = s_sl_top, s_over = 1, memset(U, 0, (size_t)SL_ALL * 4), s_ol_hot_.n = 0;
        if (v->kind == OL_HOME) ol_home(), ol_bubble(550, 84, 400, v->help);
        else if (v->kind == OL_RANKED) ol_ranked();
        else if (v->kind == OL_WAIT) ol_wait();
        else if (v->kind == OL_RESULT) ol_result();
        else ol_list();
        if (v->kind == OL_WAIT) rm_feet(z, v->state != 1, "");
        else rm_feet(v->edit ? e : k, v->edit ? 4 : 3, v->kind == OL_LIST && v->n > 8 ? fmt("%d / %d", v->row + 1, v->n) : "");
        s_over = 0, U = u;
        pthread_mutex_lock(&s_ol_mx), s_ol_hot = s_ol_hot_, pthread_mutex_unlock(&s_ol_mx);
    }
    sl_top();
    if (v->kind == OL_RESULT && v->res.state == 4 && v->res.rank >= 0) {      /* the emblem: a promotion lands from far */
        const int e = (int)(144 * v->pulse); if (v->pulse > 1.02f) disc(792, 299, (float)e * .5f, RGB(255, 240, 180), RGB(255, 200, 80), 0, 0);
        emblem(v->res.rank, 792, 299, e > 260 ? 260 : e);
    }
    for (int i = 0; i < s_ol_hot_.n; i++) if (s_ol_hot_.r[i].i == v->row && v->state != 1) {      /* what is chosen: its frame glides */
        const float q = s_ol.gw <= 0 ? 1 : .42f, x = s_ol_hot_.r[i].x, y = s_ol_hot_.r[i].y, w = s_ol_hot_.r[i].w, h = s_ol_hot_.r[i].h;
        s_ol.gx += (x - s_ol.gx) * q, s_ol.gy += (y - s_ol.gy) * q, s_ol.gw += (w - s_ol.gw) * q, s_ol.gh += (h - s_ol.gh) * q;
        if (fabsf(s_ol.gx - x) + fabsf(s_ol.gy - y) + fabsf(s_ol.gw - w) + fabsf(s_ol.gh - h) < 1.2f) s_ol.gx = x, s_ol.gy = y, s_ol.gw = w, s_ol.gh = h;
        box((int)(s_ol.gx + .5f) - 3, (int)(s_ol.gy + .5f) - 3, (int)(s_ol.gw + .5f) + 6, (int)(s_ol.gh + .5f) + 6, 11, 0, 0, 0, C_GOLD, 3.2f);
    }
    static uint32_t began;                                /* (the first picture takes longer: the time counts from when it is there) */
    if (began != s_ol.from && t - s_ol.from < OL_IN) { const uint32_t late = now_ms() - t; s_ol.from += late, began = s_ol.from; }
    s_ol.at = now_ms();
    const uint32_t old = (int32_t)(t - s_ol.from) < 0 ? 0 : t - s_ol.from;
    if (old < OL_DARK) ol_black(old * 255 / OL_DARK);
    else { s_ol_cover = 1; if (old < OL_IN) { const uint32_t k = (old - OL_DARK) * 255 / (OL_IN - OL_DARK); sl_rows(ol_dark_rows, &k, UI_H); } }
    {   static int log_ = -1; static uint32_t n, all; if (log_ < 0) log_ = getenv("IW_SEL_LOG") != NULL; all += (uint32_t)(rt_now_us() - t0); if (++n == 60) { if (log_) rt_log("online page: %u us a picture", all / 60); n = all = 0; } }
    return 1;
}
