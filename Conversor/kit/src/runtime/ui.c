/*
 * The port's own screens (thor/ui.h): settings, shop, profiles.
 *
 * Each picture is laid out anew. What can be chosen says so as it is drawn, hot(); the next picture's events, a click, a
 * key or the pad's directions, are given to the widgets of the last one by where they are on the screen, so there is one
 * way to write a screen and every device can use it. The window's thread does it all; the game's only asks for a screen
 * (ui_open) and is told of what is wished for (ui_wish), the picture's copies a finished one.
 * The pictures of the shop and of the fighters are the game's own, read from the player's disc (art.c).
 */
#include "ui.h"
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "art.h"
#include "config.h"
#include "lang.h"
#include "netplay.h"
#include "netses.h"
#include "panel.h"
#include "rt.h"
#include "sfx.h"
#include "emoji.h"
#include "ways.h"
#include "ui_draw.h"
#include "emblems.h"
#include "discord.h"

int ux_menus(void);                              /* runtime/ux.c */
int ux_hud(void);
int ux_auto_perf(void);
void ux_set_auto_perf(int v);
void ux_set_menus(int v);
void ux_set_hud(int v);
void ux_settings_save(void);
const char *om_fighter(int id);                  /* runtime/online_menu.c */
const char *om_rank(int k, int level);
const char *om_region(int i);
void om_name(char out[12]);
int om_setting(int which, int by);               /* ... the ONLINE settings: 0 rivals near, 1 ping, 2 direct, 3 delay, 4 port, 5 region */

#define T tr
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER, s_in_mx = PTHREAD_MUTEX_INITIALIZER;
static int s_show;                               /* the buffer that is whole */

/* ------------------------------------------------------------------ the widgets and who they are given to */
enum { W_FOCUS = 1, W_PRESS = 2, W_LEFT = 4, W_RIGHT = 8, W_VALUE = 16 };
typedef struct { int id, x, y, w, h, how; } Hot;
static Hot s_hot[160], s_new[160];
static int s_hots, s_news, s_focus, s_press, s_side, s_held = -1, s_aim;     /* s_side: -1 1 the value's change; s_aim: the focus to the first one */
static float s_mx_x = -1, s_mx_y;
/* what came since the last picture (s_in_mx) */
static struct { float x, y; int moved, down, hit, wheel, n; uint8_t key[16]; char text[96]; } s_in;
static volatile int s_rm_key, s_rm_pad;                  /* ui_rooms.h: the key that starts a line of the chat; the last press came from a controller */
static int s_down, s_wheel, s_back, s_turn;

static int hot(int id, int x, int y, int w, int h, int how) {
    if (s_news < 160) s_new[s_news++] = (Hot){id, x, y, w, h, how};
    int r = s_focus == id ? W_FOCUS : 0;
    if (s_press == id) r |= W_PRESS;
    if (s_focus == id && s_side) r |= s_side < 0 ? W_LEFT : W_RIGHT;
    return r;
}
static const Hot *under(float x, float y) {
    for (int i = s_hots - 1; i >= 0; i--) {
        const Hot *h = &s_hot[i];
        if (x >= (float)h->x && y >= (float)h->y && x < (float)(h->x + h->w) && y < (float)(h->y + h->h)) return h;
    }
    return NULL;
}
static const Hot *hot_of(int id) { for (int i = 0; i < s_hots; i++) if (s_hot[i].id == id) return &s_hot[i]; return NULL; }
static struct { int first, last, up, down, also; } s_roll;     /* a list longer than its place: its rows' numbers, what there is above and below */
static volatile int s_page;
static int s_tab;
/* the pages' tabs, and what the foot has for a pointer (close, the page before and after: a button and the edges do these) */
static int is_tab(const Hot *h) { return h->y == 58 && h->id >= 10 && h->id < 20; }
static int is_foot(const Hot *h) { return h->y == 626 && (h->id == 30 || h->id == 40 || h->id == 41); }
static struct { int id, x, y, to, dx, dy, page; } s_came;       /* the last step: the way back leads to where it began */
static struct { int on, dx, y; } s_edge;                         /* a page turned from its edge: the focus comes in by the other one, at the same height */
/* to the nearest that way; at the end, round to the other side (a button held stops there), or the next page of a shelf */
static void steer(int dx, int dy, int held) {
    const Hot *f = hot_of(s_focus), *best = NULL, *far_ = NULL, *aside = NULL, *back = hot_of(s_came.id), *turn = dx ? hot_of(dx < 0 ? 40 : 41) : NULL;
    float least = 1e9f, most = 4, near_ = 1e9f;
    const int page = s_page * 100 + s_tab;
    if (!f) { s_aim = 1; return; }
    const int rolls = s_roll.also && s_focus >= s_roll.first + s_roll.also ? s_focus - s_roll.also : s_focus;      /* (a second button of the rows') */
    if ((dy < 0 && rolls == s_roll.first && s_roll.up) || (dy > 0 && rolls == s_roll.last && s_roll.down)) { s_wheel = -dy; return; }
    if (back && s_came.to == s_focus && s_came.page == page && s_came.dx == -dx && s_came.dy == -dy && back->x == s_came.x && back->y == s_came.y) {
        s_came.id = s_came.to, s_came.to = back->id, s_came.dx = dx, s_came.dy = dy, s_came.x = f->x, s_came.y = f->y, s_focus = back->id;
        return;
    }
    for (int i = 0; i < s_hots; i++) {
        const Hot *h = &s_hot[i];
        float ax = (float)(h->x + h->w / 2 - f->x - f->w / 2), ay = (float)(h->y + h->h / 2 - f->y - f->h / 2), on = ax * (float)dx + ay * (float)dy;
        if (h == f || is_foot(h) || (dx && is_tab(h) != is_tab(f))) continue;
        float gap = dx ? fmaxf((float)h->y - (float)(f->y + f->h), (float)f->y - (float)(h->y + h->h)) : fmaxf((float)h->x - (float)(f->x + f->w), (float)f->x - (float)(h->x + h->w));
        if (gap <= 0 && -on > most && !(dy && is_tab(h))) most = -on, far_ = h;
        if (on < 4) continue;
        if (gap > 0 && (dx > 0 ? h->x < f->x + f->w - 8 : dx < 0 ? h->x + h->w > f->x + 8 : dy > 0 ? h->y < f->y + f->h - 8 : h->y + h->h > f->y + 8)) continue;      /* (askew of it: only what is all past it) */
        if (dx && gap > 0 && on + gap * 3 < near_) near_ = on + gap * 3, aside = h;
        float cost = on + (gap > 0 ? gap * 4 + 60 : 0) + fabsf(dx ? ay : ax) * .3f;
        if (dx && gap > 0) continue;
        if (cost < least) least = cost, best = h;
    }
    if (!best && dx) best = aside;                       /* (nothing beside it: what is that way at all) */
    if (dx > 0 && turn && is_foot(turn) && f->id >= 100 && best && best->id < 100) best = NULL;      /* (a shelf's next page, before the button beside it: the thing itself does what that one does) */
    if (!best && turn && is_foot(turn) && !is_tab(f) && !is_foot(f)) {
        if (!held) s_press = turn->id, s_edge.on = 1, s_edge.dx = dx, s_edge.y = f->y;
        return;
    }
    if (best) s_came.id = f->id, s_came.x = f->x, s_came.y = f->y, s_came.to = best->id, s_came.dx = dx, s_came.dy = dy, s_came.page = page;
    else if (!held) best = far_;
    if (best) s_focus = best->id;
}
static void edge_in(void) {
    const Hot *best = NULL;
    int least = 1 << 30;
    for (int i = 0; i < s_hots; i++) {
        const Hot *h = &s_hot[i];
        const int cost = abs(h->y - s_edge.y) * 8 + (s_edge.dx > 0 ? h->x : 1280 - h->x);
        if (h->id >= 100 && !is_foot(h) && !is_tab(h) && cost < least) least = cost, best = h;
    }
    s_edge.on = 0;
    if (best) s_focus = best->id, s_aim = 0;
}

/* ---- what a screen is made of */
/* the frame about what has the focus. On a page it is drawn last, and goes from one place to the next (ui_glide) */
static struct { int later, on; float x, y, w, h, r, cx, cy, cw, ch; } s_lit;
static void lit(int x, int y, int w, int h, float r) {
    if (s_lit.later) { s_lit.on = 1, s_lit.x = (float)x, s_lit.y = (float)y, s_lit.w = (float)w, s_lit.h = (float)h, s_lit.r = r; return; }
    box(x - 3, y - 3, w + 6, h + 6, r + 3, C_GOLD, C_GOLD, 0, C_GOLD, 2.6f);
}
static int button(int id, int x, int y, int w, int h, const char *s, int on, int live) {
    int r = live ? hot(id, x, y, w, h, 0) : 0, f = r & W_FOCUS;
    box(x, y, w, h, 7, on || f ? RGB(26, 118, 236) : RGB(58, 74, 100), on || f ? RGB(8, 74, 176) : RGB(40, 54, 76), live ? 255 : 120, on || f ? C_SKY : RGB(74, 92, 122), 1.2f);
    if (f) lit(x, y, w, h, 7);
    text((float)(x + w / 2), (float)(y + h / 2), s, h > 40 ? 17 : 15, live ? C_WHITE : C_DIM, MID, w - 18);
    return r & W_PRESS;
}
/* a row: its name, its value with the two arrows; the change asked for */
enum { ROW_H = 46, ROW_DY = 54 };
static int value_row(int id, int x, int y, int w, int name_w, const char *name, const char *value, int live) {
    int r = live ? hot(id, x, y, w, ROW_H, W_VALUE) : 0, f = r & W_FOCUS, by = 0;
    const float mid = (float)y + ROW_H / 2, ax = (float)(x + name_w + 22), bx = (float)(x + w - 22);
    box(x, y, w, ROW_H, 5, f ? RGB(24, 38, 58) : C_CELL, C_CELL, 255, 0, 0);
    box(x + name_w, y, w - name_w, ROW_H, 5, f ? RGB(58, 84, 126) : C_VALUE, f ? RGB(44, 66, 104) : C_VALUE, 255, 0, 0);
    if (f) lit(x, y, w, ROW_H, 5);
    ball((float)(x + 24), mid, 10);
    text((float)(x + 46), mid, name, 15, live ? C_WHITE : C_DIM, LEFT, name_w - 54);
    arrow(ax, mid, 9, 0, f ? C_GOLD : C_DIM), arrow(bx, mid, 9, 1, f ? C_GOLD : C_DIM);
    text((ax + bx) / 2, mid, value, 15, live ? C_WHITE : C_DIM, MID, w - name_w - 76);
    if (r & W_LEFT) by = -1;
    if (r & W_RIGHT) by = 1;
    if (r & W_PRESS) by = s_mx_x > 0 && s_mx_x < ax + 30 ? -1 : 1;
    return by;
}
static int slider(int id, int x, int y, int w, int name_w, const char *name, int v, int max, const char *say) {
    int by = value_row(id, x, y, w, name_w, name, "", 1), x0 = x + name_w + 48, x1 = x + w - 128, at = x0 + (x1 - x0) * v / max;
    box(x0, y + 18, x1 - x0, 10, 5, C_INK, C_INK, 255, 0, 0);
    if (at > x0 + 10) box(x0, y + 18, at - x0, 10, 5, C_GOLD, RGB(242, 112, 10), 255, 0, 0);
    disc((float)at, (float)y + 23, 10, C_WHITE, RGB(200, 212, 232), C_INK, 1.5f);
    text((float)(x + w - 46), (float)y + 23, say, 14, C_WHITE, RIGHT, 70);
    if (s_held == id && s_down && s_mx_x >= (float)(x0 - 12) && s_mx_x <= (float)(x1 + 12)) return (int)((s_mx_x - (float)x0) / (float)(x1 - x0) * (float)max + .5f) - v;
    return by;
}
static char s_note[96];
static uint32_t s_note_at;
static int s_note_bad;
static uint32_t now_ms(void) { return (uint32_t)(plat_time_us() / 1000u); }
static void note(int bad, const char *s) { snprintf(s_note, sizeof s_note, "%s", s); s_note_at = now_ms(), s_note_bad = bad; }

enum { PX = 70, PY = 34, PW = 1140, PH = 652, X0 = PX + 26, X1 = PX + PW - 26, Y0 = PY + 24, TOP = 122 };
static Img *s_room;                                      /* the Warrior's Room, behind the shop */
static int frame_whole(void);                            /* it is a place of its own, not a window over the fight */
static void frame(int room) {
    static uint32_t *kept[4];                            /* (always the same: made once) */
    static const void *of[4];
    const int whole = frame_whole(), k = (room && s_room) + 2 * whole;
    if (kept[k] && of[k] == (k & 1 ? (const void *)s_room : NULL)) { memcpy(U, kept[k], (size_t)UI_W * UI_H * 4); return; }
    for (int i = 0; i < UI_W * UI_H; i++) U[i] = 0xA6000000u;
    if (whole) box(10, 10, UI_W - 20, UI_H - 20, 18, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 2), box(18, 18, UI_W - 36, UI_H - 36, 13, C_PANEL, RGB(20, 30, 44), 255, RGB(96, 34, 6), 2);
    else box(PX, PY, PW, PH, 18, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 2), box(PX + 8, PY + 8, PW - 16, PH - 16, 13, C_PANEL, RGB(20, 30, 44), 255, RGB(96, 34, 6), 2);
    if (room && s_room) {                                /* (as far as the frame goes, its corners round) */
        const int x0 = whole ? 20 : PX + 10, y0 = whole ? 20 : PY + 10, w = whole ? UI_W - 40 : PW - 20, h = whole ? UI_H - 40 : PH - 20, r = 11;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const int cx = x < r ? r - x : x >= w - r ? x - w + r + 1 : 0, cy = y < r ? r - y : y >= h - r ? y - h + r + 1 : 0;
                if (cx * cx + cy * cy <= r * r) dot(x0 + x, y0 + y, s_room->px[y * s_room->h / h * s_room->w + x * s_room->w / w], 60);
            }
    }
    if (!kept[k]) kept[k] = malloc((size_t)UI_W * UI_H * 4);
    if (kept[k]) memcpy(kept[k], U, (size_t)UI_W * UI_H * 4), of[k] = k & 1 ? (const void *)s_room : NULL;
}
static int s_confirm;                                    /* a question is up */
/* the tabs along the top; L1 and R1 turn them */
static uint32_t s_tab_dots;                              /* those with something to be had: a mark on them */
static int tabs(const char *const *name, int n, int at, int x, int w) {
    int each = w / n, was = at;
    box(x - 6, Y0 - 6, w + 6, 52, 8, C_CELL, C_CELL, 255, 0, 0);
    for (int i = 0; i < n; i++) if (button(10 + i, x + i * each, Y0, each - 6, 40, name[i], i == at, 1)) at = i;
    for (int i = 0; i < n; i++) if (s_tab_dots >> i & 1 && i != at) disc((float)(x + i * each + each - 24), Y0 + 20, 7, RGB(255, 232, 110), RGB(255, 150, 20), C_INK, 1.5f);
    s_tab_dots = 0;
    if (s_turn && !s_confirm) at = (at + s_turn + n) % n;
    if (at != was) s_aim = 1;
    return at;
}
static float hint(float x, float y, int in, int in2, const char *s);
enum { FOOT_ROWS = 1, FOOT_CLOSE = 2 };                    /* its rows change with left and right; it closes */
static const char *s_foot_do, *s_foot_back;               /* what CROSS and TRIANGLE do here, when it is another thing */
static void foot(int what) {
    const char *const does = s_foot_do ? s_foot_do : "Choose", *const back = s_foot_back ? s_foot_back : "Close";
    s_foot_do = s_foot_back = NULL;
    if (s_note[0] && now_ms() - s_note_at < 3800) {
        box(X0, 630, 620, 36, 8, s_note_bad ? RGB(96, 26, 26) : RGB(22, 84, 44), s_note_bad ? RGB(76, 18, 20) : RGB(16, 66, 34), 255, s_note_bad ? C_RED : C_GREEN, 1.5f);
        text(X0 + 16, 648, s_note, 14, C_WHITE, LEFT, 590);
    } else {                                               /* (the buttons of what the player holds) */
        float x = hint(X0 + 4, 648, IN_L1, IN_R1, T("Other page"));
        x = what & FOOT_ROWS ? hint(x, 648, IN_LEFT, IN_RIGHT, T("Change")) : hint(x, 648, IN_CROSS, -1, T(does));
        if (what & FOOT_CLOSE) hint(x, 648, IN_TRIANGLE, -1, T(back));
    }
}

