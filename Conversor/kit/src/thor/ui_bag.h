/* The inventory: all that is this account's, each thing on its own (a fighter's clothes, an aura, a colour of ki, the chests'
   keys), the rarest first, and the one chosen seen from near. And its button in the ONLINE menu's corner.
   (only ui.c includes it, after the shop) */
void np_suits_read(const char *l, uint8_t *suit);          /* runtime/netplay.c */
enum { BAG_MOST = 1600, BAG_PAGE = 8 };
typedef struct { Prize p; short many, line; } Thing;        /* line: the shop's, of the item it is of; -1: a key */
static Thing s_bag[BAG_MOST];
static int s_things, s_bag_page, s_bag_at;

static int rarity_of(char kind, int num) {
    for (int i = 0; i < s_chests; i++) for (int k = 0; k < s_chest[i].n; k++) if (s_chest[i].p[k].kind == kind && s_chest[i].p[k].num == num) return s_chest[i].p[k].rarity;
    return kind == 'Y' ? 1 : 0;
}
static void bag_add(char kind, int num, int chr, int many, int line, int rarity) {
    if (s_things < BAG_MOST) s_bag[s_things++] = (Thing){{(uint8_t)rarity, 1, (uint16_t)num, (uint8_t)chr, kind}, (short)many, (short)line};
}
static int bag_worn(const SesBlock *b, const Thing *q) {     /* the server's word: each fighter has his clothes */
    if (q->line < 0) return 0;
    if (q->p.kind != 'S') return ses_int(b->line[q->line] + 2, 4);
    static uint8_t suit[48];
    static uint32_t read;
    if (read != b->serial) {
        read = b->serial, memset(suit, 0, sizeof suit);
        for (int i = 0; i < b->n; i++) if (b->line[i][0] == 'W') np_suits_read(b->line[i] + 2, suit);
    }
    return q->p.chr < DEMONS && suit[q->p.chr] == q->p.num;
}
static int bag_order(const void *a, const void *b) {
    const Thing *x = a, *y = b;
    if ((x->p.kind == 'Y') != (y->p.kind == 'Y')) return x->p.kind == 'Y' ? -1 : 1;
    if (x->p.rarity != y->p.rarity) return y->p.rarity - x->p.rarity;
    if (x->p.kind != y->p.kind) return x->p.kind == 'S' ? -1 : y->p.kind == 'S' ? 1 : x->p.kind - y->p.kind;
    return x->p.num != y->p.num ? x->p.num - y->p.num : x->p.chr - y->p.chr;
}
/* kind 0: everything */
static void bag_fill(const SesBlock *b, char kind) {
    s_things = 0;
    for (int i = 0; i < b->n; i++) {
        char id[16], icon[8];
        if (b->line[i][0] == 'Y' && (!kind || kind == 'Y')) {
            ses_field(b->line[i] + 2, 0, id, sizeof id);
            const int k = key_theme(id);
            if (k >= 0) bag_add('Y', k, 255, ses_int(b->line[i] + 2, 1), -1, k == 5 || k == 9 ? 3 : 2);
        }
        if (b->line[i][0] != 'I' || !on_shelf(b->line[i], NULL)) continue;
        ses_field(b->line[i] + 2, 5, icon, sizeof icon);
        if (!icon[0] || (kind && icon[0] != kind)) continue;
        const int num = atoi(icon + 1), rarity = rarity_of(icon[0], num);
        const uint64_t part = part_of(b->line[i]);
        if (icon[0] != 'S') bag_add(icon[0], num, 255, 1, i, rarity);
        else for (int c = 0; c < DEMONS; c++) if (part ? part >> c & 1 : skin_fits(num, c)) bag_add('S', num, c, 1, i, rarity);
    }
    qsort(s_bag, (size_t)s_things, sizeof *s_bag, bag_order);
}
/* what is worn now, over the rest: an aura and a colour of ki (the clothes are chosen with the fighter).
   Pressed: to that thing, where it is taken off; an empty place: to the ones that fit in it */
