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
static struct { float x, y; int moved, down, hit, wheel, n; uint8_t key[16]; char text[32]; } s_in;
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
static void steer(int dx, int dy) {                      /* to the nearest that way */
    const Hot *f = hot_of(s_focus), *best = NULL;
    float least = 1e9f;
    if (!f) { s_aim = 1; return; }
    for (int i = 0; i < s_hots; i++) {
        const Hot *h = &s_hot[i];
        float ax = (float)(h->x + h->w / 2 - f->x - f->w / 2), ay = (float)(h->y + h->h / 2 - f->y - f->h / 2), on = ax * (float)dx + ay * (float)dy;
        if (h == f || on < 4) continue;
        float gap = dx ? fmaxf((float)h->y - (float)(f->y + f->h), (float)f->y - (float)(h->y + h->h)) : fmaxf((float)h->x - (float)(f->x + f->w), (float)f->x - (float)(h->x + h->w));
        float cost = on + (gap > 0 ? gap * 4 + 60 : 0) + fabsf(dx ? ay : ax) * .3f;
        if (dx && gap > 0) continue;
        if (cost < least) least = cost, best = h;
    }
    if (best) s_focus = best->id;
}

/* ---- what a screen is made of */
static void lit(int x, int y, int w, int h, float r) { box(x - 3, y - 3, w + 6, h + 6, r + 3, C_GOLD, C_GOLD, 0, C_GOLD, 2.6f); }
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
static void frame(int room) {
    for (int i = 0; i < UI_W * UI_H; i++) U[i] = 0xA6000000u;
    box(PX, PY, PW, PH, 18, RGB(255, 132, 48), C_FRAME, 255, RGB(150, 44, 4), 2);
    box(PX + 8, PY + 8, PW - 16, PH - 16, 13, C_PANEL, RGB(20, 30, 44), 255, RGB(96, 34, 6), 2);
    if (room && s_room)
        for (int y = 0; y < PH - 24; y++)
            for (int x = 0; x < PW - 24; x++) dot(PX + 12 + x, PY + 12 + y, s_room->px[y * s_room->h / (PH - 24) * s_room->w + x * s_room->w / (PW - 24)], 60);
}
static int s_confirm;                                    /* a question is up */
/* the tabs along the top; L1 and R1 turn them */
static int tabs(const char *const *name, int n, int at, int x, int w) {
    int each = w / n, was = at;
    box(x - 6, Y0 - 6, w + 6, 52, 8, C_CELL, C_CELL, 255, 0, 0);
    for (int i = 0; i < n; i++) if (button(10 + i, x + i * each, Y0, each - 6, 40, name[i], i == at, 1)) at = i;
    if (s_turn && !s_confirm) at = (at + s_turn + n) % n;
    if (at != was) s_aim = 1;
    return at;
}
static void foot(const char *hint) {
    if (s_note[0] && now_ms() - s_note_at < 3800) {
        box(X0, 630, 620, 36, 8, s_note_bad ? RGB(96, 26, 26) : RGB(22, 84, 44), s_note_bad ? RGB(76, 18, 20) : RGB(16, 66, 34), 255, s_note_bad ? C_RED : C_GREEN, 1.5f);
        text(X0 + 16, 648, s_note, 14, C_WHITE, LEFT, 590);
    } else text(X0 + 4, 648, hint, 13, C_DIM, LEFT, 620);
}

/* ------------------------------------------------------------------ the screens */
static volatile int s_page, s_ask_page, s_ask_tab, s_ask_new, s_wish;
static char s_who[12], s_ask_who[12];
static int s_tab, s_main;                                /* s_main: opened from the main menu, where the game can be asked for its own screens */
static struct { int on, in; } s_grab;                    /* a key or button asked for: on 1 a key, 2 a button; in: for what */
static struct { int on, max, raw; char t[40]; } s_edit;  /* on: 1 being written, 2 done; raw: as typed (a password) */

/* ---- settings */
typedef struct { int key; const char *name, *help; const char *v[6]; } Set;
enum { S_MENUS = -1, S_HUD = -2, S_PERF = -3 };                       /* (these two are kept by runtime/ux.c) */
static const Set k_video[] = {
    {CF_FULL, "Full screen", "The whole screen, or a window. F11 or Alt + Enter also change it.", {"Off", "On"}},
    {CF_SIZE, "Window size", "How big the window is when it is not full screen.", {"Automatic", "960 x 540", "1280 x 720", "1600 x 900", "1920 x 1080", "2560 x 1440"}},
    {CF_VSYNC, "Vertical sync", "On: no tearing. Off: the buttons answer a little sooner.", {"Off", "On"}},
    {CF_FPS, "Show frame rate", "Pictures per second, at the bottom of the screen.", {"Off", "On"}},
    {CF_WIDE, "Screen shape", "16:9 shows more of the stage. 4:3 is the PlayStation 2's, with black bars.", {"4:3", "16:9"}},
    {S_MENUS, "Menus in 16:9", "The game's own menus were made for 4:3.", {"Stretched", "Golden border", "Black bars"}},
    {S_HUD, "Health bars in 16:9", "Where health, ki and time are during a fight.", {"At the edges", "In the middle", "Stretched"}},
    {CF_BURST, "Aura Burst (L2)", "In versus and training, from the next fight on.", {"Classic", "New", "Off"}},
    {S_PERF, "Automatic performance", "Online: a lighter picture when the device cannot keep up.", {"Off", "On"}},
    {CF_SMOOTH, "Smooth motion", "Extra pictures between the game's 60. The buttons answer a little later.", {"Off", "120 FPS", "Screen rate"}}};