/* ------------------------------------------------------------------ the screens */
static volatile int s_page, s_ask_page, s_ask_tab, s_ask_new, s_wish;
static char s_who[12], s_ask_who[12];
static char s_wish_arg[16];
static volatile int s_from_rooms;                        /* the profile was opened from the rooms: back to them */
static int s_tab, s_main;                                /* s_main: opened from the main menu, where the game can be asked for its own screens */
static struct { int on, in; } s_grab;                    /* a key or button asked for: on 1 a key, 2 a button; in: for what */
static struct { int on, max, raw; char t[84]; } s_edit;  /* on: 1 being written, 2 done; raw: as typed, 1 a password, 2 with spaces and accents */

/* ---- settings */
typedef struct { int key; const char *name, *help; const char *v[8]; } Set;
enum { S_MENUS = -1, S_HUD = -2, S_PERF = -3, S_QUALITY = -4 };                       /* (these two are kept by runtime/ux.c) */
static const Set k_video[] = {
    {CF_FULL, "Full screen", "The whole screen, or a window. F11 or Alt + Enter also change it.", {"Off", "On"}},
    {CF_SIZE, "Window size", "How big the window is when it is not full screen.", {"Automatic", "960 x 540", "1280 x 720", "1600 x 900", "1920 x 1080", "2560 x 1440"}},
    {CF_VSYNC, "Vertical sync", "On: no tearing. Off: the buttons answer a little sooner.", {"Off", "On"}},
    {CF_FPS, "Show frame rate", "Pictures per second, at the bottom of the screen.", {"Off", "On"}},
    {CF_WIDE, "Screen shape", "16:9 shows more of the stage. 4:3 is the PlayStation 2's, with black bars.", {"4:3", "16:9"}},
    {S_MENUS, "Menus in 16:9", "The game's own menus were made for 4:3.", {"Stretched", "Golden border", "Black bars"}},
    {S_HUD, "Fight bars", "Health, ki and time: the original ones, the modern ones with faces, or the classic ones, as in the arcades.", {"Original", "Original, centred", "Original, stretched", "Modern bars", "Classic bars"}},
    {CF_BURST, "Aura Burst (L2)", "In versus and training, from the next fight on.", {"Classic", "New", "Off"}},
    {S_PERF, "Automatic performance", "Online: a lighter picture when the device cannot keep up.", {"Off", "On"}},
    {CF_SMOOTH, "Smooth motion", "Extra pictures between the game's 60. The buttons answer a little later.", {"Off", "120 FPS", "Screen rate"}}};
static const Set k_graphics[] = {
    {S_QUALITY, "Graphics quality", "Sets the three below at once. Lower it if the game does not hold 60.", {"Light", "Normal", "High", "Ultra", "Custom"}},
    {CF_RES, "Internal resolution", "How many pixels the 3D is drawn with. Less is lighter on the video card.", {"PlayStation 2", "70%", "80%", "90%", "100%", "Maximum"}},
    {CF_TEX, "Textures", "The clothes, the stages and the game's own menus enlarged with clean lines.", {"Original", "2x", "4x"}},
    {CF_SHARP, "Sharp menus and bars", "The menus, the letters and the bars enlarged without blur.", {"Off", "On"}},
    {CF_GRADE, "Colours", "Vivid: more contrast and colour than on the PlayStation 2.", {"Original", "Vivid"}},
    {CF_BRIGHT, "Brightness", "How light the picture is.", {0}},
    {CF_CONTRAST, "Contrast", "The distance between light and dark.", {0}},
    {CF_COLOUR, "Saturation", "How strong the colours are.", {0}},
    {CF_LIGHT, "Lighting", "Only changes your screen. It does not affect online fights.", {"From the game", "Soft glow", "Sunset", "Anime", "Night", "Dawn", "Cinema"}},
    {CF_SOFTSHADOW, "Shadows", "Soft: the fighters' shadows with smooth edges.", {"Original", "Soft"}},
    {CF_SKINFX, "Skin effects", "The fire, sparks and trails of the skins. Only changes your screen.", {"Off", "On"}}};
static const Set k_audio[] = {
    {CF_MASTER, "Volume", "Everything.", {0}},
    {CF_MUSIC, "Music", "The music and the films.", {0}},
    {CF_FX, "Effects and voices", "The blows, the menus and the voices of the fights.", {0}},
    {CF_BACKMUTE, "Silent in the background", "No sound while another window is in front.", {"Off", "On"}}};
static const struct { const Set *set; int n; } k_sets[UT_N] = {[UT_VIDEO] = {k_video, 10}, [UT_GRAPHICS] = {k_graphics, 10}, [UT_AUDIO] = {k_audio, 4}};
static const char *s_help;
#if defined(__ANDROID__) || defined(__SWITCH__)
enum { TEX_NORMAL = 0 };
#else
enum { TEX_NORMAL = 1 };
#endif
static const uint8_t k_quality[4][3] = {{2, 0, 0}, {4, TEX_NORMAL, 1}, {5, 1, 1}, {5, 2, 1}};      /* CF_RES, CF_TEX, CF_SHARP */
static int quality_now(void) {
    int i = 0;
    while (i < 4 && (g_cfg[CF_RES] != k_quality[i][0] || g_cfg[CF_TEX] != k_quality[i][1] || g_cfg[CF_SHARP] != k_quality[i][2])) i++;
    return i;
}
static void set_row(int i, const Set *s, int y) {
    const int k = s->key, v = k == S_MENUS ? ux_menus() : k == S_HUD ? ux_hud() : k == S_PERF ? ux_auto_perf() : k == S_QUALITY ? quality_now() : g_cfg[k], max = k == S_QUALITY ? 3 : k == S_PERF ? 1 : k == S_HUD ? 4 : k < 0 ? 2 : config_max(k);
    const int live = plat_can(1) || (k != CF_FULL && k != CF_SIZE && k != CF_VSYNC && k != CF_BACKMUTE);
    int by;
    if (s_focus == 100 + i) s_help = s->help;
    if (!s->v[0]) by = slider(100 + i, X0, y, 700, 290, T(s->name), v, max, k == CF_BRIGHT || k == CF_CONTRAST || k == CF_COLOUR ? fmt("%+d", v - 10) : fmt("%d%%", v * 100 / max));
    else {
        by = value_row(100 + i, X0, y, 700, 290, T(s->name), T(s->v[v]), live);
        if (by && v > max) by = (by > 0 ? 2 : 1) - v;     /* (from the player's own mixture) */
        else if (by) by = (v + by + max + 1) % (max + 1) - v;
    }
    if (!by) return;
    if (k == S_MENUS) ux_set_menus(v + by), ux_settings_save();
    else if (k == S_HUD) ux_set_hud(v + by), ux_settings_save();
    else if (k == S_PERF) ux_set_auto_perf((v + by) & 1), ux_settings_save();
    else if (k == S_QUALITY) config_set(CF_RES, k_quality[v + by][0]), config_set(CF_TEX, k_quality[v + by][1]), config_set(CF_SHARP, k_quality[v + by][2]);
    else config_set(k, v + by);
}
static const char *const k_in_say[IN_N] = {"Up", "Right", "Down", "Left", "Triangle", "Circle", "Cross", "Square", "L1", "R1", "L2", "R2", "START", "SELECT",
                                           "Stick up", "Stick right", "Stick down", "Stick left"};
static const char *pad_name(int kind, int b) {
    static const char *const x[16] = {"Up", "Right", "Down", "Left", "Y", "B", "A", "X", "LB", "RB", "LT", "RT", "START", "BACK", "LS", "RS"};
    static const char *const p[16] = {"Up", "Right", "Down", "Left", "Triangle", "Circle", "Cross", "Square", "L1", "R1", "L2", "R2", "OPTIONS", "SHARE", "L3", "R3"};
    return b >= PB_RAW ? fmt(T("Button %d"), b - PB_RAW + 1) : T((kind == PK_XBOX ? x : p)[b]);
}
static void pad_sign(int in, float x, float y) {          /* the PS2 pad's signs */
    static const uint32_t c[4] = {RGB(70, 220, 160), RGB(255, 96, 96), RGB(120, 160, 255), RGB(240, 130, 220)};
    static const float way[4][3][2] = {{{-.7f, .5f}, {0, -.7f}, {.7f, .5f}}, {{-.5f, -.7f}, {.7f, 0}, {-.5f, .7f}}, {{-.7f, -.5f}, {.7f, -.5f}, {0, .7f}}, {{.5f, -.7f}, {.5f, .7f}, {-.7f, 0}}};
    static const float tri[3][2] = {{0, -.85f}, {.85f, .65f}, {-.85f, .65f}}, hole[3][2] = {{0, -.35f}, {.45f, .4f}, {-.45f, .4f}};
    static const float cross[12][2] = {{-.8f, -.55f}, {-.55f, -.8f}, {0, -.25f}, {.55f, -.8f}, {.8f, -.55f}, {.25f, 0}, {.8f, .55f}, {.55f, .8f}, {0, .25f}, {-.55f, .8f}, {-.8f, .55f}, {-.25f, 0}};
    const uint32_t in_ = RGB(34, 38, 50);
    disc(x, y, 13, RGB(56, 62, 78), RGB(24, 28, 38), RGB(110, 120, 146), 1.2f);
    if (in <= IN_LEFT || in >= IN_SUP) poly(way[in >= IN_SUP ? in - IN_SUP : in], 3, x, y, 9, in >= IN_SUP ? C_GOLD : C_WHITE);
    else if (in == IN_TRIANGLE) poly(tri, 3, x, y, 9, c[0]), poly(hole, 3, x, y, 9, in_);
    else if (in == IN_CIRCLE) disc(x, y, 7.5f, in_, in_, c[1], 2.2f);
    else if (in == IN_CROSS) poly(cross, 12, x, y, 9, c[2]);
    else if (in == IN_SQUARE) box((int)x - 7, (int)y - 7, 14, 14, 1, in_, in_, 255, c[3], 2.2f);
    else text(x, y, in == IN_START ? "ST" : in == IN_SELECT ? "SE" : k_in_say[in], 9, C_WHITE, MID, 24);
}
static void controls(void) {
    static int kind = -2;                                 /* -1 the keyboard, else PK_* */
    static const char *const name[4] = {"Keyboard", "Xbox", "PlayStation", "Other"};
    const int x1 = X0 + 726, w1 = X1 - x1;
    if (kind < -1) kind = plat_pad_kind();
    if (!plat_can(2)) {
        if (kind < 0) kind = PK_XBOX;
        text(X0 + 4, 500, T("The buttons on the screen: the phone's Back, then Edit buttons."), 15, C_SOFT, LEFT, 700);
    }
    {
        for (int i = !plat_can(2); i < 4; i++) if (button(60 + i, X0 + i * 178, 118, 170, 36, T(name[i]), kind == i - 1, 1)) kind = i - 1, s_grab.on = 0;
        for (int i = 0; i < IN_N; i++) {
            int x = X0 + i / 6 * 238, y = 166 + i % 6 * 52, asked = s_grab.on && s_grab.in == i, r = hot(100 + i, x, y, 230, 44, 0), n = 0;
            char say[64] = "";
            for (int b = 0; b < (kind < 0 ? 512 : PB_N) && n < 2; b++)
                if ((kind < 0 ? g_key_map[b] : g_pad_map[kind][b]) == i + 1) snprintf(say + strlen(say), sizeof say - strlen(say), "%s%s", n++ ? " / " : "", kind < 0 ? plat_key_name(b) : pad_name(kind, b));
            box(x, y, 230, 44, 5, C_CELL, C_CELL, 255, 0, 0);
            box(x + 118, y, 112, 44, 5, asked ? RGB(160, 84, 6) : r & W_FOCUS ? RGB(58, 84, 126) : C_VALUE, asked ? RGB(130, 60, 0) : C_VALUE, 255, 0, 0);
            if (r & W_FOCUS) lit(x, y, 230, 44, 5);
            pad_sign(i, (float)(x + 20), (float)(y + 22));
            text((float)(x + 38), (float)(y + 22), T(k_in_say[i]), 13, C_WHITE, LEFT, 76);
            text((float)(x + 174), (float)(y + 22), asked ? "..." : say[0] ? say : "-", 14, C_WHITE, MID, 102);
            if (r & W_PRESS && !s_grab.on) {
                if (kind < 0 || plat_pad_kind() == kind) s_grab.on = kind < 0 ? 1 : 2, s_grab.in = i;
                else note(1, T("Connect this controller first."));
            }
            if (r & W_FOCUS) s_help = s_grab.on ? (kind < 0 ? "Press the new key. Esc gives up." : "Press the new button. Esc gives up.") : "Choose a button, then press the new one. The two change places.";
        }
    }
    int by = value_row(130, x1, 166, w1, 190, T("Dead zone"), fmt("%d%%", g_cfg[CF_DEAD] * 5), 1);
    if (by) config_set(CF_DEAD, g_cfg[CF_DEAD] + by);
    if (s_focus == 130) s_help = "How far the sticks move before they count. More, if the fighter walks alone.";
    if (plat_can(1)) {
        if ((by = value_row(131, x1, 218, w1, 190, T("Vibration"), fmt("%d%%", g_cfg[CF_RUMBLE] * 10), 1))) config_set(CF_RUMBLE, g_cfg[CF_RUMBLE] + by);
        if (s_focus == 131) s_help = "How strongly the controller shakes.";
        if (value_row(132, x1, 270, w1, 190, T("Other controllers"), T(g_cfg[CF_OTHERPADS] ? "On" : "Off"), 1)) config_set(CF_OTHERPADS, !g_cfg[CF_OTHERPADS]);
        if (s_focus == 132) s_help = "PlayStation and generic controllers. Turn it off if yours disconnects by itself.";
        if (value_row(133, x1, 322, w1, 190, T("Mouse in the menus"), T(g_cfg[CF_MOUSE] ? "On" : "Off"), 1)) config_set(CF_MOUSE, !g_cfg[CF_MOUSE]);
        if (s_focus == 133) s_help = "Point and click. The right button goes back.";
    }
    {
        static const char *const icon[IK_N + 1] = {"Automatic", "Keyboard", "Xbox", "PlayStation", "Switch"};
        if ((by = value_row(134, x1, plat_can(1) ? 374 : 218, w1, 190, T("Button icons"), T(icon[g_cfg[CF_ICONS]]), 1))) config_set(CF_ICONS, (g_cfg[CF_ICONS] + by + IK_N + 1) % (IK_N + 1));
        if (s_focus == 134) s_help = "Automatic follows what you are using: the keyboard, or the controller and its kind.";
    }
    {
        int k = plat_pad_kind();
        text((float)(x1 + 4), 440, fmt(T("Connected: %s"), k < 0 ? T("none") : T(name[k + 1])), 13, k < 0 ? C_DIM : C_GREEN, LEFT, w1);
        if (button(40, x1, 572, w1, 40, T("Default controls"), 0, 1)) config_binds_default(kind), note(0, T("Done."));
    }
    if (s_help) wrap((float)x1, 470, T(s_help), 14, C_SOFT, w1, 23, LEFT);
}
static void languages(void) {
    s_help = "The port's menus, the settings and the online mode. The story and its subtitles are pictures of the American disc: they stay in English.";
    for (int i = 0; i < LANG_N; i++) {
        int x = X0 + i % 2 * 354, y = TOP + i / 2 * 118, r = hot(100 + i, x, y, 344, 104, 0), on = g_lang == i;
        box(x, y, 344, 104, 10, on ? RGB(26, 118, 236) : RGB(38, 52, 76), on ? RGB(8, 74, 176) : C_CELL, 255, on ? C_SKY : RGB(62, 80, 110), 1.5f);
        if (r & W_FOCUS) lit(x, y, 344, 104, 10);
        text((float)x + 172, (float)y + 52, k_lang_name[i], 26, C_WHITE, MID, 300);
        if (r & W_PRESS) config_set(CF_LANG, i);
    }
}
static void online_settings(void) {
    static const struct { int which; const char *name, *help; } o[6] = {
        {5, "Region", "Where you play from: rivals near you come first."}, {0, "Rivals", "Who the queues may pair you with."}, {1, "Show ping", "The connection's speed, in the lists and in the fights."},
        {2, "Direct link", "Faster fights, but the rival's game learns your address."}, {3, "Input delay", "Steps from the button to the move, in rooms of yours. The server adds what the distance needs."},
        {4, "Port", "The port a room of yours opens on, for the local network."}};
    for (int i = 0; i < 6; i++) {
        int v = om_setting(o[i].which, 0);
        const char *say = i == 0 ? T(om_region(v)) : i == 1 ? T(v ? "My region" : "Any") : i < 4 ? T(v ? "On" : "Off") : fmt("%d", v);
        int by = value_row(100 + i, X0, TOP + i * ROW_DY, 700, 290, T(o[i].name), say, 1);
        if (by) om_setting(o[i].which, by);
        if (s_focus == 100 + i) s_help = o[i].help;
    }
}
/* the chosen lighting on a fight's picture (light_png.h), by the same numbers as the screen's (light_styles.h) */
#include "light_png.h"
#include "light_styles.h"
uint8_t *ux_png_decode(const unsigned char *png, int n, int *w, int *h);
/* (the preview's picture: its HUD left as it is, as on the screen: the left panel's outline, the right one its mirror,
   the clock) */
