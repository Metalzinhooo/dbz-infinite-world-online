/* The end of a fight online, after Street Fighter 6's: who won over the winner's scene, then a still picture of the winner,
   near, that fills the screen, with what they say, the score, and each player's own small menu on their side.
   And the word on leaving out the entrances, which both must ask for.
   (only ui.c includes it, after the selection, whose pieces it is made of) */
#include "rematch.h"
static void rm_face(int c, int x, int y, int small), rm_lock(int x, int y);      /* ui_rooms.h */
enum { AG_X = 36, AG_W = 250, AG_Y = 474, AG_H = 26, AG_DY = 30 };
void select_fight(SelView *out);                          /* runtime/select.c: who fought, dressed as they were, and where */
static struct { uint32_t since, at, told, sure[2], pic; float y[2]; int row[2], ok[2], secs, fresh, have; SelView who; } s_ag;

/* what each says after winning, by the game's order of the fighters */
static const char *const k_said[42] = {
    "That was fun! Let's fight again soon!", "I felt that one! Got any more?", "Did I win? I didn't even get angry!", "I'll protect everyone, whatever it takes.",
    "You trained hard. So did I.", "Justice always strikes the final pose!", "Hey, that was a great game!", "Know your place before a prince.",
    "I don't need to shout to beat you.", "The future is safe for one more day.", "Too slow! And I was going easy!", "I won? I mean... of course I won!",
    "Your guard opens when you get impatient.", "Discipline beats raw power.", "Once a desert wolf, always a wolf!", "The champion wins again! Autographs later!",
    "Never take your eyes off me.", "Two poses, one victory!", "Grandpa will love this story!", "Weak. Barely worth the trip.",
    "Is that all? I was only stretching!", "A perfect pose for a perfect win!", "Full power! How was that?", "You should have begged while you could.",
    "It is over. The birds are quiet again.", "Relax. It was only a game to me.", "Try not to scratch my clothes next time.", "My calculations were correct.",
    "Perfection has no rival.", "Hungry now. You look like candy!", "I'm bored. Find me someone stronger.", "(It laughs, and wants more.)",
    "The dark realm thanks you for your strength.", "The strongest in the universe is me.", "A low-class warrior changed his fate.", "I'm not done yet... stand up!",
    "Despair suits you.", "Gii! Gigii!", "Kneel before the new order.", "Your data was useful. You were not.",
    "Janemba! Janemba!", "A calm mind lands the last blow."};