static const Set k_graphics[] = {
    {CF_RES, "Internal resolution", "How many pixels the 3D is drawn with. Less is lighter on the video card.", {"PlayStation 2", "70%", "80%", "90%", "100%", "Maximum"}},
    {CF_MIP, "Texture filter", "How distant textures are smoothed.", {"None", "Soft", "Sharp"}},
    {CF_SHARP, "Sharp letters and bars", "The 2D pictures enlarged without blur.", {"Off", "On"}},
    {CF_DEFLICK, "Television softening", "The slight blur the original used for old televisions.", {"Off", "On"}},
    {CF_GRADE, "Colours", "Vivid: more contrast and colour than on the PlayStation 2.", {"Original", "Vivid"}},
    {CF_BRIGHT, "Brightness", "How light the picture is.", {0}},
    {CF_CONTRAST, "Contrast", "The distance between light and dark.", {0}},
    {CF_COLOUR, "Saturation", "How strong the colours are.", {0}}};
static const Set k_audio[] = {
    {CF_MASTER, "Volume", "Everything.", {0}},
    {CF_MUSIC, "Music", "The music and the films.", {0}},
    {CF_FX, "Effects and voices", "The blows, the menus and the voices of the fights.", {0}},
    {CF_BACKMUTE, "Silent in the background", "No sound while another window is in front.", {"Off", "On"}}};