static int light_hud(int x, int y) {
    static const float p[][2] = {{5, 33.5f}, {18.5f, 16.3f}, {37, 16}, {88, 15.6f}, {88.5f, 14.2f}, {115.5f, 14.4f}, {113, 25.5f},
                                 {76, 25.5f}, {72.5f, 34}, {53, 34.5f}, {33.5f, 35}, {31.5f, 40.5f}, {19.5f, 41.5f}, {5, 36.5f}};
    const float px = (x + .5f > 170 ? 340 - (x + .5f) : x + .5f), py = y + .5f, cx = x + .5f - 170.4f, cy = py - 20.7f;
    int in = cx * cx + cy * cy < 144;
    for (int i = 0, j = 13; i < 14; j = i++)
        if ((p[i][1] > py) != (p[j][1] > py) && px < (p[j][0] - p[i][0]) * (py - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}
static void light_preview(int x, int y) {
    static Img base, lit;
    static int made = -1;
    const int v = g_cfg[CF_LIGHT];
    if (!base.px) {
        base.px = (uint32_t *)ux_png_decode(k_light_0, (int)sizeof k_light_0, &base.w, &base.h);
        if (!base.px) return;
        lit = base;
        lit.px = malloc((size_t)base.w * base.h * 4);
    }
    if (!lit.px || v < 1 || v >= LIGHT_N) { img(&base, x, y, 255); return; }
    if (made != v) {
        const LightStyle *s = &k_light_styles[made = v];
        for (int j = 0; j < base.h; j++)
            for (int i = 0; i < base.w; i++) {
                float c[3], glow[3] = {0, 0, 0};
                int n = 0;
                for (int b = -4; b <= 4; b += 2)          /* (the glow: the bright parts around, at the preview's size) */
                    for (int a = -4; a <= 4; a += 2, n++) {
                        int p = i + a < 0 ? 0 : i + a >= base.w ? base.w - 1 : i + a, q = j + b < 0 ? 0 : j + b >= base.h ? base.h - 1 : j + b;
                        uint32_t o = base.px[q * base.w + p];
                        float l = (.299f * (o & 255) + .587f * (o >> 8 & 255) + .114f * (o >> 16 & 255)) / 255, k = clamp01((l - .55f) / .35f);
                        for (int m = 0; m < 3; m++) glow[m] += (float)(o >> 8 * m & 255) / 255 * k;
                    }
                const float up = 1 - (float)j / base.h, dx = (float)i / base.w - .85f, dy = up - .95f, sun = expf(-(dx * dx + dy * dy) * 5);
                for (int m = 0; m < 3; m++) {
                    float t = (float)(base.px[j * base.w + i] >> 8 * m & 255) / 255;
                    t = 1 - (1 - t) * (1 - glow[m] / n * s->glow);
                    t = clamp01(t * (s->bot[m] + (s->top[m] - s->bot[m]) * up) + s->lift[m]);
                    c[m] = 1 - (1 - t) * (1 - s->sun[m] * sun);
                }
                const float l = .299f * c[0] + .587f * c[1] + .114f * c[2];
                for (int m = 0; m < 3; m++) {
                    float t = clamp01(l + (c[m] - l) * s->sat);
                    c[m] = t + (t * t * (3 - 2 * t) - t) * s->curve;
                }
                const int hud = light_hud(i, j);
                lit.px[j * lit.w + i] = hud ? base.px[j * base.w + i] : RGB((int)(c[0] * 255), (int)(c[1] * 255), (int)(c[2] * 255));
            }
    }
    img(&lit, x, y, 255);
}
static void settings(void) {
    static const char *const name[UT_N] = {"Video", "Graphics", "Audio", "Controls", "Language", "Online"};
    static Img *corp;
    const char *t[UT_N];
    const int x = X0 + 726, w = X1 - x;
    for (int i = 0; i < UT_N; i++) t[i] = T(name[i]);
    frame(0);
    s_tab = tabs(t, UT_N, s_tab, X0, X1 - X0);
    s_help = NULL;
    const Set *set = k_sets[s_tab].set;
    const int n = k_sets[s_tab].n;
    for (int i = 0; i < n; i++) set_row(i, &set[i], TOP + i * ROW_DY - (n > 9 ? 4 * i : n > 8 ? i : 0));
    if (s_tab == UT_CONTROLS) controls();
    else if (s_tab == UT_LANGUAGE) languages();
    else if (s_tab == UT_ONLINE) online_settings();
    if (s_tab != UT_CONTROLS) {
        static int asked;
        if (!asked++) { Img *m = art_load(ART_USA, 334, 1, 1); corp = m ? art_scale(m, 190, 190, 0) : NULL; art_free(m); }
        box(x, TOP, w, 438, 10, C_CELL, RGB(14, 21, 32), 255, 0, 0);
        if (s_tab == UT_GRAPHICS && s_focus == 100 + 8) light_preview(x + (w - 340) / 2, 140);
        else img(corp, x + (w - 190) / 2, 140, 60);
        if (s_help) wrap((float)(x + w / 2), 360, T(s_help), 16, C_SOFT, w - 40, 26, MID);
        if (config_restart()) wrap((float)(x + w / 2), 520, T("Part of it waits for the next start."), 14, C_GOLD, w - 40, 22, MID);
    }
    if (n && button(40, x, 572, w, 40, T("Default values"), 0, 1)) {
        for (int i = 0; i < n; i++) if (set[i].key >= 0) config_defaults(set[i].key, set[i].key);
        note(0, T("Done."));
    }
    foot(FOOT_ROWS | FOOT_CLOSE);
    if (button(30, X1 - 170, 626, 170, 42, T("Close"), 0, 1)) ui_close();
    if (config_restart()) {
        if (plat_can(3) && !netplay_active() && button(31, X1 - 410, 626, 230, 42, T("Restart the game"), 1, 1)) config_flush(), plat_restart();
    } else if (s_main && button(32, X1 - 410, 626, 230, 42, T("Original options"), 0, 1)) s_wish = UW_OPTIONS, ui_close();
}

/* ---- asking the server: again after a while, or when the connection is a new one */
static struct { char cmd[40]; uint32_t at, links; } s_want[SES_N];
static SesBlock s_got[SES_N];
static int s_old_server;
static const SesBlock *want(int which, uint32_t every, const char *f, ...) {
    char c[40];
    va_list ap;
    va_start(ap, f);
    vsnprintf(c, sizeof c, f, ap);
    va_end(ap);
    int other = strcmp(c, s_want[which].cmd) != 0;
    if (ses_state() == 2 && (other || s_want[which].links != ses_links() || (every && now_ms() - s_want[which].at > every))) {
        if (other) ses_forget(which), memset(&s_got[which], 0, sizeof s_got[which]);
        ses_ask("%s", c);
        snprintf(s_want[which].cmd, sizeof s_want[which].cmd, "%s", c);
        s_want[which].at = now_ms(), s_want[which].links = ses_links();
    }
    ses_copy(which, &s_got[which]);
    return &s_got[which];
}
static void again(int which) { s_want[which].links = 0; }
#include "keys3d.h"
/* the keys, as the server names them, in the order of the themes */
static int key_theme(const char *id) {
    static const char *const k[KEYS_] = {"KSPACE", "KDEMON", "KDESERT", "KCYBER", "KDRUID", "KNATAL", "KCLASSIC", "KAURA", "KMAGIC", "KDRAGON", "KOLIMPO"};
    for (int i = 0; i < KEYS_; i++) if (!strcmp(id, k[i])) return i;
    return -1;
}
static const char *const k_key_name[KEYS_] = {"Star Compass Key", "Hellfire Key", "Scarab Key", "Neon Access Key", "Living Root Key", "Polar Star Key", "Capsule Key", "Burning Ki Key", "Crystal Ki Key", "Shenlong Key", "Thunderbolt Key"};
static float key_turn(void) { return .75f * sinf((float)(now_ms() % 6283185u) * .0011f); }      /* (to and fro: its face is what is worth seeing) */
/* the names of those in a list "KSPACE,KNATAL" */
static const char *keys_said(const char *l) {
    static char s[96];
    char id[12];
    s[0] = 0;
    for (; *l; l += strcspn(l, ","), l += *l == ',') {
        snprintf(id, sizeof id, "%.*s", (int)strcspn(l, ","), l);
        const int k = key_theme(id);
        if (k >= 0) snprintf(s + strlen(s), sizeof s - strlen(s), "  + %s", T(k_key_name[k]));
        if (!strcspn(l, ",")) break;
    }
    return s;
}
static int chest_busy(void);
static void win_skip(void);
static void chest_failed(void), chest_heard(const char *l);
static int rooms_said(const char *l);                    /* ui_rooms.h */
static void hear(void) {
    static const struct { const char *word, *say; } no[] = {
        {"COINS", "You don't have enough Zeni."}, {"KEY", "You need this chest's key."}, {"WAIT", "The free chest isn't ready yet."}, {"LIMIT", "That's all your chests for today. Come back tomorrow!"}, {"PRICE", "The price has changed. Look again."}, {"OWNED", "This is already yours."}, {"TAKENTODAY", "You already took today's gift. Come back tomorrow!"},
        {"NOTYET", "Not finished yet."}, {"CLAIMED", "You already took this one."}, {"NOTYOURS", "You don't have this one."}, {"BUSY", "Somebody is busy."}, {"FULL", "There is no place left."}, {"GONE", "It is not there anymore."}, {"SPAM", "Slow down a little!"},
        {"REPORTED", "You already reported them today."}, {"REPORTS", "That's enough reports for today."}, {"CODEUSED", "You already used this code."}, {"CODEOVER", "This code has run out."}, {"CODEWAIT", "Too many wrong codes. Try again later."}, {"CODE", "That code doesn't exist or has expired."}};
    char l[64];
    while (ses_said_ui(l, sizeof l)) {
        if (s_page == UI_ROOMS && rooms_said(l)) continue;
        if (!strncmp(l, "OK DAILY ", 9) || !strncmp(l, "OK CLAIM ", 9)) note(0, fmt("+%s Zeni!%s", money(atoi(l + 9)), strchr(l, '|') ? keys_said(strchr(l, '|') + 1) : "")), again(SES_GOALS), again(SES_SHOP), again(SES_CHESTS);
        else if (!strncmp(l, "OK KEY ", 7)) {
            char id[12];
            ses_field(l + 7, 0, id, sizeof id);
            note(0, fmt(T("You got: %s!"), key_theme(id) >= 0 ? T(k_key_name[key_theme(id)]) : id)), again(SES_SHOP), again(SES_CHESTS);
        }
        else if (!strncmp(l, "OK BUY", 6)) note(0, T("It's yours!")), again(SES_SHOP);
        else if (!strncmp(l, "OK CODE ", 8)) {              /* (Zeni, or an item's name) */
            char name[32];
            ses_field(l + 8, 1, name, sizeof name);
            note(0, name[0] ? fmt(T("You got: %s!"), T(name)) : fmt("+%s Zeni!", money(atoi(l + 8)))), again(SES_GOALS), again(SES_SHOP), again(SES_CHESTS);
        }
        else if (!strncmp(l, "OK OPEN ", 8)) chest_heard(l + 8);
        else if (!strncmp(l, "OK WEAR", 7)) again(SES_SHOP);
        else if (!strncmp(l, "OK FACE", 7)) again(SES_CARD);
        else if (!strncmp(l, "OK FRIEND", 9) || !strncmp(l, "OK BLOCK", 8)) again(SES_CARD), again(SES_FRIENDS);
        else if (!strncmp(l, "OK INV", 6)) note(0, T("They got your invitation!"));
        else if (!strncmp(l, "OK REPORT", 9)) note(0, T("Thank you! The server's owner will look into it."));
        else if (!strncmp(l, "NO COMMAND", 10)) s_old_server = 1;
        else if (!strncmp(l, "NO ", 3)) {
            const char *say = "That didn't work.";
            for (unsigned i = 0; i < sizeof no / sizeof *no; i++) if (!strncmp(l + 3, no[i].word, strlen(no[i].word))) { say = no[i].say; break; }
            note(1, T(say)), om_call_failed();
            if (chest_busy()) chest_failed();
        }
    }
}
static int reachable(const SesBlock *b) {                /* 0: said why there is nothing to show */
    if (b->serial) return 1;
    text(UI_W / 2, 360, T(s_old_server ? "The server doesn't have this yet. Try again later." : ses_state() == 2 || ses_state() == 1 ? "Loading..." : "The server could not be reached."), 20, C_SOFT, MID, 900);
    return 0;
}
static const char *span(int s) { return s >= 172800 ? fmt(T("%d days"), s / 86400) : s >= 7200 ? fmt(T("%d hours"), s / 3600) : fmt(T("%d min"), s / 60 > 0 ? s / 60 : 1); }
static void coin(float x, float y, float r) {
    disc(x, y, r, RGB(255, 232, 130), RGB(238, 158, 22), RGB(138, 78, 0), r * .14f);
    disc(x, y, r * .7f, RGB(255, 214, 84), RGB(250, 184, 46), RGB(196, 120, 10), r * .08f);
    text(x, y, "Z", (int)(r * .8f), RGB(255, 246, 206), MID, 0);
}

/* ---- the shop: Babidi's, as in the Warrior's Room */
#include "ui_items.h"
void np_own_look(int look);                       /* runtime/netplay.c */
void np_own_magic(int magic);
enum { CARD_W = 188, CARD_H = 236, PER_PAGE = 8 };
static Img *s_babidi[2], *s_plate, *s_new_sign;
static Img *shop_img(int k, int w, int h) {              /* w 0: as wide as its height asks */
    Img *m = art_load(ART_USA, 65, -1, k), *o = m ? art_scale(m, w ? w : m->w * h / m->h, h, 0) : NULL;
    art_free(m);
    return o;
}
static void shop_art(void) {
    static int done;
    if (done++) return;
    s_room = art_load(ART_USA, 65, -1, 0);
    s_babidi[0] = shop_img(30, 0, 290), s_babidi[1] = shop_img(28, 0, 290);
    s_plate = shop_img(25, 250, 60), s_new_sign = shop_img(20, 74, 52);
}
static void babidi(int pose, const char *say) {          /* on the left, and what he says over him */
    static const float tail[3][2] = {{-.6f, -.9f}, {.5f, -.9f}, {.3f, .9f}};
    const Img *m = s_babidi[pose];
    box(X0, TOP, 270, 168, 16, RGB(70, 44, 106), RGB(40, 24, 66), 255, RGB(196, 160, 255), 2.5f);
    poly(tail, 3, X0 + 160, 300, 18, RGB(196, 160, 255));
    wrap(X0 + 135, TOP + 28, say, 15, C_WHITE, 236, 25, MID);
    if (m) img(m, X0 + (270 - m->w) / 2, 616 - m->h + (int)(5 * sinf((float)now_ms() * .0022f)), 255);
}
static void purse(int coins) {
    if (s_plate) img(s_plate, X1 - 256, Y0 - 12, 255);
    else box(X1 - 256, Y0 - 8, 250, 52, 12, RGB(120, 78, 30), RGB(80, 48, 14), 255, C_GOLD, 2);
    coin(X1 - 32, Y0 + 18, 17);
    text(X1 - 58, Y0 + 18, money(coins), 20, C_WHITE, RIGHT, 124);
}
/* the day's gift, a code, and the latest that came and went */
static int gift_waits(const SesBlock *b) { return b->serial && !ses_int(b->head, 3); }
static int goal_waits(const SesBlock *b) {               /* one of them is done and not yet taken */
    for (int i = 0; i < b->n; i++) { const char *l = b->line[i] + 2; if (b->line[i][0] == 'G' && ses_int(l, 3) > 0 && ses_int(l, 4) >= ses_int(l, 3) && !ses_int(l, 6)) return 1; }
    return 0;
}
static const char *goal_line(const SesBlock *b, char kind) { const char *l = NULL; for (int i = 0; i < b->n; i++) if (b->line[i][0] == kind) l = b->line[i] + 2; return l; }
static int goal_event(const char *line) { char id[12]; if (!line) return -1; ses_field(line, 0, id, sizeof id); return key_theme(id); }
static void gifts(void) {
    static const char *const why[][2] = {{"FIGHT", "Fight"}, {"WINCHEST", "Victory Chest"}, {"FIRSTWIN", "First win of the day"}, {"DAILY", "Daily gift"}, {"GOAL", "Goal"}, {"SEASON", "End of the season"}, {"BUY", "Purchase"}, {"CHEST", "Chest"}, {"REPEATED", "Repeated prize"}, {"PRIZE", "Chest prize"}, {"ADMIN", "Gift from the server"}, {"CODE", "Code"}, {"KEY", "Key"}};
    const SesBlock *b = want(SES_GOALS, 30000, "GOALS");
    if (!reachable(b)) return;
    const char *h = b->head, *pay_day = goal_line(b, 'P'), *key_days = goal_line(b, 'J');
    int day = ses_int(h, 1), gift = ses_int(h, 2), taken = ses_int(h, 3), days = ses_int(h, 4);
    if (days < 1 || days > 10) days = 7;
    const int event = goal_event(goal_line(b, 'V'));
    box(X0, 118, X1 - X0, 306, 12, C_CELL, C_CELL, 220, 0, 0);
    text(X0 + 24, 146, T("Daily gift"), 22, C_GOLD, LEFT, 420);
    text(X1 - 24, 146, fmt(T("Day %d in a row"), day), 15, C_SOFT, RIGHT, 300);
    const int step = (X1 - X0 - 48 + 14) / days, w = step - 14, H = 170, Y = 172;
    for (int i = 0; i < days; i++) {
        const int x = X0 + 24 + i * step, cx = x + w / 2, at = (day - 1) % days, now = i == at, got = i < at || (now && taken);
        box(x, Y, w, H, 11, now ? RGB(176, 104, 8) : RGB(40, 56, 82), now ? RGB(112, 56, 0) : RGB(24, 34, 50), 255, now ? C_GOLD : RGB(62, 80, 110), now ? 2 : 1.5f);
        text((float)cx, (float)(Y + 22), fmt(T("Day %d"), i + 1), 15, C_WHITE, MID, w - 14);
        int brings = 0;
        for (const char *q = key_days ? key_days : ""; *q; q++) if (*q - '0' == i + 1 && (q == key_days || q[-1] == ',') && (!q[1] || q[1] == ',' || q[1] == '|')) brings = 1;
        const int extra = event >= 0 && !got && i >= at;        /* (a key comes with it; in an event, the event's each day) */
        if (brings || extra) {
            coin((float)(cx - 34), (float)(Y + 86), 20);
            key_picture(extra ? event : (int)(now_ms() / 1500 % 5), cx - 14, Y + 46, brings && extra ? 44 : 64, 78, key_turn());
            if (brings && extra) key_picture((int)(now_ms() / 1500 % 5), cx + 22, Y + 46, 40, 78, -key_turn());
        } else coin((float)cx, (float)(Y + 86), 26);
        text((float)cx, (float)(Y + H - 22), got ? T("Taken") : now ? fmt("%d", gift) : pay_day ? fmt("%d", ses_int(pay_day, i)) : "", 17, got ? C_GREEN : now ? C_GOLD : C_WHITE, MID, w - 14);
    }
    static uint32_t drawn_at;                            /* (it has just come: the focus goes to it) */
    if (!taken && now_ms() - drawn_at > 500) s_aim = 1;
    drawn_at = now_ms();
    if (button(100, 640 - 170, 356, 340, 52, taken ? T("Come back tomorrow") : fmt(T("Take %d Zeni"), gift), !taken, !taken)) ses_ask("DAILY");
    /* a code */
    const int y = 442, H2 = 164, half = (X1 - X0 - 20) / 2, x2 = X0 + half + 20, typing = s_edit.on == 1, at_code = hot(140, X0 + 24, y + 62, half - 148, 48, 0);
    box(X0, y, half, H2, 12, C_CELL, C_CELL, 220, 0, 0);
    text(X0 + 24, (float)(y + 30), T("Redeem a code"), 18, C_GOLD, LEFT, half - 48);
    box(X0 + 24, y + 62, half - 148, 48, 8, typing ? RGB(58, 84, 126) : C_VALUE, C_VALUE, 255, 0, 0);
    if (at_code & W_FOCUS || typing) lit(X0 + 24, y + 62, half - 148, 48, 8);
    text(X0 + 40, (float)(y + 86), typing || s_edit.t[0] ? fmt("%s%s", s_edit.t, typing && now_ms() / 400 % 2 ? "_" : "") : T("Type it here"), 16, typing || s_edit.t[0] ? C_WHITE : C_DIM, LEFT, half - 180);
    if (at_code & W_PRESS && !typing) s_edit.on = 1, s_edit.max = 24, s_edit.t[0] = 0;
    if ((button(141, X0 + half - 112, y + 62, 88, 48, "OK", s_edit.t[0] != 0, s_edit.t[0] != 0) || s_edit.on == 2) && s_edit.t[0]) ses_ask("CODE %s", s_edit.t), s_edit.t[0] = 0, s_edit.on = 0;
    if (s_edit.on == 2) s_edit.on = 0;
    /* what came and went */
    box(x2, y, half, H2, 12, C_CELL, C_CELL, 220, 0, 0);
    text((float)(x2 + 24), (float)(y + 30), T("Latest"), 18, C_GOLD, LEFT, half - 48);
    int n = 0;
    for (int i = 0; i < b->n && n < 3; i++) {
        if (b->line[i][0] != 'E') continue;
        char what[16];
        const int a = ses_int(b->line[i] + 2, 0), Y2 = y + 66 + n++ * 32;
        ses_field(b->line[i] + 2, 1, what, sizeof what);
        const char *s = what;
        for (unsigned j = 0; j < sizeof why / sizeof *why; j++) if (!strcmp(what, why[j][0])) s = why[j][1];
        text((float)(x2 + 24), (float)Y2, T(s), 15, C_WHITE, LEFT, half - 170);
        text((float)(x2 + half - 24), (float)Y2, fmt("%s%s", a > 0 ? "+" : "", money(a)), 17, a > 0 ? C_GREEN : C_RED, RIGHT, 110);
    }
    if (!n) wrap((float)(x2 + 24), (float)(y + 70), T("Every online fight gives you Zeni: more when you win, and more in ranked."), 15, C_SOFT, half - 48, 24, LEFT);
}
/* the missions: today's in one row, the week's in another, each on a card of its own */
static void missions(void) {
    static const char *const kind[4] = {"FIGHTS", "WINS", "RANKED", "FIGHTERS"};
    static const char *const say[4] = {"Fight %d times online", "Win %d online fights", "Ranked fights: %d", "Fight with %d different fighters"};
    const SesBlock *b = want(SES_GOALS, 30000, "GOALS");
    if (!reachable(b)) return;
    const char *h = b->head, *key_line = goal_line(b, 'J'), *event_line = goal_line(b, 'V');
    const int event = goal_event(event_line);
    for (int week = 0; week < 2; week++) {
        const int y = 114 + week * 252, W = 350, H = 180;
        int n = 0;
        text(X0 + 4, (float)(y + 20), T(week ? "This week" : "Today"), 22, C_GOLD, LEFT, 220);
        text(X1 - 4, (float)(y + 20), fmt(T("%s left"), span(ses_int(h, week ? 6 : 5))), 15, C_SOFT, RIGHT, 220);
        if (key_line && ses_int(key_line, week ? 2 : 1)) {
            const int two = !week && event >= 0, kx = X0 + 214;
            key_picture((int)((now_ms() + (week ? 700 : 0)) / 1500 % 5), kx, y, 36, 40, key_turn());
            if (two) {
                char name[32];
                ses_field(event_line, 1, name, sizeof name);
                key_picture(event, kx + 32, y, 36, 40, key_turn());
                text((float)(kx + 76), (float)(y + 21), fmt(T("All three: 2 keys!  %s: %s left"), T(name), span(ses_int(event_line, 2))), 15, C_WHITE, LEFT, 540);
            } else text((float)(kx + 44), (float)(y + 21), T("All three bring a chest's key!"), 15, C_WHITE, LEFT, 540);
        }
        for (int i = 0; i < b->n && n < 3; i++) {
            char id[8], k[12], d[4];
            const char *l = b->line[i] + 2;
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, d, sizeof d), ses_field(l, 2, k, sizeof k);
            if (b->line[i][0] != 'G' || (d[0] == 'W') != week) continue;
            const int goal = ses_int(l, 3), did = ses_int(l, 4), pay = ses_int(l, 5), got = ses_int(l, 6), x = X0 + n++ * (W + 19), Y = y + 46, full = goal > 0 && did >= goal, in = W - 40;
            int q = 0;
            for (int j = 0; j < 4; j++) if (!strcmp(k, kind[j])) q = j;
            box(x, Y, W, H, 12, full && !got ? RGB(30, 58, 60) : C_CELL, full && !got ? RGB(18, 38, 42) : C_CELL, 235, full && !got ? C_GREEN : RGB(52, 68, 96), full && !got ? 2 : 1.2f);
            const char *what = fmt(T(say[q]), goal);
            if (text_w(what, 17) > (float)in) wrap((float)(x + 20), (float)(Y + 20), what, 16, got ? C_SOFT : C_WHITE, in, 21, LEFT);
            else text((float)(x + 20), (float)(Y + 32), what, 17, got ? C_SOFT : C_WHITE, LEFT, in);
            box(x + 20, Y + 62, in - 72, 16, 8, C_INK, C_INK, 255, 0, 0);
            if (did && goal) box(x + 20, Y + 62, 16 + (in - 88) * (did < goal ? did : goal) / goal, 16, 8, full ? C_GREEN : C_GOLD, full ? RGB(30, 150, 60) : RGB(242, 112, 10), 255, 0, 0);
            text((float)(x + W - 20), (float)(Y + 70), fmt("%d/%d", did, goal), 16, full ? C_GREEN : C_SOFT, RIGHT, 64);
            if (full && !got) { if (button(110 + week * 4 + n, x + 20, Y + 112, in, 48, fmt(T("Take %d Zeni"), pay), 1, 1)) ses_ask("CLAIM %s", id); }
            else if (got) text((float)(x + W / 2), (float)(Y + 136), T("Taken"), 18, C_GREEN, MID, in);
            else coin((float)(x + 38), (float)(Y + 136), 16), text((float)(x + 64), (float)(Y + 136), fmt("+%s Zeni", money(pay)), 18, C_GOLD, LEFT, 200);
        }
    }
}
static int s_sure_price;
static char s_sure[12];
/* cat: a shelf of the shop; NULL: the inventory, all that is this account's */
/* the fighters whose clothes of this pack are this account's, when it has only some of them */
static uint64_t part_of(const char *line) {
    const SesBlock *b = &s_got[SES_SHOP];
    char icon[8];
    int k;
    unsigned long long who;
    if (ses_int(line + 2, 3)) return 0;
    ses_field(line + 2, 5, icon, sizeof icon);
    for (int i = 0; icon[0] == 'S' && i < b->n; i++) if (b->line[i][0] == 'H' && sscanf(b->line[i], "H %d|%llx", &k, &who) == 2 && k == atoi(icon + 1)) return who;
    return 0;
}
static int on_shelf(const char *line, const char *cat) {
    char c[16];
    if (line[0] != 'I') return 0;
    if (!cat) return ses_int(line + 2, 3) != 0 || part_of(line) != 0;
    ses_field(line + 2, 1, c, sizeof c);
    return !strcmp(c, cat);
}
static const char *const k_skin_say[SKIN_SIMPLE] = {NULL, NULL, "All 42 fighters on a trip through space! And each transformation has a suit of its own.", "42 fighters, 42 demons! And each transformation wakes another one.",
    "For Goku's first outfit: the clothes of his driving lesson!", "For Piccolo's first outfit: the clothes of his driving lesson!", "For Trunks' first outfit: the desert fox, with its hood, ears and tail!",
    "For Krillin's first outfit: a robe of waves, beads and a straw hat!", "For Goku's first outfit: a tunic with the night sky on it!", "For Goku's first outfit: a yellow jacket against the snow!", "For Vegeta's first outfit: a long purple coat against the snow!",
    "All 42 fighters under the desert's sun: pharaohs, nomads, mummies and scorpions!", "All 42 fighters in a city of neon! And each transformation turns the power up.",
    "42 guardians of the old forest! And each transformation makes it grow.", "For Super Buu: volcanic stone. The more he is hurt, the more it burns!",
    "42 fighters ready for the holidays: Santas, elves, snowmen and kings! And each transformation brings more."};
/* the skins' shelf has tabs of its own: whose they are. All of them, and each fighter's, ten to a page */
enum { WHOSE = 10, WHOSE_PAGES = (DEMONS + WHOSE - 1) / WHOSE };
static const char *const k_whose[DEMONS] = {"Goku", "Goku GT", "Kid Gohan", "Teen Gohan", "Gohan", "Saiyaman", "Goten", "Vegeta", "Vegeta GT", "Trunks", "Kid Trunks", "Krillin", "Piccolo", "Tien",
    "Yamcha", "Hercule", "Videl", "Saiyaman 2", "Pan", "Raditz", "Nappa", "Ginyu", "Recoome", "Frieza", "Android 16", "Android 17", "Android 18", "Dr. Gero", "Cell", "Majin Buu", "Super Buu", "Kid Buu",
    "Dabura", "Cooler", "Bardock", "Broly", "Syn Shenron", "Saibaman", "Baby", "Super 17", "Janemba", "Pikkon"};
static int s_whose = -1, s_whose_page;                   /* (-1: all) */
static int for_him(const char *line) {
    char icon[8];
    ses_field(line + 2, 5, icon, sizeof icon);
    return s_whose < 0 || (icon[0] == 'S' && skin_fits(atoi(icon + 1), s_whose));
}
static int whose_tabs(void) {                            /* 1: another one chosen */
    const int x = X0 + 290, was = s_whose;
    if (button(60, x, TOP, 78, 58, T("All"), s_whose < 0, 1)) s_whose = -1;
    if (button(61, x + 84, TOP, 32, 58, "<", 0, 1)) s_whose_page = (s_whose_page + WHOSE_PAGES - 1) % WHOSE_PAGES;
    for (int i = 0; i < WHOSE; i++) {
        const int chr = s_whose_page * WHOSE + i;
        if (chr < DEMONS && button(62 + i, x + 122 + i % 5 * 126, TOP + i / 5 * 31, 120, 27, T(k_whose[chr]), chr == s_whose, 1)) s_whose = chr;
    }
    if (button(61 + WHOSE + 1, x + 122 + 5 * 126, TOP, 32, 58, ">", 0, 1)) s_whose_page = (s_whose_page + 1) % WHOSE_PAGES;
    return was != s_whose;
}
#include "ui_chests.h"
static void shelf(const SesBlock *b, const char *cat) {
    static int page;
    const int whose = cat && !strcmp(cat, "SKINS"), down = whose ? 66 : 0, high = whose ? 210 : CARD_H, pic = whose ? 126 : 142, step = whose ? 217 : 248;
    if (whose && whose_tabs()) page = 0;
    preview_of(whose ? s_whose : -1);
    int seen = 0, coins = ses_int(b->head, 0);
    const char *say = cat ? "Welcome, warrior! Look at what my magic brought you..." : "All of this is yours! In character select, left and right change your skin.";
    char c[16], id[12], name[32], icon[8];
    for (int i = 0; i < b->n; i++) seen += on_shelf(b->line[i], cat) && (!whose || for_him(b->line[i]));
    int pages = seen > PER_PAGE ? (seen + PER_PAGE - 1) / PER_PAGE : 1;
    if (page >= pages) page = 0;
    if (seen) for (int i = 0, k = -1, n = 0; i < b->n && n < PER_PAGE; i++) {
        const char *l = b->line[i] + 2;
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, c, sizeof c), ses_field(l, 6, name, sizeof name);
        if (!on_shelf(b->line[i], cat) || (whose && !for_him(b->line[i])) || ++k < page * PER_PAGE) continue;
        int x = X0 + 290 + n % 4 * 200, y = TOP + down + n / 4 * step, cx = x + CARD_W / 2, price = ses_int(l, 2), own = ses_int(l, 3) || part_of(b->line[i]), on = ses_int(l, 4), r = hot(100 + n++, x, y, CARD_W, high, 0);
        box(x, y, CARD_W, high, 14, on ? RGB(40, 110, 60) : RGB(66, 52, 104), RGB(28, 22, 48), 255, on ? C_GREEN : own ? C_SKY : RGB(150, 116, 220), 2);
        box(x + 12, y + 12, CARD_W - 24, pic, 10, RGB(96, 76, 150), RGB(44, 34, 78), 255, 0, 0);
        ses_field(l, 5, icon, sizeof icon);
        const uint64_t part = part_of(b->line[i]);
        if (part) part_picture(atoi(icon + 1), part, x + 14, y + 14, CARD_W - 28, pic - 4);
        else if (!item_picture(icon, x + 14, y + 14, CARD_W - 28, pic - 4, (r & W_FOCUS) != 0)) star((float)cx, (float)(y + 84), 58, RGB(130, 104, 196)), item_ball((float)cx, (float)(y + 84), 42, 4);
        if (!own) img(s_new_sign, x + 120, y - 6, 255);
        text((float)cx, (float)(y + pic + (whose ? 29 : 34)), T(name), 16, C_WHITE, MID, CARD_W - 18);
        if (own) text((float)cx, (float)(y + high - (whose ? 23 : 26)), part ? fmt("%s  %d / %d", on ? T("In use") : "", bits(part), skin_many(atoi(icon + 1))) : T(on ? "In use" : "Yours"), 15, on ? C_GREEN : C_SKY, MID, 170);
        else coin((float)(x + 58), (float)(y + high - (whose ? 23 : 26)), 13), text((float)(x + 78), (float)(y + high - (whose ? 23 : 26)), money(price), 17, coins >= price ? C_GOLD : C_RED, LEFT, 100);
        if (r & W_FOCUS) lit(x, y, CARD_W, high, 14), say = icon[0] == 'M' && !own && coins >= price ? "It paints your energy blasts and waves! Press to buy it." : icon[0] == 'S' && !own && atoi(icon + 1) > 1 && atoi(icon + 1) < SKIN_SIMPLE ? k_skin_say[atoi(icon + 1)] : own && icon[0] == 'S' ? "Put it on when choosing your fighter." : own ? "Excellent taste! Press to wear it, or to take it off." : coins >= price ? "A fine choice... Press to buy it!" : "Not enough Zeni! Go fight online and come back.";
        if (r & W_PRESS) {
            if (own && icon[0] == 'S') {}                 /* (the clothes are put on in character select) */
            else if (own) ses_ask("WEAR %s|%s", c, on ? "" : id);
            else snprintf(s_sure, sizeof s_sure, "%s", id), s_sure_price = price, s_confirm = 1;
        }
    } else if (!cat) {
        say = "Nothing here yet! What you buy or win is kept here.";
    } else {
        say = "My magic is still brewing the goods! Save your Zeni and come back soon...";
        for (int i = 0; i < PER_PAGE; i++) {
            int x = X0 + 290 + i % 4 * 200, y = TOP + i / 4 * 248, cx = x + CARD_W / 2, r = hot(100 + i, x, y, CARD_W, CARD_H, 0);
            box(x, y, CARD_W, CARD_H, 14, RGB(52, 44, 80), RGB(24, 20, 40), 255, RGB(96, 80, 140), 2);
            box(x + 12, y + 12, CARD_W - 24, 142, 10, RGB(62, 52, 98), RGB(34, 28, 58), 255, 0, 0);
            item_ball((float)cx, (float)(y + 84), 44, 1 + i % 4);
            text((float)cx, (float)(y + 192), T("Coming soon"), 16, C_SOFT, MID, CARD_W - 20);
            if (r & W_FOCUS) lit(x, y, CARD_W, CARD_H, 14);
        }
    }
    babidi(!seen, T(say));
    if (pages > 1 && button(41, X1 - 350, 626, 170, 42, fmt("%d / %d", page + 1, pages), 0, 1)) page++;
}
static int s_chested;                                    /* it sells by chests: their tab is the second */
static int in_chests(void) { return s_page == UI_SHOP && s_chested && s_tab == 1; }
static void wearing(const SesBlock *b) {                 /* what the server says this account wears */
    int look = 0, magic = 0;
    for (int i = 0; i < b->n; i++) {
        char icon[8];
        if (b->line[i][0] != 'I' || !ses_int(b->line[i] + 2, 4)) continue;
        ses_field(b->line[i] + 2, 5, icon, sizeof icon);
        if (icon[0] == 'A') look |= (atoi(icon + 1) & 15) << 8;
        if (icon[0] == 'M') magic = atoi(icon + 1);
    }
    np_own_magic(magic);
    np_own_look(look);
}
static void shop(void) {
    static const char *const named[][2] = {{"SKINS", "Skins"}, {"AURAS", "Auras"}, {"MAGICS", "Magic"}, {"TITLES", "Titles"}, {"EXTRAS", "Extras"}};
    static char cat[6][16];
    static int cats;
    const SesBlock *b = want(SES_SHOP, 60000, "SHOP"), *ch = b->serial ? want(SES_CHESTS, 60000, "CHESTS") : &s_got[SES_CHESTS];
    const char *t[8];
    int n = 0;
    shop_art();
    if (ch->serial) read_chests(ch);
    const int chested = s_chested = ch->serial ? s_chests > 0 : !s_old_server;       /* (a server without them sells as before) */
    if (b->serial) {
        cats = 0;
        for (int i = 0; i < b->n; i++) if (b->line[i][0] == 'K' && cats < 6) snprintf(cat[cats++], sizeof cat[0], "%.15s", b->line[i] + 2);
        wearing(b);
    }
    t[n++] = T("Daily gift");
    t[n++] = T(chested ? "Chests" : "Inventory");             /* (the inventory has a page of its own: ui_bag.h) */
    for (int i = 0; !chested && i < cats; i++) {
        t[n] = cat[i];
        for (int j = 0; j < 5; j++) if (!strcmp(cat[i], named[j][0])) t[n] = T(named[j][1]);
        n++;
    }
    const int goals = n;                                      /* (always the last: the others' places are known elsewhere) */
    t[n++] = T("Missions");
    frame(1);
    if (chest_busy()) s_turn = 0;
    const int was = s_tab;
    if (chested) {
        for (int i = 0; i < s_chests; i++) if (!locked(&s_chest[i]) && !s_chest[i].price && s_chest[i].have < s_chest[i].n + own_odds(&s_chest[i])) s_tab_dots |= 2;
    }
    if (b->serial && !chest_busy()) { const SesBlock *g = want(SES_GOALS, 30000, "GOALS"); if (gift_waits(g)) s_tab_dots |= 1; if (goal_waits(g)) s_tab_dots |= 1u << goals; }
    int at = tabs(t, n, s_tab < n ? s_tab : 0, X0, X1 - X0 - 280);
    if (chest_busy()) at = was;
    if (cats) s_tab = at;                                 /* (before they are known the tab asked for waits) */
    purse(b->serial ? ses_int(b->head, 0) : 0);
    if (chest_busy()) chests(ch);
    else if (!reachable(b)) ;
    else if (s_tab == 0) gifts();
    else if (s_tab == goals) missions();
    else if (chested) chests(ch);
    else shelf(b, s_tab == 1 ? NULL : cat[s_tab - 2 < cats ? s_tab - 2 : 0]);
    if (in_chests() && s_case >= 0) s_foot_do = s_focus == 60 ? "Open" : "Choose", s_foot_back = "Back";
    foot(FOOT_CLOSE);
    const int near_ = in_chests() && (s_case >= 0 || chest_busy());      /* (from a chest: back to all of them, not out of the shop) */
    if (button(30, X1 - 170, 626, 170, 42, T(near_ ? "Back" : "Close"), 0, 1)) { if (near_) s_back = 1; else ui_close(); }
    if (s_confirm) {                                      /* nothing under it can be chosen */
        for (int i = 0; i < UI_W * UI_H; i++) U[i] = mix(U[i], C_INK, 170);
        s_news = 0;
        box(390, 250, 500, 220, 16, C_PANEL, RGB(20, 30, 44), 255, C_FRAME, 4);
        wrap(640, 310, fmt(T("Buy it for %s Zeni?"), money(s_sure_price)), 20, C_WHITE, 440, 30, MID);
        if (button(200, 420, 390, 210, 50, T("Yes"), 1, 1)) ses_ask("BUY %s|%d", s_sure, s_sure_price), s_confirm = 0, s_aim = 1;
        if (button(201, 650, 390, 210, 50, T("No"), 0, 1)) s_confirm = 0, s_aim = 1;
        if (s_focus != 200 && s_focus != 201) s_focus = 201;
    }
}

