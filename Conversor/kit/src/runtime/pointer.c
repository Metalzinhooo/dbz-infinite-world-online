/*
 * The pointer in the game's own menus. They know a cursor and the pad only: for each menu this knows where its things are
 * on the picture and where the game keeps its cursor, and presses the pad's buttons until the cursor is on what the
 * pointer is over, then CROSS for a click. Nothing is written in the game's memory, so that online it is like any press.
 *
 * Which menu is up: by the tasks the game runs (their function, + 0x1c of a task; their own words from + 0x30).
 * Places are in a picture of 800 x 450 (the menus as they are, stretched). Read from the pad's thread: a word may be old
 * by a step, and then the next look puts it right.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "config.h"
#include "rt.h"
#include "ui.h"
#include "trainhud.h"
#include "select.h"

enum { UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, CROSS = 0x40, BACK = 0x10, START = 0x800 };
uint32_t kernel_main_gp(void);
int panel_fight(void);
static uint32_t plat_ms(void) { return (uint32_t)(plat_time_us() / 1000u); }
int netplay_active(void);
int np_is_host(void);

static uint32_t w(uint32_t a) { uint32_t v; memcpy(&v, g_ram + (a & 0x1FFFFFCu), 4); return v; }
static int b1(uint32_t a) { return g_ram[a & 0x1FFFFFFu]; }
static int h2(uint32_t a) { int16_t v; memcpy(&v, g_ram + (a & 0x1FFFFFEu), 2); return v; }
static float fl(uint32_t a) { uint32_t v = w(a); float f; memcpy(&f, &v, 4); return f; }
static uint32_t gp(uint32_t back) { return w(kernel_main_gp() - back); }

/* the tasks' list, looked through once a time */
enum { T_MAX = 96 };
static struct { uint32_t fn, at; char name[16]; } s_task[T_MAX];
static int s_tasks;
static void tasks(void) {
    uint32_t n = w(0x4acd58);
    for (s_tasks = 0; s_tasks < T_MAX && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28)) {
        s_task[s_tasks].fn = w(n + 0x1c), s_task[s_tasks].at = n;
        memcpy(s_task[s_tasks].name, g_ram + (n & 0x1FFFFFFu), 15), s_task[s_tasks++].name[15] = 0;
    }
}
static uint32_t task(uint32_t fn) { for (int i = 0; i < s_tasks; i++) if (s_task[i].fn == fn) return s_task[i].at; return 0; }

/* what a menu says of the pointer */
typedef struct {
    uint32_t press;             /* the button that brings the cursor nearer, 0: it is there */
    uint32_t click;             /* what a click on it is (once the cursor is there) */
    uint32_t now;               /* (held, not pressed: a walk) */
    int again;                  /* (a click that only opens the way: the same one goes on after it) */
    int hover;                  /* the cursor follows the pointer without a click */
    int turns, dir;             /* a wheel: so many steps of this button, counted by `cursor` */
    uint32_t cursor;            /* changes when a press was taken */
} Aim;

/* (ux.c) the Options' cursors all go through two functions of the game, told of where the cursor is: the list's, then
   at + 4 the rows' of the page that is open, then + 8 a value's */
static volatile struct { uint32_t base, at, when; } s_list;
void pointer_list(uint32_t at) {
    if (at < s_list.base || at > s_list.base + 0x10) s_list.base = at;
    s_list.at = at, s_list.when = plat_ms();
}
/* (ux.c) the memory card's YES and NO are drawn */
static volatile uint32_t s_card;
void pointer_card(void) { s_card = plat_ms(); }

static int row(float y, float y0, float dy, int n) { int i = (int)floorf((y - y0) / dy + .5f); return i >= 0 && i < n ? i : -1; }
static int in(float x, float a, float b) { return x >= a && x < b; }
/* a list whose cursor is at `cur`: one way, or the shorter one if it goes round (n) */
static int list(Aim *a, int cur, int want, int n) {
    if (want < 0) return 0;
    int d = want - cur;
    if (n && d > n / 2) d -= n;
    if (n && -d > n / 2) d += n;
    a->cursor = (uint32_t)cur, a->press = d < 0 ? UP : d ? DOWN : 0, a->hover = 1, a->click = CROSS;
    return 1;
}
static int wheel(Aim *a, float x, float y, const int16_t (*p)[2], int n, float r, uint32_t less, uint32_t more) {
    for (int i = 0; i < n; i++) {
        const float dx = x - p[i][0], dy = y - p[i][1];
        if (dx * dx + dy * dy > r * r) continue;
        const int k = i & 1 ? (i + 1) / 2 : -i / 2;            /* 0, +1, -1, +2, -2 ... */
        a->turns = k < 0 ? -k : k, a->dir = (int)(k < 0 ? less : more), a->click = CROSS;
        return 1;
    }
    return 0;
}