static void ag_rays(int y0, int y1, const void *a_) {     /* the winner's light: rays from behind them, darker to the edges */
    const int s = *(const int *)a_;
    const uint32_t hot = s ? RGB(120, 205, 255) : RGB(255, 196, 96);
    for (int y = y0; y < y1; y++) for (int x = 0; x < UI_W; x++) {
        const float dx = (float)x - 640, dy = (float)y - 300, d = sqrtf(dx * dx + dy * dy) / 760, an = atan2f(dy, dx);
        const float v = sinf(an * 13 + .6f) * sinf(an * 29 + 2) + .35f * sinf(an * 61);
        const uint32_t c = U[y * UI_W + x];
        U[y * UI_W + x] = mix(mix(c, RGB(6, 8, 22), (uint32_t)(clamp01(d - .25f) * 190)), hot, (uint32_t)(clamp01((v - .1f) * 2.2f) * clamp01(1.15f - d) * 92 + clamp01(.55f - d) * 170)) | 0xFF000000u;
    }
}
static void ag_place(int side) {                          /* where they fought, out of focus, in the winner's colour */
    uint32_t *p = s_ag.who.stage_won >= 0 && s_ag.who.stage_won < SEL_ANY ? sl_photo(s_ag.who.stage_won) : NULL;
    enum { K = 8, GW = UI_W / K, GH = UI_H / K };
    static uint32_t g[GW * GH];
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
        uint32_t c[3] = {60, 66, 92}, n = 1;
        if (p) { c[0] = c[1] = c[2] = n = 0; for (int b = y * K - 8; b < y * K + 16; b += 2) for (int a = x * K - 8; a < x * K + 16; a += 2) if (a >= 0 && b >= 0 && a < UI_W && b < UI_H) { const uint32_t q = p[b * UI_W + a]; c[0] += q & 255, c[1] += q >> 8 & 255, c[2] += q >> 16 & 255, n++; } }
        g[y * GW + x] = RGB(c[0] / n, c[1] / n, c[2] / n);
    }
    free(p);
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) {
        const uint32_t w = side == 1 || (side < 0 && x + (360 - y) / 4 > 640) ? RGB(24, 84, 190) : RGB(206, 84, 24);
        U[y * UI_W + x] = mix(bil(g, GW, GH, ((float)x + .5f) / K, ((float)y + .5f) / K), w, 120) | 0xFF000000u;
    }
    if (side >= 0) sl_rows(ag_rays, &side, UI_H);
}
/* the still picture, made once: the winner near; after a draw, the two */
static void ag_still(int win) {
    uint32_t *const was = U;
    s_sl_base_is = -1, U = s_sl_base;                     /* (the stage's screen makes its own again) */
    ag_place(win);
    if (win >= 0) {
        const int chr = s_ag.who.chr[win]; float k = 1, in = 0, down = 0;      /* (as the VS screen has them) */
        for (size_t q = 0; q < sizeof k_face / sizeof *k_face; q++) if (k_face[q].who == chr) k = k_face[q].k, in = k_face[q].in, down = k_face[q].down;
        if (s_ag.have) sl_pic(s_sl_pic[2 + win].px, 1100, 900, 550, 450, 640 + (win ? -in : in) * 1.35f, 290 + down * 1.3f, 1.24f * k, 0, 0, UI_W, UI_H);
    }
    else for (int i = 0; i < 2; i++) if (s_ag.have >> i & 1) sl_pic(s_sl_pic[i].px, WW, WH, WW / 2, WH, i ? 850 : 430, 760, 1.1f, 0, 0, UI_W, UI_H);
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) {      /* darker where there is something to read */
        const float e = fabsf((float)x - 640) / 640, a = clamp01((e - .42f) * 1.9f) * clamp01(((float)y - 330) / 110) * .8f, b = clamp01(((float)y - 540) / 130) * .72f;
        const float v = a > b ? a : b;
        if (v > 0) U[y * UI_W + x] = mix(U[y * UI_W + x], RGB(6, 8, 18), (uint32_t)(v * 255)) | 0xFF000000u;
    }
    U = was;
}
/* a band that fades to the middle of the screen, from its player's side */
static void ag_band(int s, int y, int w, int h, uint32_t a, uint32_t b, uint32_t al) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const uint32_t f = i < w / 2 ? al : al * (uint32_t)(w - i) / (uint32_t)(w - w / 2);
        dot(s ? UI_W - AG_X - 1 - i : AG_X + i, y + j, mix(a, b, (uint32_t)(j * 255 / h)), f);
    }
}
static const char *ag_gain(const Rematch *r, int s, float u, uint32_t *c) {      /* what the fight gave or took */
    if (r->stake) {
        const int d = r->winner < 0 ? 0 : r->winner == s ? r->stake : -r->stake;
        *c = d > 0 ? C_GOLD : d < 0 ? RGB(255, 140, 120) : C_WHITE;
        return d ? fmt(T(r->stake == 1 ? "%s ball" : "%s balls"), fmt("%+d", d)) : T("The balls stay");
    }
    if (!r->ranked || !r->counted) return "";
    const int d = r->points[s], more = r->points[2 + s], n = r->points[4 + s];
    *c = n ? C_WHITE : d > 0 ? C_GOLD : d < 0 ? RGB(255, 140, 120) : C_WHITE;
    if (n) return fmt(T("Placement %d of %d"), n, r->points[6]);
    static char o[96];
    snprintf(o, sizeof o, "%s", fmt(T("%s points"), fmt("%+d", (int)((float)d * u + (d < 0 ? -.5f : .5f)))));
    if (more) { const size_t k = strlen(o); snprintf(o + k, sizeof o - k, "  (%s)", fmt(T("+%d of them a bonus"), more)); }
    return o;
}
static void ag_side(const Rematch *r, int s, float u) {
    static const char *const k[4] = {"Rematch", "Change fighter", "Back to the room", "Main menu"};
    const int at = s ? RIGHT : LEFT; const float x = s ? UI_W - AG_X - 14 : AG_X + 14;
    uint32_t c = C_WHITE;
    const char *const g = ag_gain(r, s, u, &c);
    text(x, AG_Y - 38, np_side_name(s), 18, C_WHITE, at, 240);
    if (*g) text(x, AG_Y - 17, g, 13, c, at, 250);
    for (int i = 0; i < 4; i++) {
        const int y = AG_Y + i * AG_DY, mine_ = (s == r->v.side ? r->v.allowed : r->v.side < 0 ? r->v.allowed | r->v.other : r->v.other) >> i & 1;
        const int on = r->v.row[s] == i && r->v.flow < 0, taken = r->v.flow == i, ok = on && r->v.ok[s];
        if (taken) ag_band(s, y, AG_W, AG_H, RGB(255, 226, 110), RGB(236, 130, 16), 245);
        else if (ok) ag_band(s, y, AG_W, AG_H, RGB(70, 190, 110), RGB(20, 110, 60), 235);
        const uint32_t ink = taken ? C_INK : !mine_ ? RGB(118, 126, 146) : C_WHITE;
        s_plain = taken;
        text(x, (float)y + 14, i == NV_LOBBY && !r->room ? T(r->stake ? "Back to the hunt" : "Leave the match") : T(k[i]), 15, ink, at, AG_W - 50);
        s_plain = 0;
        if (!mine_) rm_lock(s ? UI_W - AG_X - AG_W + 14 : AG_X + AG_W - 30, y + 13);
        if (ok || taken) { const float q = s ? UI_W - AG_X - AG_W + 60 : AG_X + AG_W - 60, z = (float)y + 13; line_to(q - 5, z, q - 1, z + 4, 1.4f, C_WHITE, 255), line_to(q - 1, z + 4, q + 6, z - 5, 1.4f, C_WHITE, 255); }
    }
    if (r->gone && s != r->v.side) text(x, AG_Y + 4 * AG_DY + 12, T("Left the match"), 13, C_RED, at, 250);
}
static void ag_score(const Rematch *r, int win) {
    enum { X = 468, Y = 538, SW = 344, SH = 46 };
    const int a = r->won[0], b = r->won[1], all = a + b;
    const uint32_t line = RGB(150, 160, 186);
    text(640, Y - 12, r->need > 1 ? fmt(T("First to %d wins"), r->need) : T(r->ranked ? "Ranked match" : r->stake ? "Sphere Hunt" : "Fights won"), 13, C_WHITE, MID, 180);
    box(X, Y, SW, SH, 6, RGB(24, 30, 46), RGB(12, 16, 28), 225, line, 1.2f);
    for (int s = 0; s < 2; s++) {
        const int fx = s ? X + SW - 62 : X + 1;
        for (int y = Y + 2; y < Y + SH - 2; y++) for (int x = s ? X + SW - 62 : X + 2; x < (s ? X + SW - 2 : X + 62); x++) dot(x, y, s ? S_TWO_ : S_ONE_, 200);
        rm_face(s_ag.who.chr[s], fx - 8, Y - 14, 1);
        if (win == !s) for (int y = Y + 2; y < Y + SH - 2; y++) for (int x = fx; x < fx + 60; x++) dot(x, y, RGB(10, 12, 22), 130);
        text(s ? X + SW - 98 : X + 98, Y + 24, win < 0 ? T("Draw") : T(win == s ? "WON" : "LOST"), 11, win == s ? C_GOLD : RGB(170, 178, 198), MID, 60);
    }
    text(640, Y + 25, fmt("%d - %d", a, b), 21, C_WHITE, MID, 60);
    if (all) {                                            /* how much each has won */
        const int w = SW * a / all;
        for (int y = Y + SH + 8; y < Y + SH + 14; y++) for (int x = 0; x < SW; x++) dot(X + x, y, x < w ? S_ONE : S_TWO, 255);
        text(X - 8, Y + SH + 11, fmt("%d%%", 100 * a / all), 12, C_WHITE, RIGHT, 0), text(X + SW + 8, Y + SH + 11, fmt("%d%%", 100 - 100 * a / all), 12, C_WHITE, LEFT, 0);
    }
}
static void ag_marks(const Rematch *r, uint32_t t, float dt) {
    const float beat = .5f + .5f * sinf((float)(t % 62832u) / 1000 * 5);
    if (r->v.flow < 0) for (int s = 0; s < 2; s++) {      /* each player's own mark, on their side */
        const float want = (float)(AG_Y + r->v.row[s] * AG_DY);
        if (s_ag.y[s] <= 0) s_ag.y[s] = want;
        s_ag.y[s] += (want - s_ag.y[s]) * (1 - expf(-dt * 24));
        if (fabsf(s_ag.y[s] - want) < .6f) s_ag.y[s] = want;
        const int y = (int)(s_ag.y[s] + .5f);
        if (!r->v.ok[s]) ag_band(s, y, AG_W, AG_H, s ? S_TWO : S_ONE, s ? S_TWO_ : S_ONE_, (uint32_t)(150 + 50 * beat));
        for (int j = y; j < y + AG_H; j++) for (int i = 0; i < 4; i++) dot(s ? UI_W - AG_X - 1 - i : AG_X + i, j, r->v.ok[s] ? C_GREEN : C_GOLD, 255);
    }
    const int left = r->v.known && r->v.flow < 0 && !r->gone ? r->v.secs : 0;
    if (left > 0) text(640, 506, fmt("%d", left), 17, left > 10 ? C_GOLD : C_RED, MID, 60);
}
static const char *ag_say(const Rematch *r, uint32_t *ink) {
    const NpVote *v = &r->v; const int me = v->side;
    const char *t; uint32_t c = C_WHITE; static char low[128];
    if (r->gone || v->flow >= 0) t = r->text, c = r->gone || v->flow >= NV_LOBBY ? RGB(255, 140, 120) : C_GREEN;
    else if (!v->known) t = T("Waiting for the server...");
    else if (me < 0) t = T("They are choosing what comes next");
    else if (v->ok[me] && v->row[0] != v->row[1]) t = fmt(T("%s is on another choice"), np_side_name(1 - me)), c = C_GOLD;
    else if (v->ok[me]) t = fmt(T("Waiting for %s"), np_side_name(1 - me));
    else if (r->need > 1 && (r->won[0] >= r->need || r->won[1] >= r->need)) t = fmt(T("%s wins the set!"), np_side_name(r->won[0] < r->won[1])), c = C_GOLD;
    else if (r->need > 1) t = T("The set is not over: go on with the rematch"), c = C_GOLD;
    else if (r->ranked) t = T(v->left ? "Whoever wins the rematch earns more points" : "No rematch left in this match"), c = v->left ? C_WHITE : C_GOLD;
    else if (r->stake) t = T(r->winner < 0 ? "A draw changes nothing." : "The winner takes the balls right away.");
    else if (!v->left) t = T("One fight at a time here");
    else if (v->left != NV_NONE) t = fmt(T("Rematches left: %d"), v->left);
    else t = T("As many rematches as you like");
    snprintf(low, sizeof low, "%s", t);
    for (char *p = low; *p; p++) if (*p == '\n') *p = ' ';
    *ink = c;
    return low;
}
static int ag_tick(void) {                                /* as sl_tick */
    static uint32_t spent, frames;
    Rematch r;
    if (!rematch_view(&r) || !sl_ready()) { s_ag.since = 0; return 0; }
    const uint32_t t = now_ms();
    if (s_ag.since == r.since && t - s_ag.at < 15) return -1;
    const uint64_t t0 = rt_now_us();
    const int win = r.winner == 0 || r.winner == 1 ? r.winner : -1;
    if (s_ag.since != r.since) {
        memset(&s_ag, 0, sizeof s_ag), s_ag.since = r.since, s_ag.at = t, s_ag.secs = 99, s_ag.fresh = 1;
        disc_ready(), select_fight(&s_ag.who), ag_still(win), sfx_play(SFX_SCREEN);
        for (int i = 0; i < 2; i++) s_ag.row[i] = r.v.row[i];
    }
    int have = 0;                                         /* (the same picture as the VS screen's: it is there already) */
    if (win >= 0) have = sl_ask(2 + win, &s_ag.who, 0, .5f, 1100, 900, .56f, .12f) != 0;
    else for (int i = 0; i < 2; i++) have |= (sl_ask(i, &s_ag.who, 0, .5f, WW, WH, 0, .14f) != 0) << i;
    if (have != s_ag.have) s_ag.have = have, s_ag.pic = t, ag_still(win);
    const float dt = fminf((float)(t - s_ag.at) / 1000, .05f);
    s_ag.at = t;
    static uint32_t opened, shown_;
    if (shown_ != r.since) shown_ = r.since, opened = t;
    for (int i = 0; i < 2; i++) { if (r.v.ok[i] && !s_ag.ok[i]) s_ag.sure[i] = t; s_ag.ok[i] = r.v.ok[i]; }
    if (r.v.known && r.v.flow < 0 && r.v.secs <= 10 && r.v.secs < s_ag.secs && r.v.secs > 0) sfx_play(SFX_TICK);
    if (r.v.known) s_ag.secs = r.v.secs;
    if (r.counted && !s_ag.told) s_ag.told = t;
    memcpy(U, s_sl_base, (size_t)SL_ALL * 4);
    /* what does not move is kept, and made again when it changes */
    struct { Rematch r; uint32_t fill; } now; static uint8_t kept[sizeof now];
    memset(&now, 0, sizeof now), memcpy(&now.r, &r, sizeof r);
    const float go = clamp01((float)(t - s_ag.told) / 900);      /* (the points count up) */
    if (r.counted && go < 1) now.fill = t;
    if (s_ag.fresh || memcmp(kept, &now, sizeof now)) {
        const int me = r.v.side, mine_ = me >= 0 && r.v.flow < 0 && !r.gone;
        uint32_t *const was = U, ink;
        memcpy(kept, &now, sizeof now), s_ag.fresh = 0, s_sl_top_is = 0;
        U = s_sl_top, s_over = 1, memset(U, 0, (size_t)SL_ALL * 4);
        text(36, 38, T("RESULT"), 24, C_GOLD, LEFT, 260);
        for (int s = 0; s < 2; s++) ag_side(&r, s, 1 - (1 - go) * (1 - go));
        ag_score(&r, win);
        if (win >= 0 && s_ag.who.chr[win] >= 0 && s_ag.who.chr[win] < 42) text(640, 628, fmt("\"%s\"", T(k_said[s_ag.who.chr[win]])), 17, C_WHITE, MID, 660);
        const char *const say = ag_say(&r, &ink);
        text(640, 656, say, 13, ink, MID, 600);
        if (mine_) { float x = AG_X; if (r.v.ok[me]) hint(x, 696, IN_CIRCLE, -1, T("Think again")); else x = hint(x, 696, IN_UP, IN_DOWN, T("Choose")), hint(x, 696, IN_CROSS, -1, T("Confirm")); }
        else if (me < 0) text(AG_X, 696, T("You are watching"), 13, C_GOLD, LEFT, 0);
        s_over = 0, U = was;
    }
    ag_marks(&r, t, dt), sl_top();
    const float f = 1 - clamp01((float)(t - (s_ag.pic ? s_ag.pic : t)) / 260);      /* (a flash, as a photograph is taken) */
    if (f > 0 && s_ag.pic) for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], C_WHITE, (uint32_t)(f * f * 200)) | 0xFF000000u;
    uint32_t a = t - opened < 200 ? (t - opened) * 255 / 200 : 255;
    if (r.closed && t - r.closed > 800) a = t - r.closed < 1050 ? 255 - (t - r.closed - 800) * 255 / 250 : 0;
    if (a < 255) for (int i = 0; i < SL_ALL; i++) U[i] = (U[i] & 0xFFFFFFu) | a << 24;
    spent += (uint32_t)(rt_now_us() - t0);
    if (++frames == 60) rt_log("rematch: %u us a picture", spent / 60), spent = frames = 0;
    return 1;
}
static void ag_mouse(float x, float y, int hit) {
    static int over = -1;
    const int i = (int)floorf((y - AG_Y) / AG_DY), on = (x < AG_X + AG_W || x >= UI_W - AG_X - AG_W) && i >= 0 && i < 4 ? i : -1;
    if (hit && y >= 676) rematch_point(-1, 1);            /* (the words below: think again) */
    else if (on >= 0 && (hit || on != over)) rematch_point(on, hit);
    over = on;
}
/* ---- over the fight itself: the entrances' word, and who won */
static int wn_up(void) { int a[2], s, c; return skip_view(a, &s) == 1 ? s >= 0 : winner_view(&c) >= 0; }
static int wn_tick(void) {                                /* as sl_tick */
    static uint32_t since, at, last; static int was = -1;
    int asked[2], side, chr = 0, key = 0;
    const int skip = skip_view(asked, &side) == 1 && side >= 0, win = skip ? -1 : winner_view(&chr);
    if (!skip && win < 0) { was = -1; return 0; }
    const uint32_t t = now_ms();
    key = skip ? 1 + asked[side] + 2 * asked[1 - side] : 10 + win;
    if (key != was) { since = t; if (skip && was > 0 && asked[1 - side]) sfx_play(SFX_MOVE); }
    else if (t - since > 700 && (t - since < 3500 || t - since > 4100) && t - last < 400) return -1;      /* (it stands still by now) */
    else if (t - at < 15) return -1;
    was = key, at = last = t;
    const float u = clamp01((float)(t - since) / 240), e = 1 - (1 - u) * (1 - u) * (1 - u);
    memset(U, 0, (size_t)SL_ALL * 4), s_over = 1;
    if (skip) {
        const char *const s = T(asked[side] ? "Only the rival's OK is missing" : asked[1 - side] ? "The rival wants to skip: accept?" : "Skip the entrance");
        const int w = (int)text_w(s, 15) + 62, x = UI_W - 28 - w, y = 664;
        box(x, y, w, 32, 8, RGB(20, 26, 42), RGB(10, 14, 26), 215, asked[side] ? C_GREEN : asked[1 - side] ? C_GOLD : RGB(120, 130, 156), 1.4f);
        if (asked[side]) line_to((float)x + 15, y + 16, (float)x + 20, y + 21, 1.8f, C_GREEN, 255), line_to((float)x + 20, y + 21, (float)x + 29, y + 10, 1.8f, C_GREEN, 255);
        else sign(IN_CROSS, (float)x + 12, y + 16, 12);
        text((float)x + 44, y + 17, s, 15, C_WHITE, LEFT, 0);
        for (int i = 0; i < 2; i++) disc((float)x + w - 22 + i * 10, y - 7, 3.6f, asked[i] ? C_GREEN : RGB(90, 98, 120), asked[i] ? C_GREEN : RGB(60, 68, 90), C_INK, 1);      /* (who asked) */
    } else {
        const uint32_t al = t - since < 3600 ? 255 : t - since < 3900 ? 255 - (t - since - 3600) * 255 / 300 : 0;
        const char *const who = om_fighter(chr);
        const int half = (int)((text_w(who, 24) / 2 + 60) * e), y0 = 470;
        for (int y = y0; al && y < y0 + 34; y++) for (int i = -half; i < half; i++) dot(640 + i, y, mix(win ? S_TWO : S_ONE, win ? S_TWO_ : S_ONE_, (uint32_t)((y - y0) * 7)), (uint32_t)(clamp01((1 - fabsf((float)i) / (float)half) * 2.4f) * (float)al * .9f));
        if (al == 255) text(640, y0 + 18, who, 24, C_WHITE, MID, 460);      /* (goes with the game's own word, that is under it) */
    }
    s_over = 0;
    return 1;
}