/* ---- the profile */
static const char *const k_regs[7] = {"--", "SA", "NA", "EU", "AF", "AS", "OC"};
static void emblem(int k, int cx, int cy, int size) {            /* (each dot the mean of those it covers) */
    const int n = size > 48 ? 192 : 96;
    if (k < 0 || k > 12 || size < 1) return;
    const unsigned char *px = n == 192 ? k_emblem_big_px[k] : k_emblem_px[k], *pal = n == 192 ? k_emblem_big_pal[k] : k_emblem_pal[k];
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const int x0 = x * n / size, y0 = y * n / size, xe = (x + 1) * n / size, ye = (y + 1) * n / size, x1 = xe > x0 ? xe : x0 + 1, y1 = ye > y0 ? ye : y0 + 1;
            uint32_t r = 0, g = 0, b = 0, a = 0;
            for (int v = y0; v < y1; v++)
                for (int u = x0; u < x1; u++) { const unsigned char *c = pal + 4 * px[v * n + u]; r += c[0] * c[3], g += c[1] * c[3], b += c[2] * c[3], a += c[3]; }
            if (!a) continue;
            const uint32_t all = a * 2 / (uint32_t)((x1 - x0) * (y1 - y0));
            dot(cx - size / 2 + x, cy - size / 2 + y, RGB(r / a, g / a, b / a), all > 253 ? 255 : all);
        }
}
static int s_fact_y;
static void fact(const char *name, const char *value, uint32_t c, int k) {     /* k: a rank's emblem, -1 none */
    const int y = s_fact_y;
    box(X0, y, 620, ROW_H, 5, C_CELL, C_CELL, 255, 0, 0);
    box(X0 + 250, y, 370, ROW_H, 5, C_VALUE, C_VALUE, 255, 0, 0);
    ball(X0 + 24, (float)y + 23, 10);
    text(X0 + 46, (float)y + 23, name, 16, C_WHITE, LEFT, 196);
    text(X0 + 604, (float)y + 23, value, 16, c, RIGHT, k >= 0 ? 290 : 342);
    emblem(k, X0 + 278, y + 23, 42);
    s_fact_y += ROW_DY;
}
/* the one they chose, else who they fight with the most: himself, in the game's stance, going round. pick: it can be changed */
static int figure(int id, int skin, int pick, int x, int y, int w, int h) {
    static uint32_t px[FIGHTER_W * FIGHTER_H];
    const int px0 = x + (w - FIGHTER_W) / 2, py0 = y + 12, ok = preview_fighter(id, skin, px);
    box(x, y, w, h, 10, RGB(46, 74, 122), RGB(12, 18, 28), 255, 0, 0);
    for (int j = 0; j < h - 58; j++)                       /* a light behind him, and what he stands on */
        for (int i = 4; i < w - 4; i++) {
            const float dx = (float)(i - w / 2) / 210, dy = (float)(j - 170) / 190, ex = (float)(i - w / 2) / 196, ey = (float)(j - (12 + FIGHTER_H - 38)) / 34, g = 1 - dx * dx - dy * dy, e = ex * ex + ey * ey;
            if (g > 0) dot(x + i, y + j, RGB(112, 164, 232), (uint32_t)(g * g * 92));
            if (e < 1) dot(x + i, y + j, e > .86f ? RGB(140, 186, 240) : RGB(38, 58, 94), e > .86f ? 200 : 170);
        }
    if (ok > 0)
        for (int j = 0; j < FIGHTER_H; j++)
            for (int i = px0 < x ? x - px0 : 0; i < FIGHTER_W && px0 + i < x + w; i++) { const uint32_t p = px[j * FIGHTER_W + i]; if (p >> 24) dot(px0 + i, py0 + j, p, p >> 24); }
    else text((float)(x + w / 2), (float)(y + h / 2 - 20), ok ? "?" : T("Loading..."), ok ? 90 : 16, ok ? RGB(58, 78, 112) : C_SOFT, MID, w - 40);
    if (pick) return value_row(44, x, y + h - ROW_H, w, 140, T("Fighter"), om_fighter(id), 1);
    text((float)(x + w / 2), (float)(y + h - 24), om_fighter(id), 17, C_WHITE, MID, w - 40);
    return 0;
}
static const char *date(int at) {
    static const char *const m[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    time_t t = at;
    struct tm *l = localtime(&t);
    return !l || at < 1000 ? "-" : fmt("%d %s %d", l->tm_mday, T(m[l->tm_mon]), l->tm_year + 1900);
}
static void past_fights(const SesBlock *b) {
    if (!b->n) text(X0 + 310, 340, T("No fights yet"), 18, C_DIM, MID, 600);
    for (int i = 0; i < b->n && i < 8; i++) {
        const char *q = b->line[i] + 2;
        char kind[4], res[4], other[12], who[16];
        int y = TOP + i * ROW_DY, r = hot(100 + i, X0, y, 620, ROW_H, 0);
        ses_field(q, 0, kind, sizeof kind), ses_field(q, 1, res, sizeof res), ses_field(q, 5, other, sizeof other), ses_field(q, 6, who, sizeof who);
        uint32_t c = res[0] == 'W' ? C_GREEN : res[0] == 'L' ? C_RED : C_SOFT;
        box(X0, y, 620, ROW_H, 5, C_CELL, C_CELL, 255, 0, 0), box(X0, y, 92, ROW_H, 5, mix(C_CELL, c, 70), mix(C_CELL, c, 40), 255, 0, 0);
        if (r & W_FOCUS) lit(X0, y, 620, ROW_H, 5);
        text(X0 + 46, (float)y + 23, T(res[0] == 'W' ? "Win" : res[0] == 'L' ? "Loss" : "Draw"), 15, c, MID, 84);
        text(X0 + 106, (float)y + 23, fmt("%s  x  %s", om_fighter(ses_int(q, 3)), om_fighter(ses_int(q, 4))), 12, C_SOFT, LEFT, 220);
        text(X0 + 340, (float)y + 23, who, 15, C_WHITE, LEFT, 126);
        if (kind[0] == 'R') text(X0 + 544, (float)y + 23, fmt("%+d RP", ses_int(q, 2)), 13, C_GOLD, RIGHT, 76);
        text(X0 + 610, (float)y + 23, span(ses_int(q, 7)), 12, C_DIM, RIGHT, 62);
        if (r & W_PRESS && other[0]) snprintf(s_who, sizeof s_who, "%s", other), s_aim = 1;
    }
}
static void card(void) {
    static int page;
    static int page_told;                                  /* (choosing why they are reported) */
    static char of[12] = "?";
    if (strcmp(of, s_who)) snprintf(of, sizeof of, "%s", s_who), page = page_told = 0;
    const SesBlock *b = want(SES_CARD, 20000, "CARD%s%s", s_who[0] ? " " : "", s_who);
    if (!reachable(b)) return;
    const char *h = b->head;
    char name[16], title[24], reg[4], id[12];
    ses_field(h, 0, id, sizeof id), ses_field(h, 1, name, sizeof name), ses_field(h, 2, title, sizeof title), ses_field(h, 3, reg, sizeof reg);
    const int coins = ses_int(h, 28), me = coins >= 0, k = ses_int(h, 4), w = ses_int(h, 13), l = ses_int(h, 14), d = ses_int(h, 15), away = ses_int(h, 30), secs = ses_int(h, 31), fav = ses_int(h, 32);
    int region = 0;
    for (int i = 0; i < 7; i++) if (!strcmp(reg, k_regs[i])) region = i;
    s_fact_y = TOP;
    if (page_told && !me) {                                /* (Servidor/avisos.py: REASONS, in this order) */
        static const char *const k_why[] = {"Cheating", "Leaving fights", "Insults in the chat", "Offensive name", "Something else"};
        if (page_told == 2) page_told = 1, s_focus = 45;   /* (just opened: on the first reason) */
        text(X0 + 310, TOP + 22, T("What did they do?"), 22, C_WHITE, MID, 600);
        text(X0 + 310, TOP + 54, T("The server's owner gets it, with your last fight."), 14, C_SOFT, MID, 600);
        for (int i = 0; i < 5; i++) if (button(45 + i, X0, TOP + 84 + i * 58, 620, 48, T(k_why[i]), 0, 1)) ses_ask("REPORT %d %s", i, id), page_told = 0, s_aim = 1;
        if (button(50, X0, 566, 620, 44, T("Never mind"), 0, 1)) page_told = 0, s_aim = 1;
    } else if (page == 0) {
        fact(T("Name"), name, C_WHITE, -1);
        if (me) fact(T("Money"), fmt("%s Zeni", money(coins)), C_GOLD, -1);          /* (the server tells it to its owner only) */
        else fact(T("World position"), ses_int(h, 11) ? fmt("#%d", ses_int(h, 11)) : "-", C_WHITE, -1);
        fact(T("Rank"), k >= 0 ? om_rank(k, ses_int(h, 5)) : fmt(T("Placement %d/%d"), ses_int(h, 18), ses_int(h, 19)), C_WHITE, k);
        fact(T("Title"), title[0] ? title : T("None"), title[0] ? C_SKY : C_DIM, -1);
        fact(T("Region"), T(om_region(region)), C_WHITE, -1);
        fact(T("Joined"), date(ses_int(h, 29)), C_WHITE, -1);
        fact(T("Last seen"), away <= 0 ? T("Online now") : fmt(T("%s ago"), span(away)), away <= 0 ? C_GREEN : C_WHITE, -1);
        fact(T("Time fighting"), secs >= 360 ? fmt("%d,%d h", secs / 3600, secs % 3600 / 360) : fmt("%d min", secs / 60), C_WHITE, -1);
    } else if (page == 1) {
        const int nx = ses_int(h, 8), lo = ses_int(h, 7), rp = ses_int(h, 6);
        fact(fmt(T("Season %d"), ses_int(h, 26)), k >= 0 ? om_rank(k, ses_int(h, 5)) : T("No rank yet"), C_WHITE, k);
        fact("RP", k < 0 ? "-" : nx > 0 ? fmt("%d / %d", rp, nx) : fmt("%d", rp), C_GOLD, -1);
        if (k >= 0 && nx > lo) {
            box(X0 + 266, s_fact_y - 17, 336, 5, 2, C_INK, C_INK, 255, 0, 0);
            if (rp > lo) box(X0 + 266, s_fact_y - 17, 6 + 330 * (rp - lo) / (nx - lo), 5, 2, C_GOLD, C_GOLD, 255, 0, 0);
        }
        fact(T("Ranked fights"), fmt(T("%d W  %d L  %d D"), w, l, d), C_WHITE, -1);
        fact(T("Win rate"), w + l + d ? fmt("%d%%", w * 100 / (w + l + d)) : "-", C_WHITE, -1);
        fact(T("Streak"), fmt(T("%d   best %d"), ses_int(h, 16), ses_int(h, 17)), C_WHITE, -1);
        fact(T("World / region"), ses_int(h, 11) ? fmt("#%d   #%d", ses_int(h, 11), ses_int(h, 12)) : "-", C_WHITE, -1);
        fact(T("Best rank"), ses_int(h, 9) >= 0 ? om_rank(ses_int(h, 9), ses_int(h, 10)) : "-", C_WHITE, ses_int(h, 9));
        fact(T("Casual fights"), fmt(T("%d W  %d L  %d D"), ses_int(h, 20), ses_int(h, 21), ses_int(h, 22)), C_WHITE, -1);
    } else past_fights(b);
    if (!page_told || me) {
        if (button(40, X0, 566, 90, 44, "<", 0, 1)) page = (page + 2) % 3;
        text(X0 + 310, 588, fmt(T("Profile  %d/3"), page + 1), 16, C_SOFT, MID, 300);
        if (button(41, X0 + 530, 566, 90, 44, ">", 1, 1)) page = (page + 1) % 3;
    }
    const int x = X0 + 640, fw = X1 - x;
    static int chosen = -1; static uint64_t chose;         /* (one's own, not told to the server until it stays a while) */
    char have[8];
    const int can = ses_field(h, 34, have, sizeof have), told = can ? atoi(have) : -1;
    int now = told >= 0 ? told : ses_int(h, 33) && fav >= 0 ? fav : 0;
    if (me && chosen >= 0) now = chosen;
    const int by = figure(now, ses_int(h, 35), me && can, x, TOP, fw, 430);
    if (by) chosen = (now + by + 42) % 42, chose = now_ms();
    if (me && chosen >= 0 && chose && now_ms() - chose > 500) ses_ask("FACE %d", chosen), chose = 0;
    if (me && chosen >= 0 && !chose && told == chosen) chosen = -1;
    if (me) {
        if (button(42, x, 566, fw / 2 - 5, 44, T("Account"), 0, s_main)) s_wish = UW_ACCOUNT, ui_close();
        if (button(43, x + fw / 2 + 5, 566, fw / 2 - 5, 44, T("Replays"), 0, s_main)) s_wish = UW_REPLAYS, ui_close();
    } else {
        int f = ses_int(h, 24), bl = ses_int(h, 25), bw = (fw - 20) / 3;
        if (button(42, x, 566, bw, 44, T(f ? "Remove friend" : "Add friend"), !f, 1)) ses_ask("FRIEND %d %s", !f, id);
        if (button(43, x + bw + 10, 566, bw, 44, T(bl ? "Unblock" : "Block"), 0, 1)) ses_ask("BLOCK %d %s", !bl, id);
        if (button(44, x + 2 * bw + 20, 566, bw, 44, T("Report"), page_told, 1)) page_told = page_told ? 0 : 2, s_aim = 1;
    }
}
static int s_person_in;                                   /* what a row leaves at its right for a button */
static void person(int id, int y, const char *pid, const char *name, const char *mid, const char *right, uint32_t c, int k) {
    const int w = X1 - X0 - s_person_in;
    int r = hot(id, X0, y, w, 56, 0);
    box(X0, y, w, 56, 6, r & W_FOCUS ? RGB(44, 66, 104) : C_CELL, C_CELL, 255, 0, 0);
    if (r & W_FOCUS) lit(X0, y, w, 56, 6);
    emblem(k, X0 + 120, y + 28, 50);
    text(X0 + 170, (float)y + 28, name, 18, C_WHITE, LEFT, 260);
    text(X0 + 440, (float)y + 28, mid, 15, C_SOFT, LEFT, 330);
    text((float)(X0 + w - 24), (float)y + 28, right, 16, c, RIGHT, 260);
    if (r & W_PRESS) snprintf(s_who, sizeof s_who, "%s", pid), s_tab = 1, s_aim = 1;
}
static void ranking(void) {
    static int region, page;
    const SesBlock *b = want(SES_TOP, 60000, "TOP %s %d 0", k_regs[region], page);
    int pages = b->serial ? (ses_int(b->head, 2) + 5) / 6 : 1, by;
    if (pages < 1) pages = 1;
    if ((by = value_row(60, X0, 118, 560, 200, T("Region"), T(region ? om_region(region) : "The whole world"), 1))) region = (region + by + 7) % 7, page = 0;
    if ((by = value_row(61, X0 + 580, 118, X1 - X0 - 580, 200, T("Page"), fmt("%d / %d", page + 1, pages), 1))) page = (page + by + pages) % pages;
    if (!reachable(b)) return;
    if (!b->n) text(UI_W / 2, 380, T("Nobody here yet."), 18, C_DIM, MID, 600);
    for (int i = 0; i < b->n && i < 6; i++) {
        const char *l = b->line[i] + 2;
        char id[12], name[16];
        int w = ses_int(l, 6), lo = ses_int(l, 7), n = ses_int(l, 0), y = 180 + i * 70, k = ses_int(l, 3);
        ses_field(l, 1, id, sizeof id), ses_field(l, 2, name, sizeof name);
        person(100 + i, y, id, name, om_rank(k, ses_int(l, 4)), fmt("%d RP   %d%%", ses_int(l, 5), w + lo ? w * 100 / (w + lo) : 0), C_GOLD, k);
        text(X0 + 46, (float)y + 28, fmt("%d", n), 22, n == 1 ? C_GOLD : n == 2 ? RGB(214, 222, 236) : n == 3 ? RGB(222, 146, 84) : C_DIM, MID, 70);
    }
}
static void people(int found) {                           /* the friends, or who was looked for */
    const SesBlock *b = found ? want(SES_FOUND, 0, "FIND %s", s_edit.t) : want(SES_FRIENDS, 15000, "FRIENDS");
    static int top;
    if (!reachable(b)) return;
    if (!b->n) text(UI_W / 2, 360, T(found ? "Nobody with that name." : "No friends yet. Look for someone by name, up there."), 18, C_DIM, MID, 900);
    top -= s_wheel;
    if (top > b->n - 8) top = b->n - 8;
    if (top < 0) top = 0;
    s_roll.first = 100, s_roll.last = 107, s_roll.also = 20, s_roll.up = top > 0, s_roll.down = top < b->n - 8;
    for (int i = top; i < b->n && i < top + 8; i++) {
        char id[12], name[16];
        const char *l = b->line[i] + 2;
        int on = ses_int(l, 2), y = TOP + (i - top) * 61;
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, name, sizeof name);
        s_person_in = found ? 0 : 190;
        person(100 + i - top, y, id, name, "", T(on ? "Online now" : "Offline"), on ? C_GREEN : C_DIM, -1);
        s_person_in = 0;
        if (!found && on) {
            const int left = om_call_left(id);
            if (left) box(X1 - 180, y, 180, 56, 7, RGB(150, 44, 36), RGB(150, 44, 36), 0, C_RED, 2);
            if (button(120 + i - top, X1 - 180, y, 180, 56, left ? fmt("%s (%d)", T("Cancel"), left) : T("Invite"), 0, 1)) om_call(id);
        }
        ball(X0 + 120, (float)(y + 28), 14);
    }
}
#include "ui_presets.h"
static void profile(void) {
    static const char *const name[4] = {"Ranking", "Profile", "Presets", "Friends"};
    static int found;
    const char *t[4];
    for (int i = 0; i < 4; i++) t[i] = T(name[i]);
    frame(0);
    if (s_pre.sel) {                                      /* (from the selection: his presets alone) */
        SelView v;
        select_view(&v);
        if (v.phase != SEL_FIGHTER) { s_back = 1, s_focus = 60; return; }      /* (the match went on without him) */
        ball(X0 + 20, Y0 + 20, 15), text(X0 + 48, Y0 + 21, T("Create your preset"), 24, C_GOLD, LEFT, 700);
        presets();
        if (s_focus >= 100) s_foot_back = "Back";
        foot(FOOT_CLOSE);
        if (button(30, X1 - 170, 626, 170, 42, T("Done"), 0, 1)) s_back = 1;
        return;
    }
    int at = tabs(t, 4, s_tab, X0, 536);
    if (at != s_tab) s_tab = at, found = 0;
    box(X0 + 554, Y0 - 6, X1 - X0 - 554, 52, 8, C_CELL, C_CELL, 255, 0, 0);
    int r = hot(20, X0 + 560, Y0, 380, 40, 0);
    box(X0 + 560, Y0, 380, 40, 7, s_edit.on ? RGB(58, 84, 126) : C_VALUE, C_VALUE, 255, 0, 0);
    if (r & W_FOCUS || s_edit.on) lit(X0 + 560, Y0, 380, 40, 7);
    if (s_edit.on || s_edit.t[0]) text(X0 + 576, Y0 + 20, fmt("%s%s", s_edit.t, s_edit.on && now_ms() / 400 % 2 ? "_" : ""), 16, C_WHITE, LEFT, 350);
    else text(X0 + 576, Y0 + 20, T("Search player..."), 16, C_DIM, LEFT, 350);
    if (r & W_PRESS && s_edit.on != 1) s_edit.on = 1, s_edit.max = 11, s_edit.t[0] = 0;
    if (s_edit.on == 2) {
        s_edit.on = 0;
        if (s_edit.t[0]) found = 1, s_tab = 3, s_aim = 1, s_want[SES_FOUND].cmd[0] = 0;
    }
    if (button(21, X0 + 956, Y0, X1 - X0 - 956, 40, T("Me"), s_tab == 1 && !s_who[0], 1)) s_who[0] = 0, s_tab = 1, found = 0;
    if (s_tab == 0) ranking();
    else if (s_tab == 1) card();
    else if (s_tab == 2) { presets(); if (s_focus >= 100) s_foot_back = "Back"; }
    else people(found);
    foot(s_tab == 2 && s_focus == 70 ? FOOT_CLOSE | FOOT_ROWS : FOOT_CLOSE);
    if (button(30, X1 - 170, 626, 170, 42, T(s_tab == 1 && s_who[0] && !s_ask_who[0] ? "Back" : "Close"), 0, 1)) s_back = 1;
}

