/* The presets (runtime/presets.h): their page in the profile, and what the selection's small menu tells of them (runtime/ui.c
   includes it). */
#include "presets.h"
int wardrobe_of(int chr, int own[SKINS], int *skin);      /* runtime/ux.c */
#define P_ULT RGB(255, 176, 60)
#define P_POW RGB(255, 112, 104)
#define P_GRN RGB(96, 224, 128)
static uint32_t pre_colour(int kind) { return kind == 1 ? P_ULT : kind == 2 ? P_POW : P_GRN; }
/* the game's own drawing of a capsule, this high; green or red */
static void pill(int green, int cx, int cy, int h) {
    static struct { int h; Img *m; } had[2][4];
    int i = 0;
    while (i < 4 && had[green][i].h && had[green][i].h != h) i++;
    if (i == 4) return;
    if (!had[green][i].h) {
        had[green][i].h = h;
        Img *all = art_load(ART_USA, 0, 3, 22), *c = all ? art_crop(all, 0, green ? 48 : 0, 44, 48) : NULL;
        had[green][i].m = c ? art_scale(c, h * 44 / 48, h, 0) : NULL;
        art_free(c), art_free(all);
    }
    const Img *m = had[green][i].m;
    if (m) for (int y = 0; y < m->h; y++) for (int x = 0; x < m->w; x++) { const uint32_t p = m->px[y * m->w + x]; if (p >> 24) dot(cx - m->w / 2 + x, cy - m->h / 2 + y, p, p >> 24); }
}
/* what does not count in a ranked match */
static void padlock(int cx, int cy, int h, uint32_t k) {
    const int w = h * 3 / 4, b = h * 11 / 20, y = cy + h / 2 - b;
    box(cx - w * 3 / 10, cy - h / 2, w * 6 / 10, h * 7 / 10, (float)w * .3f, 0, 0, 0, k, (float)h * .13f);
    box(cx - w / 2, y, w, b, (float)h * .12f, k, mix(k, C_INK, 70), 255, C_INK, 1);
    box(cx - 1, y + b * 3 / 10, h > 18 ? 3 : 2, b * 4 / 10, 1, C_INK, C_INK, 255, 0, 0);
}
static void ki_bars(int right, int cy, int n, int k) {
    for (int i = 0; i < n; i++) box(right - (n - i) * (k + 2), cy - k * 13 / 20, k, k * 13 / 10, 3, RGB(255, 232, 110), RGB(244, 140, 12), 255, C_INK, 1.3f);
}
/* a set in the small menu: the ultimate over the powers and the greens */
static void pre_strip(int x, int y, int w, const int set[PRE_SLOTS], int ranked) {
    box(x, y, w, 84, 6, C_CELL, RGB(12, 18, 28), 255, RGB(52, 68, 96), 1.2f);
    for (int i = 0; i < PRE_SLOTS; i++) {
        const Caps *c = caps_of(set[i]);
        const int half = (w - 16) / 2, cx = i ? x + 8 + (i - 1) % 2 * half : x + 8, cy = i ? y + 41 + (i - 1) / 2 * 25 : y + 16, wide = i ? half - 30 : w - 130;
        const int shut = ranked && caps_again(set[i]);
        if (shut) padlock(cx + 11, cy, 19, C_GOLD); else pill(i > 2, cx + 11, cy, i ? 22 : 26);
        text((float)cx + 27, (float)cy, c ? c->kind == 3 ? T("Transform!") : c->name : T("Nothing here"), i ? 12 : 15, !c || shut ? C_DIM : i ? C_WHITE : C_GOLD, LEFT, wide);
        if (!i && c) ki_bars(x + w - 10, cy, c->ki, 12);
    }
}

