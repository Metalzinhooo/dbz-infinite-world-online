/* The rooms: the list of them, and a room from inside (its tables, who is there and the chat, all in one picture).
   The server's side is Servidor/lobby.py. (only ui.c includes it) */
int np_must_update(void);
const char *om_me(void);                                 /* online_menu.c: this account's id */
enum { RS_NONE, RS_MAKE, RS_CODE, RS_SIT, RS_MINE, RS_WHO, RS_CALL, RS_ASKED, RS_EXIT, RS_LEAVE, RS_SAY, RS_FOUND, RS_RULES };
enum { RM_ROWS = 5, RM_ALL = 160, RM_RING = 64, RM_TABLES = 5, RM_PEOPLE = 16 };
enum { RI_ROW = 100, RI_TABLE = 100, RI_TRAIN = 110, RI_WHO = 120, RI_CHAT = 140, RI_SEND = 141, RI_GO = 60, RI_MAKE = 61, RI_CODE = 62, RI_NEW = 63, RI_MODE = 80, RI_CALL = 70, RI_LEAVE = 71, RI_RULES = 72, RI_SHEET = 200 };
typedef struct { char at[8], id[8], name[12], t[104]; int kind; } RmSay;      /* kind 1: the room's own words */
static struct {
    int sheet, sheet_was, filter, at, top, inside, table, private_, size, king, wins, up;
    char code[8], who[8], name[16], room[8], last[RM_TABLES][64], wanted[8];
    uint32_t seen, links, joined, mark, gone_at, lb_at, lb_serial;
    uint32_t rules, draft; int draft_shut, making;       /* a new room's rules; those on the rules' sheet, and whose they are */
    RmSay say[RM_RING]; int says;
    uint32_t *bg; int bg_is;
    uint32_t *thumb[12], *view[12];
} s_rm = {.size = 16, .wins = 5, .bg_is = -1};
static SesBlock s_rm_lb;

