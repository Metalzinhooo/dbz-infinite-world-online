/* The training fight's display: the input history down the sides, the frame meter along the bottom, and its pause menu.
   What they show is runtime/trainhud.c's. (only ui.c includes it) */
#include "trainhud.h"
int om_train_out(void);                                  /* online_menu.c: the way back to the room, nothing to ask */
/* waiting for a rival in a room, the way out goes back to it */
static const char *tp_name(int page, int row, const char *name) { OmWait o; return !page && row == TG_MAIN && om_wait(&o) ? "Back to the room" : name; }
int np_look(int side);                                   /* runtime/netplay.c: the skin worn there, its aura from bit 8 */
#define P_ONE RGB(255, 122, 34)
#define P_TWO RGB(52, 142, 255)
#define F_START RGB(0, 182, 146)
#define F_ACTIVE RGB(214, 38, 92)
#define F_RECOVER RGB(0, 112, 196)
#define F_MOVE RGB(70, 226, 244)
#define F_STUN RGB(252, 232, 50)
#define F_SHOT RGB(236, 134, 14)
static const uint32_t k_part[] = {[TH_NONE] = RGB(44, 58, 82), [TH_START] = F_START, [TH_ACTIVE] = F_ACTIVE, [TH_RECOVER] = F_RECOVER, [TH_MOVE] = F_MOVE, [TH_STUN] = F_STUN};

/* whose it is: a plate in his colour, with one of the balls */
const char *np_player(int side);
static int sf_up(void);
static int s_plate_names;                                /* a replay: who they are */
static void plate(int x, int y, int w, int side) {
    box(x, y, w, 17, 5, side ? RGB(84, 168, 255) : RGB(255, 158, 62), side ? RGB(16, 74, 176) : RGB(206, 74, 8), 232, side ? RGB(8, 34, 84) : RGB(104, 34, 4), 1.2f);
    box(x + 3, y + 2, w - 6, 5, 3, C_WHITE, C_WHITE, 46, 0, 0);
    ball((float)x + 9, (float)y + 8.5f, 9.5f);
    text((float)x + 23, (float)y + 9, s_plate_names ? np_player(side) : fmt(T("Player %d"), side + 1), 12, C_WHITE, LEFT, w - 27);
}
/* ---- the input history: how long, which way, which buttons; the newest on top. Small, and the fight seen through it */
enum { HI_Y = 180, HI_DY = 19, HI_W = 126 };
static void train_history(const ThView *v, int side) {
    static const uint8_t order[] = {IN_SQUARE, IN_TRIANGLE, IN_CROSS, IN_CIRCLE, IN_L1, IN_R1, IN_L2, IN_R2, IN_SELECT, IN_START};
    const int top = HI_Y + (ux_hud() == 4 ? 22 : s_plate_names && !sf_up() ? 212 : 0);     /* (below the Classic bars' faces; in a replay with the game's own bars, below its words of the damage) */
    const int most = ((ux_hud() == 4 ? 600 : 706) - top) / HI_DY;      /* down to the foot of the screen, or to the Classic bars' ki */
    const int x = side ? UI_W - HI_W - 8 : 8;
    if (v->rows[side]) plate(x, top - 29, HI_W, side);
    for (int i = 0; i < v->rows[side] && i < most; i++) {
        const ThRow *r = &v->row[side][i];
        const int mid = top + i * HI_DY, way = r->buttons >> 12;
        float at = (float)x + 58;
        box(x, mid - 9, HI_W, 18, 5, i ? C_CELL : RGB(44, 66, 104), i ? RGB(14, 21, 32) : C_CELL, i ? 128 : 205, i ? 0 : C_GOLD, i ? 0 : 1.3f);
        box(x, mid - 9, 34, 18, 5, C_VALUE, C_VALUE, i ? 120 : 190, 0, 0);
        text((float)x + 28, (float)mid, fmt("%d", r->frames), 12, i ? C_WHITE : C_GOLD, RIGHT, 0);
        /* (port order: up, right, down, left from 0x1000) */
        if (way) way_sign((float)x + 43, (float)mid, 8, way, C_WHITE);
        else text((float)x + 43, (float)mid, "N", 10, RGB(190, 196, 208), MID, 0);
        for (unsigned b = 0; b < sizeof order; b++) {
            if (!(r->buttons & 0x0fff & k_in_bit[order[b]])) continue;
            sign(order[b], at, (float)mid, 8.5f);
            at += sign_w(order[b], 8.5f) + 3;
        }
    }
}

/* ---- the frame meter: a cell a frame, a bar for each side. Low and thin, the stage seen behind the cells not reached */
enum { MT_X = 240, MT_W = 800, MT_H = 14, MT_1 = 637, MT_2 = 654 };
static void meter_cell(int x, int y, int w, int h, const ThCell *c, int now) {
    uint32_t col = k_part[c->kind];
    box(x, y, w, h, 0, mix(col, C_WHITE, c->kind ? 84 : 20), mix(col, C_INK, c->kind ? 62 : 20), c->kind ? 250 : 130, 0, 0);
    if (c->mark & TM_SAFE) for (int j = 2; j + 2 <= h; j += h > 20 ? 6 : 5) box(x, y + j, w, h > 20 ? 3 : 2, 0, C_WHITE, C_WHITE, 255, 0, 0);
    if (c->mark & TM_SHOT) box(x, y + h - h / 3, w, h / 3, 0, F_SHOT, F_SHOT, 255, 0, 0);
    if (now) box(x - 1, y - 1, w + 2, h + 2, 1, 0, 0, 0, C_GOLD, 1.8f);
}
static void train_bar(const ThView *v, int side, int y) {
    const uint32_t his = side ? RGB(74, 150, 255) : C_FRAME;
    box(MT_X - 4, y - 2, MT_W + 7, MT_H + 4, 4, RGB(8, 13, 24), RGB(16, 25, 42), 190, mix(his, C_INK, 70), 1.2f);      /* the groove they lie in */
    for (int i = 0; i < TH_PIPS; i++) {
        const int a = MT_X + i * MT_W / TH_PIPS, w = MT_W / TH_PIPS - 1;
        const ThCell *c = &v->cell[side][i];
        if (!c->kind && !c->mark) box(a, y, w, MT_H, 0, i % 10 == 9 ? RGB(78, 104, 150) : RGB(46, 64, 98), RGB(28, 41, 66), 150, 0, 0);
        else {
            meter_cell(a, y, w, MT_H, c, 0);
            box(a, y + 1, w, MT_H / 2 - 2, 0, C_WHITE, C_WHITE, 58, 0, 0), box(a, y + MT_H - 2, w, 2, 0, C_INK, C_INK, 70, 0, 0);      /* light above, shade below */
        }
    }
    if (v->at >= 0) box(MT_X + v->at * MT_W / TH_PIPS - 1, y - 2, MT_W / TH_PIPS + 1, MT_H + 4, 2, 0, 0, 0, C_GOLD, 2);
    for (int i = 0; i < TH_PIPS; i++) if (v->cell[side][i].len) text((float)(MT_X + (i + 1) * MT_W / TH_PIPS - 2), (float)y + MT_H / 2.f, fmt("%d", v->cell[side][i].len), 13, C_WHITE, RIGHT, 0);
}
static void train_stats(const ThView *v, int side, float y) {
    const int run = v->running, adv = side ? -v->advantage : v->advantage, say = !run && v->have_adv;
    struct { const char *name, *v; uint32_t c; } part[3] = {
        {"Startup", v->startup[side] ? fmt("%dF", v->startup[side]) : "--", C_WHITE},
        {"Total", !run && v->total[side] ? fmt("%dF", v->total[side]) : "--", C_WHITE},
        {"Advantage", say ? fmt("%+dF", adv) : "--", !say || !adv ? C_WHITE : adv > 0 ? RGB(112, 190, 255) : RGB(255, 104, 96)}};
    plate(MT_X - 4, (int)y - 9, 128, side);
    if (v->code[side][2]) text((float)MT_X + 128, y, fmt("%d-%x-%d: %d", v->code[side][0], v->code[side][1], v->code[side][2], v->code[side][3]), 12, C_GOLD, LEFT, 110);
    for (int i = 0; i < 3; i++) {                          /* three columns, to the bar's other end */
        const int vw = 54, right = MT_X + MT_W + 3 - (2 - i) * 218;
        const uint32_t c = part[i].c == C_WHITE ? part[i].v[0] == '-' ? C_DIM : C_GOLD : part[i].c;
        text((float)(right - vw - 8), y, T(part[i].name), 13, C_SOFT, RIGHT, 0);
        box(right - vw, (int)y - 9, vw, 18, 5, RGB(52, 76, 116), C_VALUE, 225, part[i].v[0] == '-' && !part[i].v[2] ? 0 : mix(c, C_INK, 90), 1.2f);
        text((float)right - vw / 2.f, y, part[i].v, 14, c, MID, 0);
    }
}