/* ---- a new version is out */
#define RELEASES_URL "https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest"
static void open_url(const char *url) {
    rt_log("opened: %s", url);
    if (!getenv("IW_NO_BROWSER")) plat_open_url(url);
}
static void update(void) {
    const int must = np_must_update();
    for (int i = 0; i < UI_W * UI_H; i++) U[i] = 0xA6000000u;
    box(290, 150, 700, 420, 18, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 2);
    box(298, 158, 684, 404, 13, C_PANEL, RGB(20, 30, 44), 255, RGB(96, 34, 6), 2);
    ball(360, 218, 26);
    text(404, 204, T("New version available"), 26, C_GOLD, LEFT, 550);
    text(404, 238, fmt(T("Version %s is out. Yours is %s."), np_latest(), GAME_VERSION), 16, C_WHITE, LEFT, 550);
    int n = wrap(336, 300, T(must ? "To play online you need the new version. The rest of the game still works in this one." : "Download it to have what is new."), 18, C_WHITE, 608, 28, LEFT);
#ifdef __ANDROID__
    wrap(336, (float)(314 + n * 28), T("The installer downloads it and makes the game again. Your saves stay."), 16, C_SOFT, 608, 25, LEFT);
#else
    static int can = -1;                    /* (the launcher brings it: app_sdl.c) */
    if (can < 0) can = plat_update(0);
    wrap(336, (float)(314 + n * 28), T(can ? "The launcher downloads and installs it, then compiles the game again. Your saves stay." : "Download it, open the new launcher and compile the game again."), 16, C_SOFT, 608, 25, LEFT);
    if (can) {
        if (button(30, 336, 480, 380, 54, T("Update now"), 1, 1)) {
            if (plat_update(1)) ui_close();
            else can = 0;
        }
    } else
#endif
#ifdef __ANDROID__
    if (button(30, 336, 480, 380, 54, T("Update now"), 1, 1)) open_url(RELEASES_URL), ui_close();      /* (the app knows this address: its own window) */
#else
    if (button(30, 336, 480, 380, 54, T("Download"), 1, 1)) open_url(RELEASES_URL), ui_close();
#endif
    if (button(31, 732, 480, 212, 54, T("Not now"), 0, 1)) s_back = 1;
}

