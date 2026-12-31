/* The Victory Chest: who wins a fight online sees it open by itself, over the picture, before the menu after the fight. Only
   Zeni inside; the server has already drawn it and paid (its SHOP block says so: Q the fight|the coins|the rarity).
   (only ui.c includes it, after the inventory) */
int np_results(void), np_after_fight(void);                 /* runtime/netplay.c */
enum { WIN_LANDS = 420, WIN_OPENS = 1150, WIN_COUNTS = 950, WIN_ENDS = 4300, WIN_X = 140, WIN_Y = 104, WIN_W_ = 1000, WIN_H_ = 512 };
static struct { int fights, hope, asks, amount, rarity; uint32_t ended, after, serial, drawn; char ref[32], told[32]; volatile uint32_t at; volatile int skip; } s_win;

int ui_win_up(void) { return s_win.at != 0; }
int ui_win_opened(void) { return s_win.at && now_ms() - s_win.at >= WIN_OPENS; }
/* the menu after the fight waits: the chest is there, or it is about to come */
int ui_win_hold(void) { return s_win.at || s_win.hope; }

static void win_hear(void) {
    static SesBlock b;
    ses_copy(SES_SHOP, &b);
    if (b.serial == s_win.serial) return;
    s_win.serial = b.serial;
    for (int i = 0; i < b.n; i++) {
        char ref[32];
        if (b.line[i][0] != 'Q') continue;
        ses_field(b.line[i] + 2, 0, ref, sizeof ref);
        if (!ref[0] || !strcmp(ref, s_win.told)) continue;
        snprintf(s_win.ref, sizeof s_win.ref, "%s", ref);
        s_win.amount = ses_int(b.line[i] + 2, 1), s_win.rarity = ses_int(b.line[i] + 2, 2) & 3;
    }
}
static void win_poll(void) {
    static const int ask[4] = {900, 2200, 4000, 6500};
    const int n = np_results();
    const uint32_t now = now_ms();
    if (n != s_win.fights) {
        if (n > s_win.fights && np_by_server() && !np_watching() && np_winner() == !np_is_host()) s_win.hope = 1, s_win.asks = 0, s_win.ended = now, s_win.after = 0, s_win.ref[0] = 0;
        s_win.fights = n;
    }
    if (!s_win.hope) return;
    if (np_in_fight() || now - s_win.ended > 20000) { s_win.hope = 0; return; }
    if (s_win.asks < 4 && now - s_win.ended > (uint32_t)ask[s_win.asks] && ses_state() == 2) s_win.asks++, ses_ask("SHOP");
    if (!s_win.ref[0]) win_hear();
    if (!np_after_fight()) return;
    if (!s_win.after) s_win.after = now | 1;
    if (s_win.ref[0] && !s_page) {
        rt_log("online: the victory chest: %s, %d", s_win.ref, s_win.amount);
        snprintf(s_win.told, sizeof s_win.told, "%s", s_win.ref);
        s_win.hope = s_win.skip = 0, s_win.drawn = 0, s_win.at = now | 1;
    } else if (now - s_win.after > 1500) s_win.hope = 0;        /* (none this time, or the server is late: nobody waits for it) */
}
static void win_draw(int ms) {
    const int open = ms >= WIN_OPENS, run = ms - WIN_OPENS, cx = WIN_X + WIN_W_ / 2;
    const uint32_t col = s_win.rarity ? k_rare_c[s_win.rarity] : C_GOLD;
    for (int i = 0; i < UI_W * UI_H; i++) U[i] = 0x96000000u;
    box(WIN_X, WIN_Y, WIN_W_, WIN_H_, 20, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 3);
    box(WIN_X + 16, WIN_Y + 70, WIN_W_ - 32, WIN_H_ - 86, 14, mix(RGB(24, 28, 48), col, 46), RGB(12, 14, 26), 255, mix(C_INK, col, 190), 2);
    text((float)cx, WIN_Y + 38, T("Victory Chest"), 30, C_WHITE, MID, WIN_W_ - 60);
    const int floor_ = WIN_Y + 404;                             /* where it stands */
    glow_at((float)cx, (float)floor_ - 130, 300, 165, col, open ? 170 : 80);
    if (open) beams((float)cx, (float)floor_ - 146, 168, RGB(255, 240, 190), run < 400 ? 90 + 150 * (400 - run) / 400 : 90);
    const float in = clamp01((float)ms / WIN_LANDS), hit = ms > WIN_LANDS ? clamp01(1 - (float)(ms - WIN_LANDS) / 160) : 0;
    const float shake = open || ms < WIN_LANDS + 200 ? 0 : 7 * clamp01((float)(ms - WIN_LANDS - 200) / (WIN_OPENS - WIN_LANDS - 200)), pop = open ? 12 * clamp01(1 - (float)run / 220) : 0;
    const int w = 384 + (int)(20 * hit + pop), h = 360 - (int)(22 * hit - pop), up = (int)(250 * (1 - in) * (1 - in));
    glow_at((float)cx, (float)floor_ - 10, 190 * (.5f + .5f * in), 24, RGB(0, 0, 0), 170);
    const Img *m = lid_img(9, lid_swing(run));
    if (open) sparkles((float)cx, (float)floor_ - 150, col, run);
    if (m) {
        const int x = cx - w / 2 + (int)(sinf((float)ms * .06f) * shake), y = floor_ - h + 26 - up - (int)(fabsf(sinf((float)ms * .024f)) * shake);
        const int cut = WIN_Y + 74 - y;                         /* (it comes from behind the title) */
        if (cut <= 0) shrunk(m->px, m->w, m->h, x, y, w, h, 0);
        else if (cut < h) shrunk(m->px + cut * m->h / h * m->w, m->w, m->h - cut * m->h / h, x, y + cut, w, h - cut, 0);
    }
    if (open) for (int i = 0; i < 16; i++) {                    /* coins that jump out of it, to both sides */
        const float t = (float)(run - i * 45) / 1000, side = i & 1 ? 1.f : -1.f, v = 150 + 23 * (float)(i * 7 % 9);
        if (t <= 0) continue;
        const float x = (float)cx + side * (40 + v * t * 1.25f), y = (float)floor_ - 150 - (330 + 22 * (float)(i * 5 % 7)) * t + 760 * t * t, rest = (float)floor_ + 4 - 6 * (float)(i % 3);
        coin(y > rest && t > .3f ? (float)cx + side * (190 + 15.5f * (float)(i / 2)) : x, y > rest && t > .3f ? rest : y, 13);
    }
    if (open) {
        const float t = clamp01((float)run / WIN_COUNTS), k = 1 - (1 - t) * (1 - t) * (1 - t);
        const int big = 46 + (int)(8 * clamp01(1 - fabsf((float)run - WIN_COUNTS - 60) / 160));
        text((float)cx, WIN_Y + 450, fmt("+%s Zeni", money((int)(k * (float)s_win.amount + .5f))), big, t < 1 ? C_WHITE : C_GOLD, MID, WIN_W_ - 80);
        if (s_win.rarity && t >= 1) box(WIN_X + 40, WIN_Y + 432, 150, 36, 8, col, mix(col, C_INK, 110), 255, 0, 0), text(WIN_X + 115, WIN_Y + 450, T(k_rarity[s_win.rarity]), 17, C_WHITE, MID, 138);
    }
}
/* -1: it is not there; 1: it was drawn again */
static int win_tick(void) {
    const uint32_t now = now_ms();
    if (!s_win.at) return -1;
    int ms = (int)(now - s_win.at);
    if (s_win.skip) {                                           /* (once: straight to the coins; again: away) */
        s_win.skip = 0;
        if (ms < WIN_OPENS + WIN_COUNTS) s_win.at = (now - WIN_OPENS - WIN_COUNTS) | 1, ms = WIN_OPENS + WIN_COUNTS;
        else if (ms > WIN_OPENS + WIN_COUNTS + 1000) ms = WIN_ENDS;      /* (whoever presses without stopping still sees them) */
    }
    if (ms >= WIN_ENDS || np_in_fight()) { s_win.at = 0; return -1; }
    if (now - s_win.drawn < 16) return 0;
    static uint32_t of; static int heard;                       /* it lands, opens, the coins, the sum */
    if (!s_win.drawn || of > now) heard = 0;
    of = now;
#define CUE(t) (heard < (t) && ms >= (t))
    if (CUE(WIN_LANDS)) sfx_play(SFX_LAND);
    if (CUE(WIN_OPENS)) sfx_play(SFX_OPEN);
    if (ms > WIN_OPENS + 120 && ms < WIN_OPENS + WIN_COUNTS && heard / 95 != ms / 95) sfx_play_at(SFX_COIN, .55f);
    if (CUE(WIN_OPENS + WIN_COUNTS)) sfx_play(s_win.rarity > 1 ? SFX_RARE : SFX_PRIZE);
#undef CUE
    heard = ms;
    s_win.drawn = now;
    win_draw(ms);
    return 1;
}
static void win_skip(void) { if (s_win.at && now_ms() - s_win.at > 900) s_win.skip = 1; }      /* (what was still pressed from the fight does not count) */