/* ---- the menus. 1: the pointer is over something of it; 0: over nothing; -1: not this menu */
static int duel_modes(Aim *a, float x, float y) {
    const uint32_t t = task(0x2de300);
    if (!t) return -1;
    return in(x, 225, 575) && list(a, b1(w(t + 0x30) + 0x5b), row(y, 122, 41.3f, 4), 4);
}
/* the characters' wheel(s): an icon brings it to the front, the one in front or the picture chooses it */
static int characters(Aim *a, float x, float y) {
    static const int16_t two[13][2] = {{285, 224}, {275, 275}, {272, 172}, {248, 323}, {248, 123}, {206, 365}, {203, 83}, {147, 393}, {147, 50}, {82, 411}, {80, 27}, {18, 414}, {17, 30}},
        one[8][2] = {{287, 224}, {265, 298}, {264, 149}, {200, 360}, {209, 87}, {130, 403}, {124, 45}, {30, 418}};
    int seen = 0;
    uint32_t up[2] = {0, 0};
    for (int i = 0; i < s_tasks; i++) if (!strncmp(s_task[i].name, "CHARASEL", 8) && seen < 2) { if (s_task[i].fn == 0x2b9fd0) up[seen] = s_task[i].at; seen++; }
    if (!up[0] && !up[1]) return -1;
    int side = x >= 400;
    if (netplay_active()) side = !np_is_host();
    else if (up[0] && up[1]) side = 0;
    if (!up[side] && !netplay_active()) side = !side;
    if (!up[side]) return 0;
    a->cursor = (uint32_t)b1(w(up[side] + 0x30) + 4);
    const float mx = side ? 803 - x : x;
    if (task(0x3718e0) || task(0x2e3580) ? wheel(a, mx, y, one, 8, 34, UP, DOWN) : wheel(a, mx, y, two, 13, 27, UP, DOWN)) return 1;
    if (in(mx, 30, 245) && in(y, 60, 420)) { a->click = CROSS; return 1; }
    return 0;
}
/* Normal, Custom, Skill Edit, Health Bars, Time Limit, CPU level */
static int tray(Aim *a, float x, float y) {
    const uint32_t t = task(0x2c0ef0);
    if (!t) return -1;
    const uint32_t s = w(t + 0x30);
    const float ox = b1(s + 4) ? 573 : 0;
    x -= ox;
    if (!in(x, 0, 227)) return 0;
    const int at = in(y, 107, 141) ? 0 : in(y, 141, 174) ? 1 : in(y, 174, 208) ? 2 : in(y, 216, 284) ? 3 : in(y, 294, 366) ? 4 : in(y, 370, 440) ? 5 : -1;
    if (!list(a, b1(s), at, 0)) return 0;
    if (at < 3 || a->press) { if (at >= 3) a->click = 0; return 1; }
    /* a value: the one under the pointer, or a step by its arrows */
    const float cells = at == 3 ? (x - 40) / 21.2f : at == 5 ? (x - 60) / 21.7f : 9;
    const int v = at == 3 ? b1(s + 6) - 1 : at == 5 ? b1(s + 9) : b1(s + 8), n = at == 3 ? 7 : 5;
    a->cursor = (uint32_t)v | 0x100u;
    if (at != 4 && cells >= 0 && cells < (float)n) {
        const int k = (int)cells - v;
        a->turns = k < 0 ? -k : k, a->dir = k < 0 ? LEFT : RIGHT, a->click = 0;
    } else a->click = x < 113 ? LEFT : RIGHT;
    return 1;
}
static int stages(Aim *a, float x, float y) {
    static const int16_t p[13][2] = {{398, 352}, {557, 286}, {242, 332}, {612, 190}, {175, 262}, {588, 120}, {186, 190}, {531, 84}, {228, 137}, {467, 68}, {283, 102}, {405, 70}, {344, 80}};
    const uint32_t t = task(0x2d9420);
    if (!t) return -1;
    a->cursor = (uint32_t)h2(w(t + 0x30) + 0xea);
    if (wheel(a, x, y, p, 1, 67, LEFT, RIGHT) || wheel(a, x, y, p, 5, 58, LEFT, RIGHT) || wheel(a, x, y, p, 13, 33, LEFT, RIGHT)) return 1;
    if (in(x, 215, 590) && in(y, 110, 280)) { a->click = CROSS; return 1; }          /* the stage's own picture */
    return 0;
}
/* a fight's pause and what comes after it: as many rows as its table says, in the middle */
static int fight_window(Aim *a, float x, float y) {
    uint32_t t;
    const uint32_t m = gp(0x7e30);
    if ((t = task(0x24aac0))) {                                          /* the training's */
        const uint32_t s = w(t + 0x30);
        int page, sel;
        if (trainhud_menu(&page, &sel)) {                                /* (drawn by the port, in 1280 x 720: thor/ui_train.h) */
            const float X = x * 1.6f, Y = y * 1.6f;
            if (in(Y, TP_TAB_Y, TP_TAB_Y + TP_TAB_H) && in(X, TP_TAB_X, TP_TAB_X + 2 * TP_TAB_W)) {
                const int to = X >= TP_TAB_X + TP_TAB_W;
                a->cursor = (uint32_t)page, a->hover = 0, a->click = to == page ? 0 : to ? 0x0008u : 0x0004u;
                return 1;
            }
            const int at = row(Y, TP_Y + TP_H / 2, TP_DY, page ? TT_N : TG_N);
            if (!in(X, TP_X, TP_X + TP_W) || !list(a, sel, at, 0)) return 0;
            if (!a->press && in(X, TP_X + TP_NAME, TP_X + TP_W) && (page ? at != TT_RECORD && at != TT_PLAY && at != TT_RESET : at >= TG_CPU && at <= TG_DISPLAY)) a->click = in(X, 0, TP_X + (TP_NAME + TP_W) / 2) ? LEFT : RIGHT;
            return 1;
        }
        const int at = row(y, 75, 29.55f, 11);
        if (!in(x, 112, 688) || !list(a, h2(s + 8), at, 0)) return 0;
        if (at >= 1 && at <= 6 && !a->press) a->click = in(x, 112, 400) ? LEFT : RIGHT;
        return 1;
    }
    PauseView pv;
    const int ours = pause_view(&pv);                                    /* (drawn by the port, in 1280 x 720: thor/ui_train.h) */
    if ((t = task(0x24c950))) {
        const uint32_t s = w(t + 0x30);
        if (ours) {
            const float X = x * 1.6f;
            const int at = row(y * 1.6f, (float)(PW_Y(pv.n) + PW_HEAD + PW_H / 2), PW_DY, pv.n);
            return w(s + 4) == 1 && in(X, PW_X + 18, PW_X + PW_W - 18) && list(a, pv.sel, at, pv.n);
        }
        int n = 3;
        if (h2(m + 0x10c2) != -1 || h2(m + 0x10c6)) n = (int)w(gp(0x7e18u - 4u * (uint32_t)(h2(m + 0x10c6) & 3)) + 16u * (uint32_t)(h2(m + 0x1070) & 31));
        if (n < 1 || n > 7 || w(s + 4) != 1) return 0;
        return in(x, 285, 515) && list(a, h2(s + 8), row(y, 245.5f - 18.5f * (float)(n - 1), 37, n), n);
    }
    if ((t = task(0x24c4d0)) || (t = task(0x24a720))) {
        const uint32_t s = w(t + 0x30);
        int at_, n_;
        int ask = trainhud_ask(&at_, &n_), top = 0;
        if (ours && pv.ask) ask = pv.ask, at_ = ask == TA_MOVES ? pv.mv_at : pv.ask_no, n_ = pv.mv_n, top = pv.mv_top;
        else if (ask == TA_MOVES) { ThView v; trainhud_view(&v); top = v.mv_top; }
                             /* (the port's, in 1280 x 720: thor/ui_train.h) */
        if (ask == TA_SURE) {
            const float X = x * 1.6f, Y = y * 1.6f;
            const int k = in(X, TW_BX, TW_BX + TW_BW) ? 0 : in(X, TW_BX + TW_BDX, TW_BX + TW_BDX + TW_BW) ? 1 : -1;
            return in(Y, TW_BY, TW_BY + TW_BH) && list(a, at_, k, 0);
        }
        if (ask == TA_MOVES) {
            const float X = x * 1.6f;
            const int k = row(y * 1.6f, TV_Y + TV_H / 2, TV_DY, TH_MOVES);
            return in(X, TV_X, TV_X + TV_W) && k >= 0 && k + top < n_ && list(a, at_, k + top, n_);
        }
        const int moves = task(0x24c4d0) && h2(s + 8) == 1 && !h2(m + 0x10c6);
        if (moves) {                                                     /* the list of moves */
            if (in(x, 718, 758)) { a->click = y < 150 ? UP : DOWN; return 1; }
            if (!in(x, 60, 715) || !list(a, h2(s + 0xa), row(y, 76, 31, 6), 0)) return 0;
            a->click = 0;
            return 1;
        }
        const int at = row(y, 222, 37, 2);                               /* YES, NO */
        return in(x, 225, 575) && at >= 0 && list(a, h2(s + 0xa), at, 0);
    }
    return -1;
}
static int warriors_room(Aim *a, float x, float y) {
    if (!task(0x3718e0)) return -1;
    const uint32_t s = gp(0x6f5c);
    const int state = (int)w(s + 0x1c), sub = (int)w(s + 0x20);
    if (state == 1) return in(x, 68, 482) && list(a, (int)w(s + 0x10), row(y, 126, 62.5f, 3), 3);
    if (state == 4) {                                                     /* the guide's pages, and the dots that stand for them */
        const int k = row(y, 100, 19.2f, 14) - (int)w(s + 0x28);
        a->cursor = w(s + 0x28), a->click = y < 100 ? UP : DOWN;
        if (x < 70 && in(y, 92, 358)) a->turns = k < 0 ? -k : k, a->dir = k < 0 ? UP : DOWN, a->click = 0;
        return 1;
    }
    if (state != 3) return 0;
    if (sub == 2) return in(x, 68, 482) && list(a, (int)w(s + 0x14), row(y, 126, 62.5f, 3), 3);
    if (sub != 7) return 0;
    if (w(s + 0x14) == 1) {                                              /* the shop */
        const int tab = (int)floorf((x - 66) / 74);
        if (in(y, 88, 145) && tab >= 0 && tab < 5) {
            const int k = tab - (int)w(s + 0xc0);
            a->cursor = w(s + 0xc0) | 0x100u, a->turns = k < 0 ? -k : k, a->dir = k < 0 ? LEFT : RIGHT;
            return 1;
        }
        if (in(y, 290, 312) && in(x, 100, 660)) { a->click = DOWN; return 1; }
        return in(x, 30, 662) && list(a, (int)w(s + 0xc8), row(y, 166, 37, 4), 0);
    }
    if (w(s + 0x14) == 2) {                                              /* the skills acquired */
        if (y < 90 || y > 402) { a->click = y < 90 ? UP : DOWN; return 1; }
        return in(x, 30, 750) && list(a, (int)w(s + 0x124), row(y, 105, 35, 9), 0);
    }
    return 0;
}
static int skill_edit(Aim *a, float x, float y) {
    const uint32_t t = task(0x2e3580);
    if (!t) return -1;
    const int state = (int)w(t + 0x38);
    if ((state != 3 && state != 7) || (task(0x3718e0) && task(0x2b9fd0))) return -1;
    const uint32_t s = gp(0x7130) + 0x5c + 0x338u * (w(t + 0x30) & 1u);
    const int room = task(0x3718e0) != 0;                                /* (there both are up: the list, the tray) */
    const int left = in(x, 15, 395), right = in(x, 405, 790);
    if (state == 3) {
        static const int16_t k_y[9] = {149, 178, 204, 236, 266, 294, 322, 351, 381};
        if (room ? !right : !left && !right) return 0;
        for (int i = 0; i < 9; i++) if (fabsf(y - k_y[i]) < 14.5f) {
            if (i < 8 && w(s + 0x108 + 4u * (uint32_t)i) == 0xffffffffu) return 0;
            return list(a, (int)w(s + 0x20), i, 9);
        }
        return 0;
    }
    if (state == 7) {
        const uint32_t l = s + 0x60 + 32u * (w(s + 0x24) & 7u);
        const int n = h2(l + 0x1a) - (int)w(l);
        if (room && right) { a->click = BACK, a->again = 1; return 1; }
        if (!left && !right) return 0;
        if (in(y, 45, 125)) { a->click = in(x, 200, 400) || x > 600 ? RIGHT : LEFT; return 1; }
        return list(a, (int)w(l + 4), row(y, 151, 29.2f, n < 9 ? n : 9), 0);
    }
    return 0;
}
/* Dragon Mission's and Fighter's Road's map: a click walks there; on the fighter, it is what is there */
static struct { float x, y, lx, ly; uint32_t since; int on; } s_walk;
static uint32_t walking(void) {
    if (!s_walk.on) return 0;
    const float x = fl(0x5c1580), y = fl(0x5c1584), dx = s_walk.x - x, dy = s_walk.y - y;
    const uint32_t t = plat_ms();
    if (!task(0x2fe060) || (fabsf(dx) < 5 && fabsf(dy) < 5)) { s_walk.on = 0; return 0; }
    if (fabsf(x - s_walk.lx) + fabsf(y - s_walk.ly) > 1) s_walk.lx = x, s_walk.ly = y, s_walk.since = t;
    if (t - s_walk.since > 600) { s_walk.on = 0; return 0; }              /* (the edge of the map) */
    return (dx < -4 ? LEFT : dx > 4 ? RIGHT : 0) | (dy < -4 ? UP : dy > 4 ? DOWN : 0);
}
static int map(Aim *a, float x, float y, int down, int hit) {
    if (!task(0x2fe060)) return -1;
    const uint32_t s = gp(0x7064);
    const float px = fl(0x5c1580), py = fl(0x5c1584);
    const float tx = fl(s + 0x29c) + (x - 400) * .8f, ty = fl(s + 0x2a0) + (y - 225);
    if (fabsf(tx - px) < 32 && fabsf(ty - py) < 46 && !s_walk.on) { a->click = CROSS; return 1; }
    if (hit || down) s_walk.x = tx, s_walk.y = ty, s_walk.lx = px, s_walk.ly = py, s_walk.since = plat_ms(), s_walk.on = 1;
    return 1;
}
static int mission(Aim *a, float x, float y) {
    if (!task(0x2fbb30)) {
        if (!task(0x365d00)) return -1;
        return in(x, 230, 570) && list(a, (int)w(gp(0x6f64) + 0x1c), row(y, 255, 37, b1(0x5c1588) ? 2 : 1), 0);
    }
    const uint32_t s = gp(0x7064);
    const int right = (int)w(s + 0x358), n = (int)w(s + 0x370), l = (int)w(s + 0x35c), cur = (int)w(s + 0x360),
        rows = l == 0 ? w(s + 0x4ac) == 1 ? 2 : 3 : h2(s + 0x36c);
    if (in(x, 38, 346) && in(y, 92, 250)) {
        const int at = row(y, 118, 50.5f, n < 1 || n > 3 ? 3 : n);
        if (at < 0) return 0;
        if (right) { a->click = BACK, a->again = 1; return 1; }
        return list(a, l, at, 0);
    }
    if (x < 388) return 0;
    if (!right) { a->click = CROSS, a->again = 1, a->cursor = 0x200; return 1; }
    if (l == 0) {
        const int at = in(y, 92, 134) ? 0 : in(y, 166, 208) ? 1 : in(y, 222, 264) ? rows - 1 : -1;
        if (at < 0 || (at == 1 && rows < 3 && y < 210) || !list(a, cur, at, 0)) return 0;
        if (at < rows - 1 && !a->press) a->click = x < 594 ? LEFT : RIGHT;
        return 1;
    }
    if (l == n - 1) { a->click = y < 225 ? UP : DOWN, a->cursor = (uint32_t)cur; return 1; }  /* the details' pages */
    return list(a, cur, row(y, 113, 50, rows > 0 && rows < 7 ? rows : 1), 0);
}
static int options(Aim *a, float x, float y) {
    if (!task(0x2afbe0) && plat_ms() - s_list.when > 200) return -1;
    if (plat_ms() - s_list.when > 200) {                                 /* brightness, the screen's place */
        if (in(x, 428, 786) && in(y, 382, 438)) { a->click = START; return 1; }
        if (in(x, 35, 180) && in(y, 110, 412)) { a->click = y < 225 ? UP : DOWN; return 1; }
        if (x < 60 || x > 740) { a->click = x < 60 ? LEFT : RIGHT; return 1; }
        if (in(x, 360, 440) && (y < 60 || y > 400)) { a->click = y < 60 ? UP : DOWN; return 1; }
        return 0;
    }
    const int page = (int)w(s_list.base), cur = (int)w(s_list.base + 4), left = in(x, 38, 340) && in(y, 120, 285);
    if (s_list.at == s_list.base) return left && list(a, page, row(y, 139, 41, 4), 4);
    if (page == 1) {                                                     /* the controls */
        if (in(x, 480, 720) && in(y, 15, 55)) { a->click = START; return 1; }
        if (!in(x, 30, 280)) return 0;
        const int at = in(y, 140, 180) ? 0 : in(y, 185, 262) ? 1 : in(y, 270, 347) ? 2 : -1;
        if (!list(a, cur, at, 0)) return 0;
        if (!a->press) a->click = x < 155 ? LEFT : RIGHT;
        return 1;
    }
    if (left) { a->click = BACK, a->again = 1; return 1; }
    if (x < 365) return 0;
    if (page == 0) return list(a, cur, row(y, 197, 39, 2), 0);
    if (page == 2) {                                                     /* the screen */
        const int at = row(y, 194, 40, 3);
        if (!list(a, cur, at, 3)) return 0;
        if (at == 2 && !a->press) a->click = RIGHT;
        return 1;
    }
    if (!list(a, cur, row(y, 169, 43.3f, 4), 4)) return 0;               /* the sound */
    if (!a->press) a->click = x < 685 ? LEFT : RIGHT;
    return 1;
}
static int boot(Aim *a, float x, float y) {
    if (task(0x2da2e0)) { a->click = START; return 1; }                  /* PRESS START */
    const uint32_t t = task(0x2c2ac0);
    if (!t) return -1;
    extern int who_rows(float *y0, float *dy, int *n, int *cur);
    float y0, dy;
    int n, cur;
    if (who_rows(&y0, &dy, &n, &cur)) return in(x, 100, 430) && list(a, cur, row(y, y0, dy, n), 0);   /* (who.c: who plays) */
    return in(x, 130, 400) && list(a, (int)w(w(t + 0x30) + 0x12c) - 1, row(y, 170, 58, 2), 0);
}
static int card(Aim *a, float x, float y) {
    if (plat_ms() - s_card > 120) return -1;
    return in(x, 345, 455) && list(a, (int)(w(kernel_main_gp() - 0x71e4) & 1u), row(y, 291, 26, 2), 0);
}