static int s_bag_want = -1;
static void bag_equipped(const SesBlock *b) {
    static const char *const what[2] = {"Aura", "Ki magic"};
    static const char kind[2] = {'A', 'M'};
    for (int k = 0; k < 2; k++) {
        const int x = X0 + k * 288, y = TOP + 24, w = 278, h = 118;
        int num = -1;
        for (int i = 0; i < b->n && num < 0; i++) {
            char icon[8];
            if (b->line[i][0] != 'I' || !ses_int(b->line[i] + 2, 4)) continue;
            ses_field(b->line[i] + 2, 5, icon, sizeof icon);
            if (icon[0] == kind[k]) num = atoi(icon + 1);
        }
        const int rare = num < 0 ? 0 : rarity_of(kind[k], num) & 3, r = hot(90 + k, x, y, w, h, 0);
        const uint32_t c = num < 0 ? RGB(70, 86, 118) : k_rare_c[rare];
        box(x, y, w, h, 12, num < 0 ? RGB(24, 30, 46) : mix(RGB(34, 40, 60), k_rare_low[rare], 90), num < 0 ? RGB(16, 20, 32) : k_rare_low[rare], num < 0 ? 200 : 255, r & W_FOCUS ? C_WHITE : c, 2);
        if (num >= 0) {
            const Prize p = {(uint8_t)rare, 1, (uint16_t)num, 255, kind[k]};
            prize_picture(&p, x + 8, y + 8, 100, h - 16, mix(RGB(34, 40, 60), k_rare_low[rare], 110));
            own_mark(x + w - 18, y + 18);
        } else box(x + 12, y + 12, 92, h - 24, 10, RGB(12, 16, 26), RGB(12, 16, 26), 160, RGB(58, 72, 100), 1.5f), text((float)(x + 58), (float)(y + h / 2), "+", 40, RGB(96, 116, 154), MID, 0);
        text((float)(x + 120), (float)(y + 38), T(what[k]), 14, C_SOFT, LEFT, 126);
        if (num < 0) text((float)(x + 120), (float)(y + 66), T("Empty slot"), 18, C_SOFT, LEFT, 148);
        else wrap((float)(x + 120), (float)(y + 64), thing_name(kind[k], num), 17, C_WHITE, 150, 21, LEFT);
        if (r & W_PRESS) s_tab = k + 3, s_bag_want = num, s_aim = 1;
    }
    text(X0 + 2, TOP + 9, T("Equipped"), 16, C_GOLD, LEFT, 270);
}
static void bag(void) {
    static const char *const name[5] = {"All", "Keys", "Skins", "Auras", "Magic"};
    static const char kind[5] = {0, 'Y', 'S', 'A', 'M'};
    static int was;
    const SesBlock *b = want(SES_SHOP, 60000, "SHOP"), *ch = b->serial ? want(SES_CHESTS, 60000, "CHESTS") : &s_got[SES_CHESTS];
    const char *t[5];
    shop_art();
    if (ch->serial) read_chests(ch);
    if (b->serial) wearing(b);
    frame(1);
    for (int i = 0; i < 5; i++) t[i] = T(name[i]);
    s_tab = tabs(t, 5, s_tab < 5 ? s_tab : 0, X0, X1 - X0 - 280);
    if (was != s_tab) was = s_tab, s_bag_page = s_bag_at = 0;
    purse(b->serial ? ses_int(b->head, 0) : 0);
    foot(T(s_things > BAG_PAGE ? "L1 / R1: tabs      Cross / click: choose" : "L1 / R1: tabs      Cross / click: choose      Triangle / Esc: close"));
    if (button(30, X1 - 170, 626, 170, 42, T("Close"), 0, 1)) { ui_close(); return; }
    if (!reachable(b)) return;
    bag_equipped(b);
    bag_fill(b, kind[s_tab]);
    if (s_bag_want >= 0) {
        for (int i = 0; i < s_things; i++) if (kind[s_tab] && s_bag[i].p.num == s_bag_want) s_bag_at = i, s_bag_page = i / BAG_PAGE;
        s_bag_want = -1;
    }
    const int pages = s_things > BAG_PAGE ? (s_things + BAG_PAGE - 1) / BAG_PAGE : 1, rx = X0 + 588, rw = X1 - rx;
    if (s_bag_page >= pages) s_bag_page = pages - 1;
    static int had;
    if (had != !!s_things) had = !had, s_aim = 1;
    if (!s_things) {
        box(X0, TOP + 164, 566, 318, 12, RGB(24, 30, 46), RGB(16, 20, 32), 200, RGB(46, 58, 82), 1.2f);
        wrap(X0 + 283, TOP + 310, T(kind[s_tab] == 'Y' ? "No keys yet! Look for them in the Free Chest." : "Nothing here yet! What you buy or win is kept here."), 17, C_SOFT, 440, 26, MID);
        return;
    }
    if (s_bag_at >= s_things) s_bag_at = s_things - 1;
    if (s_bag_at / BAG_PAGE != s_bag_page) s_bag_at = s_bag_page * BAG_PAGE;
    int act = 0;
    for (int n = 0; n < BAG_PAGE; n++) {
        const int i = s_bag_page * BAG_PAGE + n, x = X0 + n % 4 * 144, y = TOP + 164 + n / 4 * 164;
        if (i >= s_things) { box(x, y, 134, 154, 9, RGB(24, 30, 46), RGB(16, 20, 32), 200, RGB(46, 58, 82), 1.2f); continue; }
        const Thing *q = &s_bag[i];
        const int r = hot(100 + n, x, y, 134, 154, 0);
        prize_card(&q->p, x, y, 134, 154, (r & W_FOCUS) != 0, 0);
        if (i == s_bag_at) box(x - 1, y - 1, 136, 156, 10, 0, 0, 0, C_WHITE, 2);
        if (q->many > 1) box(x + 88, y + 6, 40, 24, 8, C_INK, C_INK, 220, k_rare_c[q->p.rarity], 1.5f), text((float)(x + 108), (float)(y + 18), fmt("x%d", q->many), 14, C_WHITE, MID, 38);
        if (bag_worn(b, q)) own_mark(x + 120, y + 14);
        if (r & W_PRESS) { if (i == s_bag_at) act = 1; s_bag_at = i; }
    }
    if (pages > 1) {
        if (button(40, X0 + 360, 626, 60, 42, "<", 0, 1)) s_bag_page = (s_bag_page + pages - 1) % pages, s_bag_at = s_bag_page * BAG_PAGE;
        text(X0 + 466, 647, fmt("%d / %d", s_bag_page + 1, pages), 16, C_WHITE, MID, 84);
        if (button(41, X0 + 512, 626, 60, 42, ">", 0, 1)) s_bag_page = (s_bag_page + 1) % pages, s_bag_at = s_bag_page * BAG_PAGE;
    }
    /* the one chosen, from near */
    const Thing *q = &s_bag[s_bag_at];
    const Prize *p = &q->p;
    prize_near(NULL, p, rx, TOP);
    box(rx + 10, TOP + 10, 130, 30, 7, k_rare_c[p->rarity], mix(k_rare_c[p->rarity], C_INK, 110), 255, 0, 0);
    text((float)(rx + 75), TOP + 25, T(p->kind == 'Y' ? p->num == 5 ? "Event" : "Key" : k_rarity[p->rarity]), 15, C_WHITE, MID, 120);
    if (q->many > 1) text((float)(rx + rw - 18), TOP + 26, fmt("x%d", q->many), 22, C_WHITE, RIGHT, 80);
    text((float)(rx + 14), TOP + 450, prize_name(p), 20, C_WHITE, LEFT, 270);
    if (p->kind == 'Y') {
        int k = -1;
        for (int i = 0; i < s_chests; i++) if (key_theme(s_chest[i].key) == p->num) k = i;
        text((float)(rx + 14), TOP + 476, k >= 0 ? T(s_chest[k].name) : "", 13, C_SOFT, LEFT, 270);
        if (button(60, rx + 296, TOP + 440, rw - 296, 48, T("To the chest"), 1, k >= 0) || (act && k >= 0)) s_page = UI_SHOP, s_tab = 1, s_case = k, s_kind = 3, s_grid = 0, s_look = -1, s_aim = 1;
    } else {
        char id[16], cat[16];
        const char *l = b->line[q->line] + 2;
        const int on = bag_worn(b, q);
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, cat, sizeof cat);
        text((float)(rx + 14), TOP + 476, p->chr < DEMONS ? thing_name(p->kind, p->num) : "", 13, C_SOFT, LEFT, 270);
        if (p->kind == 'S') wrap((float)(rx + rw - 102), TOP + 456, T("Put it on when choosing your fighter."), 13, C_GOLD, 204, 17, MID);
        else if (button(60, rx + 296, TOP + 440, rw - 296, 48, T(on ? "Take it off" : "Wear it"), !on, 1) || act) ses_ask("WEAR %s|%s", cat, on ? "" : id);
    }
}

