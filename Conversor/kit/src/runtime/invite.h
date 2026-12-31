/* A friend's invitation (online_menu.c): it comes wherever the game is, by the menus' connection, and is said in a small card over
   the picture (thor/ui_invite.h) for as long as the server says it stands. L3 accepts and R3 shows more, then refuses; the server puts
   the two in one room and says so to both (INVGO), and each game goes to its rooms by itself, from a fight too. */
static struct {
    volatile int ring, open, sent, go;       /* sent: accepted, the server's word is waited for; go: to the rooms */
    uint32_t at, ms, press, told, from, rang;      /* press: L3 went down in a fight, where it has to be held; told: a card that only says something */
    int fight, jumped, n, size, priv, face, rank, level;
    uint32_t rules;
    char id[12], who[12], lobby[16], say[96];
    float bx[2][4];                          /* where the card's two buttons were drawn, for a finger or the mouse */
} s_iv;
static struct { char id[12]; uint32_t at; } s_call[6];       /* whom this one calls */
enum { IV_MS = 15000, IV_HOLD = 700, IV_SAID = 3200 };
static uint32_t iv_now(void) { return (uint32_t)(plat_time_us() / 1000u) | 1u; }

int om_call_left(const char *id) {
    for (int i = 0; i < 6; i++) if (s_call[i].at && !strcmp(s_call[i].id, id)) { const int left = IV_MS - (int)(iv_now() - s_call[i].at); if (left > 0) return left / 1000 + 1; s_call[i].at = 0; }
    return 0;
}
static void iv_uncall(const char *id) { for (int i = 0; i < 6; i++) if (!strcmp(s_call[i].id, id)) s_call[i].at = 0; }
void om_call(const char *id) {               /* calls them, or takes it back */
    if (om_call_left(id)) { iv_uncall(id); ses_ask("UNINV %s", id); return; }
    int k = 0;
    for (int i = 0; i < 6; i++) if (!s_call[i].at || (s_call[k].at && (int32_t)(s_call[i].at - s_call[k].at) < 0)) { k = i; if (!s_call[i].at) break; }
    snprintf(s_call[k].id, sizeof s_call[k].id, "%s", id), s_call[k].at = iv_now();
    ses_ask("INV %s", id);
}
void om_call_failed(void) {                  /* (the server said NO just after) */
    int k = -1;
    for (int i = 0; i < 6; i++) if (s_call[i].at && iv_now() - s_call[i].at < 3000 && (k < 0 || (int32_t)(s_call[i].at - s_call[k].at) > 0)) k = i;
    if (k >= 0) s_call[k].at = 0;
}

static void iv_say(const char *fmt, const char *who) { snprintf(s_iv.say, sizeof s_iv.say, tr(fmt), who); s_iv.told = iv_now(); sfx_play(SFX_BACK); }
static void iv_answer(int yes) {
    if (!s_iv.ring || s_iv.sent) return;
    ses_ask(yes ? "INVYES %s" : "INVNO %s", s_iv.id);
    sfx_play(yes ? SFX_OK : SFX_BACK);
    if (yes) s_iv.sent = 1, s_iv.at = iv_now(); else s_iv.ring = 0;
    s_iv.press = 0;
}
/* the two buttons, each time they are read: 1 accept, 2 the details and then refuse. 1: they are the card's now, not the game's */
int om_invite_pad(uint32_t b) {
    static uint32_t was;
    const uint32_t new_ = b & ~was;
    was = b;
    if (!s_iv.ring || s_iv.sent || iv_now() - s_iv.at < 350) { s_iv.press = 0; return s_iv.ring; }      /* (pressed for something else as it came) */
    if (new_ & 1) { if (s_iv.fight) s_iv.press = iv_now(); else iv_answer(1); }
    else if (!(b & 1)) s_iv.press = 0;
    else if (s_iv.press && iv_now() - s_iv.press >= IV_HOLD) iv_answer(1);
    if (new_ & 2 && s_iv.ring && !s_iv.sent) { if (s_iv.open) iv_answer(0); else s_iv.open = 1; }
    return !s_iv.fight;
}
int om_invite_point(float x, float y, int hit) {     /* 0 to 1 over the picture; 1: it is on the card's buttons */
    if (!s_iv.ring || s_iv.sent) return 0;
    for (int i = 0; i < 2; i++) if (x * 1280 >= s_iv.bx[i][0] && x * 1280 < s_iv.bx[i][0] + s_iv.bx[i][2] && y * 720 >= s_iv.bx[i][1] && y * 720 < s_iv.bx[i][1] + s_iv.bx[i][3]) {
        if (hit && iv_now() - s_iv.at >= 350) { if (!i) iv_answer(1); else if (s_iv.open) iv_answer(0); else s_iv.open = 1; }
        return 1;
    }
    return 0;
}
void om_invite_place(int i, int x, int y, int w, int h) { s_iv.bx[i][0] = (float)x, s_iv.bx[i][1] = (float)y, s_iv.bx[i][2] = (float)w, s_iv.bx[i][3] = (float)h; }
int om_invite(OmInvite *o) {
    memset(o, 0, sizeof *o);
    const uint32_t now = iv_now();
    if (s_iv.ring) {
        const int left = (int)s_iv.ms - (int)(now - s_iv.at);
        o->kind = s_iv.sent ? 2 : 1, o->left = left > 0 && !s_iv.sent ? left : 0, o->all = (int)s_iv.ms, o->since = now - s_iv.from;
        o->open = s_iv.open, o->fight = s_iv.fight, o->hold = s_iv.press ? (float)(now - s_iv.press) / IV_HOLD : 0;
        o->n = s_iv.n, o->size = s_iv.size, o->priv = s_iv.priv, o->rules = s_iv.rules, o->face = s_iv.face, o->rank = s_iv.rank, o->level = s_iv.level;
        snprintf(o->who, sizeof o->who, "%s", s_iv.who), snprintf(o->lobby, sizeof o->lobby, "%s", s_iv.lobby);
        return 1;
    }
    if (s_iv.told && now - s_iv.told < IV_SAID) { o->kind = 3, o->since = now - s_iv.told, snprintf(o->say, sizeof o->say, "%s", s_iv.say); return 1; }
    return 0;
}