static const struct { const Set *set; int n; } k_sets[UT_N] = {[UT_VIDEO] = {k_video, 10}, [UT_GRAPHICS] = {k_graphics, 8}, [UT_AUDIO] = {k_audio, 4}};
static const char *s_help;
static void set_row(int i, const Set *s, int y) {
    const int k = s->key, v = k == S_MENUS ? ux_menus() : k == S_HUD ? ux_hud() : k == S_PERF ? ux_auto_perf() : g_cfg[k], max = k == S_PERF ? 1 : k < 0 ? 2 : config_max(k);
    const int live = plat_can(1) || (k != CF_FULL && k != CF_SIZE && k != CF_VSYNC && k != CF_BACKMUTE);
    int by;
    if (s_focus == 100 + i) s_help = s->help;
    if (!s->v[0]) by = slider(100 + i, X0, y, 700, 290, T(s->name), v, max, k == CF_BRIGHT || k == CF_CONTRAST || k == CF_COLOUR ? fmt("%+d", v - 10) : fmt("%d%%", v * 100 / max));
    else {
        by = value_row(100 + i, X0, y, 700, 290, T(s->name), T(s->v[v]), live);
        if (by) by = (v + by + max + 1) % (max + 1) - v;
    }
    if (!by) return;
    if (k == S_MENUS) ux_set_menus(v + by), ux_settings_save();
    else if (k == S_HUD) ux_set_hud(v + by), ux_settings_save();
    else if (k == S_PERF) ux_set_auto_perf((v + by) & 1), ux_settings_save();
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
        int k = plat_pad_kind();
        text((float)(x1 + 4), 396, fmt(T("Connected: %s"), k < 0 ? T("none") : T(name[k + 1])), 13, k < 0 ? C_DIM : C_GREEN, LEFT, w1);
        if (button(40, x1, 572, w1, 40, T("Default controls"), 0, 1)) config_binds_default(kind), note(0, T("Done."));
    }
    if (s_help) wrap((float)x1, 436, T(s_help), 14, C_SOFT, w1, 23, LEFT);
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
        img(corp, x + (w - 190) / 2, 140, 60);
        if (s_help) wrap((float)(x + w / 2), 360, T(s_help), 16, C_SOFT, w - 40, 26, MID);
        if (config_restart()) wrap((float)(x + w / 2), 520, T("Part of it waits for the next start."), 14, C_GOLD, w - 40, 22, MID);
    }
    if (n && button(40, x, 572, w, 40, T("Default values"), 0, 1)) {
        for (int i = 0; i < n; i++) if (set[i].key >= 0) config_defaults(set[i].key, set[i].key);
        note(0, T("Done."));
    }
    foot(T("L1 / R1: tabs      Arrows: choose and change      Triangle / Esc: close"));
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
    static const char *const k[KEYS_] = {"KSPACE", "KDEMON", "KDESERT", "KCYBER", "KDRUID", "KNATAL", "KCLASSIC", "KAURA", "KMAGIC", "KDRAGON"};
    for (int i = 0; i < KEYS_; i++) if (!strcmp(id, k[i])) return i;
    return -1;
}
static const char *const k_key_name[KEYS_] = {"Star Compass Key", "Hellfire Key", "Scarab Key", "Neon Access Key", "Living Root Key", "Polar Star Key", "Capsule Key", "Burning Ki Key", "Crystal Ki Key", "Shenlong Key"};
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
static void hear(void) {
    static const struct { const char *word, *say; } no[] = {
        {"COINS", "You don't have enough Zeni."}, {"KEY", "You need this chest's key."}, {"WAIT", "The free chest isn't ready yet."}, {"LIMIT", "That's all your chests for today. Come back tomorrow!"}, {"PRICE", "The price has changed. Look again."}, {"OWNED", "This is already yours."}, {"TAKENTODAY", "You already took today's gift. Come back tomorrow!"},
        {"NOTYET", "Not finished yet."}, {"CLAIMED", "You already took this one."}, {"NOTYOURS", "You don't have this one."}, {"GONE", "It is not there anymore."}, {"SPAM", "Slow down a little!"},
        {"REPORTED", "You already reported them today."}, {"REPORTS", "That's enough reports for today."}, {"CODEUSED", "You already used this code."}, {"CODEOVER", "This code has run out."}, {"CODEWAIT", "Too many wrong codes. Try again later."}, {"CODE", "That code doesn't exist or has expired."}};
    char l[64];
    while (ses_said_ui(l, sizeof l)) {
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
        else if (!strncmp(l, "OK REPORT", 9)) note(0, T("Thank you! The server's owner will look into it."));
        else if (!strncmp(l, "NO COMMAND", 10)) s_old_server = 1;
        else if (!strncmp(l, "NO ", 3)) {
            const char *say = "That didn't work.";
            for (unsigned i = 0; i < sizeof no / sizeof *no; i++) if (!strncmp(l + 3, no[i].word, strlen(no[i].word))) { say = no[i].say; break; }
            note(1, T(say));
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
static void rewards(void) {
    static const char *const kind[4] = {"FIGHTS", "WINS", "RANKED", "FIGHTERS"};
    static const char *const say[4] = {"Fight %d times online", "Win %d online fights", "Ranked fights: %d", "Fight with %d different fighters"};
    static const char *const why[][2] = {{"FIGHT", "Fight"}, {"WINCHEST", "Victory Chest"}, {"FIRSTWIN", "First win of the day"}, {"DAILY", "Daily gift"}, {"GOAL", "Goal"}, {"SEASON", "End of the season"}, {"BUY", "Purchase"}, {"CHEST", "Chest"}, {"REPEATED", "Repeated prize"}, {"PRIZE", "Chest prize"}, {"ADMIN", "Gift from the server"}, {"CODE", "Code"}, {"KEY", "Key"}};
    const SesBlock *b = want(SES_GOALS, 30000, "GOALS");
    if (!reachable(b)) return;
    const char *h = b->head;
    int day = ses_int(h, 1), gift = ses_int(h, 2), taken = ses_int(h, 3), days = ses_int(h, 4);
    if (days < 1 || days > 10) days = 7;
    box(X0, 118, X1 - X0, 148, 10, C_CELL, C_CELL, 220, 0, 0);
    text(X0 + 20, 142, T("Daily gift"), 18, C_GOLD, LEFT, 230);
    text(X0 + 20, 172, fmt(T("Day %d in a row"), day), 14, C_SOFT, LEFT, 230);
    static uint32_t drawn_at;                            /* (it has just come: the focus goes to it) */
    if (!taken && now_ms() - drawn_at > 500) s_aim = 1;
    drawn_at = now_ms();
    if (button(100, X0 + 20, 196, 226, 52, taken ? T("Come back tomorrow") : fmt(T("Take %d Zeni"), gift), !taken, !taken)) ses_ask("DAILY");
    const char *pay_day = "", *key_days = "", *key_line = NULL, *event_line = NULL;
    for (int i = 0; i < b->n; i++) if (b->line[i][0] == 'P') pay_day = b->line[i] + 2;
    for (int i = 0; i < b->n; i++) if (b->line[i][0] == 'J') key_days = key_line = b->line[i] + 2; else if (b->line[i][0] == 'V') event_line = b->line[i] + 2;
    int event = -1;
    if (event_line) { char id[12]; ses_field(event_line, 0, id, sizeof id), event = key_theme(id); }
    for (int i = 0; i < days; i++) {
        int w = (X1 - X0 - 290) / days, x = X0 + 270 + i * w, cx = x + (w - 8) / 2, at = (day - 1) % days, now = i == at, got = i < at || (now && taken);
        box(x, 134, w - 8, 116, 9, now ? RGB(176, 104, 8) : RGB(40, 56, 82), now ? RGB(112, 56, 0) : RGB(24, 34, 50), 255, now ? C_GOLD : RGB(62, 80, 110), 1.5f);
        text((float)cx, 152, fmt(T("Day %d"), i + 1), 13, C_WHITE, MID, w - 16);
        int brings = 0;
        for (const char *q = key_days; *q; q++) if (*q - '0' == i + 1 && (q == key_days || q[-1] == ',') && (!q[1] || q[1] == ',' || q[1] == '|')) brings = 1;
        if (brings || (event >= 0 && !got && i >= at)) {        /* (a key comes with it; in an event, the event's each day) */
            coin((float)(cx - 26), 190, 15);
            key_picture(event >= 0 && !got && i >= at ? event : (int)(now_ms() / 1500 % 5), cx - 12, 162, brings && event >= 0 && !got ? 34 : 50, 58, key_turn());
            if (brings && event >= 0 && !got && i >= at) key_picture((int)(now_ms() / 1500 % 5), cx + 18, 162, 34, 58, -key_turn());
        } else coin((float)cx, 190, 19);
        text((float)cx, 232, got ? T("Taken") : now ? fmt("%d", gift) : *pay_day ? fmt("%d", ses_int(pay_day, i)) : "", 14, got ? C_GREEN : now ? C_GOLD : C_SOFT, MID, w - 14);
    }
    for (int week = 0; week < 2; week++) {
        int x = X0 + week * 550, w = 538, n = 0;
        box(x, 278, w, 250, 10, C_CELL, C_CELL, 220, 0, 0);
        text((float)(x + 20), 300, T(week ? "This week" : "Today"), 18, C_GOLD, LEFT, 260);
        text((float)(x + w - 20), 300, fmt(T("%s left"), span(ses_int(h, week ? 6 : 5))), 13, C_DIM, RIGHT, 220);
        if (key_line && ses_int(key_line, week ? 2 : 1)) {
            key_picture((int)((now_ms() + (week ? 700 : 0)) / 1500 % 5), x + 16, 490, 34, 38, key_turn());
            if (!week && event >= 0) {
                char name[32];
                ses_field(event_line, 1, name, sizeof name);
                key_picture(event, x + 46, 490, 34, 38, key_turn());
                text((float)(x + 88), 510, fmt(T("All three: 2 keys!  %s: %s left"), T(name), span(ses_int(event_line, 2))), 13, C_GOLD, LEFT, 436);
            } else text((float)(x + 58), 510, T("All three bring a chest's key!"), 13, C_GOLD, LEFT, 460);
        }
        for (int i = 0; i < b->n; i++) {
            char id[8], k[12], d[4];
            const char *l = b->line[i] + 2;
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, d, sizeof d), ses_field(l, 2, k, sizeof k);
            if (b->line[i][0] != 'G' || (d[0] == 'W') != week || n > 2) continue;
            int goal = ses_int(l, 3), did = ses_int(l, 4), pay = ses_int(l, 5), got = ses_int(l, 6), y = 322 + n++ * 66, q = 0, full = goal > 0 && did >= goal;
            for (int j = 0; j < 4; j++) if (!strcmp(k, kind[j])) q = j;
            text((float)(x + 20), (float)(y + 14), fmt(T(say[q]), goal), 15, got ? C_DIM : C_WHITE, LEFT, 290);
            box(x + 20, y + 30, 350, 12, 6, C_INK, C_INK, 255, 0, 0);
            if (did && goal) box(x + 20, y + 30, 14 + 336 * did / goal, 12, 6, full ? C_GREEN : C_GOLD, full ? RGB(30, 150, 60) : RGB(242, 112, 10), 255, 0, 0);
            text((float)(x + 368), (float)(y + 14), fmt("%d/%d", did, goal), 13, C_SOFT, RIGHT, 60);
            if (button(110 + week * 4 + n, x + 384, y + 4, 136, 40, got ? T("Taken") : fmt("+%d", pay), full && !got, full && !got)) ses_ask("CLAIM %s", id);
        }
    }
    const int cx = X0 + 676, typing = s_edit.on == 1, at_code = hot(140, cx + 14, 570, 262, 40, 0);
    box(cx, 540, X1 - cx, 78, 10, C_CELL, C_CELL, 220, 0, 0);
    text((float)(cx + 16), 556, T("Redeem a code"), 14, C_GOLD, LEFT, 370);
    box(cx + 14, 570, 262, 40, 7, typing ? RGB(58, 84, 126) : C_VALUE, C_VALUE, 255, 0, 0);
    if (at_code & W_FOCUS || typing) lit(cx + 14, 570, 262, 40, 7);
    text((float)(cx + 26), 590, typing || s_edit.t[0] ? fmt("%s%s", s_edit.t, typing && now_ms() / 400 % 2 ? "_" : "") : T("Type it here"), 15, typing || s_edit.t[0] ? C_WHITE : C_DIM, LEFT, 240);
    if (at_code & W_PRESS && !typing) s_edit.on = 1, s_edit.max = 24, s_edit.t[0] = 0;
    if ((button(141, cx + 286, 570, X1 - cx - 300, 40, "OK", s_edit.t[0] != 0, s_edit.t[0] != 0) || s_edit.on == 2) && s_edit.t[0]) ses_ask("CODE %s", s_edit.t), s_edit.t[0] = 0, s_edit.on = 0;
    if (s_edit.on == 2) s_edit.on = 0;
    box(X0, 540, 664, 78, 10, C_CELL, C_CELL, 220, 0, 0);
    text(X0 + 20, 560, T("Latest"), 15, C_GOLD, LEFT, 200);
    int n = 0;
    for (int i = 0; i < b->n && n < 3; i++) {
        if (b->line[i][0] != 'E') continue;
        char w[16];
        int a = ses_int(b->line[i] + 2, 0), x = X0 + 20 + n++ * 214;
        ses_field(b->line[i] + 2, 1, w, sizeof w);
        const char *s = w;
        for (unsigned j = 0; j < sizeof why / sizeof *why; j++) if (!strcmp(w, why[j][0])) s = why[j][1];
        text((float)x, 584, fmt("%s%s", a > 0 ? "+" : "", money(a)), 15, a > 0 ? C_GREEN : C_RED, LEFT, 200);
        text((float)x, 605, T(s), 12, C_DIM, LEFT, 204);
    }
    if (!n) text(X0 + 20, 592, T("Every online fight gives you Zeni: more when you win, and more in ranked."), 14, C_SOFT, LEFT, 630);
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
    t[n++] = T("Rewards");
    t[n++] = T(chested ? "Chests" : "Inventory");             /* (the inventory has a page of its own: ui_bag.h) */
    for (int i = 0; !chested && i < cats; i++) {
        t[n] = cat[i];
        for (int j = 0; j < 5; j++) if (!strcmp(cat[i], named[j][0])) t[n] = T(named[j][1]);
        n++;
    }
    frame(1);
    if (chest_busy()) s_turn = 0;
    const int was = s_tab;
    int at = tabs(t, n, s_tab < n ? s_tab : 0, X0, X1 - X0 - 280);
    if (chest_busy()) at = was;
    if (cats) s_tab = at;                                 /* (before they are known the tab asked for waits) */
    purse(b->serial ? ses_int(b->head, 0) : 0);
    if (chest_busy()) chests(ch);
    else if (!reachable(b)) ;
    else if (s_tab == 0) rewards();
    else if (chested) chests(ch);
    else shelf(b, s_tab == 1 ? NULL : cat[s_tab - 2 < cats ? s_tab - 2 : 0]);
    foot(T("L1 / R1: tabs      Cross / click: choose      Triangle / Esc: close"));
    if (button(30, X1 - 170, 626, 170, 42, T("Close"), 0, 1)) ui_close();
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
static void emblem(int k, int cx, int cy, int size) {
    for (int y = 0; k >= 0 && k < 13 && y < size; y++)
        for (int x = 0; x < size; x++) {
            const unsigned char *c = k_emblem_pal[k] + 4 * k_emblem_px[k][y * 96 / size * 96 + x * 96 / size];
            dot(cx - size / 2 + x, cy - size / 2 + y, RGB(c[0], c[1], c[2]), c[3] >= 127 ? 255 : (uint32_t)c[3] * 2);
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
            for (int i = 0; i < FIGHTER_W; i++) { const uint32_t p = px[j * FIGHTER_W + i]; if (p >> 24) dot(px0 + i, py0 + j, p, p >> 24); }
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
static void person(int id, int y, const char *pid, const char *name, const char *mid, const char *right, uint32_t c, int k) {
    int r = hot(id, X0, y, X1 - X0, 56, 0);
    box(X0, y, X1 - X0, 56, 6, r & W_FOCUS ? RGB(44, 66, 104) : C_CELL, C_CELL, 255, 0, 0);
    if (r & W_FOCUS) lit(X0, y, X1 - X0, 56, 6);
    emblem(k, X0 + 120, y + 28, 50);
    text(X0 + 170, (float)y + 28, name, 18, C_WHITE, LEFT, 260);
    text(X0 + 440, (float)y + 28, mid, 15, C_SOFT, LEFT, 330);
    text(X1 - 24, (float)y + 28, right, 16, c, RIGHT, 260);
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
    for (int i = top; i < b->n && i < top + 8; i++) {
        char id[12], name[16];
        const char *l = b->line[i] + 2;
        int on = ses_int(l, 2), y = TOP + (i - top) * 61;
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, name, sizeof name);
        person(100 + i - top, y, id, name, "", T(on ? "Online now" : "Offline"), on ? C_GREEN : C_DIM, -1);
        ball(X0 + 120, (float)(y + 28), 14);
    }
}
static void profile(void) {
    static const char *const name[3] = {"Ranking", "Profile", "Friends"};
    static int found;
    const char *t[3];
    for (int i = 0; i < 3; i++) t[i] = T(name[i]);
    frame(0);
    int at = tabs(t, 3, s_tab, X0, 520);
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
        if (s_edit.t[0]) found = 1, s_tab = 2, s_aim = 1, s_want[SES_FOUND].cmd[0] = 0;
    }
    if (button(21, X0 + 956, Y0, X1 - X0 - 956, 40, T("Me"), s_tab == 1 && !s_who[0], 1)) s_who[0] = 0, s_tab = 1, found = 0;
    if (s_tab == 0) ranking();
    else if (s_tab == 1) card();
    else people(found);
    foot(T("L1 / R1: tabs      Cross / click: choose      Triangle / Esc: close"));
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
void ui_open(int page, int tab, int from_main) { s_ask_page = page, s_ask_tab = tab, s_ask_who[0] = 0, s_main = from_main, s_ask_new = 1; }
void ui_player(const char *id, int from_main) { snprintf(s_ask_who, sizeof s_ask_who, "%s", id); s_ask_page = UI_PROFILE, s_ask_tab = 1, s_main = from_main, s_ask_new = 1; }
void ui_close(void) { s_page = UI_NONE, s_grab.on = s_edit.on = s_confirm = 0; config_flush(); }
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
void ui_wheel(int by) { IN_LOCK; s_in.wheel += by; IN_UNLOCK; }
void ui_key(int k) { IN_LOCK; if (s_in.n < 16) s_in.key[s_in.n++] = (uint8_t)k; IN_UNLOCK; }
void ui_text(const char *t) { IN_LOCK; strncat(s_in.text, t, sizeof s_in.text - strlen(s_in.text) - 1); IN_UNLOCK; }
void ui_feed(uint32_t b) {
    static const struct { uint32_t b; int k; } map[] = {{0x1000, UK_UP}, {0x4000, UK_DOWN}, {0x8000, UK_LEFT}, {0x2000, UK_RIGHT}, {0x40, UK_OK}, {0x800, UK_OK}, {0x10, UK_BACK}, {0x20, UK_BACK}, {4, UK_PREV}, {8, UK_NEXT}};
    static uint32_t last, at;
    uint32_t hit = b & ~last, now = now_ms(), rep = 0;
    if (s_page && !s_grab.on && s_edit.on != 1) {
        if (hit & 0xF000u) at = now + 380;
        else if (b & 0xF000u && (int32_t)(now - at) >= 0) at = now + 70, rep = b & 0xF000u;
        for (unsigned i = 0; i < sizeof map / sizeof *map; i++) if ((hit | rep) & map[i].b) ui_key(map[i].k);
    }
    if (hit & 0xFFFFu) win_skip();
    last = b;
}
uint32_t ui_pad(uint32_t b) {                            /* (what closed the screen is not the game's) */
    static uint32_t eat, start;
    static int was, resume;
    uint32_t now = now_ms();
    int up = ui_up();
    if (up != was) {                                      /* (a fight waits at its own pause; online nothing does) */
        if (up) resume = panel_fight() == 1 && !netplay_active();
        if (resume) start = now + 130;
        was = up;
    }
    uint32_t pause = resume && (int32_t)(start - now) > 0 ? 0x800u : 0;
    if (up) { eat = b; return pause; }
    if (ui_win_up()) { eat = b; return 0; }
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
    char t[32];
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
            if (s_edit.on == 1 && s_press != 20 && s_press != 140) s_edit.on = 0;
        }
    }
    if (s_edit.on == 1) {
        size_t l = strlen(s_edit.t);
        for (const char *p = t; *p && l < (size_t)s_edit.max; p++) {
            char c = *p >= 'a' && *p <= 'z' && !s_edit.raw ? (char)(*p - 32) : *p;
            if ((s_edit.raw && c > 32 && c < 127) || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(" ._!-", c)) s_edit.t[l++] = c, s_edit.t[l] = 0;
        }
    }
    for (int i = 0; i < n; i++) {
        const Hot *f = hot_of(s_focus);
        const int k = key[i];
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
        else if (k == UK_BACK) s_back = 1;
        else if (k == UK_PREV || k == UK_NEXT) s_turn = k == UK_PREV ? -1 : 1;
        else if ((k == UK_LEFT || k == UK_RIGHT) && f && f->how & W_VALUE) s_side = k == UK_LEFT ? -1 : 1;
        else if (k >= UK_UP && k <= UK_RIGHT) steer(k == UK_LEFT ? -1 : k == UK_RIGHT, k == UK_UP ? -1 : k == UK_DOWN);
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
int ui_shown(void) { return ui_up() || ui_win_up() || ui_corner_on() || ui_bag_on() || flags_on() || trainhud_on(); }
int ui_corner_mouse(float x, float y, int hit) {
    x *= UI_W, y *= UI_H;
    if (ui_win_up()) { if (hit) win_skip(); return 1; }
    if (flags_mouse(x, y, hit) || bag_mouse(x, y, hit)) return 1;
#ifndef __ANDROID__
    if (g_cfg[CF_MOUSE] && ui_corner_on() && np_latest()[0] && x >= NV_X && x < NV_X + NV_W && y >= NV_Y && y < NV_Y + NV_H) {
        s_co.over = 0;
        if (hit) ui_open(UI_UPDATE, 0, 1);
        return 1;
    }
#endif
    s_co.over = g_cfg[CF_MOUSE] && ui_corner_on() && x >= CO_X - 8 && x < CO_X + CO_S + 8 && y >= CO_Y - 8 && y < CO_Y + CO_S + 8;
    if (!s_co.over || !hit) return s_co.over;
    s_co.go = 1;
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

static const uint16_t k_train_btn[] = {
    0x0001, 0x0004, 0x0200, 0x0080, 0x0010, 0x0040, 0x0020, 0x0400, 0x0008, 0x0002, 0x0100, 0x0800
};
static int train_btn_span(uint16_t bit) {
    if (bit == 0x0001 || bit == 0x0002 || bit == 0x0004 || bit == 0x0008) return 36;
    if (bit == 0x0800) return 46;
    if (bit == 0x0100) return 54;
    return 28;
}
static int train_row_width(const ThRow *r) {
    int w = 46, drawn = 0;
    if (r->buttons & 0xf000) w += 28, drawn++;
    if (r->stick & 15) w += 28, drawn++;
    if (r->stick >> 4) w += 28, drawn++;
    for (int i = 0; i < (int)(sizeof k_train_btn / sizeof k_train_btn[0]); i++)
        if (r->buttons & k_train_btn[i]) w += train_btn_span(k_train_btn[i]), drawn++;
    if (!drawn) w += 18;
    return w;
}
static void train_poly(const float (*p)[2], int n, float x, float y, float k, uint32_t c) {
    poly(p, n, x, y, k + 2.4f, C_INK);
    poly(p, n, x, y, k, c);
}
static void train_stick(float x, float y, uint8_t d, int click);
static void train_cap(float x, float y) {
    disc(x, y, 13.0f, C_INK, C_INK, C_INK, 0);
    disc(x, y, 10.2f, RGB(58, 62, 72), RGB(22, 24, 30), RGB(150, 154, 162), 1.4f);
}
static void train_shoulder(float x, float y, int tall, const char *lab) {
    int w = tall ? 28 : 32, h = tall ? 20 : 16;
    box((int)(x - w / 2) - 2, (int)(y - h / 2) - 2, w + 4, h + 4, tall ? 5.0f : 4.0f, C_INK, C_INK, 255, C_INK, 0);
    box((int)(x - w / 2), (int)(y - h / 2), w, h, tall ? 4.0f : 3.0f, RGB(86, 90, 98), RGB(34, 36, 44), 255, RGB(168, 172, 180), 1.2f);
    text(x, y, lab, 12, C_WHITE, MID, 0);
}
static void train_symbol(float x, float y, uint16_t bit) {
    static const float tri[3][2] = {{0, -.78f}, {.90f, .78f}, {-.90f, .78f}};
    static const float hole[3][2] = {{0, -.34f}, {.40f, .34f}, {-.40f, .34f}};
    static const float cross[12][2] = {{-.82f, -.5f}, {-.5f, -.82f}, {0, -.28f}, {.5f, -.82f}, {.82f, -.5f}, {.28f, 0}, {.82f, .5f}, {.5f, .82f}, {0, .28f}, {-.5f, .82f}, {-.82f, .5f}, {-.28f, 0}};
    const uint32_t dark = RGB(28, 30, 38);
    if (bit == 0x0080 || bit == 0x0010 || bit == 0x0040 || bit == 0x0020) {
        train_cap(x, y);
        if (bit == 0x0080) {
            box((int)x - 6, (int)y - 6, 12, 12, 1, C_INK, C_INK, 255, C_INK, 0);
            box((int)x - 5, (int)y - 5, 10, 10, 1, dark, dark, 0, RGB(242, 120, 214), 2.2f);
        } else if (bit == 0x0010) {
            train_poly(tri, 3, x, y, 6.6f, RGB(64, 214, 150));
            poly(hole, 3, x, y, 6.4f, dark);
        } else if (bit == 0x0040) {
            train_poly(cross, 12, x, y, 6.8f, RGB(110, 156, 255));
        } else {
            disc(x, y, 6.6f, C_INK, C_INK, C_INK, 0);
            disc(x, y, 5.2f, dark, dark, RGB(255, 88, 88), 2.3f);
        }
    } else if (bit == 0x0004) {
        train_shoulder(x, y, 0, "L1");
    } else if (bit == 0x0008) {
        train_shoulder(x, y, 0, "R1");
    } else if (bit == 0x0001) {
        train_shoulder(x, y, 1, "L2");
    } else if (bit == 0x0002) {
        train_shoulder(x, y, 1, "R2");
    } else if (bit == 0x0200 || bit == 0x0400) {
        train_stick(x, y, 0, 1);
    } else if (bit == 0x0100 || bit == 0x0800) {
        int start = bit == 0x0800, w = start ? 40 : 48, h = 16;
        box((int)(x - w / 2) - 2, (int)(y - h / 2) - 2, w + 4, h + 4, 8, C_INK, C_INK, 255, C_INK, 0);
        box((int)(x - w / 2), (int)(y - h / 2), w, h, 7, RGB(78, 82, 90), RGB(32, 34, 42), 255, RGB(156, 160, 168), 1.2f);
        text(x, y, start ? "START" : "SELECT", 10, C_WHITE, MID, 0);
    }
}
static void train_stick(float x, float y, uint8_t d, int click) {
    float kx = x, ky = y - 1;
    if (d & 8) kx -= 2.6f;
    if (d & 2) kx += 2.6f;
    if (d & 1) ky -= 2.6f;
    if (d & 4) ky += 2.6f;
    disc(x, y, 13.0f, C_INK, C_INK, C_INK, 0);
    disc(x, y, 10.2f, RGB(52, 56, 64), RGB(20, 22, 28), RGB(140, 144, 152), 1.3f);
    disc(kx, ky, click ? 4.4f : 5.6f, RGB(74, 78, 86), RGB(32, 34, 42), RGB(168, 172, 180), 1.2f);
    disc(kx - 1.2f, ky - 1.4f, 1.5f, RGB(188, 192, 200), RGB(188, 192, 200), RGB(188, 192, 200), 0);
}
static void train_dpad(float x, float y, uint8_t d) {
    const uint32_t idle = RGB(58, 62, 72), lit = RGB(236, 238, 242);
    box((int)x - 6, (int)y - 13, 12, 26, 2, C_INK, C_INK, 255, C_INK, 0);
    box((int)x - 13, (int)y - 6, 26, 12, 2, C_INK, C_INK, 255, C_INK, 0);
    box((int)x - 4, (int)y - 11, 8, 22, 1, idle, idle, 255, idle, 0);
    box((int)x - 11, (int)y - 4, 22, 8, 1, idle, idle, 255, idle, 0);
    if (d & 1) box((int)x - 3, (int)y - 10, 6, 8, 1, lit, lit, 255, lit, 0);
    if (d & 4) box((int)x - 3, (int)y + 2, 6, 8, 1, lit, lit, 255, lit, 0);
    if (d & 8) box((int)x - 10, (int)y - 3, 8, 6, 1, lit, lit, 255, lit, 0);
    if (d & 2) box((int)x + 2, (int)y - 3, 8, 6, 1, lit, lit, 255, lit, 0);
    box((int)x - 2, (int)y - 2, 4, 4, 1, RGB(36, 38, 46), RGB(36, 38, 46), 255, RGB(36, 38, 46), 0);
}
static void train_history(const ThView *v, int side, int y) {
    if (!v->rows[side]) return;
    for (int i = v->rows[side] - 1; i >= 0; i--) {
        const ThRow *r = &v->row[side][i];
        char n[8];
        int col = side ? UI_W - 16 - train_row_width(r) : 16;
        int drawn = 0;
        uint32_t ink = i == 0 ? C_WHITE : RGB(210, 214, 220);
        snprintf(n, sizeof n, "%u", r->frames);
        text((float)(col + 26), (float)y, n, 15, ink, RIGHT, 0);
        col += 46;
        if (r->buttons & 0xf000) train_dpad((float)col, (float)y, (uint8_t)(((r->buttons & 0x1000) ? 1 : 0) | ((r->buttons & 0x2000) ? 2 : 0) | ((r->buttons & 0x4000) ? 4 : 0) | ((r->buttons & 0x8000) ? 8 : 0))), col += 28, drawn = 1;
        if (r->stick & 15) train_stick((float)col, (float)y, r->stick & 15, 0), col += 28, drawn = 1;
        if (r->stick >> 4) train_stick((float)col, (float)y, (uint8_t)(r->stick >> 4), 0), col += 28, drawn = 1;
        for (int b = 0; b < (int)(sizeof k_train_btn / sizeof k_train_btn[0]); b++) {
            if (!(r->buttons & k_train_btn[b])) continue;
            train_symbol((float)col, (float)y, k_train_btn[b]);
            col += train_btn_span(k_train_btn[b]);
            drawn = 1;
        }
        if (!drawn) box(col - 2, y - 2, 14, 4, 1, ink, ink, 255, C_INK, 1);
        y -= 34;
    }
}
static void train_cell(int x, int y, int w, int h, uint32_t c) {
    for (int j = 0; j < h; j++) {
        if (y + j < 0 || y + j >= UI_H) continue;
        uint32_t *row = U + (y + j) * UI_W;
        for (int i = 0; i < w; i++) {
            if (x + i < 0 || x + i >= UI_W) continue;
            row[x + i] = c;
        }
    }
}
static uint32_t train_pip_color(uint8_t k) {
    if (k == TH_START) return RGB(36, 210, 78);
    if (k == TH_ACTIVE) return RGB(232, 36, 48);
    if (k == TH_SHOT) return RGB(242, 132, 28);
    if (k == TH_RECOVER) return RGB(42, 108, 232);
    if (k == TH_STUN) return RGB(242, 208, 36);
    if (k == TH_INVULN) return RGB(236, 240, 246);
    return RGB(28, 32, 40);
}
static void train_stats(float x, float y, int side, const ThView *v, int bar_w) {
    const int size = 13;
    char num[16];
    float cx = x;
    text(cx, y, "Startup", size, C_WHITE, LEFT, 0);
    cx += text_w("Startup", size) + 8;
    if (v->startup[side]) snprintf(num, sizeof num, "%dF", v->startup[side]);
    else snprintf(num, sizeof num, "--");
    text(cx, y, num, size, C_WHITE, LEFT, 0);
    cx += text_w(num, size) + 12;
    text(cx, y, "/", size, RGB(170, 176, 186), LEFT, 0);
    cx += text_w("/", size) + 12;
    text(cx, y, "Total", size, C_WHITE, LEFT, 0);
    cx += text_w("Total", size) + 8;
    if (v->total[side]) snprintf(num, sizeof num, "%dF", v->total[side]);
    else snprintf(num, sizeof num, "--");
    text(cx, y, num, size, C_WHITE, LEFT, 0);
    cx += text_w(num, size) + 12;
    text(cx, y, "/", size, RGB(170, 176, 186), LEFT, 0);
    cx += text_w("/", size) + 12;
    text(cx, y, "Advantage", size, C_WHITE, LEFT, 0);
    cx += text_w("Advantage", size) + 8;
    int adv = side ? -v->advantage : v->advantage;
    if (v->have_adv) snprintf(num, sizeof num, "%+d", adv);
    else snprintf(num, sizeof num, "--");
    uint32_t ink = !v->have_adv ? C_WHITE : adv > 0 ? RGB(80, 170, 255) : adv < 0 ? RGB(255, 80, 72) : C_WHITE;
    text(cx, y, num, size, ink, LEFT, 0);
    text(x + (float)bar_w, y, side ? "Player 2" : "Player 1", size, C_WHITE, RIGHT, 0);
}
static void train_bar(int x0, int y, int pw, int gap, int ph, const uint8_t *pip) {
    int bar_w = TH_PIPS * (pw + gap) - gap;
    train_cell(x0 - 2, y - 2, bar_w + 4, ph + 4, RGB(6, 8, 12));
    for (int i = 0; i < TH_PIPS; i++)
        train_cell(x0 + i * (pw + gap), y, pw, ph, train_pip_color(pip[i]));
}
static void train_draw(void) {
    ThView v;
    trainhud_view(&v);
    memset(U, 0, UI_W * UI_H * 4);
    if (!v.on) return;
    train_history(&v, 0, 576);
    train_history(&v, 1, 576);
    const int x0 = 40, pw = 14, gap = 1, ph = 13;
    const int bar_w = TH_PIPS * (pw + gap) - gap;
    const int y1 = 648, y2 = 666;
    train_stats((float)x0, 626, 0, &v, bar_w);
    train_bar(x0, y1, pw, gap, ph, v.pip[0]);
    train_bar(x0, y2, pw, gap, ph, v.pip[1]);
    train_stats((float)x0, 700, 1, &v, bar_w);
    if (v.recording) text(640, 36, "RECORDING", 16, C_GOLD, MID, 0);
    else if (v.playing) text(640, 36, "PLAYING", 16, C_GOLD, MID, 0);
}
static int train_tick(void) {
    static int was;
    const int on = trainhud_on() && !ui_up();
    if (!on) { was = 0; return 0; }
    train_draw();
    was = 1;
    return 1;
}

int ui_tick(void) {
    static uint32_t at;
    const uint32_t now = now_ms();
    const int fresh = s_ask_new;
    win_poll();
    if (fresh) {
        char p[600];
        const char *d = getenv("IW_DATA");
        s_page = s_ask_page, s_tab = s_ask_tab, s_ask_new = 0, s_aim = 1, s_note[0] = 0, s_old_server = 0;
        snprintf(s_who, sizeof s_who, "%s", s_ask_who);
        s_grab.on = s_edit.on = s_confirm = 0, s_edit.t[0] = 0;
        snprintf(p, sizeof p, "%s/disc.iso", d && *d ? d : "data");
        panel_open_disc(p);
    }
    if (!s_page) {
        const int won = win_tick();
        if (won >= 0) s_co.drawn = s_co.over = s_bg.drawn = s_bg.over = 0, s_fl.drawn = s_fl.over = -1;
        if (!won) return 0;
        if (won > 0) goto whole;
        const int flags = flags_tick();
        if (trainhud_on() && !ui_up()) { train_tick(); goto whole; }
        if (flags_on() ? !flags : ui_bag_on() || !ui_corner_on() ? !bag_tick() && !corner_tick() : !corner_tick()) return 0;
        goto whole;
    }
    s_co.drawn = s_co.over = s_bg.drawn = s_bg.over = 0, s_fl.drawn = s_fl.over = -1;
    IN_LOCK;
    const int busy = s_in.moved || s_in.hit || s_in.wheel || s_in.n || s_in.text[0] || s_in.down;
    IN_UNLOCK;
    if (!fresh && now - at < (busy || (s_page == UI_SHOP && chest_busy()) ? 16u : s_page == UI_SHOP || s_page == UI_BAG ? 50u : s_page == UI_PROFILE && s_tab == 1 ? 33u : 90u)) return 0;      /* (the shop and the profile: their fighters turn) */
    at = now;
    events();
    hear();
    for (int pass = 0; pass < 2; pass++) {                /* (again when what was pressed moved the focus elsewhere) */
        const int tab = s_tab;
        s_news = 0;
        if (s_page == UI_SHOP) shop();
        else if (s_page == UI_BAG) bag();
        else if (s_page == UI_MAIL) mailbox();
        else if (s_page == UI_PROFILE) profile();
        else if (s_page == UI_UPDATE) update();
        else settings();
        s_press = -1, s_side = s_turn = s_wheel = 0;
        memcpy(s_hot, s_new, sizeof s_hot), s_hots = s_news;
        if (!s_aim && tab == s_tab && hot_of(s_focus)) break;
        s_aim = 0, s_focus = in_chests() && hot_of(60) ? 60 : in_chests() && hot_of(59) ? 59 : in_chests() && hot_of(100) ? 100 : hot_of(10 + s_tab) ? 10 + s_tab : s_hots ? s_hot[0].id : -1;
        if (s_focus != 60 && s_focus != 59) for (int i = 0; i < s_hots; i++) if (s_hot[i].id >= 100) { s_focus = s_hot[i].id; break; }
    }
    if (s_back) {
        s_back = 0;
        if (s_confirm) s_confirm = 0, s_aim = 1;
        else if (in_chests() && chest_back()) ;
        else if (s_page == UI_PROFILE && s_tab == 1 && s_who[0] && !s_ask_who[0]) s_who[0] = 0, s_aim = 1;
        else ui_close();
    }
whole:
    pthread_mutex_lock(&s_mx);
    s_show = U == s_buf[1];
    U = s_buf[!s_show];
    pthread_mutex_unlock(&s_mx);
    return 1;
}
const uint32_t *ui_pixels(void) {
    pthread_mutex_lock(&s_mx);
    return s_buf[s_show];
}
void ui_pixels_done(void) {
    pthread_mutex_unlock(&s_mx);
}