/* ---- the pad. One button at a time: down for a while, then up until the game took it (its cursor moved) or half a second */
static struct { float x, y; int down; uint32_t moved, hit; } s_at;
static volatile int s_busy;                                              /* 1 over something, 0 over nothing, -1 no menu of these */
void pointer_at(float x, float y, int down, int hit) {
    if (x != s_at.x || y != s_at.y) s_at.moved = plat_ms() | 1u;
    s_at.x = x, s_at.y = y, s_at.down = down;
    if (hit) s_at.hit = plat_ms() | 1u, s_at.moved = s_at.hit;
}
int pointer_over(void) { return s_busy; }
int pointer_has_task(uint32_t fn) {                                     /* (any thread) the game runs this task now */
    uint32_t n = w(0x4acd58);
    for (int i = 0; i < T_MAX && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++) if (w(n + 0x1c) == fn) return 1;
    return 0;
}
/* a fight's window is up: the pause, or what comes after it */
int pointer_window(void) {
    uint32_t n = w(0x4acd58);
    for (int i = 0; i < T_MAX && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = w(n + 0x28), i++) {
        const uint32_t f = w(n + 0x1c);
        if (f == 0x24c950 || f == 0x24aac0 || f == 0x24c4d0 || f == 0x24a720) return 1;
    }
    return 0;
}