static void iv_come(const char *l) {         /* code|name|room|id|people|places|rules|private|face|rank|level|seconds */
    char t[16];
    if (s_iv.ring || s_iv.go) return;        /* (one at a time) */
    ses_field(l, 1, s_iv.who, sizeof s_iv.who), ses_field(l, 2, s_iv.lobby, sizeof s_iv.lobby), ses_field(l, 3, s_iv.id, sizeof s_iv.id), ses_field(l, 6, t, sizeof t);
    if (!s_iv.id[0]) return;
    s_iv.n = ses_int(l, 4), s_iv.size = ses_int(l, 5), s_iv.rules = (uint32_t)strtoul(t, NULL, 16), s_iv.priv = ses_int(l, 7), s_iv.face = ses_int(l, 8), s_iv.rank = ses_int(l, 9), s_iv.level = ses_int(l, 10);
    s_iv.ms = (uint32_t)ses_int(l, 11) * 1000u;
    if (s_iv.ms < 3000 || s_iv.ms > 60000) s_iv.ms = IV_MS;
    s_iv.open = s_iv.sent = 0, s_iv.press = s_iv.told = 0, s_iv.at = s_iv.from = iv_now(), s_iv.ring = 1;
    sfx_play(SFX_CALL), s_iv.rang = s_iv.at;
}
/* each step of the game */
static void invite_step(uint8_t *m, int fight) {
    char l[160], id[12], who[12];
    s_iv.fight = fight;
    if (s_iv.rang && iv_now() - s_iv.rang >= 230) { s_iv.rang = 0; if (s_iv.ring && !s_iv.sent) sfx_play(SFX_CALL); }
    while (ses_call(l, sizeof l)) {
        const char *p = strchr(l, ' ') ? strchr(l, ' ') + 1 : "";
        ses_field(p, 0, id, sizeof id), ses_field(p, 1, who, sizeof who);
        if (!strncmp(l, "INV ", 4)) iv_come(p);
        else if (!strncmp(l, "INVNO ", 6)) { if (om_call_left(id)) iv_say("%s refused the invitation.", who); iv_uncall(id); }
        else if (!strncmp(l, "INVOFF ", 7)) { if (s_iv.ring && !strcmp(id, s_iv.id)) { iv_say(s_iv.sent ? "The invitation of %s is over." : "%s took the invitation back.", s_iv.who); s_iv.ring = 0; } }
        else if (!strncmp(l, "INVGO ", 6)) { iv_uncall(id), s_iv.ring = 0, s_iv.told = 0, s_iv.jumped = 0; if (!netplay_active()) s_iv.go = (int)(g_frame_count | 1u); rt_log("invite: to the room with %s", who); }
    }
    if (s_iv.ring && iv_now() - s_iv.at > (s_iv.sent ? 6000u : s_iv.ms)) s_iv.ring = 0;
    if (!s_iv.go) return;
    if ((int32_t)(g_frame_count - (uint32_t)s_iv.go) > 3600 || netplay_active()) { s_iv.go = 0; return; }
    if (fight) s_iv.jumped = (int)(g_frame_count | 1u);      /* (left by its own pause, which goes to the main menu by itself: a second way there at the same time hangs the load) */
    int menu = 0;
    for (uint32_t i = 0, n = rd(0x4acd58u); i < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; n = rd((n & 0x1FFFFFFu) + 0x28u), i++) menu |= rd((n & 0x1FFFFFFu) + 0x1cu) == 0x2c5800u;
    if (!menu && !fight && !s_tr.on && (!s_iv.jumped || g_frame_count - (uint32_t)s_iv.jumped > 600u) && rd(GPA(0x721c)) == 0xFFFFFFFFu) s_iv.jumped = (int)g_frame_count, m[0x5c0c90u + 0x71u] = 1, m[0x5c0c90u + 0x72u] = 5;      /* (as the way back of the rooms' training) */
    if (s_tr.on) s_tr.quit = 1;
}
/* the main menu is there: into the rooms */
static int invite_enter(void) {
    if (!s_iv.go) return 0;
    const int st = np_state();
    s_iv.go = 0;
    if (st == NP_CONNECTED || st == NP_PLAYING) return 0;
    np_cancel();
    s_local = 0, s_gone = 0, s_rooms_back = s_hunt = s_asked_lobby = 0, s_depth = 0;
    ses_on(1);
    show(PG_ONLINE, 0, 0);
    ui_open(UI_ROOMS, 1, 1);
    return 1;
}