/* ---- the pause menu: the options screen's own frame, tabs and rows (ui.c), and beside them what the row does, done by the
   two who fight, in the game's own moves (preview.c) */
typedef struct { const char *name, *help; int n; const char *v[6]; } Tr;      /* n: how many values; 0 an action */
static const char *const k_status[4] = {"FIRST ATTACK", "3 HITS", "DAMAGE 1280", "MAX 2460"};
static const Tr k_game_rows[TG_N] = {
    [TG_CONTINUE] = {"Continue", "Back to the fight.", 0, {0}},
    [TG_CPU] = {"CPU behavior", "What the other fighter does while you train.", 5, {"Do nothing", "Guard type 1", "Guard type 2", "Battle", "Player control"}},
    [TG_LEVEL] = {"CPU level", "How strong the CPU is when it fights. Only with the behavior on Battle.", 5, {"Very weak", "Weak", "Normal", "Strong", "Very strong"}},
    [TG_KI] = {"Ki blast reaction", "What the other fighter does with your ki blasts.", 3, {"Do nothing", "Deflect", "Reflect"}},
    [TG_COUNTER] = {"Counter", "The other fighter answers your blows with counters.", 2, {"Off", "On"}},
    [TG_ROLL] = {"Roll", "The other fighter rolls as it gets up.", 2, {"Off", "On"}},
    [TG_DISPLAY] = {"Game's own display", "The original numbers and commands. Only with the frame meter and the input history off.", 4, {"Status and commands", "Status", "Commands", "Off"}},
    [TG_RESET] = {"Reset standing position", "Both fighters go back to where the fight began.", 0, {0}},
    [TG_SKILLS] = {"List of moves", "The fighter's combos and powers. The one you choose stays on the screen while you train.", 0, {0}},
    [TG_FIGHTER] = {"Select character", "Train with other fighters.", 0, {0}},
    [TG_MAIN] = {"Main menu", "Leave the training.", 0, {0}}};
static const Tr k_tool_rows[TT_N] = {
    [TT_METER] = {"Frame meter", "Each cell is a frame. The colours tell what the fighter is doing in it.", 2, {"Off", "On"}},
    [TT_INPUTS] = {"Input history", "The buttons pressed and for how many frames, the newest on top.", 3, {"Off", "Player 1", "Both"}},
    [TT_SAFE] = {"Invincibility frames", "White stripes on the meter: nothing can hit the fighter in those frames.", 2, {"Off", "On"}},
    [TT_RECORD] = {"Record dummy", "You control the other fighter and what you do is kept.", 0, {0}},
    [TT_PLAY] = {"Play recording", "The other fighter repeats the recording again and again.", 0, {0}},
    [TT_REVERSAL] = {"Reversal", "What the other fighter does as soon as it can move after a hit.", 3, {"Off", "Recording", "Attack"}},
    [TT_BLOCK] = {"Block after first hit", "The first blow lands and the next ones are guarded: it shows if your combo is real.", 2, {"Off", "On"}},
    [TT_RESET] = {"Reset position", "Puts both fighters back and returns to the fight.", 0, {0}},
    [TT_ICONS] = {"Button icons", "Automatic follows what you are using: the keyboard, or the controller and its kind.", 5, {"Automatic", "Keyboard", "Xbox", "PlayStation", "Switch"}}};