static int rm_scene(const char *name, const char *code) {      /* a room's scenery: its own, always the same */
    (void)name;
    uint32_t h = 2166136261u;
    for (; *code; code++) h = (h ^ (uint8_t)*code) * 16777619u;
    return (int)(h % 12);
}
static void rm_back(int stage) {
    if (!s_rm.bg) s_rm.bg = malloc((size_t)SL_ALL * 4), s_rm.bg_is = -1;
    if (s_rm.bg && s_rm.bg_is != stage) {
        uint32_t *p = sl_photo(stage);
        for (int i = 0; i < SL_ALL; i++) s_rm.bg[i] = mix(p ? p[i] : RGB(40, 60, 90), RGB(10, 14, 30), 120) | 0xFF000000u;
        free(p), s_rm.bg_is = stage;
    }
    if (s_rm.bg) memcpy(U, s_rm.bg, (size_t)SL_ALL * 4); else for (int i = 0; i < SL_ALL; i++) U[i] = RGB(16, 24, 40);
}
/* a piece of a stage's picture, kept: every k points of it, from x0 y0 */
static const uint32_t *rm_piece(uint32_t **kept, int stage, int w, int h, float k, int x0, int y0) {
    if (kept[stage]) return kept[stage];
    uint32_t *p = sl_photo(stage), *o = p ? malloc((size_t)(w * h) * 4) : NULL;
    for (int y = 0; o && y < h; y++) for (int x = 0; x < w; x++) o[y * w + x] = bil(p, UI_W, UI_H, (float)x0 + (float)x * k, (float)y0 + (float)y * k);
    free(p);
    return kept[stage] = o;
}
static void rm_face(int c, int x, int y, int small) {     /* the game's own drawing of a fighter */
    static Img *kept[42][2]; static uint8_t asked[42][2];
    if (c < 0 || c >= 42) { text((float)x + 40, (float)y + 32, "?", 34, RGB(210, 220, 240), MID, 0); return; }
    if (!asked[c][small]) asked[c][small] = 1, kept[c][small] = small ? panel_bust(c, 0, 78, 61) : panel_bust(c, 0, 82, 63);
    if (kept[c][small]) img(kept[c][small], x, y, 255);
}
static void rm_signal(int x, int y, int ms) {
    const int n = ms <= 0 ? 0 : ms < 50 ? 4 : ms < 90 ? 3 : ms < 150 ? 2 : 1;
    const uint32_t c = n > 2 ? C_GREEN : n > 1 ? C_GOLD : C_RED, d = RGB(52, 62, 82);
    for (int i = 0; i < 4; i++) box(x + i * 5, y + 4 - i * 3, 4, 4 + i * 3, 1, i < n ? c : d, i < n ? c : d, 255, 0, 0);
}
static void rm_lock(int x, int y) { box(x + 3, y - 8, 10, 12, 5, 0, 0, 0, C_GOLD, 2.4f), box(x, y - 1, 16, 11, 2, C_GOLD, RGB(214, 150, 30), 255, C_INK, 1); }
static int rm_hot(int id, int x, int y, int w, int h) { return s_rm.sheet ? 0 : hot(id, x, y, w, h, 0); }      /* (nothing under a sheet can be chosen) */
static int rm_button(int id, int x, int y, int w, int h, const char *s, int side, int size) {      /* side 0 1 the two colours, -1 plain */
    const int r = id >= RI_SHEET ? hot(id, x, y, w, h, 0) : rm_hot(id, x, y, w, h);
    if (side < 0) box(x, y, w, h, 8, C_VALUE, C_CELL, 255, RGB(74, 92, 122), 1.4f); else sl_side(x, y, w, h, 8, side);
    text((float)x + (float)w / 2, (float)y + (float)h / 2 + 1, s, size, C_WHITE, MID, w - 14);
    if (r & W_FOCUS) lit(x, y, w, h, 8);
    return r & W_PRESS;
}
#ifdef __SWITCH__
int sw_keyboard(const char *initial, char *out, int max, int secret);   /* app_switch.c */
#endif
static void rm_from_utf8(char *o, const char *s, int max) {
    int n = 0;
    for (; *s && n < max - 1; s++) {
        const uint8_t c = (uint8_t)*s;
        if ((c == 0xc2 || c == 0xc3) && ((uint8_t)s[1] & 0xc0) == 0x80) o[n++] = (char)((c & 3) << 6 | ((uint8_t)*++s & 63));
        else if (c == ' ' && (!n || o[n - 1] == ' ')) ;      /* (some of the server's words are set for the old panel) */
        else if (c < 128) o[n++] = (char)c;
        else if (c >= 0xc0) o[n++] = '?';
    }
    o[n] = 0;
}
/* a line to write in: one at a time, of whom says what */
static int s_rm_of;
static void rm_talk(const char *t);
static void rm_sheet(int which);
static int rm_write(int of, int id, int x, int y, int w, int h, char *v, int max, int how, const char *none) {      /* 1: written */
    const int on = s_edit.on == 1 && s_rm_of == of, r = id >= RI_SHEET || s_rm.sheet == RS_NONE ? hot(id, x, y, w, h, 0) : 0;
    int done = 0;
    if (on && s_press >= 0 && s_press != id) snprintf(v, (size_t)max + 1, "%s", s_edit.t), s_edit.on = s_edit.raw = 0, s_edit.t[0] = 0;      /* (something else was chosen: what is written stays) */
    box(x, y, w, h, 7, on ? RGB(58, 84, 126) : C_VALUE, on ? RGB(40, 60, 94) : C_CELL, 255, on ? C_GOLD : RGB(74, 92, 122), on ? 2.6f : 1.4f);
    if (r & W_FOCUS && !on) lit(x, y, w, h, 7);
    const char *s = on ? s_edit.t : v;
    const float m = (float)y + (float)h / 2 + 1;
    if (!*s && !on) text((float)x + 14, m, none, 15, C_DIM, LEFT, w - 28);
    else {                                               /* (a long one: its end) */
        const int room = w - (on && max > 20 ? 78 : 30);
        while (*s && text_w(s, 15) > (float)room) s++;
        text((float)x + 14, m, fmt("%s%s", s, on && now_ms() / 400 % 2 ? "_" : ""), 15, C_WHITE, LEFT, 0);
        if (on && max > 20) text((float)(x + w) - 10, m, fmt("%d/%d", (int)strlen(s_edit.t), max), 11, C_DIM, RIGHT, 0);
    }
    const int key = of == 3 && s_rm_key && !s_rm.sheet;
    if (of == 3) s_rm_key = 0;
    if (on || !(r & W_PRESS || key)) ;
    else if (of == 3 && !key && s_rm_pad) rm_sheet(RS_SAY);
#ifdef __SWITCH__
    else {                                               /* (the console's own keyboard) */
        char typed[256], u[200]; int n = 0;
        for (const char *q = v; *q && n < 196; q++) { const uint8_t c = (uint8_t)*q; if (c < 128) u[n++] = (char)c; else u[n++] = (char)(0xc0 | c >> 6), u[n++] = (char)(0x80 | (c & 63)); }
        u[n] = 0;
        if (sw_keyboard(u, typed, max, 0)) { rm_from_utf8(v, typed, max + 1); if (how != 2) for (char *q = v; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32; return 1; }
    }
#else
    else s_edit.on = 1, s_edit.max = max, s_edit.raw = how, s_rm_of = of, snprintf(s_edit.t, sizeof s_edit.t, "%s", v);
#endif
    if (s_edit.on == 2 && s_rm_of == of) snprintf(v, (size_t)max + 1, "%s", s_edit.t), s_edit.on = 0, s_edit.raw = 0, s_edit.t[0] = 0, done = 1;
    return done;
}
static void rm_talk(const char *t) {
    char o[100];
    int n = 0;
    for (; *t && n < 96; t++) { const uint8_t c = (uint8_t)*t; if (c < 128) { if (c != '|') o[n++] = (char)c; } else o[n++] = (char)(0xc0 | c >> 6), o[n++] = (char)(0x80 | (c & 63)); }
    o[n] = 0;
    if (strspn(o, " ") < strlen(o)) ses_ask("CHAT %s", o);
}

/* ---- what the server says of the room */
static const char *rm_line(char kind, int i) {
    for (int k = 0; k < s_rm_lb.n; k++) if (s_rm_lb.line[k][0] == kind && s_rm_lb.line[k][1] == ' ' && i-- == 0) return s_rm_lb.line[k] + 2;
    return NULL;
}
static const char *rm_named(const char *name) {
    const char *l; char n[12];
    for (int i = 0; (l = rm_line('U', i)); i++) if (ses_field(l, 1, n, sizeof n), !strcmp(n, name)) return l;
    return NULL;
}
static const char *rm_of(const char *id) {
    const char *l; char n[8];
    for (int i = 0; (l = rm_line('U', i)); i++) if (ses_field(l, 0, n, sizeof n), !strcmp(n, id)) return l;
    return NULL;
}
static int rm_my_table(int *seat) {                      /* 1 on, 0 none; seat: 1 at it, 0 in its line */
    const char *l, *me = rm_of(om_me()); char a[12], b[12], n[12];
    if (seat) *seat = 0;
    if (!me) return 0;
    ses_field(me, 1, n, sizeof n);
    for (int i = 0; (l = rm_line('S', i)); i++) if (ses_field(l, 4, a, sizeof a), ses_field(l, 5, b, sizeof b), !strcmp(a, n) || !strcmp(b, n)) { if (seat) *seat = 1; return ses_int(l, 0); }
    return 0;
}
static RmSay *rm_say(void) {
    if (s_rm.says == RM_RING) memmove(s_rm.say, s_rm.say + 1, sizeof *s_rm.say * (RM_RING - 1)), s_rm.says--;
    RmSay *o = &s_rm.say[s_rm.says++];
    memset(o, 0, sizeof *o);
    return o;
}
static void rm_hear(void) {
    char l[128], t[104], code[8];
    const uint32_t now = now_ms();
    ses_copy(SES_LOBBY, &s_rm_lb);
    if (s_rm.lb_serial != s_rm_lb.serial) s_rm.lb_serial = s_rm_lb.serial, s_rm.lb_at = now;
    ses_field(s_rm_lb.head, 0, code, sizeof code);
    if (!code[0]) { if (!s_rm.gone_at) s_rm.gone_at = now | 1; return; }
    s_rm.gone_at = 0;
    if (strcmp(code, s_rm.room)) {                       /* another room: its chat came just before it did */
        snprintf(s_rm.room, sizeof s_rm.room, "%s", code), s_rm.says = 0, s_rm.seen = s_rm.mark, s_rm.joined = now, s_rm.links = ses_links();
        memset(s_rm.last, 0, sizeof s_rm.last);
        for (int i = 0; i < RM_TABLES; i++) { const char *s = rm_line('S', i); if (s) ses_field(s, 14, s_rm.last[i], sizeof s_rm.last[i]); }
    }
    if (s_rm.links != ses_links()) s_rm.links = ses_links(), s_rm.joined = now;
    const uint32_t all = ses_chats();
    if (all - s_rm.seen > 60) s_rm.seen = all - 60;
    for (; s_rm.seen != all; s_rm.seen++) {
        RmSay n = {0};
        if (!ses_chat((int)(all - 1 - s_rm.seen), l, sizeof l)) continue;
        ses_field(l, 0, n.at, sizeof n.at), ses_field(l, 1, n.id, sizeof n.id), ses_field(l, 2, n.name, sizeof n.name), ses_field(l, 3, t, sizeof t);
        if (!strcmp(n.name, "SERVIDOR")) for (char *q = t; (q = strchr(q, ',')) != NULL; q++)      /* (its words come cut for the old panel) */
            if (q[1] && q[1] != ' ' && strlen(t) + 2 < sizeof t) memmove(q + 2, q + 1, strlen(q + 1) + 1), q[1] = ' ';
        rm_from_utf8(n.t, t, sizeof n.t);
        int h, m, again_ = 0;
        if (sscanf(n.at, "%d:%d", &h, &m) == 2) {        /* (the server's clock is Greenwich's) */
            time_t z = time(NULL); struct tm g = *gmtime(&z), q = *localtime(&z);
            m += h * 60 + (q.tm_hour - g.tm_hour) * 60 + q.tm_min - g.tm_min, m = (m + 2880) % 1440;
            snprintf(n.at, sizeof n.at, "%02d:%02d", m / 60, m % 60);
        }
        if (now - s_rm.joined < 3000) for (int i = 0; i < s_rm.says; i++) again_ |= !s_rm.say[i].kind && !strcmp(s_rm.say[i].at, n.at) && !strcmp(s_rm.say[i].id, n.id) && !strcmp(s_rm.say[i].t, n.t);
        if (!again_) *rm_say() = n, s_rm.up = 0;
    }
    for (int i = 0; i < RM_TABLES; i++) {                /* what happened at the tables, in the player's language */
        const char *s = rm_line('S', i); char last[64], a[32], b[32]; int k;
        if (!s) break;
        ses_field(s, 14, last, sizeof last);
        if (!strcmp(last, s_rm.last[i])) continue;
        snprintf(s_rm.last[i], sizeof s_rm.last[i], "%s", last);
        if (!last[0]) continue;
        RmSay *o = rm_say(); o->kind = 1;
        char *x = strstr(last, " BEAT ");
        if (x) *x = 0, snprintf(o->t, sizeof o->t, T("%s beat %s at table %d"), last, x + 6, ses_int(s, 0));
        else if (!strncmp(last, "DRAW: ", 6) && (x = strstr(last + 6, " X "))) *x = 0, snprintf(o->t, sizeof o->t, T("%s and %s drew at table %d"), last + 6, x + 3, ses_int(s, 0));
        else if ((x = strrchr(last, ':')) && sscanf(x, ": %d WINS", &k) == 1) *x = 0, snprintf(o->t, sizeof o->t, T("%s won %d in a row at table %d!"), last, k, ses_int(s, 0));
        else s_rm.says--;
        (void)a, (void)b;
    }
}
static void rm_join(const char *code) { snprintf(s_rm.wanted, sizeof s_rm.wanted, "%s", code); s_rm.mark = ses_chats(); ses_ask("LJOIN %s", code); }

/* ---- a room's rules (netplay.h, NR_) */
typedef struct { const char *name, *about; uint32_t rules; } RmMode;
#define R_(i, at) ((uint32_t)(i) << (at))
static const RmMode k_modes[] = {
    {"Server rules", "The rules of the ranked match.", 0},
    {"Lightning", "Two bars and one minute.", R_(2, 0) | R_(1, 3)},
    {"Bare fists", "Nobody transforms.", R_(1, 7) | R_(1, 8)},
    {"No limits", "Seven bars, endless ki, every capsule.", R_(7, 0) | R_(4, 3) | R_(1, 6) | R_(1, 16)},
    {"Showdown", "First to three wins.", R_(2, 13)}};
enum { RM_MODES = sizeof k_modes / sizeof *k_modes };
static int rm_mode(uint32_t r) { for (int i = 0; i < RM_MODES; i++) if (k_modes[i].rules == r) return i; return -1; }
static const char *rm_mode_name(uint32_t r) { const int i = rm_mode(r); return T(i < 0 ? "Own rules" : k_modes[i].name); }
static const char *rm_rule_value(uint32_t r, int i) {
    static const char *const say[NR_N][2] = {[NR_CAPS] = {"Only transformations", "All"}, [NR_FORMS] = {"Allowed", "Forbidden"}, [NR_SHIPS] = {"Allowed", "Forbidden"}, [NR_STYLE] = {"Normal", "Fast"}, [NR_KI] = {"Normal", "Endless"}};
    const int v = nr_get(r, i);
    return i == NR_LIFE ? fmt(T(nr_bars(r) > 1 ? "%d bars" : "%d bar"), nr_bars(r)) : i == NR_TIME ? fmt(T("%d seconds"), nr_secs(r)) : i == NR_WINS ? v ? fmt(T("First to %d wins"), v + 1) : T("One fight")
         : i == NR_STAGE ? !v ? T("Vote") : v == 1 ? T("Drawn by lot") : T(k_sl_stage[v - 2]) : T(say[i][v & 1]);
}
/* in a few words, what is not the tournament's */
static const char *rm_rules_said(uint32_t r) {
    static char o[200]; int n = 0;
    static const char *const flag[NR_N] = {[NR_CAPS] = "every capsule", [NR_FORMS] = "no transformations", [NR_SHIPS] = "no reviving", [NR_STYLE] = "fast fight", [NR_KI] = "endless ki"};
    n += snprintf(o, sizeof o, "%s", rm_rule_value(r, NR_LIFE));
    if (nr_get(r, NR_TIME)) n += snprintf(o + n, sizeof o - (size_t)n, ", %s", rm_rule_value(r, NR_TIME));
    for (int i = NR_CAPS; i < NR_N; i++) if (nr_get(r, i) && n < (int)sizeof o - 40) n += snprintf(o + n, sizeof o - (size_t)n, ", %s", flag[i] ? T(flag[i]) : rm_rule_value(r, i));
    return o;
}
static uint32_t rm_hex(const char *line, int i) { char t[12]; return ses_field(line, i, t, sizeof t) ? (uint32_t)strtoul(t, NULL, 16) : 0; }

/* ---- sheets: a small question over the picture */
static int s_rm_keep;                                    /* the focus a sheet took */
static void rm_sheet(int which) { if (!s_rm.sheet && which) s_rm_keep = s_focus; s_rm.sheet = which, s_aim = 1; }
static int rm_first(void) {                              /* where the focus goes when it has to be somewhere */
    const int keep = s_rm_keep;
    if (s_rm.sheet) return hot_of(RI_SHEET) ? RI_SHEET : s_hots ? s_hot[s_hots - 1].id : -1;
    s_rm_keep = 0;
    return keep && hot_of(keep) ? keep : hot_of(s_tab ? RI_TABLE : RI_ROW + s_rm.at) ? s_tab ? RI_TABLE : RI_ROW + s_rm.at : hot_of(RI_NEW) ? RI_NEW : hot_of(RI_MAKE) ? RI_MAKE : s_hots ? s_hot[0].id : -1;
}
static int rm_open(int w, int h, const char *title) {     /* its left; the top is (720 - h) / 2 */
    const int x = 640 - w / 2, y = 360 - h / 2;
    for (int i = 0; i < SL_ALL; i++) U[i] = mix(U[i], RGB(6, 9, 18), 150) | 0xFF000000u;
    s_lit.on = 0;
    sl_panel(x, y, w, h), sl_side(x + 12, y + 12, w - 24, 38, 7, 0), text((float)x + 28, (float)y + 32, title, 18, C_WHITE, LEFT, w - 56);
    return x;
}
static int rm_value(int id, int x, int y, int w, const char *n, const char *v) { return value_row(id, x, y, w, 236, n, v, 1); }
static void rm_wish(int what, const char *arg) { snprintf(s_wish_arg, sizeof s_wish_arg, "%s", arg); s_wish = what; if (what == UW_LAN) ui_close(); }      /* (the others: the room stays over the menu until the menu is gone) */
static void rm_sheets(void) {
    enum { I = RI_SHEET };
    int x, by; char a[16];
    switch (s_rm.sheet) {
    case RS_MAKE:
        x = rm_open(560, 390, T("Create a room"));
        rm_write(1, I, x + 24, 233, 512, 44, s_rm.name, 15, 0, T("The room's name"));
        if ((by = rm_value(I + 1, x + 24, 287, 512, T("Who gets in"), T(s_rm.private_ ? "Only with the code" : "Everybody")))) s_rm.private_ ^= 1;
        if ((by = rm_value(I + 2, x + 24, 341, 512, T("Places"), fmt("%d", s_rm.size)))) s_rm.size = by > 0 ? (s_rm.size >= 16 ? 2 : s_rm.size + 1) : s_rm.size <= 2 ? 16 : s_rm.size - 1;
        if ((by = value_row(I + 5, x + 24, 395, 338, 124, T("Rules"), rm_mode_name(s_rm.rules), 1))) s_rm.rules = k_modes[(rm_mode(s_rm.rules) + by + RM_MODES + (rm_mode(s_rm.rules) < 0 && by < 0)) % RM_MODES].rules;
        if (rm_button(I + 6, x + 370, 395, 166, 46, T("Change them"), 1, 15)) { s_rm.making = 1, s_rm.draft = s_rm.rules, s_rm.draft_shut = s_rm.private_, rm_sheet(RS_RULES); break; }
        text(640, 462, fmt(T(s_rm.size < 4 ? "%d table to fight at" : "%d tables to fight at"), s_rm.size / 2 > 5 ? 5 : s_rm.size / 2), 14, C_SOFT, MID, 500);
        if (rm_button(I + 3, x + 24, 486, 330, 48, T("Open the room"), 0, 18)) {
            if (!s_rm.name[0]) note(1, T("Give the room a name."));
            else s_rm.mark = ses_chats(), ses_ask(s_rm.rules ? "LMAKE %d|%d|%s|%x" : "LMAKE %d|%d|%s", s_rm.private_, s_rm.size, s_rm.name, s_rm.rules), rm_sheet(RS_NONE);
        }
        if (rm_button(I + 4, x + 366, 486, 170, 48, T("Back"), -1, 16)) rm_sheet(RS_NONE);
        break;
    case RS_RULES: {                                     /* the rules: the owner's to change, for the others to see */
        static const char *const name[NR_N] = {"Health", "Time", "Capsules", "Transformations", "Reviving", "Stage", "To win", "Fight", "Ki"};
        static const uint8_t most[NR_N] = {7, 4, 1, 1, 1, 13, 2, 1, 1}, row[NR_N] = {NR_LIFE, NR_TIME, NR_WINS, NR_STAGE, NR_KI, NR_CAPS, NR_FORMS, NR_SHIPS, NR_STYLE};
        char owner[8];
        ses_field(s_rm_lb.head, 2, owner, sizeof owner);
        const int mine = s_rm.making || (!strcmp(owner, om_me()) && rm_line('U', 0)), mode = rm_mode(s_rm.draft);
        if (!s_rm.making && !mine) s_rm.draft = rm_hex(s_rm_lb.head, 8), s_rm.draft_shut = ses_int(s_rm_lb.head, 5);
        x = rm_open(1040, 540, T(mine ? s_rm.making ? "The room's rules" : "Room settings" : "The rules of this room"));
        for (int i = 0; i < RM_MODES; i++) {             /* the ready ones */
            const int bx = x + 24 + i * 199, r = mine ? hot(I + 20 + i, bx, 152, 194, 44, 0) : 0;
            if (i == mode) sl_side(bx, 152, 194, 44, 8, 1); else box(bx, 152, 194, 44, 8, C_VALUE, C_CELL, 255, RGB(74, 92, 122), 1.4f);
            text((float)bx + 97, 175, T(k_modes[i].name), 16, i == mode || mine ? C_WHITE : C_DIM, MID, 180);
            if (r & W_FOCUS) lit(bx, 152, 194, 44, 8);
            if (r & W_PRESS) s_rm.draft = k_modes[i].rules;
        }
        text(640, 214, mode < 0 ? T("Rules of your own") : T(k_modes[mode].about), 15, C_GOLD, MID, 880);
        for (int i = 0; i < NR_N; i++) {
            const int q = row[i], y = 234 + i % 5 * 54, v = q == NR_LIFE ? nr_bars(s_rm.draft) - 1 : nr_get(s_rm.draft, q), n = q == NR_LIFE ? 7 : most[q] + 1;
            by = value_row(I + 1 + i, x + 24 + i / 5 * 500, y, 492, 236, T(name[q]), rm_rule_value(s_rm.draft, q), mine);
            if (by) { const int now = (v + by + n) % n; s_rm.draft = nr_set(s_rm.draft, q, q == NR_LIFE ? now + 1 == 5 ? 0 : now + 1 : now); }
        }
        if (value_row(I + 10, x + 524, 450, 492, 236, T("Who gets in"), T(s_rm.draft_shut ? "Only with the code" : "Everybody"), mine)) s_rm.draft_shut ^= 1;
        text(640, 524, T("The Aura Burst (L2) stays banned in every room."), 13, C_SOFT, MID, 880);
        if (mine && rm_button(I, x + 24, 552, 660, 50, T(s_rm.making ? "Use these rules" : "Save"), 0, 19)) {
            if (s_rm.making) s_rm.rules = s_rm.draft, s_rm.private_ = s_rm.draft_shut, rm_sheet(RS_MAKE); else ses_ask("LSET %d|%x", s_rm.draft_shut, s_rm.draft), rm_sheet(RS_NONE);
            break;
        }
        if (rm_button(I + 11, mine ? x + 696 : x + 24, 552, mine ? 320 : 992, 50, T("Back"), -1, 16)) rm_sheet(s_rm.making ? RS_MAKE : RS_NONE);
        break;
    }
    case RS_CODE:
        x = rm_open(560, 270, T("I have a code"));
        if (rm_write(2, I, x + 24, 296, 330, 48, s_rm.code, 5, 0, T("The room's code")) && s_rm.code[0]) rm_join(s_rm.code), rm_sheet(RS_NONE);
        if (rm_button(I + 1, x + 366, 296, 170, 48, T("Enter"), 0, 18) && s_rm.code[0]) rm_join(s_rm.code), rm_sheet(RS_NONE);
        text((float)x + 28, 372, T("Playing at home, without the server?"), 14, C_SOFT, LEFT, 500);
        if (rm_button(I + 2, x + 24, 392, 330, 46, T("Home network or address"), 1, 16)) rm_wish(UW_LAN, "");
        if (rm_button(I + 3, x + 366, 392, 170, 46, T("Back"), -1, 16)) rm_sheet(RS_NONE);
        break;
    case RS_SIT:                                         /* a free table */
        x = rm_open(560, s_rm.king ? 374 : 320, fmt(T("Table %d"), s_rm.table));
        by = 360 - (s_rm.king ? 374 : 320) / 2 + 62;
        if (rm_value(I + 2, x + 24, by, 512, T("Fight"), T(s_rm.king ? "King of the table" : "Duel"))) s_rm.king ^= 1;
        text(640, (float)by + 64, T(s_rm.king ? "The winner stays, and the next in line comes." : "One fight, and the table is free again."), 14, C_SOFT, MID, 500);
        if (s_rm.king) { by += 84; const int d = rm_value(I + 3, x + 24, by, 512, T("Most wins"), fmt("%d", s_rm.wins)); s_rm.wins = (s_rm.wins + d + 9) % 10 + 1; by -= 30; }
        if (rm_button(I, x + 24, by + 88, 512, 50, T("Sit and wait"), 0, 19)) ses_ask("SIT %d %s 0 %d", s_rm.table, s_rm.king ? "K" : "D", s_rm.wins), rm_sheet(RS_NONE);
        if (rm_button(I + 1, x + 24, by + 146, 512, 50, T("Wait in training mode"), 1, 19)) ses_ask("SIT %d %s 0 %d", s_rm.table, s_rm.king ? "K" : "D", s_rm.wins), rm_sheet(RS_NONE), rm_wish(UW_TRAIN, "");
        if (rm_button(I + 4, x + 24, by + 204, 512, 40, T("Back"), -1, 16)) rm_sheet(RS_NONE);
        break;
    case RS_MINE:                                        /* waiting at one, or in its line */
        x = rm_open(480, 252, fmt(T("Table %d"), s_rm.table));
        if (rm_button(I, x + 24, 298, 432, 50, T("Wait in training mode"), 1, 19)) rm_sheet(RS_NONE), rm_wish(UW_TRAIN, "");
        if (rm_button(I + 1, x + 24, 356, 432, 46, T("Give up the place"), -1, 16)) ses_ask("STAND"), rm_sheet(RS_NONE);
        if (rm_button(I + 2, x + 24, 410, 432, 40, T("Keep waiting"), -1, 16)) rm_sheet(RS_NONE);
        break;
    case RS_WHO: {
        const char *l = rm_of(s_rm.who), *me = rm_of(om_me()); char owner[8];
        if (!l) { rm_sheet(RS_NONE); break; }
        const int mine = !strcmp(s_rm.who, om_me()), free_ = ses_int(l, 4) == 0 && me && ses_int(me, 4) == 0;
        ses_field(l, 1, a, sizeof a), ses_field(s_rm_lb.head, 2, owner, sizeof owner);
        const int own = !mine && !strcmp(owner, om_me()), h = 180 + (mine ? 0 : 56) + (own ? 56 : 0) + 24;
        x = rm_open(480, h, a);
        int y = 360 - h / 2 + 64;
        text(640, (float)y + 8, T(ses_int(l, 2) < 0 ? "Not ranked yet" : om_rank(ses_int(l, 2), ses_int(l, 3))), 15, C_GOLD, MID, 430), y += 28;
        if (!mine) { if (rm_button(I, x + 24, y, 432, 48, T(free_ ? "Challenge" : "Busy now"), free_ ? 0 : -1, 18) && free_) ses_ask("CHAL %s 0", s_rm.who), rm_sheet(RS_NONE); y += 56; }
        if (rm_button(I + 1, x + 24, y, 432, 46, T("See the profile"), 1, 16)) { rm_sheet(RS_NONE); s_from_rooms = 1, ui_player(mine ? "" : s_rm.who, 1); break; }
        y += 54;
        if (own) {
            if (rm_button(I + 2, x + 24, y, 212, 44, T(ses_int(l, 5) ? "Unmute" : "Mute"), -1, 15)) ses_ask("SILENCE %s", s_rm.who), rm_sheet(RS_NONE);
            if (rm_button(I + 3, x + 244, y, 212, 44, T("Take out of the room"), -1, 15)) ses_ask("KICK %s", s_rm.who), rm_sheet(RS_NONE);
            y += 52;
        }
        if (rm_button(I + 4, x + 24, y, 432, 38, T("Back"), -1, 15)) rm_sheet(RS_NONE);
        break;
    }
    case RS_CALL: {                                      /* friends to be called here */
        const SesBlock *b = want(SES_FRIENDS, 8000, "FRIENDS");
        int n = 0;
        x = rm_open(560, 480, T("Invite friends"));
        for (int i = 0; i < b->n && n < 7; i++) {
            const char *l = b->line[i] + 2; char id[8];
            if (!ses_int(l, 2)) continue;                /* (only who is online) */
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, a, sizeof a);
            const int left = om_call_left(id);
            if (rm_button(I + n, x + 24, 302 - 120 + n * 48, 512, 42, left ? fmt("%s: %s (%d)", a, T("Cancel"), left) : a, left ? -1 : 1, 16)) om_call(id);
            n++;
        }
        if (!n) text(640, 330, T(b->serial ? "No friend is online now." : "Loading..."), 17, C_SOFT, MID, 500);
        if (rm_button(I + 9, x + 24, 534, 512, 44, T("Back"), -1, 16)) rm_sheet(RS_NONE);
        break;
    }
    case RS_ASKED: {                                     /* somebody challenges */
        const char *l = rm_line('C', 0);
        if (!l) { rm_sheet(RS_NONE); break; }
        char id[8];
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, a, sizeof a);
        const int left = ses_int(l, 2) - (int)(now_ms() - s_rm.lb_at) / 1000;
        x = rm_open(480, 230, T("A challenge!"));
        text(640, 325, fmt(T("%s wants to fight you!"), a), 19, C_WHITE, MID, 430), text(640, 354, fmt("%d", left > 0 ? left : 0), 15, C_GOLD, MID, 0);
        if (rm_button(I, x + 24, 386, 252, 50, T("Accept"), 0, 19)) ses_ask("ACC %s", id), rm_sheet(RS_NONE);
        if (rm_button(I + 1, x + 286, 386, 170, 50, T("Refuse"), -1, 16)) ses_ask("DEC %s", id), rm_sheet(RS_NONE);
        break;
    }
    case RS_SAY: {                                       /* with a controller: ready words, one press each */
        static const char *const say[8] = {"Hello!", "Want to fight?", "Good fight!", "One more?", "That was close!", "Well played!", "Wait a moment.", "I have to go. Bye!"};
        x = rm_open(620, 360, T("Room chat"));
        for (int i = 0; i < 8; i++) if (rm_button(I + i, x + 24 + i % 2 * 290, 246 + i / 2 * 50, 282, 44, T(say[i]), 1, 16)) rm_talk(T(say[i])), rm_sheet(RS_NONE);
        if (rm_button(I + 8, x + 24, 456, 282, 44, T("Write"), 0, 16)) rm_sheet(RS_NONE), s_rm_key = 1;
        if (rm_button(I + 9, x + 314, 456, 282, 44, T("Back"), -1, 16)) rm_sheet(RS_NONE);
        break;
    }
    case RS_LEAVE:
        x = rm_open(480, 262, T("Leave the room?"));
        if (rm_button(I, x + 24, 294, 432, 48, T("Leave the room"), 0, 18)) { ses_ask("LLEAVE"), ses_forget(SES_LOBBY), memset(&s_rm_lb, 0, sizeof s_rm_lb), s_rm.room[0] = 0, s_tab = 0, rm_sheet(RS_NONE); break; }
        if (rm_button(I + 1, x + 24, 350, 432, 46, T("Go to the menu and stay in it"), 1, 16)) { rm_sheet(RS_NONE), ui_close(); break; }
        if (rm_button(I + 2, x + 24, 404, 432, 44, T("Stay here"), -1, 16)) rm_sheet(RS_NONE);
        break;
    }
}

