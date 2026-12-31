/* The Sphere Hunt: the dragon balls of the community's Discord at stake in one fight (Servidor/esferas.py; the bot keeps
   them). (only ui.c includes it) */
enum { HI_STAKE = 100, HI_GO = 110, HI_NO = 200 };
static struct { int stake; uint32_t from; } s_hu = {.stake = 1};

/* a place for a ball that is not there: its outline and its stars, faint */
static void hu_ball(float x, float y, float r, int stars, int have, int bet) {
    if (have) item_ball(x, y, r, stars);
    else disc(x, y, r, RGB(30, 42, 64), RGB(16, 23, 37), RGB(74, 92, 122), 2), text(x, y, fmt("%d", stars), 24, RGB(74, 92, 122), MID, 0);
    if (!bet) return;
    const float k = .5f + .5f * sinf((float)(now_ms() % 6283185u) * .005f);
    const uint32_t c = have ? C_RED : C_GREEN;
    for (int i = 0; i < 24; i++) { const float g = (float)i * .2617994f + (float)(now_ms() % 6283185u) * .0009f; disc(x + cosf(g) * (r + 8), y + sinf(g) * (r + 8), 1.8f + k * 1.1f, c, c, 0, 0); }
}
/* the dragon radar: it looks for a rival, or has found one */
static void hu_radar(float cx, float cy, float r, int found) {
    const float turn = (float)(now_ms() % 6283185u) * .0021f;
    disc(cx, cy, r + 15, RGB(236, 240, 248), RGB(150, 162, 184), C_INK, 3), disc(cx, cy, r + 4, RGB(20, 66, 44), RGB(12, 44, 30), C_INK, 2);
    box((int)cx - 13, (int)(cy - r) - 30, 26, 17, 5, RGB(236, 240, 248), RGB(150, 162, 184), 255, C_INK, 2);
    for (int y = (int)(cy - r); y <= (int)(cy + r); y++) for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
        const float u = (float)x + .5f - cx, v = (float)y + .5f - cy, d = sqrtf(u * u + v * v);
        if (d > r) continue;
        float a = turn - atan2f(v, u); a -= floorf(a / 6.2831853f) * 6.2831853f;
        const float trail = clamp01(1 - a / 1.5f), gu = fabsf(u - roundf(u / 26) * 26), gv = fabsf(v - roundf(v / 26) * 26), ln = clamp01(1.2f - fminf(gu, gv)), edge = clamp01((r - d) * .5f);
        const float l = .36f + .16f * (1 - d / r) + .34f * trail * trail;
        const uint32_t c = mix(RGB((int)(40 * l), (int)(225 * l), (int)(110 * l)), RGB(140, 255, 170), (uint32_t)(ln * 95));
        dot(x, y, c, (uint32_t)(255 * edge));
    }
    static const float at[5][2] = {{.42f, -.38f}, {-.55f, -.2f}, {.2f, .56f}, {-.3f, .42f}, {.68f, .22f}};
    for (int i = 0; i < 5; i++) {                        /* (each lights as the beam goes over it) */
        const float x = at[i][0], y = at[i][1]; float a = turn - atan2f(y, x); a -= floorf(a / 6.2831853f) * 6.2831853f;
        const float k = found ? 1 : clamp01(1 - a / 3.4f);
        if (k > .05f) disc(cx + x * r, cy + y * r, 5 + 3 * k, mix(RGB(30, 110, 60), RGB(255, 206, 70), (uint32_t)(k * 255)), mix(RGB(30, 110, 60), RGB(255, 140, 20), (uint32_t)(k * 255)), 0, 0);
    }
    const float p[3][2] = {{0, -.9f}, {.8f, .7f}, {-.8f, .7f}};
    poly(p, 3, cx, cy, 9, C_RED);
}
static void hu_card(int x, int y, int w, const char *t, int n, uint32_t c) {
    box(x, y, w, 64, 8, C_CELL, RGB(12, 18, 28), 255, c, 1.6f);
    text((float)x + 18, (float)y + 33, t, 17, C_WHITE, LEFT, w - 150), ball((float)(x + w) - 104, (float)y + 32, 15), text((float)(x + w) - 80, (float)y + 34, fmt("%d / 7", n), 22, c, LEFT, 0);
}
static void hunt(void) {
    enum { X = 34, W = 736 };
    const SesBlock *b = want(SES_BALLS, 3000, "BALLS");
    const int look = om_hunting(), known = b->serial != 0, open_ = known && ses_int(b->head, 0), have = known ? ses_int(b->head, 1) : 0;
    const char *stop = !known ? "" : have < 0 ? "Link your account on Discord first." : !open_ ? "The hunt is resting. Try again soon." : have >= 7 ? "You have the seven! Make your wish on Discord." : !have ? "You have no dragon balls yet. Catch one on Discord!" : NULL;
    const int most = stop ? 0 : 7 - have < have ? 7 - have : have;
    if (most && s_hu.stake > most) s_hu.stake = most;
    rm_back(7), sl_head(T("SPHERE HUNT"), have < 0 || !known ? "Discord" : fmt(T("You have %d of 7"), have));
    sl_panel(22, 76, 760, 584), sl_side(X, 88, W, 34, 7, 0), text(X + 14, 106, T("Your dragon balls"), 17, C_WHITE, LEFT, 0);
    if (!known) reachable(b);
    for (int i = 0; i < 7; i++) hu_ball(X + 62 + (float)i * 102, 182, 38, i + 1, i < have, most && (i >= have - s_hu.stake && i < have + s_hu.stake));
    text(X + 14, 254, T("How many do you bet?"), 17, C_GOLD, LEFT, 0);
    for (int i = 0; i < 3; i++) {
        const int x = X + i * 249, w = 238, can = i < most, on = can && s_hu.stake == i + 1, r = look ? 0 : hot(HI_STAKE + i, x, 272, w, 104, 0), n = known ? ses_int(b->head, 2 + i) : 0;
        if (on) sl_side(x, 272, w, 104, 9, 1); else box(x, 272, w, 104, 9, can ? C_VALUE : RGB(20, 28, 42), can ? C_CELL : RGB(14, 20, 31), 255, RGB(74, 92, 122), 1.4f);
        for (int k = 0; k <= i; k++) ball((float)x + (float)w / 2 + ((float)k - (float)i / 2) * 40, 304, can ? 16 : 11);
        text((float)x + (float)w / 2, 337, fmt(T(i ? "%d dragon balls" : "%d dragon ball"), i + 1), 16, can ? C_WHITE : C_DIM, MID, w - 16);
        text((float)x + (float)w / 2, 359, n ? fmt(T(n > 1 ? "%d waiting now" : "%d waiting now "), n) : T("Nobody waiting yet"), 12, n ? C_GREEN : on ? RGB(200, 218, 246) : C_DIM, MID, w - 16);
        if (r & W_FOCUS) lit(x, 272, w, 104, 9);
        if (r & W_PRESS) { if (can) s_hu.stake = i + 1, s_aim = 0, s_focus = HI_GO; else note(1, T(stop ? stop : have < i + 1 ? "You don't have that many dragon balls." : "That is more than you need to have the seven.")); }
    }
    if (most) hu_card(X, 392, 362, T("If you win"), have + s_hu.stake, C_GREEN), hu_card(X + 374, 392, 362, T("If you lose"), have - s_hu.stake, C_RED);
    else if (known) box(X, 392, W, 64, 8, C_CELL, RGB(12, 18, 28), 255, C_GOLD, 1.6f), text(X + W / 2, 425, T(stop), 18, C_GOLD, MID, W - 30);
    if (most && have + s_hu.stake == 7) text(X + W / 2, 482, T("One win and the seven are yours!"), 18, C_GOLD, MID, W);
    if (!look && rm_button(HI_GO, X, 506, W, 68, T("GO HUNTING"), most ? 0 : -1, 25)) { if (most) rm_wish(UW_HUNT, fmt("%d", s_hu.stake)), s_hu.from = now_ms(); else note(1, T(stop && *stop ? stop : "Loading...")); }
    text(X + W / 2, 610, T("The dragon balls are the ones of our Discord. Radar Z keeps them."), 14, C_SOFT, MID, W);

    sl_panel(792, 76, 466, 584), sl_side(804, 88, 442, 34, 7, 1), text(818, 106, T("How it works"), 17, C_WHITE, LEFT, 0);
    static const char *const how[6] = {"Both bet the same number.", "One fight, with the server's rules.", "The winner takes the balls right away.", "A draw changes nothing.", "Leaving the fight is losing it.", "With the seven, Shenlong grants a wish."};
    for (int i = 0; i < 6; i++) box(804, 132 + i * 44, 442, 38, 6, C_CELL, RGB(12, 18, 28), 255, 0, 0), item_ball(824, 151 + (float)i * 44, 12, i + 1), text(846, 152 + (float)i * 44, T(how[i]), 15, C_WHITE, LEFT, 392);
    char who[16] = ""; int n = 0, ago = 0;
    if (known) ses_field(b->head, 5, who, sizeof who), n = ses_int(b->head, 6), ago = ses_int(b->head, 7);
    text(818, 424, T("Your last hunt"), 15, C_SOFT, LEFT, 0);
    box(804, 440, 442, 118, 9, !n ? C_CELL : n > 0 ? RGB(24, 84, 46) : RGB(96, 28, 30), !n ? RGB(12, 18, 28) : n > 0 ? RGB(12, 46, 26) : RGB(52, 14, 18), 255, !n ? RGB(74, 92, 122) : n > 0 ? C_GREEN : C_RED, 1.6f);
    if (!n) text(1025, 499, T(known ? "You did not hunt yet." : "Loading..."), 16, C_DIM, MID, 400);
    else {
        text(1025, 467, T(n > 0 ? "VICTORY!" : "DEFEAT"), 24, n > 0 ? C_GOLD : C_WHITE, MID, 400);
        text(1025, 500, fmt(T(n > 0 ? "You took %d from %s" : "You lost %d to %s"), n > 0 ? n : -n, who), 17, C_WHITE, MID, 410);
        text(1025, 532, fmt(T("%s ago"), span(ago)), 13, C_SOFT, MID, 400);
    }
    text(1025, 600, T(have < 0 ? "On Discord, use the button \"Ligar minha conta\"." : "Win or lose, up to three hunts a day with the same rival."), 13, C_SOFT, MID, 430);
    const SlDo k[] = {{IN_CROSS, -1, "Choose"}, {IN_TRIANGLE, -1, "Back"}};
    if (!look) { rm_feet(k, 2, ""); return; }

    const int x = rm_open(560, 470, look == 1 ? T("Looking for a rival") : T("Rival found!")), s = (int)(now_ms() - s_hu.from) / 1000;
    hu_radar(640, 318, 104, look > 1);
    if (look == 1) {
        text(640, 462, fmt("%s%.*s", T("The radar is searching"), (int)(now_ms() / 400 % 4), "..."), 19, C_WHITE, MID, 500);
        text(640, 492, fmt(T(s_hu.stake > 1 ? "%d dragon balls" : "%d dragon ball"), s_hu.stake), 15, C_GOLD, MID, 0), text(640, 516, fmt("%d:%02d", s / 60, s % 60), 15, C_SOFT, MID, 0);
    } else text(640, 462, fmt(T("%s bet too!"), np_peer()), 23, C_GOLD, MID, 500), text(640, 498, T("The fight is about to start!"), 17, C_WHITE, MID, 500);
    if (look < 3 && rm_button(HI_NO, x + 170, 540, 220, 42, T("Cancel"), -1, 16)) rm_wish(UW_CANCEL, "");
}
static int hunt_back(void) { if (!om_hunting()) return 0; if (om_hunting() < 3) rm_wish(UW_CANCEL, ""); return 1; }