/* ------------------------------------------------------------------ the picture */
int ui_up(void) { return s_page != UI_NONE || s_ask_new; }
int ui_wish(void) { int w = s_wish; s_wish = 0; return w; }
const char *ui_wish_arg(void) { return s_wish_arg; }
void ui_open(int page, int tab, int from_main) { s_ask_page = page, s_ask_tab = tab, s_ask_who[0] = 0, s_main = from_main, s_ask_new = 1; }
void ui_preset_edit(int chr, int n) { s_pre.known = 1, s_pre.chr = chr, s_pre.n = n, s_pre.slot = s_pre.top = 0, s_ask_sel = 1; ui_open(UI_PROFILE, 2, 0); }
int ui_preset_at(void) { return s_pre.n; }
void ui_player(const char *id, int from_main) { snprintf(s_ask_who, sizeof s_ask_who, "%s", id); s_ask_page = UI_PROFILE, s_ask_tab = 1, s_main = from_main, s_ask_new = 1; }
void ui_close(void) { s_page = UI_NONE, s_from_rooms = 0, s_grab.on = s_edit.on = s_confirm = 0; config_flush(); }
int ui_typing(void) { return s_page && s_edit.on == 1; }
int ui_wants_key(void) { return s_page ? s_grab.on : 0; }
void ui_got_key(int sc, int b) {
    enum { ESC = 41 };
    if (s_grab.on == 1 && sc > 0 && sc != ESC) config_bind_key(s_grab.in, sc);
    else if (s_grab.on == 2 && b >= 0 && plat_pad_kind() >= 0) config_bind_pad(plat_pad_kind(), s_grab.in, b);
    else if (sc != ESC) return;
    s_grab.on = 0;
}
#define IN_LOCK pthread_mutex_lock(&s_in_mx)
#define IN_UNLOCK pthread_mutex_unlock(&s_in_mx)
void ui_mouse(float x, float y, int down) {
    IN_LOCK;
    if (x != s_in.x || y != s_in.y) s_in.moved = 1;
    if (down && !s_in.down) s_in.hit = 1;
    s_in.x = x, s_in.y = y, s_in.down = down;
    IN_UNLOCK;
}
int ui_over(void) {                                       /* (the thread that draws the screens) */
    IN_LOCK;
    const float x = s_in.x, y = s_in.y;
    IN_UNLOCK;
    return s_page && under(x, y) != NULL;
}
void ui_wheel(int by) { IN_LOCK; s_in.wheel += by; IN_UNLOCK; }
void ui_key(int k) { IN_LOCK; if (s_in.n < 16) s_in.key[s_in.n++] = (uint8_t)k; IN_UNLOCK; }
void ui_text(const char *t) { IN_LOCK; strncat(s_in.text, t, sizeof s_in.text - strlen(s_in.text) - 1); IN_UNLOCK; }
void ui_feed(uint32_t b, const uint8_t *sticks) {
    static const struct { uint32_t b; int k; } map[] = {{0x1000, UK_UP}, {0x4000, UK_DOWN}, {0x8000, UK_LEFT}, {0x2000, UK_RIGHT}, {0x40, UK_OK}, {0x800, UK_OK}, {0x10, UK_BACK}, {0x20, UK_BACK}, {4, UK_PREV}, {8, UK_NEXT}};
    static const uint8_t still[4] = {0x80, 0x80, 0x80, 0x80};
    static Ways ways;
    static uint32_t last, at, from;
    b = (b & ~0xF000u) | ways_one(&ways, b, sticks ? sticks : still, now_ms());
    uint32_t hit = b & ~last, now = now_ms(), rep = 0;
    if (s_page == UI_ROOMS && s_edit.on == 1 && input_kind() != IK_KEYS) {      /* (writing, with a controller at hand: it sends or stops) */
        if (hit & 0x840u) ui_key(UK_OK);
        if (hit & 0x30u) ui_key(UK_BACK);
    }
    if (hit & 0x840u) s_rm_pad = input_kind() != IK_KEYS;
    if (s_page && !s_grab.on && s_edit.on != 1) {
        if (hit & 0xF000u) at = now + 380, from = now;
        else if (b & 0xF000u && (int32_t)(now - at) >= 0) at = now + (now - from > 1600 ? 60 : 125), rep = b & 0xF000u;      /* (slow enough to stop at the one meant; a long way: faster) */
        for (unsigned i = 0; i < sizeof map / sizeof *map; i++) if ((hit | rep) & map[i].b) ui_key(map[i].k | (hit & map[i].b ? 0 : 0x80));
    }
    if (hit & 0xFFFFu) win_skip();
    last = b;
}
static void hots_told(void) {                            /* (tests) IW_SEL_LOG=1: what can have the focus, each time it changes */
    static int on = -1; static uint32_t was;
    if (on < 0) on = getenv("IW_SEL_LOG") != NULL;
    if (!on) return;
    uint32_t sum = (uint32_t)(s_page * 100 + s_tab);
    for (int i = 0; i < s_hots; i++) sum = sum * 31 + (uint32_t)(s_hot[i].id * 7 + s_hot[i].x * 3 + s_hot[i].y);
    if (sum == was) return;
    was = sum;
    rt_log("hots: page %d %d, focus %d", s_page, s_tab, s_focus);
    for (int i = 0; i < s_hots; i++) rt_log("hot: %d %d %d %d %d %d", s_hot[i].id, s_hot[i].x, s_hot[i].y, s_hot[i].w, s_hot[i].h, s_hot[i].how);
}
uint32_t ui_pad(uint32_t b) {                            /* (what closed the screen is not the game's) */
    static uint32_t eat, start;
    static int was, resume, wait;
    uint32_t now = now_ms();
    int up = ui_up();
    if (up != was) {                                      /* (a fight waits at its own pause; online nothing does) */
        if (up) resume = panel_fight() == 1 && !netplay_active();
        if (resume) start = now + 130;
        if (!up) wait = 1;
        was = up;
    }
    uint32_t pause = resume && (int32_t)(start - now) > 0 ? 0x800u : 0;
    if (up) { eat = b; return pause; }
    if (ui_win_up()) { eat = b, wait = 1; return 0; }
    /* the screen may close, on its own thread, before the game has seen the press that closed it: the game gets nothing until all is let go */
    if (wait) { if (b) return pause; wait = 0; }
    eat &= b;
    return (b & ~eat) | pause;
}
static struct { float x, y; int moved; uint32_t hit, asked; } s_gm;
void ui_game_point(float x, float y, int hit) {
    IN_LOCK;
    s_gm.moved |= x != s_gm.x || y != s_gm.y, s_gm.x = x, s_gm.y = y;
    if (hit) s_gm.hit = now_ms() | 1;
    IN_UNLOCK;
}
int ui_game_mouse(float *x, float *y, int *moved, int *hit) {
    if (!g_cfg[CF_MOUSE] || ui_up()) return 0;
    IN_LOCK;
    *x = s_gm.x, *y = s_gm.y, *moved = s_gm.moved, *hit = s_gm.hit && (int32_t)(now_ms() - s_gm.hit) < 300;
    s_gm.moved = 0, s_gm.hit = 0, s_gm.asked = now_ms();
    IN_UNLOCK;
    return 1;
}
int ui_game_exact(void) { return now_ms() - s_gm.asked < 250; }