/* ---- the bottom line: a notice, or what the buttons do */
static void rm_feet(const SlDo *k, int n, const char *right) {
    if (s_note[0] && now_ms() - s_note_at < 3800) {
        box(18, 666, 1244, 36, 10, s_note_bad ? RGB(96, 26, 26) : RGB(22, 84, 44), s_note_bad ? RGB(76, 18, 20) : RGB(16, 66, 34), 255, s_note_bad ? C_RED : C_GREEN, 1.5f);
        text(640, 685, s_note, 16, C_WHITE, MID, 1200);
    } else sl_feet(k, n, right);
}

/* ---- the list */
static void rm_two(float x, float y, const char *s, int side, int w);
static void rm_new(void) { if (!s_rm.name[0]) { char me[12]; om_name(me); snprintf(s_rm.name, sizeof s_rm.name, T("ROOM %.9s"), me); } rm_sheet(RS_MAKE); }
static void rm_list(void) {
    enum { X = 34, W = 736, H = 97 };
    static const char *const tb[4] = {"All rooms", "With a place", "Friends", "Live fights"};
    static int pick[RM_ALL];
    const int live = s_rm.filter == 3;
    const SesBlock *b = want(SES_LOBBIES, 4000, "LOBBIES"), *f = live ? want(SES_MATCHES, 4000, "MATCHES") : NULL;
    int n = 0, people = 0; char id[12], name[24], who[16], reg[4];
    static int coming;                                   /* (once the list is here, its first row is where to begin) */
    if (!b->serial) coming = 1; else if (coming) coming = 0, s_aim = !s_rm.sheet;
    for (int i = 0; i < b->n; i++) people += ses_int(b->line[i] + 2, 2);
    if (live) for (int i = 0; i < f->n && n < RM_ALL; i++) pick[n++] = i;
    else for (int i = 0; i < b->n && n < RM_ALL; i++) { const char *l = b->line[i] + 2; if (!s_rm.filter || (s_rm.filter == 1 ? ses_int(l, 2) < ses_int(l, 3) : ses_int(l, 7) > 0)) pick[n++] = i; }
    if (!s_rm.sheet && s_focus >= RI_ROW && s_focus < RI_ROW + RM_ALL) s_rm.at = s_focus - RI_ROW;
    s_rm.top -= s_rm.sheet ? 0 : s_wheel;
    if (s_rm.at >= n) s_rm.at = n ? n - 1 : 0;
    if (s_rm.top > n - RM_ROWS) s_rm.top = n - RM_ROWS;
    if (s_rm.top < 0) s_rm.top = 0;
    rm_back(8), sl_head(T("ROOMS"), fmt(T(people == 1 ? "%d open   %d player" : "%d open   %d players"), b->n, people));
    sl_panel(22, 76, 760, 584), box(X, 88, W, 38, 7, C_CELL, C_CELL, 255, 0, 0);
    sign(IN_L1, 42, 107, 12), sign(IN_R1, 762 - sign_w(IN_R1, 12), 107, 12);
    const int was = s_rm.filter;
    for (int i = 0; i < 4; i++) {
        const int x = 86 + i * 159, r = rm_hot(10 + i, x, 91, 155, 32);
        if (i == s_rm.filter) sl_side(x, 91, 155, 32, 6, 1); else box(x, 91, 155, 32, 6, C_VALUE, C_CELL, 255, 0, 0);
        text((float)x + 77, 107, T(tb[i]), 14, i == s_rm.filter ? C_WHITE : C_SOFT, MID, 146);
        if (r & W_FOCUS) lit(x, 91, 155, 32, 6);
        if (r & W_PRESS) s_rm.filter = i;
    }
    if (s_turn && !s_rm.sheet) s_rm.filter = (s_rm.filter + s_turn + 4) % 4;
    if (was != s_rm.filter) s_rm.at = s_rm.top = 0, s_aim = 1;
    const int none = !n && !live && b->serial && s_rm.filter != 2;      /* (the rooms are the players' own: often there is none yet) */
    if (none) {
        for (int i = 0; i < 7; i++) ball(402 + (float)(i - 3) * 46, 268 - 9 * (float)(3 - abs(i - 3)), 17);
        text(402, 332, T(b->n ? "No room with a place now" : "No room is open now"), 27, C_GOLD, MID, 680);
        text(402, 370, T("Open yours: everybody who comes online sees it here."), 16, C_WHITE, MID, 680);
        text(402, 394, T("You choose the rules, and who gets in."), 15, C_SOFT, MID, 680);
        if (rm_button(RI_NEW, 252, 424, 300, 54, T("Create a room"), 0, 21)) rm_new();
    }
    if (!n && !none) text(402, 380, T(!(live ? f : b)->serial ? ses_state() < 0 ? "The server could not be reached." : "Loading..." : live ? "No fights now." : s_rm.filter == 2 ? "No friend is in a room now." : "No rooms here. Create yours!"), 18, C_SOFT, MID, 640);
    char code[8] = ""; int full = 0;
    for (int i = s_rm.top; i < n && i < s_rm.top + RM_ROWS; i++) {
        const char *l = (live ? f : b)->line[pick[i]] + 2;
        const int y = 134 + (i - s_rm.top) * 103, r = rm_hot(RI_ROW + i, X, y, W, H), on = i == s_rm.at;
        if (live) {                                      /* a fight that can be watched */
            char a[12], c[12], kind[4];
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, kind, sizeof kind), ses_field(l, 2, a, sizeof a), ses_field(l, 3, c, sizeof c);
            box(X, y, W, H, 8, on ? RGB(44, 66, 104) : C_CELL, on ? RGB(24, 38, 62) : RGB(14, 20, 31), 245, 0, 0);
            for (int s = 0; s < 2; s++) {
                const int q = s ? X + 464 : X + 10;
                sl_side(q, y + 26, 262, 64, 7, s), rm_face(ses_int(l, 4 + s), s ? q + 178 : q + 3, y + 28, 0);
                text((float)(s ? q + 166 : q + 96), (float)y + 59, s ? c : a, 17, C_WHITE, s ? RIGHT : LEFT, 156);
            }
            text(X + W / 2, (float)y + 59, "VS", 27, C_GOLD, MID, 0);
            text(X + 14, (float)y + 14, T(kind[0] == 'R' ? "Ranked match" : kind[0] == 'K' ? "King of the table" : kind[0] == 'L' ? "Duel in a room" : kind[0] == 'E' ? "Sphere Hunt" : "Quick match"), 13, C_SOFT, LEFT, 300);
            text(X + W - 14, (float)y + 14, fmt(T("%d:%02d   %d watching"), ses_int(l, 6) / 60, ses_int(l, 6) % 60, ses_int(l, 7)), 13, C_RED, RIGHT, 300);
            if (r & W_PRESS) { rm_wish(UW_WATCH, id); return; }
        } else {
            const int p = ses_int(l, 2), m = ses_int(l, 3), fights = ses_int(l, 4), no = p >= m;
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, name, sizeof name), ses_field(l, 5, reg, sizeof reg), ses_field(l, 6, who, sizeof who);
            const uint32_t *t = rm_piece(s_rm.thumb, rm_scene(name, id), W, H, 1.5f, 80, 270);
            for (int k = 0; k < H; k++) for (int q = 0; q < W; q++) {
                const uint32_t base = on ? RGB(44, 66, 104) : RGB(24, 34, 52);
                U[(y + k) * UI_W + X + q] = t ? mix(base, t[k * W + q], (uint32_t)(clamp01((float)(q - 300) / 330) * 215)) | 0xFF000000u : base;
            }
            const uint32_t c = no ? C_RED : C_GREEN;
            box(X, y, W, H, 3, 0, 0, 0, RGB(74, 92, 122), 1.6f), box(X, y, 6, H, 2, c, c, 255, 0, 0), ball(X + 32, (float)y + 26, 12);
            text(X + 54, (float)y + 27, name, 21, on ? C_GOLD : C_WHITE, LEFT, 270), text(X + 54, (float)y + 52, who[0] ? who : T("Official room"), 13, C_SOFT, LEFT, 240);
            int region = 0; for (int q = 1; q < 7; q++) if (!strcmp(reg, k_regs[q])) region = q;
            { const uint32_t own = rm_hex(l, 8); const char *place = T(region ? om_region(region) : "The whole world"); text(X + 54, (float)y + 76, own ? fmt("%s   %s", place, rm_mode_name(own)) : place, 13, own ? C_GOLD : C_WHITE, LEFT, 300); }
            box(X + W - 190, y + 12, 176, 73, 7, RGB(12, 18, 30), RGB(12, 18, 30), 215, 0, 0), text(X + W - 102, (float)y + 32, fmt("%d / %d", p, m), 20, no ? C_RED : C_WHITE, MID, 0);
            box(X + W - 176, y + 47, 148, 7, 3, C_VALUE, C_VALUE, 255, 0, 0);
            if (p && m) box(X + W - 176, y + 47, p >= m ? 148 : 148 * p / m < 7 ? 7 : 148 * p / m, 7, 3, no ? C_RED : C_GOLD, no ? C_RED : RGB(236, 120, 20), 255, 0, 0);
            text(X + W - 102, (float)y + 70, no ? T("Full") : fights ? fmt(T(fights == 1 ? "%d fight now" : "%d fights now"), fights) : T("No fights"), 12, C_SOFT, MID, 164);
            if (r & W_PRESS) rm_join(id);
            if (on) snprintf(code, sizeof code, "%s", id), full = no;
        }
        if (r & W_FOCUS) lit(X, y, W, H, 6);
    }
    /* (the rows out of sight can be gone to) */
    if (!s_rm.sheet && s_rm.top > 0) { const int r = hot(RI_ROW + s_rm.top - 1, X, 128, W, 4, 0); if (r & W_FOCUS) s_rm.top--; arrow(402, 131, 1, 0, 0); }
    if (!s_rm.sheet && s_rm.top + RM_ROWS < n) { const int r = hot(RI_ROW + s_rm.top + RM_ROWS, X, 652, W, 4, 0); if (r & W_FOCUS) s_rm.top++; }

    sl_panel(792, 76, 466, 584);
    const SesBlock *v = code[0] ? want(SES_LSEE, 4000, "LSEE %s", code) : NULL;
    if (code[0]) {
        const char *l = NULL;
        for (int i = 0; i < b->n; i++) if (ses_field(b->line[i] + 2, 0, id, sizeof id), !strcmp(id, code)) l = b->line[i] + 2;
        if (l) {
            ses_field(l, 1, name, sizeof name);
            const uint32_t *t = rm_piece(s_rm.view, rm_scene(name, code), 442, 170, 2, 190, 150);
            for (int k = 0; t && k < 170; k++) for (int q = 0; q < 442; q++) U[(88 + k) * UI_W + 804 + q] = mix(t[k * 442 + q], RGB(12, 18, 30), k > 90 ? (uint32_t)((float)(k - 90) * 2.6f) : 0) | 0xFF000000u;
            rm_two(822, 242, fmt("%s: %s", rm_mode_name(rm_hex(l, 8)), rm_rules_said(rm_hex(l, 8))), LEFT, 412);
            text(822, 214, name, 25, C_GOLD, LEFT, 300), text(1232, 216, fmt("%d / %d", ses_int(l, 2), ses_int(l, 3)), 17, C_WHITE, RIGHT, 0);
        }
        int fights = 0, seen = 0, all = 0;
        for (int i = 0; i < v->n; i++) all += v->line[i][0] == 'U';
        text(808, 279, T("Fighting now"), 14, C_SOFT, LEFT, 0), text(808, 453, T("Who is in the room"), 14, C_SOFT, LEFT, 0);
        for (int i = 0; i < v->n; i++) {
            const char *q = v->line[i] + 2;
            if (v->line[i][0] == 'F' && fights < 2) {
                const int y = 294 + fights++ * 72;
                for (int s = 0; s < 2; s++) {
                    const int x = s ? 1048 : 804;
                    ses_field(q, s * 2, who, sizeof who), sl_side(x, y, 198, 64, 7, s), rm_face(ses_int(q, s * 2 + 1), s ? x + 118 : x + 2, y + 2, 1);
                    text((float)(s ? x + 112 : x + 86), (float)y + 33, who, 14, C_WHITE, s ? RIGHT : LEFT, 106);
                }
                text(1025, (float)y + 33, "VS", 19, C_GOLD, MID, 0);
            } else if (v->line[i][0] == 'U' && seen < 6) {
                const int x = 804 + seen % 3 * 148, y = 468 + seen / 3 * 34, more = seen == 5 && all > 6; seen++;
                box(x, y, 144, 29, 5, C_VALUE, C_CELL, 255, 0, 0);
                if (more) { text((float)x + 72, (float)y + 15, fmt(T("+ %d people"), all - 5), 12, C_WHITE, MID, 134); continue; }
                ses_field(q, 0, who, sizeof who), emblem(ses_int(q, 1), x + 16, y + 14, 23), text((float)x + 32, (float)y + 15, who, 12, C_WHITE, LEFT, 106);
            }
        }
        if (!fights) text(1025, 350, T(v->serial ? "Nobody is fighting. Go first!" : "Loading..."), 16, C_DIM, MID, 420);
        if (!all && v->serial) text(1025, 500, T("Nobody here yet."), 15, C_DIM, MID, 420);
        if (rm_button(RI_GO, 804, 546, 442, 48, T(full ? "The room is full" : "ENTER THE ROOM"), full ? -1 : 0, 20) && !full) rm_join(code);
    } else if (none) {                                    /* (the ready modes: one of them, and the room is almost there) */
        text(808, 104, T("Ready modes"), 15, C_GOLD, LEFT, 420);
        for (int i = 0; i < RM_MODES; i++) {
            const int y = 122 + i * 92, q = rm_hot(RI_MODE + i, 804, y, 442, 84);
            const uint32_t *t = rm_piece(s_rm.view, (i * 5 + 1) % 12, 442, 170, 2, 190, 150);
            for (int b_ = 0; b_ < 84; b_++) for (int a = 0; a < 442; a++) { const uint32_t base = q & W_FOCUS ? RGB(44, 66, 104) : RGB(24, 34, 52); U[(y + b_) * UI_W + 804 + a] = t ? mix(base, t[(b_ + 50) * 442 + a], (uint32_t)(clamp01((float)(a - 190) / 260) * 170)) | 0xFF000000u : base; }
            box(804, y, 442, 84, 3, 0, 0, 0, RGB(74, 92, 122), 1.6f), box(804, y, 6, 84, 2, S_ONE, S_ONE_, 255, 0, 0);
            text(826, (float)y + 30, T(k_modes[i].name), 20, q & W_FOCUS ? C_GOLD : C_WHITE, LEFT, 300), text(826, (float)y + 58, T(k_modes[i].about), 13, C_SOFT, LEFT, 400);
            if (q & W_FOCUS) lit(804, y, 442, 84, 6);
            if (q & W_PRESS) s_rm.rules = k_modes[i].rules, rm_new();
        }
    } else text(1025, 330, T(live ? "Choose a fight to watch." : "Choose a room, or create yours."), 17, C_SOFT, MID, 420);
    if (!none && rm_button(RI_MAKE, 804, 602, 217, 46, T("Create a room"), 1, 16)) rm_new();
    if (rm_button(RI_CODE, none ? 804 : 1029, 602, none ? 442 : 217, 46, T("I have a code"), -1, 16)) rm_sheet(RS_CODE);
    const SlDo k[] = {{IN_CROSS, -1, none ? "Choose" : live ? "Watch" : "Enter"}, {IN_L1, IN_R1, "Filter"}, {IN_TRIANGLE, -1, "Back"}};
    rm_feet(k, 3, "");
}