static const ThView *s_tv;
enum { SC_W = 430, SC_H = 332 };
static int s_scx, s_scy;                                 /* the scene's corner: nothing leaves it */
static void sc_dot(int x, int y, uint32_t c, uint32_t a) { if (x >= s_scx && y >= s_scy && x < s_scx + SC_W && y < s_scy + SC_H) dot(x, y, c, a); }
/* the moves all of them have (USR/DATA_CMN.AFS, file 204), and how many of the game's frames each lasts */
enum { MV_STANCE = -1, MV_PUNCH = PAIR_OWN, MV_KICK, MV_GUARD = 42, MV_HELD = 22, MV_HURT = 77, MV_SWEEP = 19, MV_FALL = 149, MV_RISE = 152, MV_ROLL = 164, MV_DODGE = 257, MV_CHARGE = 16 };
/* a move begun at `from` of the scene's own time and lasting `ms`, else what was there */
static void act(PvActor *a, int t, int from, int ms, int move) { if (t >= from && t < from + ms) a->move = move, a->at = (float)(t - from) / (float)ms; }
static void rest(PvActor *a, int t, int move) { a->move = move; const int k = t % 2600; a->at = (float)(k < 1300 ? k : 2600 - k) / 1300; }
/* gap: how far apart they stand; slide: each one's step back */
static void pair_show(const PvActor a[2], int gap, const int slide[2], int who) {
    static uint32_t px[2][PAIR_W * PAIR_H];
    PvActor b[2];
    memcpy(b, a, sizeof b);
    for (int i = 0; i < 2; i++) b[i].chr = s_tv->chr[i], b[i].costume = s_tv->costume[i], b[i].form = s_tv->form[i], b[i].skin = np_look(i) & 255;
    const int have = preview_pair(b, px), back = a[1].move >= MV_PUNCH ? 0 : 1;      /* (the one who strikes in front) */
    for (int k = 0; k < 2; k++) {
        const int i = k ? !back : back;
        if (!(have >> i & 1) || !(who >> i & 1)) continue;
        const int x0 = s_scx + SC_W / 2 - PAIR_W / 2 + (who == 3 ? i ? gap / 2 + slide[1] : -gap / 2 - slide[0] : 0), y0 = s_scy + SC_H - PAIR_H + 4;
        for (int j = 0; j < PAIR_H; j++) for (int q = 0; q < PAIR_W; q++) { const uint32_t p = px[i][j * PAIR_W + q]; if (p >> 24) sc_dot(x0 + q, y0 + j, p, p >> 24); }
    }
    if (!have) text((float)(s_scx + SC_W / 2), (float)(s_scy + SC_H / 2), T("Loading..."), 15, C_SOFT, MID, 0);
}
static void backdrop(int x, int y) {                     /* the profile's: a light behind them, and what they stand on */
    s_scx = x, s_scy = y;
    box(x, y, SC_W, SC_H, 10, RGB(46, 74, 122), RGB(12, 18, 28), 255, RGB(74, 104, 150), 1.5f);
    for (int j = 2; j < SC_H - 2; j++)
        for (int i = 2; i < SC_W - 2; i++) {
            const float dx = (float)(i - SC_W / 2) / 215, dy = (float)(j - 150) / 190, ex = (float)(i - SC_W / 2) / 206, ey = (float)(j - 298) / 28, g = 1 - dx * dx - dy * dy, e = ex * ex + ey * ey;
            if (g > 0) dot(x + i, y + j, RGB(112, 164, 232), (uint32_t)(g * g * 104));
            if (e < 1) dot(x + i, y + j, e > .9f ? RGB(140, 186, 240) : RGB(38, 58, 94), e > .9f ? 190 : 165);
        }
}
static void flare(float cx, float cy, float r, uint32_t c, uint32_t al) {
    for (int y = (int)(cy - r); y <= (int)(cy + r); y++) for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
        const float dx = ((float)x + .5f - cx) / r, dy = ((float)y + .5f - cy) / r, g = 1 - dx * dx - dy * dy;
        if (g > 0) sc_dot(x, y, c, (uint32_t)(g * g * (float)al));
    }
}
/* a blow landing: a burst that opens and is gone (k: 0 to 1) */
static void burst(float x, float y, float k, uint32_t c) {
    if (k < 0 || k >= 1) return;
    const float r = 16 + 30 * sqrtf(k), left = 1 - k;
    flare(x, y, r * 1.5f, c, (uint32_t)(230 * left)), flare(x, y, r * .7f, C_WHITE, (uint32_t)(255 * left));
    for (int i = 0; i < 9; i++) {
        const float a = (float)i * .698f + .3f, l = r * (i & 1 ? 1.5f : 1.05f), s = r * (.35f + k * .5f);
        line_to(x + cosf(a) * s, y + sinf(a) * s, x + cosf(a) * l, y + sinf(a) * l, 1.9f * left + .5f, i & 1 ? C_WHITE : c, (int)(255 * left));
    }
}
static void shield(float x, float y, float k) {          /* a blow stopped */
    if (k < 0 || k >= 1) return;
    flare(x, y, 46, RGB(120, 214, 255), (uint32_t)(190 * (1 - k)));
    for (int i = 0; i < 26; i++) { const float a = -1.25f + (float)i * .1f, r = 30 + 12 * k; line_to(x - 16 + cosf(a) * r, y + sinf(a) * r, x - 16 + cosf(a + .1f) * r, y + sinf(a + .1f) * r, 2.4f * (1 - k) + .6f, C_WHITE, (int)(255 * (1 - k))); }
}
static void ki_ball(float x, float y, float r, int t) {
    const float w = 1 + .08f * sinf((float)t * .03f);
    flare(x, y, r * 2.7f * w, RGB(80, 170, 255), 210), flare(x, y, r * 1.5f * w, RGB(190, 236, 255), 255), flare(x, y, r * .95f, C_WHITE, 255);
}
static void tag(int x, int y, const char *s, uint32_t c) {      /* a word on the scene */
    const int w = (int)text_w(s, 13) + 24;
    box(x, y, w, 26, 6, C_INK, C_INK, 205, c, 1.6f), text((float)(x + w / 2), (float)y + 13, s, 13, C_WHITE, MID, 0);
}
static void gauge(float x, float y, int n, int on, int w, int h, int gap) {      /* bars, warmer as they go */
    for (int i = 0; i < n; i++) {
        const uint32_t c = i > on ? RGB(40, 54, 78) : mix(RGB(255, 214, 70), RGB(240, 74, 16), (uint32_t)(i * 255 / (n - 1)));
        const int tall = h * (i + 3) / (n + 2);
        box((int)x + i * (w + gap), (int)y - tall, w, tall, 4, mix(c, C_WHITE, 60), c, 255, C_INK, 1.4f);
    }
}
static void bars_of(int x, int y, const char *a, const char *b, int upto) {      /* two short meters: a letter a frame */
    for (int s = 0; s < 2; s++) {
        const char *q = s ? b : a;
        const int n = (int)strlen(q);
        box(x - 4, y + s * 30 - 4, n * 14 + 7, 32, 4, RGB(5, 6, 10), RGB(5, 6, 10), 255, s ? P_TWO : P_ONE, 1.4f);
        for (int i = 0; i < n; i++) {
            const char ch = q[i];
            ThCell c = {ch == 's' ? TH_START : ch == 'a' ? TH_ACTIVE : ch == 'r' || ch == 'R' ? TH_RECOVER : ch == 'm' || ch == 'M' ? TH_MOVE : ch == 'y' ? TH_STUN : TH_NONE, ch == 'M' || ch == 'R' ? TM_SAFE : 0, 0};
            if (i > upto) c = (ThCell){0};
            meter_cell(x + i * 14, y + s * 30, 13, 24, &c, i == upto);
        }
    }
}
static void legend(int x, int y, int w) {
    static const struct { const char *name; ThCell c; } k[] = {{"Startup", {TH_START, 0, 0}}, {"Active", {TH_ACTIVE, 0, 0}}, {"Recovery", {TH_RECOVER, 0, 0}}, {"Stun", {TH_STUN, 0, 0}},
                                                            {"Movement", {TH_MOVE, 0, 0}}, {"Ki blast", {TH_NONE, TM_SHOT, 0}}, {"Invincible", {TH_RECOVER, TM_SAFE, 0}}};
    for (int i = 0; i < 7; i++) {
        const int X = x + i % 4 * (w / 4), Y = y + i / 4 * 34;
        meter_cell(X, Y, 16, 18, &k[i].c, 0), text((float)X + 24, (float)Y + 9, T(k[i].name), 13, C_WHITE, LEFT, w / 4 - 32);
    }
}
static void tape(const ThView *v, int x, int y, int w, int t) {      /* what is recorded: moves above, buttons below */
    box(x - 4, y - 4, w + 8, 50, 5, RGB(5, 6, 10), RGB(5, 6, 10), 235, C_FRAME, 1.5f);
    for (int i = 0; i < TH_TRACK && v->rec_len; i++) {
        const int a = x + i * w / TH_TRACK, b = x + (i + 1) * w / TH_TRACK - 1;
        if (v->track[i] & 1) box(a, y + 2, b - a, 17, 0, C_WHITE, RGB(190, 204, 226), 255, 0, 0);
        if (v->track[i] & 2) box(a, y + 23, b - a, 17, 0, C_GOLD, RGB(242, 112, 10), 255, 0, 0);
    }
    if (v->rec_len && t >= 0) box(x + t / 20 % w, y - 6, 3, 54, 1, C_SKY, C_SKY, 255, 0, 0);
}
static void faces(int x, int y, int t) {                 /* some of the others to choose from, going by */
    static const uint8_t who[10] = {CHR_VEGETA, CHR_PICCOLO, CHR_GOHAN, CHR_TRUNKS, CHR_KRILLIN, CHR_CELL, CHR_BROLY, CHR_SBUU, 23, 14};
    static uint32_t px[PREVIEW_W * PREVIEW_H];
    const int at = t / 1100;
    for (int k = 0; k < 6; k++) {
        const int X = x + 14 + k % 3 * 136, Y = y + 14 + k / 3 * 155, id = who[(at + k * 3) % 10], now = k == at % 6;
        box(X, Y, 130, 148, 8, now ? RGB(104, 60, 20) : RGB(34, 50, 78), now ? RGB(60, 28, 6) : C_CELL, 255, now ? C_GOLD : RGB(74, 92, 122), now ? 2.4f : 1.2f);
        if (preview_face(0, id, px) > 0)
            for (int j = 0; j < PREVIEW_H; j++) for (int i = 0; i < 126; i++) { const uint32_t p = px[j * PREVIEW_W + i + (PREVIEW_W - 126) / 2]; if (p >> 24) dot(X + 2 + i, Y + 146 - PREVIEW_H + j, p, p >> 24); }
    }
}
static void scene(const ThView *v, int x, int y, int ms) {
    PvActor a[2] = {{0}};
    int slide[2] = {0, 0}, gap = 190;
    const int t = ms % 2800, blow = ms / 2800 & 1 ? MV_KICK : MV_PUNCH, mid = x + SC_W / 2, hit = y + 128;
    for (int i = 0; i < 2; i++) rest(&a[i], ms + i * 700, MV_STANCE);
    backdrop(x, y);
    #define PAIR() pair_show(a, gap, slide, 3)
    #define AFTER(at) ((float)(t - (at)) / 380)
    if (v->page == TP_GAME) {
        const int val = v->val[v->sel];
        switch (v->sel) {
        case TG_CONTINUE: PAIR(); return;
        case TG_CPU:
            gap = 246;
            if (val < 4) act(&a[0], t, 300, 900, blow);
            if (!val) act(&a[1], t, 640, 900, MV_HURT);
            else if (val < 3) { rest(&a[1], ms, MV_HELD); act(&a[1], t, 640, 700, MV_GUARD); }
            else if (val == 3) act(&a[1], t, 640, 800, MV_HURT), act(&a[1], t, 1500, 900, MV_KICK), act(&a[0], t, 1840, 900, MV_HURT);
            PAIR();
            if (val == 1 || val == 2) shield((float)mid + 66, (float)hit, AFTER(650));
            else if (val < 4) burst((float)mid + 74, (float)hit, AFTER(650), C_GOLD);
            if (val == 3) burst((float)mid - 74, (float)hit, AFTER(1850), C_GOLD);
            if (val == 4) tag(x + SC_W - (int)text_w(fmt(T("Player %d"), 2), 13) - 40, y + 14, fmt(T("Player %d"), 2), P_TWO);
            return;
        case TG_LEVEL:
            pair_show(a, gap, slide, 2);
            gauge((float)x + 26, (float)y + 300, 5, v->val[TG_CPU] == 3 ? val : -1, 22, 96, 6);
            return;
        case TG_KI: {
            const float go = (float)(t - 610) / 520;
            gap = 250;
            act(&a[0], t, 300, 780, MV_PUNCH);
            if (!val) act(&a[1], t, 1130, 800, MV_HURT); else act(&a[1], t, 1050, 620, MV_SWEEP);
            PAIR();
            if (go >= 0 && go < 1) ki_ball((float)mid - 62 + 142 * go, (float)hit, 17, ms);
            else if (go >= 1 && !val) burst((float)mid + 84, (float)hit, AFTER(1130), RGB(120, 200, 255));
            else if (go >= 1 && go < 2.2f) {
                const float k = go - 1;
                if (val == 1) ki_ball((float)mid + 80 + 150 * k, (float)hit - 170 * k, 17, ms); else ki_ball((float)mid + 80 - 170 * k, (float)hit, 17, ms);
                shield((float)mid + 84, (float)hit, AFTER(1130));
            }
            return;
        }
        case TG_COUNTER:
            gap = 246;
            act(&a[0], t, 300, 900, blow);
            if (val) act(&a[1], t, 560, 900, MV_KICK), act(&a[0], t, 910, 900, MV_HURT); else act(&a[1], t, 640, 900, MV_HURT);
            PAIR();
            burst((float)mid + (val ? -26.f : 26.f), (float)hit, AFTER(val ? 920 : 650), val ? RGB(255, 120, 60) : C_GOLD);
            return;
        case TG_ROLL:
            gap = 200;
            if (t < 1000) a[1].move = MV_FALL, a[1].at = (float)t / 1000;
            else if (val) act(&a[1], t, 1000, 460, MV_ROLL), slide[1] = t < 1000 ? 0 : t < 1460 ? (t - 1000) * 40 / 460 : 40;
            else { a[1].move = MV_FALL, a[1].at = 1; act(&a[1], t, 1300, 900, MV_RISE); }
            PAIR();
            return;
        case TG_DISPLAY:
            PAIR();
            if (val == 0 || val == 1) for (int i = 0; i < 4; i++) text((float)x + 20, (float)(y + 28 + i * 22), k_status[i], 13, i ? C_WHITE : C_GOLD, LEFT, 0);
            if (val == 0 || val == 2) for (int i = 0; i < 3; i++) {
                way_sign((float)(x + SC_W - 96), (float)(y + 28 + i * 32), 11, i + 2, C_WHITE);
                sign(IN_SQUARE, (float)(x + SC_W - 76), (float)(y + 28 + i * 32), 11), sign(i & 1 ? IN_CROSS : IN_TRIANGLE, (float)(x + SC_W - 44), (float)(y + 28 + i * 32), 11);
            }
            return;
        case TG_RESET: break;
        case TG_SKILLS: {                                /* a combo, and its buttons coming out */
            static const uint8_t in[4] = {IN_SQUARE, IN_SQUARE, IN_TRIANGLE, IN_CIRCLE};
            float w = 3 * 14;
            for (int i = 0; i < 4; i++) w += sign_w(in[i], 22);
            act(&a[0], t, 200, 700, MV_PUNCH), act(&a[0], t, 900, 700, MV_KICK), act(&a[0], t, 1600, 900, MV_PUNCH);
            act(&a[1], t, 540, 1900, MV_HURT);
            PAIR();
            float X = (float)mid - w / 2;
            for (int i = 0; i < 4; i++) {
                const float W = sign_w(in[i], 22);
                sign(in[i], X, (float)y + 40, 22);
                if (t > 200 + i * 460) box((int)X, y + 68, (int)W, 4, 2, C_GOLD, C_GOLD, 255, 0, 0);
                X += W + 14;
            }
            return;
        }
        case TG_FIGHTER: faces(x, y, ms); return;
        case TG_MAIN: {
            static Img *corp; static int asked;
            if (!asked++) { Img *m = art_load(ART_USA, 334, 1, 1); corp = m ? art_scale(m, 210, 210, 0) : NULL; art_free(m); }
            img(corp, x + (SC_W - 210) / 2, y + 50, 255);
            return;
        }
        }
    }
    if (v->page == TP_GAME || v->sel == TT_RESET) {      /* back to their places */
        const float k = clamp01((float)(t - 300) / 700), e = 1 - (1 - k) * (1 - k);
        slide[0] = (int)(-54 * (1 - e)), slide[1] = (int)(44 * (1 - e)), gap = 236;
        PAIR();
        for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) arrow((float)(mid + s * (18 + i * 16)), (float)y + 30, 11, s > 0, i == ms / 260 % 2 ? C_GOLD : C_DIM);
        return;
    }
    switch (v->sel) {
    case TT_METER: case TT_REVERSAL: case TT_SAFE: {
        /* the blow slowed: 28 cells in a little more than two seconds, the fighters on the same clock */
        const int cell_ = t / 74, f = cell_ > 27 ? 27 : cell_, on = v->sel != TT_METER || g_cfg[CF_METER];
        gap = 246;
        if (v->sel == TT_SAFE) {
            gap = 250;
            act(&a[1], t, 0, 1050, blow), act(&a[0], t, 150, 1000, MV_DODGE);
            PAIR();
            if (v->invuln && t > 150 && t < 1150) flare((float)mid - 104, (float)hit + 34, 92, C_WHITE, 90);
            bars_of(x + 18, y + 12, v->invuln ? "..MMMMMMMMMMMmmm............" : "..mmmmmmmmmmmmmm............", "ssssaaarrrrrrrrrrrrr........", f);
            return;
        }
        act(&a[0], t, 0, 1300, blow), act(&a[1], t, 520, 1000, MV_HURT);
        if (v->sel == TT_REVERSAL && v->reversal) act(&a[1], t, 1330, 1300, MV_KICK), act(&a[0], t, 1850, 1000, MV_HURT);
        PAIR();
        burst((float)mid + 74, (float)hit + 20, (float)(t - 520) / 500, C_GOLD);
        if (v->sel == TT_REVERSAL && v->reversal) burst((float)mid - 74, (float)hit + 20, (float)(t - 1850) / 500, C_GOLD);
        if (on) bars_of(x + 18, y + 12, v->sel == TT_REVERSAL && v->reversal ? "sssssssaaarrrrrrrrrrrrrryyyy" : "sssssssaaarrrrrrrrrrrrrr....", v->sel == TT_REVERSAL && v->reversal ? ".......yyyyyyyyyyysssssssaaa" : ".......yyyyyyyyyyy..........", f);
        return;
    }
    case TT_INPUTS: {
        static const struct { uint8_t n, way, in, in2; } k[5] = {{4, 0, IN_CROSS, 255}, {12, 2, IN_SQUARE, IN_TRIANGLE}, {7, 6, 255, 255}, {5, 4, IN_L1, 255}, {31, 0, 255, 255}};
        for (int s = 0; s < 2; s++) {
            const int on = g_cfg[CF_INPUTS] > s, X = x + 12 + s * 208;
            text((float)X + 6, (float)y + 30, fmt(T("Player %d"), s + 1), 16, on ? s ? P_TWO : P_ONE : C_DIM, LEFT, 0);
            for (int i = 0; i < 5; i++) {
                const int Y = y + 74 + i * 48, q = (i + s * 2 + 5 - ms / 900 % 5) % 5;
                box(X, Y - 20, 198, 41, 5, on ? RGB(10, 15, 24) : RGB(30, 44, 68), on ? RGB(10, 15, 24) : RGB(28, 40, 62), on ? 235 : 130, !i && on ? s ? P_TWO : P_ONE : 0, !i && on ? 1.5f : 0);
                if (!on) continue;
                text((float)X + 36, (float)Y, fmt("%d", k[q].n), 15, C_WHITE, RIGHT, 0);
                if (k[q].way) way_sign((float)X + 60, (float)Y, 11, k[q].way, C_WHITE); else text((float)X + 60, (float)Y, "N", 13, C_DIM, MID, 0);
                float at = (float)X + 84;
                if (k[q].in != 255) sign(k[q].in, at, (float)Y, 13), at += sign_w(k[q].in, 13) + 5;
                if (k[q].in2 != 255) sign(k[q].in2, at, (float)Y, 13);
            }
        }
        return;
    }
    case TT_RECORD: case TT_PLAY:
        if (v->sel == TT_RECORD || v->rec_len) act(&a[1], t, 200, 900, MV_PUNCH), act(&a[1], t, 1250, 900, MV_KICK);
        pair_show(a, gap, slide, 2);
        if (v->sel == TT_RECORD) disc((float)x + 34, (float)y + 32, 12, ms / 500 % 2 ? RGB(255, 96, 84) : RGB(130, 34, 30), ms / 500 % 2 ? RGB(206, 22, 22) : RGB(90, 16, 14), C_WHITE, 2);
        else arrow((float)x + 34, (float)y + 32, 16, 1, v->rec_len ? C_GREEN : C_DIM);
        if (v->rec_len || v->sel == TT_PLAY) text((float)x + 58, (float)y + 32, v->rec_len ? fmt("%d.%d s", v->rec_len / 60, v->rec_len % 60 / 6) : T("Nothing recorded yet"), 15, v->rec_len ? C_WHITE : C_SOFT, LEFT, 340);
        return;
    case TT_BLOCK: {
        gap = 246;
        act(&a[0], t, 200, 850, MV_PUNCH), act(&a[0], t, 1250, 900, MV_KICK);
        act(&a[1], t, 530, 800, MV_HURT), act(&a[1], t, 1600, 800, v->block ? MV_GUARD : MV_HURT);
        PAIR();
        burst((float)mid + 74, (float)hit, AFTER(540), C_GOLD);
        if (v->block) shield((float)mid + 66, (float)hit, AFTER(1610)); else burst((float)mid + 74, (float)hit, AFTER(1610), C_GOLD);
        const int n = t >= 1610 ? 2 : t >= 540 ? 1 : 0;
        for (int i = 0; i < n; i++) ball((float)(x + 30 + i * 36), (float)y + 32, 14);
        return;
    }
    case TT_ICONS: {
        static const uint8_t in[8] = {IN_SQUARE, IN_TRIANGLE, IN_CROSS, IN_CIRCLE, IN_L1, IN_R1, IN_L2, IN_R2};
        static const char *const name[IK_N] = {"Keyboard", "Xbox", "PlayStation", "Switch"};
        text((float)mid, (float)y + 46, T(name[input_kind()]), 19, C_GOLD, MID, 0);
        for (int r = 0; r < 2; r++) {
            float w = 3 * 22;
            for (int i = 0; i < 4; i++) w += sign_w(in[r * 4 + i], 25);
            const float k = w > 390 ? 390 / w : 1;
            float X = (float)mid - w * k / 2;
            for (int i = 0; i < 4; i++) sign(in[r * 4 + i], X, (float)(y + 124 + r * 96), 25 * k), X += (sign_w(in[r * 4 + i], 25) + 22) * k;
        }
        return;
    }
    }
    #undef PAIR
    #undef AFTER
}
/* ---- a move: its blows in a row, each with its way and its buttons, a line under it of what it is */
static uint32_t blow_c(unsigned is) { return is & 0x700 ? RGB(255, 84, 70) : is & 0x80 ? RGB(82, 150, 255) : is & 0x30 ? RGB(92, 214, 98) : 0; }
static float move_signs(const ThMove *mv, float x, float mid, float r, float right, uint32_t done, int live) {
    static const uint8_t order[] = {IN_SQUARE, IN_TRIANGLE, IN_CROSS, IN_CIRCLE, IN_L1, IN_R1, IN_L2, IN_R2};
    for (int pass = 0; pass < 2; pass++) {               /* (first how wide it is: a long one is smaller) */
        float at = x;
        if (mv->dash) for (int i = 0; i < 2; i++) { if (pass) way_sign(at + r * .9f, mid, r * .85f, 2, C_WHITE); at += r * 1.9f; }
        for (int i = 0; i < mv->n; i++) {
            if (i || mv->dash) at += r * .55f;
            const float a0 = at;
            if (mv->b[i].guard) { if (pass) sign(IN_R1, at, mid, r); at += sign_w(IN_R1, r) + r * .2f; }
            if (mv->b[i].way) { if (pass) way_sign(at + r * .9f, mid, r * .85f, mv->b[i].way, C_WHITE); at += r * 2; }
            for (unsigned b = 0; b < sizeof order; b++) if (mv->b[i].buttons & k_in_bit[order[b]]) { if (pass) sign(order[b], at, mid, r); at += sign_w(order[b], r) + r * .2f; }
            const uint32_t c = done >> i & 1 ? C_GOLD : blow_c(mv->b[i].is);
            if (pass && c) box((int)a0, (int)(mid + r + 3), (int)(at - a0 - r * .2f), 3, 1, c, c, 255, 0, 0);
        }
        if (!pass) { if (live < 0) return at; if (at > right) r *= (right - x) / (at - x); }
        else { if (!live) box((int)x, (int)(mid - r - 2), (int)(at - x), (int)(2 * r + 9), 3, C_CELL, C_CELL, 150, 0, 0); return at; }
    }
    return x;
}
static void moves_draw(const ThView *v, int fight) {
    static const struct { uint16_t is; const char *say; } k_is[6] = {{TB_CHARGE, "Charge"}, {TB_THROUGH, "Goes through attacks"}, {TB_CRUSH, "Breaks the guard"}, {TB_NOGUARD, "Cannot be guarded"}, {TB_NODODGE, "Cannot be dodged"}, {TB_NOWARP, "Cannot be teleported from"}};
    frame(0);
    ball((float)X0 + 14, 78, 11);
    text((float)X0 + 36, 78, T("List of moves"), 22, C_GOLD, LEFT, 500);
    text((float)X1, 78, fmt("%d / %d", v->mv_n ? v->mv_at + 1 : 0, v->mv_n), 16, C_SOFT, RIGHT, 0);
    unsigned is = 0;
    for (int i = 0; i < TH_MOVES && i + v->mv_top < v->mv_n; i++) {
        const ThMove *mv = &v->mv[i];
        const int y = TV_Y + i * TV_DY, f = i + v->mv_top == v->mv_at;
        box(TV_X, y, TV_W, TV_H, 5, f ? RGB(24, 38, 58) : C_CELL, C_CELL, 255, 0, 0);
        if (f) { lit(TV_X, y, TV_W, TV_H, 5); for (int k = 0; k < mv->n; k++) is |= mv->b[k].is; }
        text(TV_X + 40, (float)(y + TV_H / 2), fmt("%d", i + v->mv_top + 1), 14, f ? C_GOLD : C_DIM, RIGHT, 0);
        move_signs(mv, TV_X + 58, (float)(y + TV_H / 2 - 2), 12.5f, (float)(TV_X + TV_W - (mv->ki ? 74 : 16)), 0, !mv->dim);
        if (mv->ki) text(TV_X + TV_W - 16, (float)(y + TV_H / 2), fmt("%d ki", mv->ki), 14, C_GOLD, RIGHT, 0);
    }
    if (v->mv_n > TH_MOVES) {
        const int h = TH_MOVES * TV_DY - 6, bar = h * TH_MOVES / v->mv_n;
        box(TV_X + TV_W + 8, TV_Y, 6, h, 3, C_CELL, C_CELL, 255, 0, 0);
        box(TV_X + TV_W + 8, TV_Y + (h - bar) * v->mv_top / (v->mv_n - TH_MOVES), 6, bar, 3, C_GOLD, C_GOLD, 255, 0, 0);
    }
    const int x = TV_X + TV_W + 30, w_ = X1 - x;
    box(x, TV_Y, w_, 6 * 40 + 24, 10, C_CELL, RGB(14, 21, 32), 255, 0, 0);
    for (int i = 0; i < 6; i++) {
        const int on = (is & k_is[i].is) != 0, y = TV_Y + 32 + i * 40;
        disc((float)x + 24, (float)y, 7, on ? blow_c(k_is[i].is) : RGB(44, 58, 82), on ? blow_c(k_is[i].is) : RGB(44, 58, 82), 0, 0);
        text((float)x + 42, (float)y, T(k_is[i].say), 15, on ? C_WHITE : C_DIM, LEFT, w_ - 54);
    }
    if (!fight) wrap((float)x + 4, TV_Y + 300, T("The fighter's combos and powers. The one you choose stays on the screen while you train."), 15, C_SOFT, w_ - 8, 25, LEFT);
    float at = (float)X0 + 4;
    at = hint(at, 648, IN_UP, IN_DOWN, T("Choose")), at = hint(at, 648, IN_LEFT, IN_RIGHT, T("Other page"));
    if (!fight) hint(at, 648, IN_CROSS, -1, T("Train this one"));
    hint((float)X1 - hint_w(IN_TRIANGLE, -1, T("Back")), 648, IN_TRIANGLE, -1, T("Back"));
}
static void sure_draw(const char *ask, int no) {
    box(TW_X, TW_Y, TW_W, TW_H, 12, C_PANEL, RGB(20, 30, 44), 255, C_FRAME, 3);
    text(640, TW_Y + 54, T(ask), 22, C_WHITE, MID, TW_W - 40);
    for (int i = 0; i < 2; i++) {
        const int x = TW_BX + i * TW_BDX, on = no == i;
        box(x, TW_BY, TW_BW, TW_BH, 8, on ? RGB(26, 118, 236) : RGB(58, 74, 100), on ? RGB(8, 74, 176) : RGB(40, 54, 76), 255, on ? C_GOLD : RGB(74, 92, 122), on ? 2.4f : 1.2f);
        text((float)(x + TW_BW / 2), TW_BY + TW_BH / 2, T(i ? "No" : "Yes"), 18, C_WHITE, MID, TW_BW - 20);
    }
}
static void menu_draw(const ThView *v, int ms) {
    const Tr *rows = v->page ? k_tool_rows : k_game_rows;
    const int n = v->page ? TT_N : TG_N, sel = v->sel >= 0 && v->sel < n ? v->sel : 0;
    static const char *const tab[2] = {"The other fighter", "Frames and recording"};
    s_tv = v;
    frame(0);
    box(X0 - 6, Y0 - 6, X1 - X0 + 12, 52, 8, C_CELL, C_CELL, 255, 0, 0);
    for (int i = 0; i < 2; i++) {
        const int x = TP_TAB_X + i * TP_TAB_W, on = v->page == i;
        box(x, TP_TAB_Y, TP_TAB_W - 6, TP_TAB_H, 7, on ? RGB(26, 118, 236) : RGB(58, 74, 100), on ? RGB(8, 74, 176) : RGB(40, 54, 76), 255, on ? C_SKY : RGB(74, 92, 122), 1.2f);
        text((float)(x + TP_TAB_W / 2 - 3), TP_TAB_Y + TP_TAB_H / 2, T(tab[i]), 15, C_WHITE, MID, TP_TAB_W - 30);
    }
    sign(IN_L1, (float)TP_TAB_X - 10 - sign_w(IN_L1, 13), TP_TAB_Y + 20, 13), sign(IN_R1, TP_TAB_X + 2 * TP_TAB_W + 4, TP_TAB_Y + 20, 13);
    for (int i = 0; i < n; i++) {
        const Tr *r = &rows[i];
        const int y = TP_Y + i * TP_DY, h = TP_H, mid = y + h / 2, f = i == sel, live = trainhud_live(v->page, i, v->val), name_w = r->n ? TP_NAME : TP_W;
        const int val = !v->page ? v->val[i] : i == TT_METER ? g_cfg[CF_METER] : i == TT_INPUTS ? g_cfg[CF_INPUTS] : i == TT_ICONS ? g_cfg[CF_ICONS] : i == TT_SAFE ? v->invuln : i == TT_REVERSAL ? v->reversal : v->block;
        box(TP_X, y, TP_W, h, 5, f ? RGB(24, 38, 58) : C_CELL, C_CELL, 255, 0, 0);
        if (r->n) box(TP_X + name_w, y, TP_W - name_w, h, 5, f ? RGB(58, 84, 126) : C_VALUE, f ? RGB(44, 66, 104) : C_VALUE, 255, 0, 0);
        if (f) lit(TP_X, y, TP_W, h, 5);
        if (live) ball(TP_X + 24, (float)mid, 10); else disc(TP_X + 24, (float)mid, 10, RGB(52, 66, 90), RGB(36, 48, 68), RGB(24, 32, 46), 1.2f);
        text(TP_X + 46, (float)mid, i == TT_PLAY && v->page && v->playing ? T("Stop playback") : T(tp_name(v->page, i, r->name)), 15, live ? C_WHITE : C_DIM, LEFT, name_w - 60);
        if (!r->n) {
            if (v->page && i == TT_PLAY) text(TP_X + TP_W - 20, (float)mid, v->rec_len ? fmt("%d.%d s", v->rec_len / 60, v->rec_len % 60 / 6) : T("Empty"), 14, live ? C_GOLD : C_DIM, RIGHT, 160);
            else arrow(TP_X + TP_W - 22, (float)mid, 9, 1, f ? C_GOLD : C_DIM);
            continue;
        }
        const float ax = (float)(TP_X + name_w + 22), bx = (float)(TP_X + TP_W - 22);
        arrow(ax, (float)mid, 9, 0, f && live ? C_GOLD : C_DIM), arrow(bx, (float)mid, 9, 1, f && live ? C_GOLD : C_DIM);
        text((ax + bx) / 2, (float)mid, T(r->v[val >= 0 && val < r->n ? val : 0]), 15, live ? C_WHITE : C_DIM, MID, TP_W - name_w - 76);
    }
    const Tr *r = &rows[sel];
    const int x = X1 - SC_W;
    scene(v, x, TOP, ms);
    box(x, TOP + SC_H + 10, SC_W, 612 - TOP - SC_H - 10, 10, C_CELL, RGB(14, 21, 32), 255, 0, 0);
    text((float)(x + 22), (float)(TOP + SC_H + 38), T(tp_name(v->page, v->sel, r->name)), 18, C_GOLD, LEFT, SC_W - 44);
    wrap((float)(x + 22), (float)(TOP + SC_H + 72), T(r->help), 15, C_SOFT, SC_W - 44, 25, LEFT);
    if (v->page == TP_TOOLS) box(TP_X, TP_Y + TT_N * TP_DY, TP_W, 84, 5, C_CELL, RGB(14, 21, 32), 255, 0, 0), legend(TP_X + 18, TP_Y + TT_N * TP_DY + 16, TP_W - 24);
    float at = (float)X0 + 4;
    at = hint(at, 648, IN_UP, IN_DOWN, T("Choose"));
    at = r->n ? hint(at, 648, IN_LEFT, IN_RIGHT, T("Change")) : hint(at, 648, IN_CROSS, -1, T("Confirm"));
    hint(at, 648, IN_L1, IN_R1, T("Other page"));
    hint((float)X1 - hint_w(IN_START, -1, T("Back to the fight")), 648, IN_START, -1, T("Back to the fight"));
}
/* over: on what is drawn there already (the modern bars). 1: a new picture, 0: nothing to say, -1: as it was */
/* ---- any other fight's pause, and the menu after a fight: a small window with the rows that mode has */
static void pause_draw(const PauseView *v) {
    static const char *const k_row[PW_N] = {"Continue", "Continue", "Fight again", "Retry the mission", "List of moves", "Select character", "Main menu", "Back to the map"};
    if (v->ask == TA_MOVES) {
        static ThView t;
        t.mv_n = v->mv_n, t.mv_at = v->mv_at, t.mv_top = v->mv_top;
        memcpy(t.mv, v->mv, sizeof t.mv);
        moves_draw(&t, 1);
        return;
    }
    const int y = PW_Y(v->n), h = PW_HEAD + v->n * PW_DY + PW_FOOT;
    if (v->ask == TA_SURE) { sure_draw(v->ask_row == PW_FIGHTER ? "Choose other fighters?" : v->ask_row == PW_7 ? "Leave the mission?" : v->after ? "Go to the main menu?" : "Leave the fight?", v->ask_no); return; }
    box(PW_X, y, PW_W, h, 14, C_PANEL, RGB(20, 30, 44), 250, C_FRAME, 4);
    ball(PW_X + 32, (float)y + 34, 11);
    text(PW_X + 52, (float)y + 34, T(v->after ? "Fight over" : "Pause"), 22, C_GOLD, LEFT, 190);
    if (!v->after && v->who == 1) text(PW_X + PW_W - 22, (float)y + 34, T("Player 2"), 14, C_SOFT, RIGHT, 100);
    for (int i = 0; i < v->n; i++) {
        const int ry = y + PW_HEAD + i * PW_DY, on = i == v->sel;
        box(PW_X + 18, ry, PW_W - 36, PW_H, 7, on ? RGB(26, 118, 236) : C_CELL, on ? RGB(8, 74, 176) : C_CELL, 255, on ? C_GOLD : RGB(40, 54, 76), on ? 2.4f : 1);
        text(640, (float)(ry + PW_H / 2), T(k_row[v->row[i]]), 18, C_WHITE, MID, PW_W - 60);
    }
    const float w = hint_w(IN_UP, IN_DOWN, T("Choose")) + 22 + hint_w(IN_CROSS, -1, T("Confirm"));
    const float at = 640 - w / 2;
    hint(at, (float)(y + h - 26), IN_UP, IN_DOWN, T("Choose")), hint(at + hint_w(IN_UP, IN_DOWN, T("Choose")) + 22, (float)(y + h - 26), IN_CROSS, -1, T("Confirm"));
}
/* 1 drawn, -1 as it was, 0 not there. bars: the fight's own, to be drawn first */
static int pause_tick(int (*bars)(void)) {
    static PauseView was, v;
    static int up, kind_was;
    if (ui_up() || !pause_view(&v)) { up = 0; return 0; }
    v.at = 0;
    const int kind = input_kind();
    if (up && kind == kind_was && !memcmp(&v, &was, sizeof v)) return -1;
    up = 1, kind_was = kind, was = v;
    if (v.after || !bars || !bars()) memset(U, 0, UI_W * UI_H * 4);
    pause_draw(&v);
    return 1;
}
static int train_tick(int over) {
    static ThView was, v;
    static uint32_t cfg, beat_was, keys_was;
    if (!trainhud_on() || ui_up()) { was.on = 0; return 0; }
    trainhud_view(&v);
    static uint32_t took, since; static int row_was = -1;
    const uint32_t beat = v.menu ? now_ms() / (took > 12 ? took * 3 : 34) : v.recording || v.playing ? now_ms() / 400 : now_ms() / 9500, kind = (uint32_t)input_kind();
    if (!over && was.on && !memcmp(&v, &was, sizeof v) && cfg == g_cfg_serial && beat == beat_was && kind == keys_was) return -1;
    was = v, cfg = g_cfg_serial, beat_was = beat, keys_was = kind;
    if (!over) memset(U, 0, UI_W * UI_H * 4);
    s_over = 1, s_plate_names = v.replay;
    if (v.menu) {
        disc_ready();
        const uint32_t t0 = now_ms();
        const int row = v.page * 100 + v.sel;
        if (row != row_was) row_was = row, since = t0;
        s_over = 0;
        if (v.ask == TA_MOVES) moves_draw(&v, 0); else { menu_draw(&v, (int)(t0 - since)); if (v.ask == TA_SURE && !om_train_out()) box(0, 0, UI_W, UI_H, 0, C_INK, C_INK, 120, 0, 0), sure_draw(v.ask_row == TG_FIGHTER ? "Choose other fighters?" : "Leave the training?", v.ask_no); }
        if (v.dark) box(0, 0, UI_W, UI_H, 0, 0xff000000u, 0xff000000u, (uint32_t)v.dark, 0, 0);
        took = now_ms() - t0;
    }
    else {
        static uint32_t kept;                              /* (who fights is kept at hand for the menu: there at once when it opens) */
        if (!v.replay && (!kept || now_ms() - kept > 9000)) {
            static uint32_t px[2][PAIR_W * PAIR_H];
            PvActor a[2] = {{0}};
            for (int i = 0; i < 2; i++) a[i] = (PvActor){v.chr[i], np_look(i) & 255, v.costume[i], v.form[i], -1, 0};
            disc_ready(), preview_pair(a, px), kept = now_ms() | 1;
        }
        for (int side = 0; side < (v.replay ? v.show_in * 2 : g_cfg[CF_INPUTS]); side++) train_history(&v, side);
        if (v.replay ? v.show_meter : g_cfg[CF_METER]) {
            const int up = v.replay ? 20 : 0, M1 = MT_1 - up, M2 = MT_2 - up;      /* (above the replay's line) */
            box(MT_X - 17, M1 - 29, MT_W + 33, 89, 12, RGB(30, 48, 80), RGB(12, 20, 36), 165, RGB(110, 38, 4), 4), box(MT_X - 16, M1 - 28, MT_W + 31, 87, 11, 0, 0, 0, C_FRAME, 2.4f), box(MT_X - 8, M1 - 26, MT_W + 15, 1, 0, RGB(255, 206, 140), RGB(255, 206, 140), 150, 0, 0);
            train_stats(&v, 0, M1 - 14), train_bar(&v, 0, M1), train_bar(&v, 1, M2), train_stats(&v, 1, M2 + MT_H + 14);
        }
        if (v.kept.n && !v.replay) {                       /* the move he is at: its blows light up as they come out */
            const float w = move_signs(&v.kept, 0, 0, 13, 620, 0, -1);
            const int x = (int)(640 - w / 2);
            box(x - 16, 560, (int)w + 32, 42, 9, C_PANEL, RGB(20, 30, 44), 225, C_FRAME, 2.2f);
            move_signs(&v.kept, (float)x, 579, 13, (float)x + 620, v.kept_done, 1);
        }
        if (v.recording || v.playing) {
            const char *s = T(v.recording ? "Recording the dummy" : "Playing the recording");
            const float w = text_w(s, 16) + 44;
            const int x = (int)(640 - w / 2);
            box(x - 14, 144, (int)w + 24, 36, 8, C_PANEL, RGB(20, 30, 44), 240, C_FRAME, 2.2f);
            if (v.recording) disc((float)x + 12, 162, 8, beat & 1 ? RGB(255, 76, 66) : RGB(130, 24, 22), beat & 1 ? RGB(214, 30, 28) : RGB(100, 18, 16), 0, 0); else arrow((float)x + 12, 162, 9, 1, C_GREEN);
            text((float)x + 32, 162, s, 16, C_WHITE, LEFT, 0);
            if (v.recording) { const char *q = T("stops"); const float W = sign_w(IN_SELECT, 11) + 6 + text_w(q, 13); sign(IN_SELECT, 640 - W / 2, 196, 11), text(640 - W / 2 + sign_w(IN_SELECT, 11) + 6, 196, q, 13, C_WHITE, LEFT, 0); }
        }
    }
    s_over = 0;
    return 1;
}