static void events(void) {
    uint8_t key[16];
    char t[96];
    IN_LOCK;
    int moved = s_in.moved, hit = s_in.hit, n = s_in.n;
    memcpy(key, s_in.key, sizeof key), memcpy(t, s_in.text, sizeof t);
    if (moved || hit) s_mx_x = s_in.x, s_mx_y = s_in.y;
    s_down = s_in.down, s_wheel = s_in.wheel;
    s_in.moved = s_in.hit = s_in.wheel = s_in.n = 0, s_in.text[0] = 0;
    IN_UNLOCK;
    s_press = -1, s_side = s_back = s_turn = 0;
    if (!s_down && !hit) s_held = -1;
    if (((moved && s_held < 0) || hit) && !s_grab.on) {
        const Hot *h = under(s_mx_x, s_mx_y);
        if (h) s_focus = h->id;
        if (hit) {
            s_press = s_held = h ? h->id : -1;
            if (s_edit.on == 1 && s_press != 20 && s_press != 140 && s_page != UI_ROOMS) s_edit.on = 0;
        }
    }
    if (s_edit.on == 1) {
        size_t l = strlen(s_edit.t);
        for (const char *p = t; *p && l < (size_t)s_edit.max; p++) {
            if (s_edit.raw == 2) {                       /* (kept in the screens' own letters) */
                const uint8_t u = (uint8_t)*p, v = u >= 0xc0 ? (uint8_t)p[1] : 0;
                const int ch = u < 128 ? u : (u == 0xc2 || u == 0xc3) && (v & 0xc0) == 0x80 ? (p++, (u & 3) << 6 | (v & 63)) : 0;
                if ((ch >= 32 && ch < 127 && ch != '|') || ch >= 160) s_edit.t[l++] = (char)ch, s_edit.t[l] = 0;
                continue;
            }
            char c = *p >= 'a' && *p <= 'z' && !s_edit.raw ? (char)(*p - 32) : *p;
            if ((s_edit.raw && c > 32 && c < 127) || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(" ._!-", c)) s_edit.t[l++] = c, s_edit.t[l] = 0;
        }
    }
    for (int i = 0; i < n; i++) {
        const Hot *f = hot_of(s_focus);
        const int k = key[i] & 0x7F, held = key[i] >> 7;
        if (s_edit.on == 1) {
            size_t l = strlen(s_edit.t);
            if (k == UK_ERASE && l) s_edit.t[l - 1] = 0;
            else if (k == UK_OK) s_edit.on = 2;
            else if (k == UK_BACK) s_edit.on = 0, s_edit.t[0] = 0;
            continue;
        }
        if (s_grab.on) continue;
        s_mx_x = -1;
        if (k == UK_OK) s_press = s_focus;
        else if (k == UK_BACK || k == UK_ERASE) s_back = 1;
        else if (k == UK_PREV || k == UK_NEXT) s_turn = k == UK_PREV ? -1 : 1;
        else if ((k == UK_LEFT || k == UK_RIGHT) && f && f->how & W_VALUE) s_side = k == UK_LEFT ? -1 : 1;
        else if (k >= UK_UP && k <= UK_RIGHT) {
            const int from = s_focus;
            steer(k == UK_LEFT ? -1 : k == UK_RIGHT, k == UK_UP ? -1 : k == UK_DOWN, held);
            if (getenv("IW_SEL_LOG")) rt_log("steer: %s from %d to %d%s", k == UK_LEFT ? "left" : k == UK_RIGHT ? "right" : k == UK_UP ? "up" : "down", from, s_focus, s_edge.on ? ", turned" : "");
        }
    }
    const Hot *f = s_wheel ? hot_of(s_focus) : NULL;
    if (f && f->how & W_VALUE) s_side = s_wheel > 0 ? 1 : -1;
}

#include "flags.h"
#include "ui_bag.h"
#include "ui_win.h"

/* ---- the button in the main menu's corner */
#ifdef __ANDROID__
enum { CO_X = 576, CO_Y = 12, CO_S = 72 };               /* (the corners are the glass buttons': beside the rows) */
#else
enum { CO_X = 1186, CO_Y = 628, CO_S = 74 };
#endif
static struct { volatile uint32_t at; volatile int lit, over, go; int drawn; } s_co;
#ifndef __ANDROID__
enum { NV_W = 330, NV_H = 44, NV_X = CO_X + CO_S - NV_W, NV_Y = CO_Y - NV_H - 14 };      /* (over it, that a new version is out; on Android the first page says it) */
#endif
void ui_corner(int lit) { s_co.lit = lit, s_co.at = now_ms() | 1; }
int ui_corner_on(void) { return DISCORD_URL[0] && s_co.at && (int32_t)(now_ms() - s_co.at) < 250 && !ui_up(); }
void ui_corner_go(void) { s_co.go = 1; }
#include "trainhud.h"
#include "preview.h"
#include "sfhud.h"
#include "select.h"
#include "sfhud_draw.h"
int sfhud_get(SfHud *out), sfhud_last(SfHud *out);
static int frame_whole(void) { return s_pre.sel && s_page == UI_PROFILE || s_main; }
static int sf_up(void) { SfHud h; return !ui_up() && sfhud_get(&h); }
static void sl_mouse(float x, float y, int hit);
int rematch_on(void);
static void ag_mouse(float x, float y, int hit);
static int wn_up(void);
static int ol_leaving(void);
static void s_ol_keep(uint32_t t), ol_under(void), sc_show(uint32_t t);
static int sc_on(void), sc_moving(uint32_t t);
static int shown(void) { return ui_up() || ui_win_up() || ui_corner_on() || ui_bag_on() || flags_on() || trainhud_on() || pause_on() || sf_up() || select_on() || rematch_on() || wn_up() || ol_on() || ol_leaving(); }
int ui_corner_mouse(float x, float y, int hit) {
    x *= UI_W, y *= UI_H;
    if (ui_win_up()) { if (hit) win_skip(); return 1; }
    if (select_on()) { sl_mouse(x, y, hit); return 1; }
    if (rematch_on()) { ag_mouse(x, y, hit); return 1; }
    if (ol_on()) return 0;                                /* (its own way: ui_game_mouse) */
    if (flags_mouse(x, y, hit) || bag_mouse(x, y, hit)) return 1;
#ifndef __ANDROID__
    if (g_cfg[CF_MOUSE] && ui_corner_on() && np_latest()[0] && x >= NV_X && x < NV_X + NV_W && y >= NV_Y && y < NV_Y + NV_H) {
        s_co.over = 0;
        if (hit) sfx_play(SFX_OK), ui_open(UI_UPDATE, 0, 1);
        return 1;
    }
#endif
    s_co.over = g_cfg[CF_MOUSE] && ui_corner_on() && x >= CO_X - 8 && x < CO_X + CO_S + 8 && y >= CO_Y - 8 && y < CO_Y + CO_S + 8;
    if (!s_co.over || !hit) return s_co.over;
    s_co.go = 1, sfx_play(SFX_OK);
#ifdef __ANDROID__
    s_co.over = 0;                                       /* (the finger is gone) */
#endif
    return 1;
}
static int corner_in(float x, float y) {                 /* 0 out of it, 1 its edge, 2 it, 3 the mark; from its middle, half its side to 1 */
    const float r = .42f, ax = fabsf(x) - 1 + r, ay = fabsf(y) - 1 + r, d = hypotf(ax > 0 ? ax : 0, ay > 0 ? ay : 0) + fminf(fmaxf(ax, ay), 0) - r;
    if (d > 0) return 0;
    if (d > -.075f) return 1;
    x /= .66f, y /= .66f;
    const float ex = (fabsf(x) - .3322f) / .18f, ey = (y - .0758f) / .2f;
    if (ex * ex + ey * ey < 1) return 2;
    const int n = sizeof k_discord / sizeof *k_discord;
    int in = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        const float *a = k_discord[i], *b = k_discord[j];
        if ((a[1] > y) != (b[1] > y) && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) in = !in;
    }
    return in ? 3 : 2;
}
static void corner_draw(int on) {
    static const float k[2][4][3] = {{{0}, {255, 255, 255}, {88, 101, 242}, {255, 255, 255}}, {{0}, {255, 206, 60}, {112, 124, 255}, {255, 255, 255}}};
    memset(U, 0, UI_W * UI_H * 4);
    for (int y = 0; y < CO_S; y++)
        for (int x = 0; x < CO_S; x++) {
            float c[3] = {0}, n = 0;
            for (int q = 0; q < 16; q++) {
                int w = corner_in(((float)x + (float)(q & 3) / 4 + .125f) * 2 / CO_S - 1, ((float)y + (float)(q >> 2) / 4 + .125f) * 2 / CO_S - 1);
                if (w) { n++; for (int i = 0; i < 3; i++) c[i] += k[on][w][i]; }
            }
            if (n > 0) U[(CO_Y + y) * UI_W + CO_X + x] = (RGB(c[0] / n, c[1] / n, c[2] / n) & 0xFFFFFFu) | (uint32_t)(n * 255 / 16) << 24;
        }
#ifndef __ANDROID__
    if (np_latest()[0]) {
        box(NV_X, NV_Y, NV_W, NV_H, 12, RGB(255, 132, 48), C_FRAME, 255, C_WHITE, 2);
        text(NV_X + NV_W / 2, NV_Y + NV_H / 2, fmt(T("New version: %s"), np_latest()), 18, C_WHITE, MID, NV_W - 24);
    }
#endif
}
static int corner_tick(void) {
    if (s_co.go) {
        s_co.go = 0;
        open_url(DISCORD_URL);
    }
    const int now = ui_corner_on() ? 1 + (s_co.lit || s_co.over) + (np_latest()[0] ? 2 : 0) : 0;
    if (now == s_co.drawn) return 0;
    s_co.drawn = now;
    if (!now) return 0;
    corner_draw(!(now & 1));
    return 1;
}