/* ---- inside */
/* small words in one line, or in two when they are long (the names of the ranks) */
static void rm_two(float x, float y, const char *s, int side, int w) {
    char a[240]; const char *cut = NULL;
    snprintf(a, sizeof a, "%s", s);
    if (text_w(a, 12) > (float)w) for (const char *q = a; (q = strchr(q, ' ')) != NULL; q++) if (!cut || fabsf((float)(q - a) - (float)strlen(a) / 2) < fabsf((float)(cut - a) - (float)strlen(a) / 2)) cut = q;
    if (!cut) { text(x, y, a, 12, C_SOFT, side, w); return; }
    a[cut - a] = 0;
    text(x, y - 7, a, 11, C_SOFT, side, w), text(x, y + 7, cut + 1, 11, C_SOFT, side, w);
}
static void rm_seat(int x, int y, int s, const char *name, int c, const char *say, int on) {
    enum { W = 262, H = 66 };
    if (!name[0]) {
        box(x, y, W, H, 7, on ? RGB(36, 60, 100) : RGB(18, 26, 42), on ? RGB(24, 40, 72) : RGB(14, 20, 32), 235, on ? C_GOLD : RGB(58, 74, 100), on ? 2.4f : 1.4f);
        text((float)x + W / 2, (float)y + H / 2, say, 15, on ? C_GOLD : C_DIM, MID, W - 20);
        return;
    }
    const char *u = rm_named(name);
    const int f = c >= 0 ? c : u ? ses_int(u, 7) : -1, k = u ? ses_int(u, 2) : -1, bx = s ? x + W - 85 : x + 3;
    box(x, y, W, H, 7, s ? RGB(34, 92, 178) : RGB(196, 84, 22), s ? RGB(12, 34, 84) : RGB(84, 28, 10), 255, s ? C_SKY : RGB(255, 190, 90), 1.4f);
    rm_face(f, bx, y + 2, 0);
    const float t = (float)(s ? x + W - 94 : x + 94);
    text(t, (float)y + 20, name, 17, C_WHITE, s ? RIGHT : LEFT, 156);
    emblem(k, (int)(s ? t - 13 : t + 13), y + 46, 27);
    if (u && ses_int(u, 4) == 5) text(k < 0 ? t : s ? t - 32 : t + 32, (float)y + 47, T("In training"), 12, C_GOLD, s ? RIGHT : LEFT, 124);
    else rm_two(k < 0 ? t : s ? t - 32 : t + 32, (float)y + 47, k < 0 ? T("Not ranked yet") : om_rank(k, ses_int(u, 3)), s ? RIGHT : LEFT, k < 0 ? 156 : 126);
}
static void rm_table(int i, const char *l) {
    enum { X = 34, W = 606, H = 104 };
    static const char *const st[4] = {"Table free", "Waiting for a rival", "Fighting", "About to start"};
    const int y = 88 + i * 112, n = ses_int(l, 0), state = ses_int(l, 3) & 3, shut = ses_int(l, 2), queue = ses_int(l, 10), streak = ses_int(l, 9);
    const uint32_t c = state == 0 ? C_GREEN : state == 2 ? C_RED : C_GOLD;
    char mode[4], a[12], b[12], mid[12], say[96];
    int seat, mine = rm_my_table(&seat);
    ses_field(l, 1, mode, sizeof mode), ses_field(l, 4, a, sizeof a), ses_field(l, 5, b, sizeof b), ses_field(l, 8, mid, sizeof mid);
    const int king = mode[0] == 'K', r = rm_hot(RI_TABLE + i, X, y, W, H), on = r & W_FOCUS;
    box(X, y, W, H, 9, on ? RGB(44, 66, 104) : C_CELL, on ? RGB(24, 38, 62) : RGB(14, 20, 31), 245, 0, 0);
    if (on) lit(X, y, W, H, 9);
    disc(X + 19, (float)y + 15, 11, RGB(255, 214, 90), RGB(236, 120, 20), RGB(96, 34, 6), 2), text(X + 19, (float)y + 15, fmt("%d", n), 13, C_WHITE, MID, 0);
    const char *kind = T(!state ? "Free table" : king ? "King of the table" : "Duel");
    text(X + 38, (float)y + 16, kind, 14, C_WHITE, LEFT, 200);
    float sx = X + 48 + text_w(kind, 14);
    if (shut) rm_lock((int)sx, y + 14), sx += 24;
    for (int k = 0; k < streak && k < 5; k++) star(sx + 6 + (float)k * 16, (float)y + 14, 7, C_GOLD);
    int at = 0;
    if (queue) at += snprintf(say + at, sizeof say - (size_t)at, T("%d in line"), queue), at += snprintf(say + at, sizeof say - (size_t)at, "   ");
    at += snprintf(say + at, sizeof say - (size_t)at, "%s", T(st[state]));
    if (state == 2) { const int s = ses_int(l, 7) + (int)(now_ms() - s_rm.lb_at) / 1000; at += snprintf(say + at, sizeof say - (size_t)at, "   %d:%02d", s / 60, s % 60); if (ses_int(l, 6)) snprintf(say + at, sizeof say - (size_t)at, T("   %d watching"), ses_int(l, 6)); }
    const float w = fminf(text_w(say, 13), 330);
    disc(X + W - 26 - w, (float)y + 15, 4, c, c, 0, 0), text(X + W - 14, (float)y + 16, say, 13, c, RIGHT, 330);
    const int can = !mine && !shut;
    rm_seat(X + 8, y + 31, 0, a, ses_int(l, 12), T(can ? "Sit and wait" : ""), on && can && !a[0]);
    rm_seat(X + W - 270, y + 31, 1, b, ses_int(l, 13), a[0] ? T(mine == n ? "Waiting..." : can ? king ? "Get in line" : "Fight here!" : "") : "", on && a[0] && !b[0] && can);
    if (mine == n && state == 1 && a[0] && !b[0] && rm_button(RI_TRAIN, X + W - 270, y + 31, 262, 66, T("Wait in training mode"), 1, 16)) { s_rm.table = n, rm_wish(UW_TRAIN, ""); return; }
    text(X + W / 2, (float)y + 64, "VS", 27, a[0] && b[0] ? C_GOLD : RGB(70, 86, 114), MID, 0);
    if (!(r & W_PRESS)) return;
    s_rm.table = n;
    if (mine == n) { if (state == 1) rm_sheet(RS_MINE); }
    else if (state == 2 && !king) { if (ses_int(l, 11)) rm_wish(UW_WATCH, mid); else note(1, T("This one can't be watched now.")); }
    else if (mine) note(1, T("You already have a place at a table."));
    else if (shut) note(1, T("That table is private."));
    else if (!state) rm_sheet(RS_SIT);
    else if (king && state == 2) rm_sheet(RS_EXIT);      /* (watch, or get in line) */
    else ses_ask("SIT %d D 0 0", n);
}
static void rm_king(void) {                              /* a king's fight: to watch it, or to get in line */
    const char *l = NULL; char mid[12];
    for (int i = 0; (l = rm_line('S', i)) && ses_int(l, 0) != s_rm.table; i++) {}
    if (!l) { rm_sheet(RS_NONE); return; }
    ses_field(l, 8, mid, sizeof mid);
    const int x = rm_open(480, 252, fmt(T("Table %d"), s_rm.table));
    if (rm_button(RI_SHEET, x + 24, 298, 432, 50, T("Get in line"), 0, 19)) ses_ask("SIT %d K 0 0", s_rm.table), rm_sheet(RS_NONE);
    if (rm_button(RI_SHEET + 1, x + 24, 356, 432, 46, T(ses_int(l, 11) ? "Watch" : "This one can't be watched now."), ses_int(l, 11) ? 1 : -1, 16) && ses_int(l, 11)) { rm_sheet(RS_NONE), rm_wish(UW_WATCH, mid); return; }
    if (rm_button(RI_SHEET + 2, x + 24, 410, 432, 40, T("Back"), -1, 16)) rm_sheet(RS_NONE);
}
static void rm_chat(void) {
    enum { LINES = 7, LEAD = 24, X = 686, TW_ = 550 };
    typedef struct { const RmSay *s; int first; float x; char t[104]; } Row;
    static Row row[RM_RING * 4]; static char mine[100];
    int n = 0;
    sl_panel(662, 378, 596, 282), sl_side(674, 390, 572, 30, 7, 0), text(688, 406, T("Room chat"), 16, C_WHITE, LEFT, 0);
    box(674, 424, 572, 180, 7, C_CELL, RGB(12, 18, 28), 255, 0, 0);
    for (int i = 0; i < s_rm.says && n < RM_RING * 4 - 6; i++) {      /* cut at the spaces, the first line after the name */
        const RmSay *s = &s_rm.say[i]; const char *p = s->t; int first = 1;
        do {
            Row *o = &row[n++]; float at = s->kind ? 0 : first ? 62 + text_w(s->name, 14) : 52;
            int end = 0, best = 0;
            for (;; end++) {
                if (p[end] && p[end] != ' ') continue;
                snprintf(o->t, sizeof o->t, "%.*s", end, p);
                if (text_w(o->t, 14) > TW_ - at) break;
                best = end;
                if (!p[end]) break;
            }
            if (!best) for (best = 1; p[best]; best++) { snprintf(o->t, sizeof o->t, "%.*s", best + 1, p); if (text_w(o->t, 14) > TW_ - at) break; }      /* (a word as long as the line) */
            snprintf(o->t, sizeof o->t, "%.*s", best, p), o->s = s, o->first = first, o->x = at, first = 0, p += best;
            while (*p == ' ') p++;
        } while (*p && n < RM_RING * 4 - 1);
    }
    if (!s_rm.sheet && s_wheel && s_mx_x > 662 && s_mx_y > 378) s_rm.up += s_wheel;
    if (s_rm.up > n - LINES) s_rm.up = n - LINES;
    if (s_rm.up < 0) s_rm.up = 0;
    if (!n) text(960, 514, T("Nobody said anything yet."), 15, C_DIM, MID, 540);
    int from = n - LINES - s_rm.up; if (from < 0) from = 0;
    for (int i = from; i < n && i < from + LINES; i++) {
        const Row *o = &row[i]; const float y = 441 + (float)((i - from) * LEAD);
        if (o->s->kind) { text(960, y, o->t, 13, C_GOLD, MID, 550); continue; }
        if (o->first) text(X, y, o->s->at, 11, C_DIM, LEFT, 0), text(X + 52, y, o->s->name, 14, strcmp(o->s->id, om_me()) ? C_SKY : C_GOLD, LEFT, 0);
        text(X + o->x, y, o->t, 14, C_WHITE, LEFT, 0);
    }
    if (rm_write(3, RI_CHAT, 674, 610, 450, 38, mine, 80, 2, T("Write here..."))) {
        if (mine[0]) rm_talk(mine), mine[0] = 0;
#ifndef __SWITCH__
        s_edit.on = 1, s_edit.t[0] = 0, s_edit.raw = 2;      /* (on to the next line) */
#endif
        s_focus = RI_CHAT;
    }
    if (rm_button(RI_SEND, 1130, 610, 116, 38, T("Send"), 1, 15) && mine[0]) rm_talk(mine), mine[0] = 0;
}
static void rm_inside(void) {
    static const char *const st[6] = {"Available", "Fighting", "Watching", "In line", "Away", "In training"};
    const uint32_t col[6] = {C_GREEN, C_RED, C_SKY, C_GOLD, C_DIM, C_GOLD};
    const char *h = s_rm_lb.head, *l; char code[8], name[24], owner[8], id[8], n[12], a[12], b[12];
    ses_field(h, 0, code, sizeof code), ses_field(h, 1, name, sizeof name), ses_field(h, 2, owner, sizeof owner);
    if (!code[0]) {                                      /* (coming, or the connection fell) */
        rm_back(0), sl_head(T("ROOMS"), ""), sl_panel(340, 280, 600, 160), text(640, 360, T(ses_state() == 2 ? "Entering the room..." : "Connecting again..."), 21, C_WHITE, MID, 560);
        if (ses_state() == 2 && s_rm.gone_at && now_ms() - s_rm.gone_at > 4000) s_tab = 0, s_rm.room[0] = 0, note(1, T("You are not in the room anymore."));
        hot(RI_SHEET, 640, 700, 1, 1, 0);
        const SlDo k[] = {{IN_TRIANGLE, -1, "Back"}}; rm_feet(k, 1, "");
        return;
    }
    if (!s_rm.sheet && rm_line('C', 0) && s_edit.on != 1) rm_sheet(RS_ASKED);
    rm_back(rm_scene(name, code)), sl_head(name, fmt("%s   %s  %s", T(ses_int(h, 5) ? "Private room" : "Public room"), T("Code"), code));
    if (rm_button(RI_RULES, 408, 25, 210, 32, !strcmp(owner, om_me()) ? T("Room settings") : rm_mode(rm_hex(h, 8)) < 0 ? T("Own rules") : fmt("%s: %s", T("Rules"), rm_mode_name(rm_hex(h, 8))), !strcmp(owner, om_me()) || rm_hex(h, 8) ? 0 : -1, 14)) s_rm.making = 0, s_rm.draft = rm_hex(h, 8), s_rm.draft_shut = ses_int(h, 5), rm_sheet(RS_RULES);
    if (rm_button(RI_CALL, 626, 25, 130, 32, T("Invite"), -1, 14)) rm_sheet(RS_CALL);
    if (rm_button(RI_LEAVE, 764, 25, 106, 32, T("Leave"), -1, 14)) rm_sheet(RS_LEAVE);
    sl_panel(22, 76, 630, 584);
    for (int i = 0; i < RM_TABLES && (l = rm_line('S', i)); i++) rm_table(i, l);
    sl_panel(662, 76, 596, 294), sl_side(674, 88, 572, 32, 7, 1), text(688, 105, T("Players"), 16, C_WHITE, LEFT, 0), text(1234, 105, fmt("%d / %d", ses_int(h, 3), ses_int(h, 4)), 16, C_WHITE, RIGHT, 0);
    for (int i = 0; i < RM_PEOPLE; i++) {
        const int x = 674 + i / 8 * 288, y = 126 + i % 8 * 29;
        l = rm_line('U', i);
        if (!l) { if (i < ses_int(h, 4)) box(x, y, 284, 27, 5, 0, 0, 0, RGB(44, 56, 78), 1.2f); continue; }
        ses_field(l, 0, id, sizeof id), ses_field(l, 1, n, sizeof n);
        const int me = !strcmp(id, om_me()), r = rm_hot(RI_WHO + i, x, y, 284, 27), k = ses_int(l, 2), ms = ses_int(l, 6);
        int s = ses_int(l, 4); const char *say = T(st[s < 0 || s > 5 ? 0 : s]), *q;
        if (s < 0 || s > 5) s = 0;
        if (s == 3) for (int j = 0; (q = rm_line('S', j)); j++) if (ses_field(q, 4, a, sizeof a), ses_field(q, 5, b, sizeof b), !strcmp(a, n) || !strcmp(b, n)) say = fmt(T("At table %d"), ses_int(q, 0));
        box(x, y, 284, 27, 5, me ? RGB(58, 84, 126) : C_VALUE, me ? RGB(36, 54, 86) : C_CELL, 255, 0, 0), emblem(k, x + 16, y + 13, 23);
        text((float)x + 32, (float)y + 14, n, 14, me ? C_GOLD : C_WHITE, LEFT, 122);
        if (!strcmp(id, owner)) star((float)x + 39 + fminf(text_w(n, 14), 122), (float)y + 13, 6, C_GOLD);
        text((float)x + 254, (float)y + 14, say, 11, col[s], RIGHT, 88), rm_signal(x + 260, y + 14, ms);
        if (r & W_FOCUS) lit(x, y, 284, 27, 5);
        if (r & W_PRESS) snprintf(s_rm.who, sizeof s_rm.who, "%s", id), rm_sheet(RS_WHO);
    }
    rm_chat();
    if (s_turn && !s_rm.sheet) { const int z = s_focus >= RI_CHAT && s_focus <= RI_SEND ? 2 : s_focus >= RI_WHO && s_focus < RI_CHAT ? 1 : 0; s_focus = (const int[3]){RI_TABLE, RI_WHO, RI_CHAT}[(z + s_turn + 3) % 3]; }
    const char *me = rm_of(om_me()); const int ms = me ? ses_int(me, 6) : 0;
    const SlDo k[] = {{IN_CROSS, -1, "Choose"}, {IN_L1, IN_R1, "Tables, players, chat"}, {IN_TRIANGLE, -1, "Leave"}}, w[] = {{IN_CROSS, -1, "Send"}, {IN_TRIANGLE, -1, "Stop writing"}};
    s_sign_typing = s_edit.on == 1;
    rm_feet(s_edit.on == 1 && s_rm_of == 3 ? w : k, s_edit.on == 1 && s_rm_of == 3 ? 2 : 3, ms > 0 ? fmt("Ping %d ms", ms) : "");
    s_sign_typing = 0;
}
/* the two who are about to fight, over the room; watching: the two to be watched */
static void rm_found(int there) {
    char a[12] = "", b[12] = ""; const char *l;
    const int watch = np_watching(), n = rm_my_table(NULL);
    if (watch && there == 2) snprintf(a, sizeof a, "%s", np_player(0)), snprintf(b, sizeof b, "%s", np_player(1));
    else if (!watch) for (int i = 0; (l = rm_line('S', i)); i++) if (ses_int(l, 0) == n) ses_field(l, 4, a, sizeof a), ses_field(l, 5, b, sizeof b);
    const int x = rm_open(820, 344, watch ? T("Going to watch") : T("Rival found!")), c = 640;
    for (int s = 0; s < 2; s++) {
        const char *who = s ? b : a, *u = who[0] ? rm_named(who) : NULL; const int q = s ? x + 456 : x + 24, k = u ? ses_int(u, 2) : -1;
        sl_side(q, 262, 340, 104, 9, s), rm_face(u ? ses_int(u, 7) : -1, s ? q + 250 : q + 8, 282, 0);
        const float t = (float)(s ? q + 238 : q + 102);
        text(t, k < 0 ? 314 : 300, who[0] ? who : "...", 25, C_WHITE, s ? RIGHT : LEFT, 220);
        if (k >= 0) emblem(k, (int)(s ? t - 16 : t + 16), 338, 34), text(s ? t - 40 : t + 40, 339, om_rank(k, ses_int(u, 3)), 14, C_WHITE, s ? RIGHT : LEFT, 180);
    }
    text((float)c, 314, "VS", 38, C_GOLD, MID, 0);
    const uint32_t own = rm_hex(s_rm_lb.head, 8);
    text((float)c, 396, own ? fmt("%s: %s", rm_mode_name(own), rm_rules_said(own)) : watch ? "" : T("Server rules: 5 health bars each"), 16, C_SOFT, MID, 760);
    text((float)c, 428, there == 2 ? T(watch ? "The fight is about to start!" : "Get ready!") : fmt("%s%.*s", T(watch ? "Going there" : "Waiting for both players"), (int)(now_ms() / 400 % 4), "..."), 20, there == 2 ? C_GOLD : C_WHITE, MID, 760);
    if (rm_button(RI_SHEET, c - 120, 462, 240, 44, T("Cancel"), -1, 16)) rm_wish(UW_CANCEL, "");
}
/* the notice over the training: waiting, and that he came */
static void rm_waiting(const OmWait *o, int y, uint32_t now) {
    char s[96]; const int secs = (int)(now - o->since) / 1000, w = 440, x = 640 - w / 2;
    snprintf(s, sizeof s, "%s%.*s", o->table < 0 ? T("Connecting again") : T(o->table || secs < 3 ? "Waiting for a rival" : "Waiting in line"), (int)(now / 400 % 4), "...");
    box(x, y, w, 40, 10, RGB(26, 38, 60), RGB(13, 19, 32), 232, RGB(240, 110, 24), 2.2f);
    ball(x + 24, (float)y + 20, 12);
    text((float)x + 46, (float)y + 21, s, 17, C_WHITE, LEFT, 210);
    if (o->table > 0) text((float)x + 352, (float)y + 21, fmt(T("Table %d"), o->table), 14, C_SOFT, RIGHT, 100);
    text((float)(x + w) - 16, (float)y + 21, fmt("%d:%02d", secs / 60, secs % 60), 17, C_GOLD, RIGHT, 0);
}
static void rm_arrival(const OmWait *o, int y) {
    const int w = 540, h = 92, x = 640 - w / 2;
    sl_panel(x, y, w, h), sl_side(x + 10, y + 10, w - 20, h - 20, 8, 1);
    rm_face(o->face, x + 14, y + 14, 0);
    text((float)x + 110, (float)y + 34, fmt(T("%s is here!"), o->who[0] ? o->who : T("Your rival")), 25, C_WHITE, LEFT, 330);
    text((float)x + 110, (float)y + 64, T("The fight is about to start!"), 16, RGB(214, 230, 255), LEFT, 330);
    text((float)(x + w) - 44, (float)y + 47, fmt("%d", o->count), 46, C_GOLD, MID, 0);
}
static void rooms(void) {
    if (s_tab == 2) s_tab = 0, s_rm.filter = 3;          /* (back from a watching) */
    rm_hear();
    if (s_rm_lb.head[0] && s_tab == 0 && s_rm.wanted[0]) s_tab = 1, s_rm.wanted[0] = 0, s_aim = 1;
    if (s_rm_lb.head[0] && s_tab == 0) s_tab = 1, s_aim = 1;      /* (one room at a time) */
    const int found = om_found();
    if (found && s_rm.sheet != RS_FOUND) s_edit.on = s_edit.raw = 0, rm_sheet(RS_FOUND);
    if (!found && s_rm.sheet == RS_FOUND) rm_sheet(RS_NONE);
    if (s_tab) rm_inside(); else rm_list();
    if (s_page != UI_ROOMS) return;
    if (s_rm.sheet == RS_FOUND) { rm_found(found); return; }
    if (s_rm.sheet == RS_EXIT) rm_king(); else if (s_rm.sheet) rm_sheets();
    if (s_rm.sheet && s_note[0] && now_ms() - s_note_at < 3800) rm_feet(NULL, 0, "");
}
static int rooms_back(void) {                            /* 1: Back had something to do in here */
    if (s_rm.sheet == RS_FOUND) { rm_wish(UW_CANCEL, ""); return 1; }
    if (s_rm.sheet == RS_RULES && s_rm.making) { rm_sheet(RS_MAKE); return 1; }
    if (s_rm.sheet) { if (s_rm.sheet == RS_ASKED) { char id[8]; const char *l = rm_line('C', 0); if (l) ses_field(l, 0, id, sizeof id), ses_ask("DEC %s", id); } rm_sheet(RS_NONE); return 1; }
    if (s_tab && s_rm_lb.head[0]) { rm_sheet(RS_LEAVE); return 1; }
    return 0;
}
static int rooms_said(const char *l) {                   /* the server's answers that are the rooms'; 1: it was one */
    static const struct { const char *word, *say; } no[] = {
        {"GONE", "It is not there anymore."}, {"BUSY", "Somebody is busy."}, {"FULL", "There is no place left."}, {"KICKED", "You can't go in there anymore."}, {"TWICE", "You already challenged them."},
        {"PRIVATE", "That table is private."}, {"MANY", "Too many challenges waiting for an answer."}, {"NOSTATION", "Every table is taken."}, {"DECLINED", "They said no this time."}, {"SPAM", "Slow down a little!"},
        {"SILENCED", "The room's owner muted you."}, {"NAME", "That name won't do."}, {"OLD", "This room's rules need the newest version of the game."}, {"BAD", "That can't be done now."}};
    if (!strncmp(l, "LX KICKED", 9)) { note(1, T("The owner took you out of the room.")); s_tab = 0; return 1; }
    if (!strncmp(l, "OK CHAL", 7)) { note(0, T("Challenge sent! Let's see what they say!")); return 1; }
    if (!strncmp(l, "OK LSET", 7)) { note(0, T("The room is as you chose!")); return 1; }
    if (!strncmp(l, "OK INV", 6)) { note(0, T("They got your invitation!")); return 1; }
    if (!strncmp(l, "OK ", 3)) return !strncmp(l, "OK SIT", 6) || !strncmp(l, "OK STAND", 8) || !strncmp(l, "OK UNINV", 8) || !strncmp(l, "OK TRAIN", 8);
    if (strncmp(l, "NO ", 3)) return 0;
    for (unsigned i = 0; i < sizeof no / sizeof *no; i++) if (!strncmp(l + 3, no[i].word, strlen(no[i].word))) { note(1, T(no[i].say)), om_call_failed(); return 1; }
    return 0;
}