/* ---- its button: a square in the ONLINE menu's corner, like the languages' where one says who plays */
#ifdef __ANDROID__
enum { BG_X = 812, BG_Y = 632, BG_S = 66 };
#else
enum { BG_X = 1186, BG_Y = 626, BG_S = 70 };
#endif
static struct { volatile uint32_t at; volatile int lit, over, go; int drawn; } s_bg;
void ui_bag(int lit) { s_bg.lit = lit, s_bg.at = now_ms() | 1; }
int ui_bag_on(void) { return s_bg.at && (int32_t)(now_ms() - s_bg.at) < 250 && !ui_up(); }
void ui_bag_go(void) { ui_open(s_bg.lit == 2 ? UI_MAIL : UI_BAG, 0, 1); }
static int bag_mouse(float x, float y, int hit) {
    s_bg.over = 0;
    if (g_cfg[CF_MOUSE] && ui_bag_on() && x >= BG_X - 8 && x < BG_X + BG_S + 8) s_bg.over = y >= BG_Y - 8 && y < BG_Y + BG_S + 8 ? 1 : y >= BG_Y - BG_S - 20 && y < BG_Y - 8 ? 2 : 0;
    if (!s_bg.over) return 0;
    if (hit) { const int to = s_bg.over == 2 ? UI_MAIL : UI_BAG; s_bg.over = 0, ui_open(to, 0, 1); }
    return 1;
}
static float bag_round(float x, float y, float w, float h, float r) {      /* how far out of a round box about 0, 0; below 0: in it */
    const float ax = fabsf(x) - w + r, ay = fabsf(y) - h + r;
    return hypotf(ax > 0 ? ax : 0, ay > 0 ? ay : 0) + fminf(fmaxf(ax, ay), 0) - r;
}
/* the picture: a pack with its flap, its pocket and its straps; u, v: from its middle, half its side to 1; 0: clear */
static uint32_t bag_at(float u, float v, int on) {
    const float d = bag_round(u, v, 1, 1, .38f);
    if (d > 0) return 0;
    if (d > -.075f) return on ? C_GOLD : C_WHITE;
    const uint32_t ink = RGB(48, 22, 14), back = mix(on ? RGB(124, 88, 255) : RGB(92, 60, 206), RGB(30, 20, 84), (uint32_t)(clamp01((v + 1) / 2) * 200));
    const float grip = bag_round(u, v + .56f, .22f, .17f, .16f), body = bag_round(u, v - .10f, .52f, .56f, .24f), flap = bag_round(u, v + .18f, .56f, .28f, .22f), pocket = bag_round(u, v - .40f, .33f, .18f, .09f), strap = bag_round(fabsf(u) - .62f, v - .20f, .10f, .28f, .09f), buckle = bag_round(u, v - .11f, .10f, .12f, .04f);
    if (buckle < 0) return buckle > -.04f ? ink : RGB(255, 214, 84);
    if (flap < 0) return flap > -.055f ? ink : mix(RGB(255, 158, 54), RGB(232, 104, 22), (uint32_t)(clamp01((v + .46f) / .56f) * 255));
    if (body < 0) {
        if (body > -.055f) return ink;
        if (pocket < 0) return pocket > -.045f ? ink : RGB(255, 150, 48);
        return RGB(214, 84, 20);
    }
    if (strap < 0) return strap > -.05f ? ink : RGB(150, 56, 20);
    return grip < 0 && grip > -.12f ? ink : back;
}
/* ---- the box of gifts and messages: a button over the inventory's, and its page. Lines: "M|id|state|gift", then
   "T|piece of the text". state 1: a gift to claim; 2: claimed; 0: only words */