/* the game's pictures come from the disc: before the first screen that shows them */
static void disc_ready(void) {
    static int done;
    char p[600];
    const char *d = getenv("IW_DATA");
    if (done++) return;
    snprintf(p, sizeof p, "%s/disc.iso", d && *d ? d : "data");
#ifdef __SWITCH__
    { FILE *t = fopen(p, "rb"); if (t) fclose(t); else snprintf(p, sizeof p, "%s/disc.iso.iso", d && *d ? d : "data"); }   /* (the name the PC gives it when extensions are hidden) */
#endif
    panel_open_disc(p);
}
#include "ui_inputs.h"
#include "ui_train.h"
#include "ui_select.h"
#include "ui_again.h"
#include "ui_rooms.h"
#include "ui_invite.h"
#include "ui_hunt.h"
#include "ui_online.h"
int ui_hunt_up(void) { return s_page == UI_HUNT || (s_ask_new && s_ask_page == UI_HUNT); }
int ui_rooms_now(void) { return s_page == UI_ROOMS && !s_ask_new; }
int ui_rooms_up(void) { return s_page == UI_ROOMS || s_from_rooms || (s_ask_new && s_ask_page == UI_ROOMS); }
void ui_chat_key(void) { if (s_page == UI_ROOMS && s_tab == 1) s_rm_key = 1; }
void ui_say(const char *s, int bad) { note(bad, s); }
/* What makes the pages flow. A page comes up out of the game's picture; when what it shows changes (a tab, a chest, a prize)
   the new comes in from the side over the old; the focus' frame goes from place to place. While any of it moves the pictures
   are drawn at once. */
static uint32_t s_was[UI_W * UI_H];                       /* the picture before the change */
static struct { uint32_t from, until, last; int way, open, key[6]; } s_flow;
static void flow_wake(uint32_t t, uint32_t ms) { if ((int32_t)(t + ms - s_flow.until) > 0) s_flow.until = t + ms; }
static int flow_on(uint32_t t) { return (int32_t)(s_flow.until - t) > 0; }
/* before the page is drawn: U is the older picture, the other buffer the one on the screen */
static void flow_see(uint32_t t, int fresh) {
    const int key[6] = {s_page, s_tab, in_chests() ? s_case : on_presets() ? s_pre.n : -1, in_chests() ? s_look : -1, in_chests() && s_reel.on ? 1 + (s_reel.on == 3) : 0, s_page == UI_ROOMS ? s_rm.sheet * 8 + s_rm.filter : s_page == UI_HUNT ? om_hunting() : s_confirm != 0};
    if (fresh) s_flow.open = 1, s_flow.from = t, s_lit.cw = 0, flow_wake(t, 260);
    else if (memcmp(key, s_flow.key, sizeof key)) {
        const int *o = s_flow.key;
        memcpy(s_was, s_buf[s_show], sizeof s_was);
        s_flow.open = 0, s_flow.from = t, s_flow.way = key[1] != o[1] ? key[1] > o[1] ? 1 : -1 : key[2] != o[2] ? key[2] > o[2] ? 1 : -1 : key[3] != o[3] ? key[3] > o[3] ? 1 : -1 : 0;
        s_lit.cw = 0, flow_wake(t, 220);
    }
    memcpy(s_flow.key, key, sizeof key);
}
static void flow_draw(uint32_t t) {
    const float dt = fminf((float)(t - s_flow.last) / 1000, .05f);
    s_flow.last = t, s_lit.later = 0;
    if (s_lit.on) {
        if (s_lit.cw <= 0) s_lit.cx = s_lit.x, s_lit.cy = s_lit.y, s_lit.cw = s_lit.w, s_lit.ch = s_lit.h;
        const float k = 1 - expf(-dt * 26);
        float far = 0;
#define TO(a, b) do { const float d_ = (b) - (a); (a) += d_ * k; if (fabsf(d_) > far) far = fabsf(d_); } while (0)
        TO(s_lit.cx, s_lit.x); TO(s_lit.cy, s_lit.y); TO(s_lit.cw, s_lit.w); TO(s_lit.ch, s_lit.h);
#undef TO
        if (far > .8f) flow_wake(t, 60); else s_lit.cx = s_lit.x, s_lit.cy = s_lit.y, s_lit.cw = s_lit.w, s_lit.ch = s_lit.h;
        lit((int)(s_lit.cx + .5f), (int)(s_lit.cy + .5f), (int)(s_lit.cw + .5f), (int)(s_lit.ch + .5f), s_lit.r);
    } else s_lit.cw = 0;
    const float all = s_flow.open ? 190 : 170, u = (float)(t - s_flow.from) / all;
    if (u >= 1 || !s_flow.from) return;
    const float e = 1 - (1 - u) * (1 - u) * (1 - u);
    const uint32_t a = (uint32_t)(e * 255);
    if (s_page == UI_ROOMS || s_page == UI_HUNT) {        /* (the whole picture: it only comes clear) */
        if (s_flow.open) for (int i = 0; i < UI_W * UI_H; i++) U[i] = (U[i] & 0xFFFFFFu) | a << 24;
        else for (int i = 0; i < UI_W * UI_H; i++) U[i] = mix(s_was[i], U[i], a) | 0xFF000000u;
        return;
    }
    if (s_flow.open) {                                    /* from a little lower, and clear */
        const int by = (int)((1 - e) * 26);
        for (int y = UI_H - 1; y >= 0; y--) {
            const uint32_t *f = U + (y - by) * UI_W; uint32_t *d = U + y * UI_W;
            const int in = y >= PY && y - by >= PY && y < PY + PH + by;
            for (int x = 0; x < UI_W; x++) { const uint32_t c = in ? f[x] : y < PY + by ? 0xA6000000u : d[x]; d[x] = (c & 0xFFFFFFu) | (c >> 24) * a / 255 << 24; }
        }
        return;
    }
    const int by = (int)((1 - e) * 46) * s_flow.way;
    for (int y = PY; y < PY + PH; y++) {
        static uint32_t row[UI_W];
        uint32_t *d = U + y * UI_W; const uint32_t *o = s_was + y * UI_W;
        const int moves = by && y > TOP - 12 && y < PY + PH - 14;
        if (moves) memcpy(row, d, sizeof row);
        for (int x = PX; x < PX + PW; x++) {
            const uint32_t n = moves && x > X0 - 12 && x < X1 + 12 && x - by > X0 - 12 && x - by < X1 + 12 ? row[x - by] : d[x];
            if (n != o[x]) d[x] = (mix(o[x], n, a) & 0xFFFFFFu) | 0xFF000000u; else d[x] = n;
        }
    }
}
static int s_ui_had_sf;                                  /* the last picture had the modern bars */
static int pause_bars(void) { SfHud sf; return sfhud_last(&sf) && sf_draw(&sf, 1); }

static int tick(void) {
    static uint32_t at;
    const uint32_t now = now_ms();
    const int fresh = s_ask_new;
    win_poll();
    if (fresh) {
        s_pre.sel = s_ask_sel, s_ask_sel = 0;
        s_page = s_ask_page, s_tab = s_ask_tab, s_ask_new = 0, s_aim = 1, s_note[0] = 0, s_old_server = 0;
        snprintf(s_who, sizeof s_who, "%s", s_ask_who);
        s_grab.on = s_edit.on = s_confirm = 0, s_edit.t[0] = 0;
        disc_ready();
    }
    if (s_page && ol_on()) s_ol_keep(now);               /* (opened from the ONLINE menu, that is there again when it closes) */
    if (!s_page) {
        const int won = win_tick();
        if (won >= 0) s_co.drawn = s_co.over = s_bg.drawn = s_bg.over = 0, s_fl.drawn = s_fl.over = -1;
        if (!won) return 0;
        if (won > 0) goto whole;
        const int sel = sl_tick();                         /* (the port's selection covers all the rest) */
        if (sel > 0) goto whole;
        if (sel < 0) return 0;
        const int again = ag_tick();                       /* (the menu after a fight online) */
        if (again > 0) goto whole;
        if (again < 0) return 0;
        const int page = ol_tick();                        /* (the ONLINE menu's pages) */
        if (page > 0) goto whole;
        if (page < 0) return 0;
        const int end = wn_tick();                         /* (over the fight's scenes) */
        if (end) s_ui_had_sf = 0;
        if (end > 0) goto whole;
        if (end < 0) return 0;
        const int stop = pause_tick(pause_bars);           /* (a fight's pause) */
        if (stop) s_ui_had_sf = 0, s_co.drawn = s_co.over = s_bg.drawn = s_bg.over = 0, s_fl.drawn = s_fl.over = -1;
        if (stop > 0) goto whole;
        if (stop < 0) return 0;
        SfHud sf;                                          /* (the modern bars; the training display over them) */
        if (!ui_up() && sfhud_get(&sf)) {
            const int tr = trainhud_on();
            if (!sf_draw(&sf, tr || !s_ui_had_sf)) return 0;
            s_ui_had_sf = 1;
            if (tr) train_tick(1);
            goto whole;
        }
        s_ui_had_sf = 0;
        if (ui_corner_on()) ol_place();                    /* (the main menu: what the next page needs is made ahead) */
        const int flags = flags_tick();
        const int trains = train_tick(0);                  /* (its display, or the pause menu) */
        if (trains > 0) goto whole;
        if (trains < 0) return 0;
        if (flags_on() ? !flags : ui_bag_on() || !ui_corner_on() ? !bag_tick() && !corner_tick() : !corner_tick()) return 0;
        goto whole;
    }
    s_co.drawn = s_co.over = s_bg.drawn = s_bg.over = 0, s_fl.drawn = s_fl.over = -1;
    IN_LOCK;
    const int busy = s_in.moved || s_in.hit || s_in.wheel || s_in.n || s_in.text[0] || s_in.down;
    IN_UNLOCK;
    if (!fresh && now - at < (busy || flow_on(now) || sc_moving(now) || (s_page == UI_SHOP && chest_busy()) ? 15u : s_page == UI_SHOP || s_page == UI_BAG || s_page == UI_HUNT || (s_page == UI_PROFILE && (s_tab == 1 || s_tab == 2)) ? 33u : 90u)) return 0;      /* (the shop and the profile: their fighters turn) */
    at = now;
    const uint64_t t0 = rt_now_us();
    const int focus0 = s_focus, tab0 = s_tab;
    const uint32_t note0 = s_note_at;
    events();
    const int pressed = s_press >= 0, moved_ = s_side || s_turn || (s_focus != focus0 && s_focus >= 0 && !fresh);
    hear();
    if (moved_ || pressed) flow_wake(now, 160);
    s_lit.later = 1;
    for (int pass = 0; pass < 2; pass++) {                /* (again when what was pressed moved the focus elsewhere) */
        const int tab = s_tab;
        s_news = s_lit.on = s_roll.up = s_roll.down = s_roll.also = 0;
        flow_see(now, fresh && !pass);
        if (s_page == UI_SHOP) shop();
        else if (s_page == UI_BAG) bag();
        else if (s_page == UI_MAIL) mailbox();
        else if (s_page == UI_ROOMS) rooms();
        else if (s_page == UI_HUNT) hunt();
        else if (s_page == UI_PROFILE) profile();
        else if (s_page == UI_UPDATE) update();
        else settings();
        s_press = -1, s_side = s_turn = s_wheel = 0;
        memcpy(s_hot, s_new, sizeof s_hot), s_hots = s_news;
        hots_told();
        if (s_edge.on == 1) { s_edge.on = 2, s_aim = 0; continue; }      /* (the page it turned to is drawn now) */
        if (s_edge.on) edge_in();
        if (!s_aim && tab == s_tab && hot_of(s_focus)) break;
        s_aim = 0, s_focus = (in_chests() || on_presets()) && hot_of(60) ? 60 : in_chests() && hot_of(59) ? 59 : in_chests() && hot_of(100) ? s_case < 0 && hot_of(100 + s_shelf_at) ? 100 + s_shelf_at : 100 : hot_of(10 + s_tab) ? 10 + s_tab : s_hots ? s_hot[0].id : -1;
        if (s_page == UI_ROOMS) s_focus = rm_first();
        else if (s_page == UI_HUNT) s_focus = hot_of(HI_NO) ? HI_NO : HI_GO;
        else if (s_focus != 60 && s_focus != 59 && !(in_chests() && s_focus >= 100)) for (int i = 0; i < s_hots; i++) if (s_hot[i].id >= 100) { s_focus = s_hot[i].id; break; }
    }
    flow_draw(now);
    if (ol_on()) ol_under(); else if (sc_on()) sc_show(now);
    {   /* (tests) IW_SEL_LOG=1: how long a page's picture takes */
        static int on = -1; static uint32_t n, all, most;
        if (on < 0) on = getenv("IW_SEL_LOG") != NULL;
        if (on) { const uint32_t d = (uint32_t)(rt_now_us() - t0); all += d, most = d > most ? d : most; if (++n == 60) rt_log("ui: page %d, %u us a picture, %u the longest", s_page, all / 60, most), n = all = most = 0; }
    }
    {                                                     /* what was done is heard */
        const int bad = s_note_at != note0 && s_note_bad;
        const int snd = s_back ? SFX_BACK : pressed ? bad ? SFX_NO : SFX_OK : moved_ || (s_tab != tab0 && !fresh) ? SFX_MOVE : 0;
        if (snd) sfx_play(snd);
    }
    if (s_back) {
        s_back = 0;
        if (s_confirm) s_confirm = 0, s_aim = 1;
        else if ((in_chests() && chest_back()) || pre_back() || (s_page == UI_ROOMS && rooms_back()) || (s_page == UI_HUNT && hunt_back())) ;
        else if (s_page == UI_PROFILE && s_tab == 1 && s_who[0] && !s_ask_who[0]) s_who[0] = 0, s_aim = 1;
        else if (s_page == UI_PROFILE && s_from_rooms) s_from_rooms = 0, ui_open(UI_ROOMS, 1, 1);
        else ui_close();
    }
whole:
    pthread_mutex_lock(&s_mx);
    s_show = U == s_buf[1];
    U = s_buf[!s_show];
    pthread_mutex_unlock(&s_mx);
    return 1;
}
/* ---- the notice over the training, while a rival is waited for: on any screen, over whatever else is drawn */
static uint32_t *s_bn_px, *s_bn_all; static int s_bn_on;
int ui_shown(void) { return shown() || s_bn_on; }
static int banner_tick(void) {
    static uint32_t at; static int counted;
    OmWait o; const uint32_t now = now_ms();
    OmInvite v; const int call = om_invite(&v), wait = !ui_up() && om_wait(&o);
    if (!wait && !call) { const int was = s_bn_on; if (was) { pthread_mutex_lock(&s_mx); s_bn_on = 0; pthread_mutex_unlock(&s_mx); } counted = 0; return was && shown(); }
    if (s_bn_on && now - at < (call && (v.since < 260 || v.hold > 0) ? 30u : 100u)) return 0;
    at = now;
    if (!s_bn_px) s_bn_px = malloc((size_t)SL_ALL * 4), s_bn_all = malloc((size_t)SL_ALL * 4);
    if (!s_bn_px || !s_bn_all) return 0;
    if (wait && o.rival && counted != o.count + 1) sfx_play(counted ? SFX_TICK : SFX_CLASH), counted = o.count + 1;
    pthread_mutex_lock(&s_mx);
    uint32_t *was = U; const int over = s_over;
    U = s_bn_px, s_over = 1, memset(U, 0, (size_t)SL_ALL * 4);
    const int sel = select_on(), y = sel ? 21 : 104;
    int page, at_;
    if (call) { const int menu = !ui_up() && (ui_corner_on() || ol_on()); rm_invite(&v, menu ? ol_on() ? 376 : 1030 : 640, menu ? ol_on() ? v.open ? 578 : 602 : 100 : ui_up() ? 14 : sel ? 21 : v.fight ? 104 : 16); }      /* (the main menu's right side; the ONLINE menu's empty corner, under its rows) */
    else if (o.rival) rm_arrival(&o, sel ? 84 : 104); else if (!trainhud_menu(&page, &at_)) rm_waiting(&o, y, now);      /* (not over the pause's rows) */
    U = was, s_over = over, s_bn_on = 1;
    pthread_mutex_unlock(&s_mx);
    return 1;
}
int ui_tick(void) { const int a = tick(), b = banner_tick(); return a || b; }
const uint32_t *ui_pixels(void) {
    pthread_mutex_lock(&s_mx);
    if (!s_bn_on) return s_buf[s_show];
    if (shown()) memcpy(s_bn_all, s_buf[s_show], (size_t)SL_ALL * 4); else memset(s_bn_all, 0, (size_t)SL_ALL * 4);
    for (int i = 0; i < UI_W * 670; i++) if (s_bn_px[i] >> 24) put(s_bn_all + i, s_bn_px[i], s_bn_px[i] >> 24);
    return s_bn_all;
}
void ui_pixels_done(void) {
    pthread_mutex_unlock(&s_mx);
}