static int look(Aim *a, float x, float y, int down, int hit) {
    int r, c;
    memset(a, 0, sizeof *a);
    tasks();
    if ((r = card(a, x, y)) >= 0 || (r = fight_window(a, x, y)) >= 0) return r;
    if ((c = characters(a, x, y)) > 0) return c;                         /* (one side may still choose while the other is at its tray) */
    if ((r = skill_edit(a, x, y)) >= 0 || (r = tray(a, x, y)) >= 0) return r;
    if (c == 0) return 0;
    if ((r = stages(a, x, y)) >= 0 || (r = duel_modes(a, x, y)) >= 0 || (r = warriors_room(a, x, y)) >= 0 || (r = map(a, x, y, down, hit)) >= 0 || (r = mission(a, x, y)) >= 0 ||
        (r = options(a, x, y)) >= 0 || (r = boot(a, x, y)) >= 0) return r;
    return -1;
}
uint32_t pointer_pad(void) {
    static struct { uint32_t bit, until, wait, cursor, goal_since, hover, done; float x, y; int goal, turns, dir, tries, opening, turned; } g;
    const uint32_t t = plat_ms();
    static uint32_t seen;
    static Aim a;
    {   /* (who.c: after a log in, the game's windows answered by itself until the main menu: Yes to make a save, then Cross) */
        extern int who_auto(int done);
        if (who_auto(pointer_has_task(0x2c58a0))) {
            if (t % 450u > 90u) return 0;
            return t - s_card < 200 && (w(kernel_main_gp() - 0x71e4) & 1u) ? UP : CROSS;
        }
    }
    if (!g_cfg[CF_MOUSE] || !s_at.moved || ui_up() || select_on()) { g.goal = 0, s_busy = -1, s_walk.on = 0; return 0; }
    if (g.bit && (int32_t)(g.until - t) > 0) return g.bit;
    if (g.bit && (int32_t)(g.until + 40 - t) > 0) return 0;                  /* (up long enough to be seen) */
    g.bit = 0;
    if (t == seen) return walking();
    seen = t;
    const uint32_t hit = s_at.hit;
    if (hit && (int32_t)(t - hit) < 400) g.x = s_at.x, g.y = s_at.y, g.goal = 2, g.goal_since = t, g.turns = -1, g.tries = g.opening = g.turned = 0;   /* a click: there, whatever moves after */
    else if (g.goal < 2 && s_at.moved != g.hover) g.x = s_at.x, g.y = s_at.y, g.goal = 1, g.goal_since = t, g.tries = g.opening = 0, g.hover = s_at.moved;
    s_at.hit = 0;
    if (!g.goal && t - g.done < 40) return walking();
    g.done = t;
    const int at = look(&a, g.goal ? g.x * 800 : s_at.x * 800, g.goal ? g.y * 450 : s_at.y * 450, s_at.down, hit != 0);
    s_busy = at;
    const uint32_t walk = walking();
    if (!g.goal) return walk;
    if (at <= 0 && g.opening && t - g.goal_since < 2500) return walk;                                             /* (a window on its way) */
    if (at <= 0 || t - g.goal_since > 6000 || (g.goal == 1 && !a.hover)) {
        if (at < 0 && g.goal == 2) g.bit = CROSS, g.until = t + 70;                            /* a screen without things of its own */
        g.goal = 0;
        return walk | g.bit;
    }
    if ((int32_t)(g.wait - t) > 0 && a.cursor == g.cursor) return walk;
    if (a.cursor != g.cursor) g.tries = 0, g.turned = 0;
    else if (g.turned) g.turns++, g.turned = 0;                                                                     /* (not taken: again) */
    if (g.goal == 2 && a.turns && g.turns < 0) g.turns = a.turns, g.dir = a.dir;                                    /* (a wheel moves under the pointer: counted once) */
    uint32_t next = a.press;
    if (g.turns > 0) next = (uint32_t)g.dir, g.turns--, g.turned = 1;
    else if (g.turns == 0) next = 0;
    if (next) {
        if (++g.tries > 3) { g.goal = 0; return walk; }
        g.bit = next, g.until = t + 45, g.wait = t + 600, g.cursor = a.cursor;
        return g.bit;
    }
    if (g.goal == 2 && g.turns < 0 && a.click) g.bit = a.click, g.until = t + 60;
    if (g.bit && a.again && ++g.opening < 3) { g.cursor = a.cursor, g.wait = t + 500; return walk | g.bit; }
    g.goal = 0, g.wait = t + 100;
    return walk | g.bit;
}
