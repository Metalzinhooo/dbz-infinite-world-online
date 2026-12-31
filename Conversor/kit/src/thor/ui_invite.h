/* The card of a friend's invitation, and what comes of one (runtime/invite.h), over whatever is on the screen */
static void iv_pill(int i, int x, int y, int w, const char *key, const char *s, int mark, uint32_t a, uint32_t b, float fill) {      /* mark: 0 yes, 1 more, 2 no */
    box(x, y, w, 28, 8, a, b, 255, 0, 0);
    if (fill > 0) box(x + 2, y + 2, (int)((float)(w - 4) * (fill < 1 ? fill : 1)), 24, 6, C_GOLD, C_GOLD, 150, 0, 0);
    if (key) box(x + 5, y + 5, 26, 18, 5, C_WHITE, RGB(214, 222, 236), 255, C_INK, 1), s_plain = 1, text((float)x + 18, (float)y + 15, key, 12, C_INK, MID, 24), s_plain = 0;
    const float cx = (float)(key ? x + 32 + (w - 34) / 2 : x + w / 2), cy = (float)y + 14;
    if (s) text(cx, cy + 1, s, 14, C_WHITE, MID, w - 40);
    else if (mark == 0) line_to(cx - 6, cy, cx - 2, cy + 5, 1.6f, C_WHITE, 255), line_to(cx - 2, cy + 5, cx + 7, cy - 5, 1.6f, C_WHITE, 255);
    else if (mark == 1) for (int k = -1; k < 2; k++) line_to(cx + (float)k * 7, cy, cx + (float)k * 7, cy, 2, C_WHITE, 255);
    else line_to(cx - 5, cy - 5, cx + 5, cy + 5, 1.6f, C_WHITE, 255), line_to(cx - 5, cy + 5, cx + 5, cy - 5, 1.6f, C_WHITE, 255);
    om_invite_place(i, x, y, w, 28);
}
static void rm_invite(const OmInvite *o, int mid, int y) {
    const float in = o->since < 220 ? 1 - (float)o->since / 220 : 0;
    y += (int)(in * in * (y > 360 ? 60.f : -60.f));
    if (o->kind != 1) {                                   /* only words */
        const char *s = o->kind == 2 ? T("Going to the room...") : o->say;
        const int w = (int)text_w(s, 16) + 76, x = mid - w / 2;
        box(x, y, w, 40, 10, RGB(26, 38, 60), RGB(13, 19, 32), 238, RGB(240, 110, 24), 2.2f), ball(x + 24, (float)y + 20, 12), text((float)x + 46, (float)y + 21, s, 16, C_WHITE, LEFT, w - 58);
        return;
    }
    const int kind = input_kind(), glass = !plat_can(2) && plat_pad_kind() < 0, hold = o->fight && !glass;
    const char *yes = glass ? NULL : kind == IK_KEYS ? "F2" : "L3", *no = glass ? NULL : kind == IK_KEYS ? "F3" : "R3";
    const char *who = fmt(T("Invitation from %s"), o->who);
    const int tw = (int)text_w(who, 16) + 1, pw = glass ? 52 : 64, yw = hold ? 112 : pw;
    const int w = 16 + tw + 14 + yw + 6 + pw + 9, h = o->open ? 72 : 48, x = mid - w / 2;
    box(x, y, w, h, 11, RGB(26, 38, 60), RGB(13, 19, 32), 238, RGB(240, 110, 24), 2.2f);
    text((float)x + 16, (float)y + 23, who, 16, C_WHITE, LEFT, tw + 4);
    iv_pill(0, x + 16 + tw + 14, y + 8, yw, yes, hold ? T("Hold") : NULL, 0, RGB(26, 128, 62), RGB(14, 88, 42), o->hold);
    iv_pill(1, x + w - 9 - pw, y + 8, pw, no, NULL, o->open ? 2 : 1, o->open ? RGB(168, 44, 40) : RGB(58, 74, 100), o->open ? RGB(118, 24, 24) : RGB(40, 54, 76), 0);
    if (o->open) {
        const char *rank = o->rank < 0 ? "" : om_rank(o->rank, o->level);
        const int rw = *rank ? (int)text_w(rank, 13) + 1 : 0;
        text((float)(x + w) - 14, (float)y + 51, rank, 13, C_GOLD, RIGHT, rw + 4);
        text((float)x + 16, (float)y + 51, strcmp(o->lobby, "-") ? fmt("%s  %d/%d", o->lobby, o->n, o->size) : T("New private room"), 13, C_SOFT, LEFT, w - 42 - rw);
    }
    if (o->all) box(x + 12, y + h - 6, (w - 24) * o->left / o->all, 2, 1, C_GOLD, C_GOLD, 255, 0, 0);
}