static int box_state(const char *l) { return ses_int(l, 2); }
/* an envelope w x h: its paper, the folds, the flap and a dragon ball for a seal; open: already claimed, paler */
static void envelope(int x, int y, int w, int h, int fresh) {
    const uint32_t ink = RGB(92, 48, 18), paper = fresh ? RGB(255, 244, 214) : RGB(196, 202, 214), shade = fresh ? RGB(255, 222, 160) : RGB(160, 168, 184);
    box(x, y, w, h, 6, paper, shade, 255, ink, 2);
    for (int i = 2; i < w - 2; i++) {
        const float u = (float)i / (float)w, k = u < .5f ? u * 2 : (1 - u) * 2;
        const int flap = y + 2 + (int)(k * (float)h * .52f), fold = y + h - 3 - (int)(k * (float)h * .34f);
        for (int j = y + 2; j < flap; j++) flag_dot(x + i, j, shade, .75f);
        for (int j = 0; j < 2; j++) flag_dot(x + i, flap + j, ink, .9f), flag_dot(x + i, fold + j, ink, .45f);
    }
    const int r = h / 6 > 4 ? h / 6 : 4;
    disc(x + w / 2, y + (int)((float)h * .54f), r, fresh ? RGB(255, 190, 50) : RGB(150, 160, 180), fresh ? RGB(232, 104, 12) : RGB(120, 128, 148), ink, 1.5f);
    if (fresh) disc(x + w / 2, y + (int)((float)h * .54f), r / 3 > 1 ? r / 3 : 2, RGB(214, 24, 20), RGB(190, 16, 16), RGB(190, 16, 16), 1);
}
static void box_button(int on, int gifts) {
    const int x = BG_X, y = BG_Y - BG_S - 14;
    box(x, y, BG_S, BG_S, 13, on ? RGB(255, 158, 54) : RGB(52, 76, 120), on ? RGB(214, 84, 20) : RGB(24, 34, 60), 255, on ? C_GOLD : C_WHITE, 3);
    envelope(x + 9, y + BG_S / 2 - 17, BG_S - 18, 34, 1);
    if (gifts) {
        disc(x + BG_S - 6, y + 6, 14, RGB(255, 92, 72), RGB(206, 26, 32), C_WHITE, 2);
        text(x + BG_S - 6, y + 6, gifts > 99 ? "99" : fmt("%d", gifts), 13, C_WHITE, MID, 0);
    }
    if (on) {
        const char *say = T("Gifts and messages");
        const int w = (int)text_w(say, 18) + 28;
        box(x - 14 - w, y + BG_S / 2 - 19, w, 38, 9, RGB(24, 34, 52), RGB(14, 22, 36), 255, RGB(70, 90, 122), 1.4f);
        text((float)(x - 14 - w / 2), y + BG_S / 2.f, say, 18, C_WHITE, MID, 0);
    }
}
static void mailbox(void) {
    static int page;
    const SesBlock *b = want(SES_BOX, 3000, "BOX");
    int first[40], n = 0;
    frame(1);
    envelope(X0 + 16, TOP - 40, 58, 40, 1);
    text((float)(X0 + 88), (float)TOP - 20, T("Gifts and messages"), 30, C_GOLD, LEFT, 0);
    foot(T("L1 / R1: tabs      Cross / click: choose      Triangle / Esc: close"));
    if (button(30, X1 - 170, 626, 170, 42, T("Close"), 0, 1)) { ui_close(); return; }
    if (!reachable(b)) return;
    for (int i = 0; i < b->n && n < 40; i++) if (b->line[i][0] == 'M') first[n++] = i;
    const int pages = n > 3 ? (n + 2) / 3 : 1;
    if (page >= pages) page = 0;
    if (!n) text(640, 330, T("Nothing here yet."), 24, C_WHITE, MID, 0);
    for (int k = 0; k < 3 && page * 3 + k < n; k++) {
        const char *m = b->line[first[page * 3 + k]];
        const int y = TOP + 10 + k * 158, state = box_state(m);
        char say[320], gift[96], id[24];
        int len = 0;
        say[0] = 0;
        ses_field(m, 1, id, sizeof id), ses_field(m, 3, gift, sizeof gift);
        for (int i = first[page * 3 + k] + 1; i < b->n && b->line[i][0] == 'T' && len < (int)sizeof say - 1; i++) len += snprintf(say + len, sizeof say - (size_t)len, "%s", b->line[i] + 2);
        box(X0 + 10, y, X1 - X0 - 20, 148, 14, state == 1 ? RGB(58, 40, 70) : C_PANEL, RGB(20, 30, 44), 255, state == 1 ? C_GOLD : C_FRAME, 2);
        envelope(X0 + 28, y + 40, 84, 60, state != 2);
        wrap((float)(X0 + 130), (float)y + 24, say, 18, C_WHITE, X1 - X0 - 390, 24, LEFT);
        if (gift[0]) text((float)(X0 + 130), (float)y + 128, fmt("%s %s", T("Gift:"), gift), 18, C_GOLD, LEFT, X1 - X0 - 390);
        if (state == 1) {
            if (button(100 + k, X1 - 230, y + 88, 200, 48, T("Claim"), 1, 1)) ses_ask("TAKE %s", id), ses_ask("BOX"), ses_forget(SES_SHOP);
        } else if (state == 2) text((float)(X1 - 130), (float)y + 112, T("Claimed"), 20, C_WHITE, MID, 0);
    }
    if (pages > 1) {
        if (button(40, X0 + 360, 626, 60, 42, "<", 0, 1)) page = (page + pages - 1) % pages;
        text((float)(X0 + 466), 647, fmt("%d / %d", page + 1, pages), 20, C_WHITE, MID, 0);
        if (button(41, X0 + 512, 626, 60, 42, ">", 0, 1)) page = (page + 1) % pages;
    }
}
static int bag_tick(void) {
    int keys = 0;
    ses_copy(SES_SHOP, &s_got[SES_SHOP]);
    for (int i = 0; i < s_got[SES_SHOP].n; i++) if (s_got[SES_SHOP].line[i][0] == 'Y') keys += ses_int(s_got[SES_SHOP].line[i] + 2, 1);
    ses_copy(SES_BOX, &s_got[SES_BOX]);
    int gifts = 0;
    for (int i = 0; i < s_got[SES_BOX].n; i++) if (!strncmp(s_got[SES_BOX].line[i], "M|", 2) && box_state(s_got[SES_BOX].line[i]) == 1) gifts++;
    const int sel = s_bg.lit ? s_bg.lit : s_bg.over, on = sel == 1, now = ui_bag_on() ? 1 + sel + 3 * keys + 3000 * gifts : 0;
    if (now == s_bg.drawn) return 0;
    s_bg.drawn = now;
    if (!now) return 0;
    memset(U, 0, UI_W * UI_H * 4);
    for (int y = -4; y < BG_S + 8; y++) for (int x = -6; x < BG_S + 6; x++) {
        const float h = BG_S / 2.f, s = bag_round((float)x + .5f - h, (float)y - 2.5f - h, h, h, 13);
        if (s < 5) flag_dot(BG_X + x, BG_Y + y, RGB(6, 12, 24), .42f * clamp01((5 - s) / 6));
        float c[3] = {0}, n = 0;
        for (int q = 0; q < 16; q++) {
            const uint32_t p = bag_at(((float)x + (float)(q & 3) / 4 + .125f) / h - 1, ((float)y + (float)(q >> 2) / 4 + .125f) / h - 1, on);
            if (p) { n++; for (int i = 0; i < 3; i++) c[i] += (float)(p >> 8 * i & 255); }
        }
        if (n > 0) flag_dot(BG_X + x, BG_Y + y, RGB(c[0] / n, c[1] / n, c[2] / n), n / 16);
    }
    if (keys) {                                             /* how many keys wait in it */
        disc(BG_X + BG_S - 6, BG_Y + 6, 14, RGB(255, 92, 72), RGB(206, 26, 32), C_WHITE, 2);
        text(BG_X + BG_S - 6, BG_Y + 6, keys > 99 ? "99" : fmt("%d", keys), 13, C_WHITE, MID, 0);
    }
    if (on) {
        const char *say = T("Inventory");
        const int w = (int)text_w(say, 18) + 28;
        box(BG_X - 14 - w, BG_Y + BG_S / 2 - 19, w, 38, 9, RGB(24, 34, 52), RGB(14, 22, 36), 255, RGB(70, 90, 122), 1.4f);
        text((float)(BG_X - 14 - w / 2), BG_Y + BG_S / 2.f, say, 18, C_WHITE, MID, 0);
    }
    box_button(sel == 2, gifts);
    return 1;
}