#include "select.h"
static struct { int n, chr, slot, top, known, sel; } s_pre;      /* sel: opened over the selection, for the one chosen there */
static volatile int s_ask_sel;
static int on_presets(void) { return s_page == UI_PROFILE && s_tab == 2; }
static int pre_back(void) {                              /* from the list to its slot */
    if (!on_presets() || s_focus < 100) return 0;
    s_focus = 60 + s_pre.slot;
    return 1;
}
static const char *pre_slot_name(int i) { return T(i == 0 ? "Ultimate" : i == 1 ? "Power 1" : i == 2 ? "Power 2" : i == 3 ? "Green capsule 1" : "Green capsule 2"); }
static const char *pre_name(const Caps *c) { return c->kind == 3 ? T("Transform!") : c->name; }
static void presets(void) {
    enum { AW = 300, BX = X0 + AW + 12, BW = 352, CX_ = BX + BW + 12, CW_ = X1 - CX_, SY = TOP + 50, SH = 62, SD = 68, LY = TOP + 50, LH = 42, LD = 47, ROWS = 7 };
    int set[PRE_SLOTS], own[SKINS], skin = 0;
    if (!s_pre.known) s_pre.known = 1, s_pre.chr = 0;
    /* the fighter */
    wardrobe_of(s_pre.chr, own, &skin);
    figure(s_pre.chr, skin, 0, X0, TOP, AW, 486);
    {
        const int y = TOP + 486 - ROW_H, r = s_pre.sel ? 0 : hot(70, X0, y, AW, ROW_H, W_VALUE), f = r & W_FOCUS;
        box(X0, y, AW, ROW_H, 7, f ? RGB(58, 84, 126) : C_VALUE, f ? RGB(44, 66, 104) : C_VALUE, 255, 0, 0);
        if (f) lit(X0, y, AW, ROW_H, 7);
        if (!s_pre.sel) arrow(X0 + 22, (float)y + 23, 9, 0, f ? C_GOLD : C_SOFT), arrow(X0 + AW - 22, (float)y + 23, 9, 1, f ? C_GOLD : C_SOFT);
        text(X0 + AW / 2, (float)y + 23, om_fighter(s_pre.chr), 18, C_WHITE, MID, AW - 80);
        const int by = r & W_LEFT ? -1 : r & W_RIGHT ? 1 : r & W_PRESS ? s_mx_x > 0 && s_mx_x < X0 + AW / 2 ? -1 : 1 : 0;
        if (by) s_pre.chr = (s_pre.chr + by + 42) % 42, s_pre.top = 0;
    }
    /* the three, and what is in this one */
    for (int i = 0; i < PRESETS; i++) if (button(50 + i, BX + i * (BW + 6) / 3, TOP, (BW + 6) / 3 - 6, 40, fmt(T("Preset %d"), i + 1), i == s_pre.n, 1) || s_focus == 50 + i) s_pre.n = i;
    if (s_focus >= 60 && s_focus < 60 + PRE_SLOTS && s_pre.slot != s_focus - 60) s_pre.slot = s_focus - 60, s_pre.top = 0;
    const int mine = preset_get(s_pre.n, s_pre.chr, set);
    const Caps *l[48];
    const int n = caps_list(s_pre.chr, s_pre.slot, l, 48), in_list = s_focus >= 100 && s_focus <= 100 + n;
    for (int i = 0; i < PRE_SLOTS; i++) {
        const Caps *c = caps_of(set[i]);
        const int y = SY + i * SD, r = hot(60 + i, BX, y, BW, SH, 0), f = r & W_FOCUS, on = i == s_pre.slot;
        const uint32_t k = i == 0 ? P_ULT : i < 3 ? P_POW : P_GRN;
        box(BX, y, BW, SH, 7, on ? RGB(58, 84, 126) : C_VALUE, on ? RGB(36, 54, 86) : C_CELL, 255, on && !f ? C_SKY : 0, on && !f ? 1.6f : 0), box(BX, y, 6, SH, 3, k, k, c ? 255 : 90, 0, 0);
        if (f) lit(BX, y, BW, SH, 7);
        box(BX + 14, y + 9, 44, 44, 9, C_CELL, RGB(12, 18, 28), 255, mix(C_CELL, k, c ? 130 : 60), 1.4f);
        if (c) pill(i > 2, BX + 36, y + 31, 34); else text(BX + 36, (float)y + 31, "+", 24, C_DIM, MID, 0);
        text(BX + 70, (float)y + 17, pre_slot_name(i), 12, k, LEFT, 180);
        const int lv = caps_level(c);
        text(BX + 70, (float)y + 42, c ? pre_name(c) : T("Nothing here"), 16, !c ? C_DIM : lv ? C_WHITE : C_SOFT, LEFT, BW - 84 - (c ? caps_again(c->first) ? 28 : c->ki * 13 : 0));
        if (c && caps_again(c->first)) padlock(BX + BW - 22, y + 42, 20, C_GOLD);
        if (c) text(BX + BW - 12, (float)y + 17, lv ? fmt(T("Lv %d"), lv) : T("Not yours yet"), 12, lv ? C_SOFT : C_RED, RIGHT, 110), ki_bars(BX + BW - 11, y + 42, c->ki, 11);
        if (r & W_PRESS) {                               /* to its list, on what is there */
            s_pre.slot = i, s_focus = 100;
            const Caps *t[48];
            const int m = caps_list(s_pre.chr, i, t, 48);
            for (int q = 0; q < m; q++) if (t[q]->first == set[i]) s_focus = 101 + q;
        }
    }
    if (button(71, BX, SY + 5 * SD + 2, BW, 40, T("Back to the fighter's own"), 0, mine)) preset_clear(s_pre.n, s_pre.chr), note(0, T("As the game has them.")), s_focus = 60 + s_pre.slot;
    /* what may go in the slot */
    const uint32_t k = s_pre.slot == 0 ? P_ULT : s_pre.slot < 3 ? P_POW : P_GRN;
    int some = 0;
    for (int i = 0; i < n; i++) some += caps_level(l[i]) > 0;
    box(CX_, TOP, CW_, 40, 7, C_CELL, RGB(12, 18, 28), 255, 0, 0), ball(CX_ + 22, TOP + 20, 10);
    text(CX_ + 42, TOP + 20, T(s_pre.slot == 0 ? "Ultimates" : s_pre.slot < 3 ? "Powers" : "Green capsules"), 18, C_GOLD, LEFT, 230), text(CX_ + CW_ - 14, TOP + 20, fmt(T("%d of %d"), some, n), 13, C_SOFT, RIGHT, 100);
    const int all = n + 1;                               /* (the first one: nothing) */
    if (in_list) { const int at = s_focus - 100; if (at < s_pre.top) s_pre.top = at; if (at >= s_pre.top + ROWS) s_pre.top = at - ROWS + 1; }
    else s_pre.top -= s_wheel;
    if (s_pre.top > all - ROWS) s_pre.top = all - ROWS;
    if (s_pre.top < 0) s_pre.top = 0;
    const int LW = all > ROWS ? CW_ - 16 : CW_;
    for (int i = 0; i < all; i++) if (i == s_pre.top - 1 || i == s_pre.top + ROWS) hot(100 + i, CX_ + 40, LY + (i - s_pre.top) * LD, 1, LH, 0);      /* (the next one that way) */
    for (int i = s_pre.top; i < all && i < s_pre.top + ROWS; i++) {
        const Caps *c = i ? l[i - 1] : NULL;
        const int y = LY + (i - s_pre.top) * LD, r = hot(100 + i, CX_, y, LW, LH, 0), f = r & W_FOCUS, lv = caps_level(c), is = c ? set[s_pre.slot] == c->first : !set[s_pre.slot];
        box(CX_, y, LW, LH, 6, f ? RGB(58, 84, 126) : C_VALUE, f ? RGB(36, 54, 86) : C_CELL, 255, 0, 0), box(CX_, y, 5, LH, 3, c ? k : C_DIM, c ? k : C_DIM, lv || !c ? 255 : 90, 0, 0);
        if (f) lit(CX_, y, LW, LH, 6);
        if (c) pill(s_pre.slot > 2, CX_ + 26, y + 21, 28);
        text(CX_ + 46, (float)y + 21, c ? pre_name(c) : T("Leave it empty"), 16, c && !lv ? C_DIM : c ? C_WHITE : C_SOFT, LEFT, LW - 60 - (is ? 28 : 0) - (c ? 52 + c->ki * 12 : 0));
        if (c && lv) text(CX_ + LW - 12, (float)y + 21, fmt(T("Lv %d"), lv), 13, C_GOLD, RIGHT, 50);
        if (c) ki_bars(CX_ + LW - 58, y + 21, c->ki, 10);
        const int shut = c && caps_again(c->first);
        if (shut) padlock(CX_ + LW - 66, y + 21, 18, lv ? C_GOLD : C_DIM);
        if (is) ball(CX_ + LW - 72 - (shut ? 20 : c ? c->ki * 12 : -46), (float)y + 21, 9);
        if (r & W_PRESS) {
            if (c && !lv) note(1, T("You do not have this capsule yet: look for it at Babidi's shop."));
            else {
                const Caps *left = preset_put(s_pre.n, s_pre.chr, s_pre.slot, c ? c->first : 0);
                note(0, left ? fmt(T("Saved. %s left: it does not go with the other."), pre_name(left)) : T("Saved.")), s_focus = 60 + s_pre.slot;
            }
        }
    }
    if (all > ROWS) { const int H = ROWS * LD - 5; box(CX_ + CW_ - 8, LY, 7, H, 3, C_CELL, C_CELL, 255, 0, 0), box(CX_ + CW_ - 8, LY + H * s_pre.top / all, 7, H * ROWS / all, 3, C_GOLD, RGB(236, 120, 20), 255, 0, 0); }
    /* what the one under the focus does */
    const Caps *c = in_list ? s_focus > 100 ? l[s_focus - 101] : NULL : caps_of(set[s_pre.slot]);
    const int y = LY + ROWS * LD + 4, lv = caps_level(c);
    box(CX_, y, CW_, TOP + 486 - y, 7, C_CELL, RGB(12, 18, 28), 255, RGB(74, 92, 122), 1.2f);
    if (!c) { text(CX_ + CW_ / 2, (float)y + 50, T(in_list ? "Nothing goes in this slot." : "Choose a slot, then its capsule."), 15, C_SOFT, MID, CW_ - 30); return; }
    text(CX_ + 16, (float)y + 22, pre_name(c), 18, k, LEFT, CW_ - 120), text(CX_ + CW_ - 14, (float)y + 22, lv ? fmt(T("Level %d"), lv) : "", 14, C_GOLD, RIGHT, 90);
    char say[160];
    if (c->kind == 3) snprintf(say, sizeof say, "%s", lv == c->levels ? fmt(T("Up to %s."), c->say) : T("The higher its level, the further he goes."));
    else if (c->kind) snprintf(say, sizeof say, "%s", c->ki ? c->ki == 1 ? T(c->first == 512 || c->first == 524 || c->first == 578 ? "1 bar of ki. Online, 2 and a half as Super Saiyan 4." : "Uses 1 bar of ki.") : fmt(T("Uses %d bars of ki."), c->ki) : T("Does not use ki."));
    else snprintf(say, sizeof say, "%s", T(c->say));
    text(CX_ + 16, (float)y + 52, say, 15, C_WHITE, LEFT, CW_ - 30);
    if (caps_again(c->first)) padlock(CX_ + 24, y + 79, 18, C_GOLD), text(CX_ + 40, (float)y + 80, T("Locked in ranked matches."), 14, C_GOLD, LEFT, CW_ - 54);
    else text(CX_ + 16, (float)y + 80, T(c->kind == 1 ? "Up and energy." : c->kind == 2 ? s_pre.slot == 1 ? "Forward and energy." : "Back and energy." : c->kind == 3 ? "It counts online too." : "Online only the transformations count."), 14, C_SOFT, LEFT, CW_ - 30);
}
