/* Training mode: hide the fight's status text and keep the input history and the frame meter. */
#include "trainhud.h"
#include "rt.h"
#include "target.h"
#include "config.h"
void og_sound(CPU *restrict c, uint8_t *restrict m, int n);      /* runtime/online_gfx.c */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define F_BASE 0x800u
#define F_SIZE 0x20d0u
#define F_STATE 0xcbcu
#define F_BOXES 0xab0u
#define F_HEALTH 0x1850u
#define F_POS 0x40u
#define F_PAD 0x13d4u
#define F_CTRL 0x1d74u
#define F_INV 0x207eu
#define TH_REC 1200

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static ThView s_view;
static uint8_t s_guard[2];
/* what each side is doing, for the meter */
static struct { int kind, state, from, start, active, recover, boxed, seg, freed, armed, grab; uint32_t step; } s_act[2];
static int s_cells, s_idle, s_contact, s_step;
static float s_hp[2];
static int s_live, s_paused, s_kept, s_list_up, s_gone;
static int s_page, s_sel, s_open, s_invuln = 1, s_recording, s_playing, s_reversal, s_block, s_resume;
static uint16_t s_menu_prev;
static int8_t s_keys[8];                    /* the pause's keys of this step: down or up, right or left, yes, start, back */
static int s_take_n, s_play_i, s_play_once, s_rev_n, s_block_hold, s_free_n, s_was_stun;
static uint16_t s_prev, s_rec_b[TH_REC], s_dummy_b;
static uint8_t s_rec_st[TH_REC][4], s_dummy_st[4] = {0x80, 0x80, 0x80, 0x80}, s_phys_st[4] = {0x80, 0x80, 0x80, 0x80};
static int16_t s_pad_was;
static int s_pad_saved;
static uint32_t s_ctrl;
static float s_home[2][3];
static int s_home_ok;
static volatile int s_drive;

static uint32_t rd32(const uint8_t *m, uint32_t a) {
    uint32_t v;
    memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 4);
    return v;
}
static uint16_t rd16(const uint8_t *m, uint32_t a) {
    uint16_t v;
    memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 2);
    return v;
}
static float rdf(const uint8_t *m, uint32_t a) {
    float v;
    memcpy(&v, m + (a & (IW_RAM_SIZE - 1u)), 4);
    return v;
}
static void wr16(uint8_t *m, uint32_t a, uint16_t v) {
    memcpy(m + (a & (IW_RAM_SIZE - 1u)), &v, 2);
}
static void wrf(uint8_t *m, uint32_t a, float v) {
    memcpy(m + (a & (IW_RAM_SIZE - 1u)), &v, 4);
}
static uint8_t rdb(const uint8_t *m, uint32_t a) {
    return m[a & (IW_RAM_SIZE - 1u)];
}

uint32_t plat_pad_buttons(void);
void plat_pad_sticks(uint8_t out[4]);

static int train_task(const uint8_t *m) {
    uint32_t n, v;
    memcpy(&n, m + 0x4acd58u, 4);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++) {
        memcpy(&v, m + ((n + 0x1cu) & 0x1FFFFFFu), 4);
        if (v == 0x255c30u) return 1;
        memcpy(&n, m + ((n + 0x28u) & 0x1FFFFFFu), 4);
    }
    return 0;
}

static int training_fight(const uint8_t *m, int fight) {
    (void)fight;
    return train_task(m);
}

static uint32_t fighter(const uint8_t *m, int side) {
    uint32_t base = rd32(m, IW_GP - 0x7380u);
    if (base < 0x100000u || base > IW_RAM_SIZE - 0x9000u) return 0;
    return base + F_BASE + F_SIZE * (uint32_t)side;
}

static int side_of_who(const uint8_t *m, uint32_t who) {
    uint32_t p1 = fighter(m, 0);
    if (!p1) return -1;
    if (who == p1) return 0;
    if (who == p1 + F_SIZE) return 1;
    return -1;
}

static uint16_t stick_ways(uint8_t x, uint8_t y) {
    return (uint16_t)((y < 0x50 ? 0x1000 : 0) | (x > 0xb0 ? 0x2000 : 0) | (y > 0xb0 ? 0x4000 : 0) | (x < 0x50 ? 0x8000 : 0));
}

/* Held buttons. The port speaks its own bits; the game's record at +0x0c is the PS2 order, a step late.
   Seen in the training fight: right 0x0020, cross 0x4000, square 0x8000. */
static uint16_t pad_held(const uint8_t *m, int side) {
    if (side == 0) return (uint16_t)plat_pad_buttons();
    uint32_t rec = 0x4ad6c0u + 0xbcu * (uint32_t)side;
    uint16_t g = rd16(m, rec + 0x0cu), v = 0;
    if (g & 0x0010) v |= 0x1000;
    if (g & 0x0020) v |= 0x2000;
    if (g & 0x0040) v |= 0x4000;
    if (g & 0x0080) v |= 0x8000;
    if (g & 0x1000) v |= 0x0010;
    if (g & 0x2000) v |= 0x0020;
    if (g & 0x4000) v |= 0x0040;
    if (g & 0x8000) v |= 0x0080;
    if (g & 0x0400) v |= 0x0004;
    if (g & 0x0800) v |= 0x0008;
    if (g & 0x0100) v |= 0x0001;
    if (g & 0x0200) v |= 0x0002;
    if (g & 0x0002) v |= 0x0200;
    if (g & 0x0004) v |= 0x0400;
    if (g & 0x0008) v |= 0x0800;
    if (g & 0x0001) v |= 0x0100;
    return v;
}

static void note_input(int side, uint16_t buttons) {
    ThView *v = &s_view;
    ThRow *r = v->row[side];
    if ((buttons & 0x5000) == 0x5000) buttons &= (uint16_t)~0x5000;
    if ((buttons & 0xa000) == 0xa000) buttons &= (uint16_t)~0xa000;
    if (v->rows[side] && r->buttons == buttons) {
        if (r->frames < 99) r->frames++;
        return;
    }
    if (v->rows[side] < TH_ROWS) v->rows[side]++;
    memmove(r + 1, r, (TH_ROWS - 1) * sizeof *r);
    r->buttons = buttons, r->frames = 1;
}

/* Seen in the training fight: 0 idle, 1 cross, 2 walk right, 3 walk left. */
static int free_state(uint16_t state) {
    return state <= 0x03;
}

/* 0x1d is the hit reaction. Nearby reaction states stay yellow until the fighter is free. */
static int stun_state(uint16_t state) {
    return state >= 0x1b && state <= 0x27;
}

static int invuln_now(const uint8_t *m, uint32_t who, uint16_t state) {
    return state == 0x28 || (who && rdb(m, who + F_INV));
}

static void dummy_own(uint8_t *m, int on) {
    uint32_t who = fighter(m, 1), ctrl;
    if (!who) return;
    ctrl = rd32(m, who + F_CTRL);
    if (ctrl < 0x100000u || ctrl > IW_RAM_SIZE - 0x40u) return;
    if (on) {
        if (!s_pad_saved) {
            s_pad_was = (int16_t)rd16(m, ctrl + 0x20u);
            s_ctrl = ctrl;
            s_pad_saved = 1;
            rt_log("treino: dummy no pad 1, indice %d", s_pad_was);
        }
        wr16(m, ctrl + 0x20u, 1);
        wr16(m, who + F_PAD, 1);
    } else if (s_pad_saved) {
        wr16(m, s_ctrl + 0x20u, (uint16_t)s_pad_was);
        wr16(m, who + F_PAD, (uint16_t)s_pad_was);
        s_pad_saved = 0;
    }
}

static void save_home(const uint8_t *m) {
    if (s_home_ok) return;
    for (int side = 0; side < 2; side++) {
        uint32_t who = fighter(m, side);
        if (!who || rdf(m, who + F_HEALTH) < 1.f) return;
        s_home[side][0] = rdf(m, who + F_POS);
        s_home[side][1] = rdf(m, who + F_POS + 4u);
        s_home[side][2] = rdf(m, who + F_POS + 8u);
    }
    s_home_ok = 1;
}

static void reset_home(uint8_t *m) {
    if (!s_home_ok) save_home(m);
    if (!s_home_ok) return;
    for (int side = 0; side < 2; side++) {
        uint32_t who = fighter(m, side);
        if (!who) continue;
        wrf(m, who + F_POS, s_home[side][0]);
        wrf(m, who + F_POS + 4u, s_home[side][1]);
        wrf(m, who + F_POS + 8u, s_home[side][2]);
    }
    rt_log("treino: posicao resetada");
}

static void tools_clear(uint8_t *m) {
    if (m) dummy_own(m, 0);
    s_page = s_sel = s_recording = s_playing = s_reversal = s_block = s_resume = 0;
    s_take_n = s_play_i = s_play_once = s_rev_n = s_block_hold = s_free_n = s_was_stun = 0;
    s_dummy_b = 0;
    s_drive = 0;
    s_home_ok = 0;
    s_invuln = 1;
    memset(s_dummy_st, 0x80, 4);
}

/* what the pause menu's second page does with a row: by -1 or 1 its next value, yes: the row is pressed. 1: it did something */
static int cycle(int k, int by) {
    const int n = config_max(k) + 1;
    config_set(k, (g_cfg[k] + by + n) % n);
    return 1;
}
static int menu_act(uint8_t *m, int by, int yes) {
    if (!by && yes) by = 1;
    switch (s_sel) {
    case TT_METER: return cycle(CF_METER, by);
    case TT_INPUTS: return cycle(CF_INPUTS, by);
    case TT_ICONS: return cycle(CF_ICONS, by);
    case TT_SAFE: s_invuln = !s_invuln; return 1;
    case TT_REVERSAL: s_reversal = (s_reversal + by + 3) % 3; return 1;
    case TT_BLOCK: s_block = !s_block; return 1;
    }
    if (!yes) return 0;
    if (s_sel == TT_RECORD) {
        s_recording = 1, s_playing = s_play_once = 0, s_take_n = 0, s_resume = 1;
        rt_log("treino: gravando dummy");
    } else if (s_sel == TT_PLAY) {
        if (s_playing) s_playing = s_play_once = 0;
        else if (s_take_n) s_playing = 1, s_play_i = s_play_once = 0, s_recording = 0, s_resume = 1;
        else return 0;
    } else if (s_sel == TT_RESET) reset_home(m), s_resume = 1;
    return 1;
}
int trainhud_live(int page, int row, const int *val) {
    if (page == TP_TOOLS) return row != TT_PLAY || val[TG_CONTINUE];      /* (there is a recording) */
    if (row == TG_LEVEL) return val[TG_CPU] == 3;
    if (row >= TG_KI && row <= TG_ROLL) return val[TG_CPU] < 3;
    if (row == TG_DISPLAY) return !g_cfg[CF_METER] && !g_cfg[CF_INPUTS];
    return 1;
}

static uint32_t pause_node(const uint8_t *m) {
    uint32_t n, v;
    memcpy(&n, m + 0x4acd58u, 4);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++) {
        memcpy(&v, m + ((n + 0x1cu) & 0x1FFFFFFu), 4);
        if (v == 0x24aac0u) return n;
        memcpy(&n, m + ((n + 0x28u) & 0x1FFFFFFu), 4);
    }
    return 0;
}

static uint32_t ask_work(const uint8_t *m);
static void ask_view(uint8_t *m);
static void kept_step(void);
static void tools_step(uint8_t *m, uint16_t state[2], float hp[2], float hp0[2]) {
    uint16_t now = (uint16_t)plat_pad_buttons();
    uint16_t hit = (uint16_t)(now & ~s_prev);
    int stun = stun_state(state[1]) || s_guard[1] || (hp0[1] > 0 && hp[1] < hp0[1] - 0.5f);
    plat_pad_sticks(s_phys_st);
    save_home(m);
    if (s_recording && (hit & 0x0100)) {
        s_recording = 0;
        s_playing = 0;
        rt_log("treino: gravacao %d", s_take_n);
    }
    if (s_recording) {
        if (s_take_n < TH_REC) {
            s_rec_b[s_take_n] = (uint16_t)(now & ~0x0100u);
            memcpy(s_rec_st[s_take_n], s_phys_st, 4);
            s_take_n++;
        } else s_recording = 0;
        s_dummy_b = (uint16_t)(now & ~0x0100u);
        memcpy(s_dummy_st, s_phys_st, 4);
    } else if (s_playing && s_take_n) {
        if (s_play_i >= s_take_n) {
            if (s_play_once) { s_playing = 0; s_play_once = 0; s_play_i = 0; }
            else s_play_i = 0;
        }
        if (s_playing) {
            s_dummy_b = s_rec_b[s_play_i];
            memcpy(s_dummy_st, s_rec_st[s_play_i], 4);
            s_play_i++;
        }
    } else {
        s_dummy_b = 0;
        memset(s_dummy_st, 0x80, 4);
    }
    if (s_block && stun && !s_was_stun) s_block_hold = 1;
    if (s_block_hold) {
        if (free_state(state[0]) && free_state(state[1]) && !stun) {
            if (++s_free_n > 8) { s_block_hold = 0; s_free_n = 0; }
        } else s_free_n = 0;
        if (s_block_hold) s_dummy_b |= 0x0040;
    }
    if (s_reversal && s_was_stun && !stun && free_state(state[1]) && !s_block_hold) {
        if (s_reversal == 1 && s_take_n) {
            s_playing = 1;
            s_play_once = 1;
            s_play_i = 0;
        } else s_rev_n = 6;
    }
    if (s_rev_n) {
        s_dummy_b |= 0x0080;
        s_rev_n--;
    }
    s_was_stun = stun;
    s_prev = now;
    s_drive = s_recording || s_playing || s_block_hold || s_rev_n;
    dummy_own(m, s_drive);
    pthread_mutex_lock(&s_mx);
    s_view.recording = s_recording, s_view.playing = s_playing;
    pthread_mutex_unlock(&s_mx);
}

/* ---- the frame meter. Both sides write a cell a step while either is doing something; it stops when both are free, goes on
   after a short rest and begins again after a long one. */
static ThCell *cell(int side, int n) { return &s_view.cell[side][n % TH_PIPS]; }
static int flying(const uint8_t *m, int side) {          /* a ki blast of theirs that can still hit (F_00225560's own test) */
    uint32_t n = rd32(m, IW_GP - 0x735cu);
    for (int k = 0; k < 64 && n >= 0x100000u && n < IW_RAM_SIZE - 0x40u; k++, n = rd32(m, n + 0x3cu))
        if (!(rd32(m, n + 0x38u) & 0x12u) && rd32(m, n + 0x28u) && (int8_t)rdb(m, n + 0x35u) == side) return 1;
    return 0;
}
static int hitting(const uint8_t *m, uint32_t who) {      /* the boxes of a blow that is out: its flags, with 0x100 */
    uint32_t n = rd32(m, who + F_BOXES);
    int f = 0;
    for (int k = 0; k < 16 && n >= 0x100000u && n < IW_RAM_SIZE - 0x40u; k++, n = rd32(m, n + 0x2cu)) {
        const uint32_t d = rd32(m, n + 0x20u);
        f |= 0x100 | (d >= 0x100000u && d < IW_RAM_SIZE - 0x10u ? rd16(m, d + 8u) & 0xff : 0);
    }
    return f;
}
static void part_ends(int side) {                        /* how long it was, on its last frame */
    if (s_cells && s_act[side].kind != TH_NONE && s_act[side].seg > 3) cell(side, s_cells - 1)->len = (uint8_t)(s_act[side].seg > 99 ? 99 : s_act[side].seg);
}
static void meter_clear(void) {
    memset(s_view.cell, 0, sizeof s_view.cell);
    memset(s_view.startup, 0, sizeof s_view.startup);
    memset(s_view.total, 0, sizeof s_view.total);
    memset(s_act, 0, sizeof s_act);
    s_cells = s_idle = s_contact = 0;
    s_view.at = -1, s_view.running = s_view.have_adv = 0;
}
static void action_ends(int side) {
    if (s_act[side].from < 0) return;
    if (!s_act[side].boxed && s_cells - s_act[side].from <= 2) {      /* a step on the way to the next one */
        for (int n = s_act[side].from; n < s_cells; n++) cell(side, n)->kind = TH_NONE;
        s_act[side].from = -1;
        return;
    }
    if (!s_act[side].boxed)                              /* nothing came out of it: no blow */
        for (int n = s_act[side].from; n < s_cells; n++) if (s_cells - n < TH_PIPS && cell(side, n)->kind == TH_START) cell(side, n)->kind = TH_MOVE;
    s_view.total[side] = s_act[side].start + s_act[side].active + s_act[side].recover;
    s_act[side].from = -1;
}
static int s_thrower = -1;           /* who holds the other: a throw that reached plays in both of them, as a blow of each */
static void meter_step(const uint8_t *m, const uint16_t state[2]) {
    int kind[2], mark[2], fresh[2] = {0, 0}, hit[2];
    if (s_thrower >= 0 && (state[0] != 0x13 || state[1] != 0x13)) s_thrower = -1;
    for (int a = 0; a < 2 && s_thrower < 0; a++)
        if (state[a] == 0x13 && state[1 - a] == 0x13 && s_act[a].kind == TH_ACTIVE && s_act[a].grab && s_act[1 - a].state != 0x13) s_thrower = a;
    for (int side = 0; side < 2; side++) {
        const uint32_t who = fighter(m, side), step = who ? rd32(m, who + 0x1830u) : 0;
        const int st = state[side], busy = !free_state((uint16_t)st), shot = flying(m, side);
        const int all = busy && who ? hitting(m, who) : 0, box = all & 0xff ? all : 0;      /* (a dash and a throw's reach have one that hurts nobody) */
        hit[side] = box;
        mark[side] = (s_invuln && who && invuln_now(m, who, (uint16_t)st) ? TM_SAFE : 0) | (shot ? TM_SHOT : 0);
        s_act[side].grab = (box & 0xff) == 2;
        if (stun_state((uint16_t)st) || s_thrower == 1 - side || (s_act[side].kind == TH_STUN && (st == 0x18 || st == 0x19))) kind[side] = TH_STUN;      /* (the last two: thrown, on the way down) */
        else if (s_thrower == side) kind[side] = TH_RECOVER, s_act[side].step = step;
        else if (!busy) kind[side] = TH_NONE;
        else {
            const int was = s_act[side].kind;
            const int blow = st == 0x13 || st == 0x35;
            fresh[side] = was == TH_NONE || was == TH_STUN || st != s_act[side].state || (blow && step != s_act[side].step && (s_act[side].boxed || s_act[side].start > 1));      /* (its number may come one frame late) */
            const int out = !fresh[side] && s_act[side].boxed;
            if (fresh[side]) s_act[side].armed = shot;      /* (one of before still flies) */
            const int thrown = blow && shot && !s_act[side].armed;                  /* a ki blast leaves: its one frame, then the recovery */
            if (!shot) s_act[side].armed = 0; else if (thrown) s_act[side].armed = 1;
            kind[side] = box || (thrown && !out) ? TH_ACTIVE : out ? TH_RECOVER : blow ? TH_START : TH_MOVE;
            s_act[side].step = step;
        }
        s_act[side].state = st;
        if (getenv("IW_HITLOG") && (kind[side] || mark[side] || st)) rt_log("th %d s%d st %02x k %d m %d box %x", s_step, side, st, kind[side], mark[side], hit[side]);
    }
    for (int side = 0; side < 2; side++) if (kind[1 - side] == TH_STUN && s_act[1 - side].kind != TH_STUN) s_contact = 1;
    const int any = kind[0] || kind[1] || (s_view.running && (mark[0] | mark[1]) & TM_SHOT);
    if (!any) {
        for (int side = 0; side < 2; side++) {
            if (s_act[side].kind) s_act[side].freed = s_step, part_ends(side), action_ends(side);
            s_act[side].kind = TH_NONE, s_act[side].seg = 0;
        }
        if (s_contact) s_view.advantage = s_act[1].freed - s_act[0].freed, s_view.have_adv = 1, s_contact = 0;
        s_view.running = 0;
        if (s_idle < 1000) s_idle++;
        return;
    }
    if (!s_view.running) {
        if (!s_cells || s_idle > 20) {       /* (what was just read of the two stays) */
            const int c = s_contact, st[4] = {s_act[0].state, s_act[1].state, (int)s_act[0].step, (int)s_act[1].step}, armed[2] = {s_act[0].armed, s_act[1].armed};
            meter_clear(), s_contact = c;
            for (int side = 0; side < 2; side++) s_act[side].state = st[side], s_act[side].step = (uint32_t)st[2 + side], s_act[side].armed = armed[side];
        }
        else for (; s_idle > 0; s_idle--, s_cells++) memset(cell(0, s_cells), 0, sizeof(ThCell)), memset(cell(1, s_cells), 0, sizeof(ThCell));
        s_idle = 0, s_view.running = 1, s_act[0].from = s_act[1].from = -1;
    }
    for (int side = 0; side < 2; side++) {
        const int k = kind[side], was = s_act[side].kind;
        if (fresh[side] || k == TH_STUN || k == TH_NONE) action_ends(side);
        if (fresh[side]) s_act[side].from = s_cells, s_act[side].start = s_act[side].active = s_act[side].recover = s_act[side].boxed = 0, s_view.total[side] = 0;
        if (k == TH_ACTIVE || (k == TH_RECOVER && !s_act[side].boxed)) {
            if (!s_act[side].boxed) {                    /* what came before was its startup, whatever it seemed */
                for (int n = s_act[side].from; n < s_cells; n++) if (s_cells - n < TH_PIPS && cell(side, n)->kind == TH_MOVE) cell(side, n)->kind = TH_START;
                s_view.startup[side] = s_act[side].start + 1;
            }
            s_act[side].boxed = 1;
        }
        if (k == TH_START || k == TH_MOVE) s_act[side].start++;
        else if (k == TH_ACTIVE) s_act[side].active++;
        else if (k == TH_RECOVER) s_act[side].recover++;
        if (k != was || fresh[side]) part_ends(side), s_act[side].seg = 0;
        if (!k && was) s_act[side].freed = s_step;
        s_act[side].kind = k, s_act[side].seg++;
        *cell(side, s_cells) = (ThCell){(uint8_t)k, (uint8_t)mark[side], 0};
        if (s_cells >= TH_PIPS) memset(cell(side, s_cells + 1), 0, sizeof(ThCell));      /* (gone round: a gap before what is left of the last time) */
    }
    s_view.at = s_cells++ % TH_PIPS;
    if (s_cells >= TH_PIPS * 100) s_cells -= TH_PIPS * 50;
}

void trainhud_blow(int side, int by, int act, int blow, int lost) {
    if (side != 0 && side != 1) return;
    s_view.code[side][0] = by, s_view.code[side][1] = act, s_view.code[side][2] = blow, s_view.code[side][3] = lost;
}
void trainhud_guard(int side) {
    if (side == 0 || side == 1) s_guard[side] = 2;
}

/* A replay: the same display, of what the two pressed. It only reads the fight, whose steps are the players' own. */
int netplay_active(void);
uint32_t netplay_buttons(int port);
void netplay_sticks(int port, uint8_t out[4]);
int np_replaying(void);
int np_replay_show(void);
int np_fight_state(void);
static int s_seen;
static int replay_step(const uint8_t *m) {
    const int state = netplay_active() && np_replaying() ? np_fight_state() : -1, there = (state >= 3 && state <= 5) && fighter(m, 0);
    if (!there) {
        if (!s_seen) return 0;
        pthread_mutex_lock(&s_mx);
        memset(&s_view, 0, sizeof s_view);
        pthread_mutex_unlock(&s_mx);
        return s_seen = 0;
    }
    uint16_t doing[2];
    pthread_mutex_lock(&s_mx);
    if (!s_seen) memset(&s_view, 0, sizeof s_view), meter_clear(), s_seen = 1, s_step = 0, s_invuln = 1;
    s_step++;
    const int show = np_replay_show();
    s_view.replay = 1, s_view.on = show != 0, s_view.show_in = show & 1, s_view.show_meter = show >> 1;
    for (int i = 0; i < 2; i++) {
        uint8_t st[4];
        netplay_sticks(i, st);
        note_input(i, (uint16_t)(netplay_buttons(i) | stick_ways(st[2], st[3])));
        doing[i] = rd16(m, fighter(m, i) + F_STATE);
    }
    meter_step(m, doing);
    pthread_mutex_unlock(&s_mx);
    return 1;
}

void trainhud_step(uint8_t *m, int fight) {
    if (replay_step(m)) return;
    if (!training_fight(m, fight)) {
        if (!s_live) return;
        pthread_mutex_lock(&s_mx);
        memset(&s_view, 0, sizeof s_view);
        pthread_mutex_unlock(&s_mx);
        s_live = 0;
        tools_clear(m);
        s_prev = 0;
        memset(s_guard, 0, sizeof s_guard);
        config_flush();
        return;
    }
    uint16_t state[2] = {0, 0};
    float hp[2] = {0, 0};
    for (int side = 0; side < 2; side++) {
        const uint32_t who = fighter(m, side);
        if (who) state[side] = rd16(m, who + F_STATE), hp[side] = rdf(m, who + F_HEALTH);
    }
    if (!s_live) {
        pthread_mutex_lock(&s_mx);
        memset(&s_view, 0, sizeof s_view);
        meter_clear();
        pthread_mutex_unlock(&s_mx);
        s_live = 1, s_step = 0, s_invuln = 1, s_kept = s_list_up = s_gone = 0;
        memcpy(s_hp, hp, sizeof s_hp);
        s_prev = (uint16_t)plat_pad_buttons();
        rt_log("treino: historico e barra de frames");
    }
    ask_view(m);
    if (pause_node(m) || ask_work(m)) {                   /* (nothing moves) */
        s_paused = 1;
        pthread_mutex_lock(&s_mx);
        s_view.on = 1;
        pthread_mutex_unlock(&s_mx);
        return;
    }
    pthread_mutex_lock(&s_mx);
    if (s_paused) config_flush();
    s_paused = s_view.menu = 0;
    pthread_mutex_unlock(&s_mx);
    s_step++;
    tools_step(m, state, hp, s_hp);
    pthread_mutex_lock(&s_mx);
    kept_step();
    s_view.on = s_step > 70 && !s_gone;                             /* (not over the loading and the fade in) */
    for (int i = 0; i < 2; i++) {
        const uint32_t who = fighter(m, i);
        s_view.chr[i] = m[0x5d7f84u + 2 * (uint32_t)i], s_view.costume[i] = who ? (int)rd32(m, who + 0xb90u) : 0, s_view.form[i] = who ? (int)rd32(m, who + 0xb94u) : 0;
    }
    if (s_view.on) for (int side = 0; side < 2; side++) {
        uint8_t st[4] = {0x80, 0x80, 0x80, 0x80};
        if (side == 0) plat_pad_sticks(st);
        note_input(side, (uint16_t)(side && s_drive ? s_dummy_b | stick_ways(s_dummy_st[2], s_dummy_st[3]) : s_recording && !side ? 0 : pad_held(m, side) | stick_ways(st[2], st[3])));
    }
    memcpy(s_hp, hp, sizeof s_hp);
    if (s_view.on) meter_step(m, state);
    pthread_mutex_unlock(&s_mx);
}

int trainhud_on(void) {
    int on;
    pthread_mutex_lock(&s_mx);
    on = s_view.on;
    pthread_mutex_unlock(&s_mx);
    return on;
}

/* the game's own numbers and command list give way to the history and the meter */
static int trainhud_hide(const uint8_t *m) { return (g_cfg[CF_METER] || g_cfg[CF_INPUTS]) && train_task(m); }

void trainhud_view(ThView *out) {
    pthread_mutex_lock(&s_mx);
    *out = s_view;
    pthread_mutex_unlock(&s_mx);
}

int trainhud_lent(void) { return s_live && s_recording && !s_paused; }
int trainhud_menu(int *page, int *sel) {
    pthread_mutex_lock(&s_mx);
    const int up = s_view.on && s_view.menu;
    *page = s_view.page, *sel = s_view.sel;
    pthread_mutex_unlock(&s_mx);
    return up;
}

int trainhud_ask(int *at, int *n) {
    pthread_mutex_lock(&s_mx);
    const int is = s_view.on && !s_view.dark ? s_view.ask : TA_NONE;
    *at = is == TA_MOVES ? s_view.mv_at : s_view.ask_no, *n = is == TA_MOVES ? s_view.mv_n : 2;
    pthread_mutex_unlock(&s_mx);
    return is;
}
int trainhud_quits(void) {                              /* (the pause's own task goes on as the question, its row kept) */
    const uint8_t *m = g_ram;
    uint32_t n = rd32(m, 0x4acd58u);
    if (!s_live) return 0;
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++, n = rd32(m, n + 0x28u)) {
        const uint32_t f = rd32(m, n + 0x1cu);
        if (f == 0x24c4d0u || f == 0x24a720u) return rd16(m, rd32(m, n + 0x30u) + 8u) == TG_MAIN;
    }
    return 0;
}
/* ---- the pause's second windows, the question and the list of moves: the game's own go on unseen too (F_0024a720 draws them).
   Their work: + 8 the pause's row, + 0xa the cursor, + 0x14 the first move seen, + 0x18 how many, + 0x20 the way out's clock */
#define MOVES 0x538f58u              /* + 8 how many records, + 0xc the records, 80 bytes each; + 0x1c the chosen one */
static uint32_t ask_work(const uint8_t *m) {
    uint32_t n = rd32(m, 0x4acd58u);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++, n = rd32(m, n + 0x28u))
        if (rd32(m, n + 0x1cu) == 0x24a720u) return rd32(m, n + 0x30u);
    return 0;
}
/* the list's own order: those of the fighter as he is (F_0027e310) */
static uint32_t move_rec(const uint8_t *m, int want) {
    const uint32_t l = rd32(m, MOVES);
    if (!l || want < 0) return 0;
    const uint32_t n = rd32(m, l + 8u), a = rd32(m, l + 0xcu);
    for (uint32_t i = 0, k = 0; i < n && i < 512; i++) if (!(rd16(m, a + 80u * i + 0x46u) & 0x10u) && k++ == (uint32_t)want) return a + 80u * i;
    return 0;
}
static void move_read(const uint8_t *m, uint32_t rec, ThMove *o) {
    memset(o, 0, sizeof *o);
    if (!rec) return;
    const uint16_t is = rd16(m, rec + 0x46u), hid = rd16(m, rec + 0x40u);
    int ki = 0;
    o->dash = is & 1, o->dim = is >> 5 & 1;
    for (uint32_t i = 0; i < TH_BLOWS; i++) {
        const uint32_t b = rd32(m, rec + 4u * i);
        if (!b) break;
        const int16_t cost = (int16_t)rd16(m, b + 0x12u);
        if (cost >= 1000 && rd16(m, b + 0x16u)) ki += cost / 1000;
        if (hid >> i & 1) continue;
        const uint16_t way = rd16(m, b), but = rd16(m, b + 2u);
        static const uint16_t port[7] = {0x80, 0x10, 0x40, 0x20, 0x04, 0x08, 0x08};
        o->b[o->n].way = (uint8_t)((way & 1 ? 2 : 0) | (way & 2 ? 8 : 0) | (way & 0x10 ? 1 : 0) | (way & 0x20 ? 4 : 0));
        for (int k = 0; k < 7; k++) if (but >> k & 1) o->b[o->n].buttons |= port[k];
        o->b[o->n].guard = rd16(m, b + 0xcu) >> 8 & 1;
        o->b[o->n].is = (uint16_t)rd32(m, b + 0x20u);
        if ((o->b[o->n].is & 0x14) == 0x14) o->b[o->n].is = (uint16_t)((o->b[o->n].is & ~0x14) | 0x200);
        o->n++;
    }
    o->ki = (uint8_t)ki;
}
static void moves_told(const uint8_t *m, int n) {         /* (tests) IW_MOVES_LOG=1 */
    static int told;
    if (told++ || !getenv("IW_MOVES_LOG")) return;
    for (int i = 0; i < n; i++) {
        const uint32_t r = move_rec(m, i);
        char t[300]; int o = 0;
        for (uint32_t k = 0; r && k < 16 && rd32(m, r + 4u * k) && o < 260; k++) { const uint32_t b = rd32(m, r + 4u * k); o += snprintf(t + o, sizeof t - (size_t)o, " %x+%x/%x/%x", rd16(m, b), rd16(m, b + 2u), rd16(m, b + 0xcu), rd32(m, b + 0x20u)); }
        t[o] = 0;
        rt_log("move %d: is %x hid %x done %x:%s", i, r ? rd16(m, r + 0x46u) : 0, r ? rd16(m, r + 0x40u) : 0, r ? rd16(m, r + 0x42u) : 0, t);
    }
}
static void moves_seen(const uint8_t *m, int n, int at, int *top, ThMove *mv) {
    if (*top > at) *top = at;
    if (*top < at - TH_MOVES + 1) *top = at - TH_MOVES + 1;
    if (*top > n - TH_MOVES) *top = n > TH_MOVES ? n - TH_MOVES : 0;
    for (int i = 0; i < TH_MOVES; i++) move_read(m, i + *top < n ? move_rec(m, i + *top) : 0, &mv[i]);
}
static ThMove s_took;                /* the one last under the cursor */
/* the move he is at: a blow is done when its buttons are pressed after the one before; it starts over after a wrong one or a while */
static void kept_step(void) {
    static uint16_t prev;
    static int at, idle;
    const uint16_t now = (uint16_t)plat_pad_buttons(), hit = (uint16_t)(now & ~prev & 0xfc);
    prev = now;
    const ThMove *k = &s_view.kept;
    if (!k->n) { at = 0; return; }
    if (++idle > 50) at = 0;
    if (at >= k->n && hit) at = 0;
    if (hit) {
        const uint16_t w = k->b[at].buttons, f = k->b[0].buttons;
        if (hit & w) { if ((now & w) == w) at++; }
        else if (!(hit & 0x0c)) at = (hit & f) && (now & f) == f;       /* (the guard is held before a blow: not a wrong one) */
        idle = 0;
    }
    s_view.kept_done = (uint16_t)((1u << at) - 1);
}
static void ask_view(uint8_t *m) {
    const uint32_t a = ask_work(m);
    const int row = a ? rd16(m, a + 8u) : 0, is = !a ? TA_NONE : row == TG_SKILLS ? TA_MOVES : TA_SURE, up = pause_node(m) != 0;
    static int sure;
    if (s_list_up && !a && !up) s_kept = 1, s_list_up = 0;      /* (a move was taken: the pause closes by itself and the fight goes on with it) */
    s_list_up = is == TA_MOVES ? 40 : s_list_up ? s_list_up - 1 : 0;
    if (sure && !a && !up) s_gone = 1, sure = 0;               /* (YES: it goes dark, with nothing over it) */
    sure = is == TA_SURE ? (rd16(m, a + 0xau) ? 0 : 40) : sure ? sure - 1 : 0;
    const int n = is == TA_MOVES ? (int)rd32(m, a + 0x18u) : 0;
    const int at = n > 0 ? (int)((rd32(m, a + 0x14u) + rd16(m, a + 0xau)) % (uint32_t)n) : 0;
    if (n) moves_told(m, n);
    float t = 0;
    if (a) { const uint32_t v = rd32(m, a + 0x20u); memcpy(&t, &v, 4); }
    const float k = (t - 18000.f) / 8;
    pthread_mutex_lock(&s_mx);
    s_view.ask = is;
    if (is) {
        s_view.ask_row = row, s_view.ask_no = rd16(m, a + 0xau) != 0;
        s_view.dark = t < 18000.f ? 0 : k >= 1 ? 255 : (int)(k * 255);
        if (is == TA_SURE) s_view.menu = 1;
    } else s_view.dark = 0;
    if (is == TA_MOVES) {
        s_view.menu = 1, s_view.mv_n = n, s_view.mv_at = at;
        moves_seen(m, n, at, &s_view.mv_top, s_view.mv);
        if (n) s_took = s_view.mv[at - s_view.mv_top];
    }
    if (s_kept) s_kept = 0, s_view.kept = s_took, s_view.kept_done = 0;      /* (the game's own list is gone once the pause closes) */
    pthread_mutex_unlock(&s_mx);
}

static uint32_t pause_task(const uint8_t *m, uint32_t fn), pause_rows(const uint8_t *m, int *n);
uint32_t trainhud_leave(int running, uint32_t step) {
    const uint8_t *m = g_ram;
    const int down = step % 12 < 4;
    uint32_t n = rd32(m, 0x4acd58u), ask = 0;
    const uint32_t pause = pause_node(m);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u && !ask; k++, n = rd32(m, n + 0x28u)) {
        const uint32_t f = rd32(m, n + 0x1cu);
        if (f == 0x24c4d0u || f == 0x24a720u) ask = rd32(m, n + 0x30u);
    }
    if (!down) return 0;
    const uint32_t other = pause ? 0 : pause_task(m, 0x24c950u);                    /* (another fight's pause, or its menu at the end: the row that leaves, whatever the mode has) */
    if (other || (ask && !pause_node(m) && pause_task(m, 0x24c4d0u))) {
        static const uint8_t out[4] = {PW_MAIN, PW_7, PW_FIGHTER, PW_AGAIN};
        int rows = 0, to = -1;
        const uint32_t r = pause_rows(m, &rows);
        if (ask && rd32(m, r + 12u * rd16(m, ask + 8u) + 4u) == 1) return 0x0010u;  /* (the list of moves: back) */
        for (int k = 0; k < 4 && to < 0; k++) for (int i = 0; i < rows && i < PW_ROWS; i++) if (rd32(m, r + 12u * (uint32_t)i + 8u) == out[k]) to = i;
        if (!ask) return to < 0 ? 0 : (int)rd16(m, other + 8u) == to ? 0x0040u : 0x4000u;
    }
    if (ask) return rd16(m, ask + 0xau) ? 0x1000u : 0x0040u;                       /* "Quit?": YES is the first */
    if (pause) {
        const uint32_t w = rd32(m, pause + 0x30u);
        int page, sel;
        if (trainhud_menu(&page, &sel) && page) return 0x0004u;
        return rd16(m, w + 8u) == TG_MAIN ? 0x0040u : 0x1000u;                     /* (it is the last one: up from the first) */
    }
    return running ? 0x0800u : 0;
}

void F_00255c30(CPU *restrict c, uint8_t *restrict m);
void hle_training_display(CPU *restrict c, uint8_t *restrict m) {
    if (trainhud_hide(m)) return;
    F_00255c30(c, m);
}

void F_00255cb0(CPU *restrict c, uint8_t *restrict m);
void hle_training_stats(CPU *restrict c, uint8_t *restrict m) {
    if (trainhud_hide(m)) return;
    F_00255cb0(c, m);
}

void F_00246f60(CPU *restrict c, uint8_t *restrict m);
void hle_training_damage(CPU *restrict c, uint8_t *restrict m) {
    if (trainhud_hide(m)) return;
    F_00246f60(c, m);
}

void F_00247900(CPU *restrict c, uint8_t *restrict m);
void hle_training_damage2(CPU *restrict c, uint8_t *restrict m) {
    if (trainhud_hide(m)) return;
    F_00247900(c, m);
}

static uint16_t game_bits(uint16_t p) {
    uint16_t g = 0;
    if (p & 0x1000) g |= 0x0010;
    if (p & 0x2000) g |= 0x0020;
    if (p & 0x4000) g |= 0x0040;
    if (p & 0x8000) g |= 0x0080;
    if (p & 0x0010) g |= 0x1000;
    if (p & 0x0020) g |= 0x2000;
    if (p & 0x0040) g |= 0x4000;
    if (p & 0x0080) g |= 0x8000;
    if (p & 0x0004) g |= 0x0400;
    if (p & 0x0008) g |= 0x0800;
    if (p & 0x0001) g |= 0x0100;
    if (p & 0x0002) g |= 0x0200;
    if (p & 0x0200) g |= 0x0002;
    if (p & 0x0400) g |= 0x0004;
    if (p & 0x0800) g |= 0x0008;
    if (p & 0x0100) g |= 0x0001;
    return g;
}

static void dummy_record(uint8_t *m) {
    uint32_t rec = 0x4ad6c0u + 0xbcu;
    uint16_t held = game_bits(s_dummy_b), was = rd16(m, rec + 0x0cu);
    wr16(m, rec + 0x0eu, (uint16_t)(held & ~was));
    wr16(m, rec + 0x10u, (uint16_t)(was & ~held));
    wr16(m, rec + 0x0cu, held);
    m[(rec + 4u) & (IW_RAM_SIZE - 1u)] = 7;
    for (int i = 0; i < 4; i++) {
        int8_t v = (int8_t)(s_dummy_st[i] - 0x80);
        m[(rec + 0x18u + (uint32_t)i) & (IW_RAM_SIZE - 1u)] = (uint8_t)v;
        m[(rec + 0x68u + (uint32_t)i) & (IW_RAM_SIZE - 1u)] = (uint8_t)v;
    }
}

void F_002035d0(CPU *restrict c, uint8_t *restrict m);
void hle_player_commands(CPU *restrict c, uint8_t *restrict m) {
    if (s_drive) {
        dummy_own(m, 1);
        dummy_record(m);
    }
    F_002035d0(c, m);
}

/* ---- the pause menu. The game's own goes on working under it, unseen: its cursor and its settings are the first page's. The
   second page takes its keys. */
#define P_KEYS 0x538f30u             /* down or up, right or left, yes, start, back: read by F_002506d0 */
static uint32_t pause_work(const uint8_t *m) {
    const uint32_t n = pause_node(m);
    return n ? rd32(m, n + 0x30u) : 0;
}
static uint32_t pause_menus(const uint8_t *m) { return rd32(m, IW_GP - 0x7e30u); }
static int pause_ours(const uint8_t *m) {                 /* (not while the game says a controller is missing) */
    const uint32_t w = pause_work(m);
    return w && !(rd32(m, pause_menus(m) + 0x10b0u) & 2u);
}

/* left and right in the list of moves: a page at a time (the game's own has no pages) */
static uint32_t pause_task(const uint8_t *m, uint32_t fn) {
    uint32_t n = rd32(m, 0x4acd58u);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++, n = rd32(m, n + 0x28u)) if (rd32(m, n + 0x1cu) == fn) return rd32(m, n + 0x30u);
    return 0;
}
/* the rows of a fight's pause: {what it ends the fight with, 0 a question 1 the list of moves, its words}, 12 bytes each */
static uint32_t pause_rows(const uint8_t *m, int *n) {
    const uint32_t w = pause_menus(m), kind = rd16(m, w + 0x10c6u) & 3u, mode = rd16(m, w + 0x1070u) & 31u;
    if ((int16_t)rd16(m, w + 0x10c2u) == -1 && !kind) { *n = (int)rd32(m, 0x457c80u); return 0x457d50u; }
    *n = (int)rd32(m, rd32(m, IW_GP - 0x7e18u + 4u * kind) + 16u * mode);
    return rd32(m, rd32(m, IW_GP - 0x7e10u + 4u * kind) + 4u * mode);
}
static void moves_page(uint8_t *m) {
    const int by = (int8_t)m[P_KEYS + 1];
    uint32_t a = ask_work(m);
    int n = 0;
    if (!by) return;
    if (a) { if (rd16(m, a + 8u) != TG_SKILLS) { if (!m[P_KEYS]) m[P_KEYS] = m[P_KEYS + 1]; return; } }
    else {
        if (!(a = pause_task(m, 0x24c4d0u))) return;
        const uint32_t r = pause_rows(m, &n);
        if (rd32(m, r + 12u * rd16(m, a + 8u) + 4u) != 1) { if (!m[P_KEYS]) m[P_KEYS] = m[P_KEYS + 1]; return; }      /* (YES and NO are side by side now: the game knows up and down) */
    }
    n = (int)rd32(m, a + 0x18u);
    if (n <= 0) return;
    int at = (int)((rd32(m, a + 0x14u) + rd16(m, a + 0xau)) % (uint32_t)n) + (by > 0 ? TH_MOVES : -TH_MOVES);
    at = at < 0 ? 0 : at >= n ? n - 1 : at;
    const uint32_t first = (uint32_t)((at - (int)rd16(m, a + 0xau) + n) % n);
    memcpy(m + ((a + 0x14u) & 0x1FFFFFFu), &first, 4);
}

void F_002506d0(CPU *restrict c, uint8_t *restrict m);
void hle_pause_keys(CPU *restrict c, uint8_t *restrict m) {
    F_002506d0(c, m);
    uint8_t *k = m + P_KEYS;
    memcpy(s_keys, k, sizeof s_keys);
    moves_page(m);
    if (!pause_ours(m)) return;
    if (s_resume) k[0] = k[1] = 0, k[2] = 1;
    else if (s_page == TP_TOOLS) k[0] = k[1] = k[2] = 0;
}

static void menu_view(const uint8_t *m, uint32_t work) {
    const uint32_t g = pause_menus(m) + 0x10c8u;
    pthread_mutex_lock(&s_mx);
    s_view.menu = s_open, s_view.page = s_page;
    s_view.sel = s_page ? s_sel : (int16_t)rd16(m, work + 8u);
    for (int i = TG_CPU; i <= TG_DISPLAY; i++) s_view.val[i] = (int16_t)rd16(m, g + 2u * (uint32_t)(i - TG_CPU));
    s_view.val[TG_CONTINUE] = s_take_n > 0;
    s_view.invuln = s_invuln, s_view.recording = s_recording, s_view.playing = s_playing, s_view.reversal = s_reversal;
    s_view.block = s_block, s_view.rec_len = s_take_n;
    memset(s_view.track, 0, sizeof s_view.track);
    for (int i = 0; i < s_take_n; i++) {
        const uint16_t b = (uint16_t)(s_rec_b[i] | stick_ways(s_rec_st[i][2], s_rec_st[i][3]));
        s_view.track[i * TH_TRACK / s_take_n] |= (uint8_t)((b & 0xf000 ? 1 : 0) | (b & 0x0fff ? 2 : 0));
    }
    pthread_mutex_unlock(&s_mx);
}

void F_0024e690(CPU *restrict c, uint8_t *restrict m);
void hle_train_pause(CPU *restrict c, uint8_t *restrict m) {
    const int ours = pause_ours(m);
    uint32_t work = pause_work(m);
    if (ours && s_resume) wr16(m, work + 8u, 0);           /* (its first row closes it) */
    memset(s_keys, 0, sizeof s_keys);
    F_0024e690(c, m);
    s_resume = 0;
    work = pause_work(m);
    s_open = ours && work && rd32(m, work + 4u) <= 1u;
    if (!work) return;
    const uint16_t now = (uint16_t)plat_pad_buttons(), hit = (uint16_t)(now & ~s_menu_prev);
    s_menu_prev = now;
    if (s_open && rd32(m, work + 4u) == 1u) {
        if (s_page == TP_GAME && s_keys[0] && !trainhud_live(TP_GAME, TG_DISPLAY, s_view.val) && rd16(m, work + 8u) == TG_DISPLAY) {
            int to = TG_RESET;
            if (s_keys[0] > 0) for (to = TG_ROLL; to && !trainhud_live(TP_GAME, to, s_view.val); ) to--;
            wr16(m, work + 8u, (uint16_t)to);
        }
        if (hit & 0x000c) s_page = !s_page, og_sound(c, m, 2);
        else if (s_page == TP_TOOLS) {
            s_view.val[TG_CONTINUE] = s_take_n > 0;
            if (s_keys[0]) {
                do s_sel = (s_sel - s_keys[0] + TT_N) % TT_N; while (!trainhud_live(TP_TOOLS, s_sel, s_view.val));
                og_sound(c, m, 2);
            } else if (s_keys[1] || s_keys[2]) {
                if (menu_act(m, s_keys[1], s_keys[2])) og_sound(c, m, s_keys[2] ? 5 : 2);
            }
        }
    }
    menu_view(m, work);
}

/* its window and its rows are not drawn: runtime/ui.c draws the menu */
static int s_hush;
void F_00247e00(CPU *restrict c, uint8_t *restrict m);
int (*pause_window_not)(void);                            /* the window is another screen's (rematch.c): nothing of it */
void hle_pause_window(CPU *restrict c, uint8_t *restrict m) { if (!s_hush && !(pause_window_not && pause_window_not())) F_00247e00(c, m); }
void F_0024af60(CPU *restrict c, uint8_t *restrict m);
void hle_train_pause_draw(CPU *restrict c, uint8_t *restrict m) { if (!s_hush) F_0024af60(c, m); }
void F_0024aac0(CPU *restrict c, uint8_t *restrict m);
void hle_train_psdrw(CPU *restrict c, uint8_t *restrict m) {
    s_hush = pause_ours(m);
    F_0024aac0(c, m);
    s_hush = 0;
}
void F_0024a720(CPU *restrict c, uint8_t *restrict m);
void hle_train_ask_draw(CPU *restrict c, uint8_t *restrict m) {      /* (what is left of it: the darkness behind and on the way out) */
    s_hush = s_live && !(rd32(m, pause_menus(m) + 0x10b0u) & 2u);
    F_0024a720(c, m);
    s_hush = 0;
}
void F_00248430(CPU *restrict c, uint8_t *restrict m);
void hle_pause_question(CPU *restrict c, uint8_t *restrict m) { if (!s_hush) F_00248430(c, m); }
void F_00248de0(CPU *restrict c, uint8_t *restrict m);
void hle_pause_moves(CPU *restrict c, uint8_t *restrict m) { if (!s_hush) F_00248de0(c, m); }

/* ---- any other fight's pause, and the menu after a fight: the same, with the rows the game has for each mode */
static PauseView s_pause;
int pause_view(PauseView *out) {
    pthread_mutex_lock(&s_mx);
    *out = s_pause;
    pthread_mutex_unlock(&s_mx);
    return out->up && (uint32_t)(rt_now_us() / 1000u) - out->at < 160u;
}
int pause_on(void) { PauseView v; return pause_view(&v); }
int pause_hushed(void) { return s_hush; }
static void pause_see(const uint8_t *m, uint32_t a, int second) {
    static int top;
    const uint32_t w = pause_menus(m);
    s_hush = a && w && !(rd32(m, w + 0x10b0u) & 2u) && !(pause_window_not && pause_window_not());
    if (!s_hush) return;
    int n = 0;
    float t;
    const uint32_t rows = pause_rows(m, &n), t_ = rd32(m, a + 0x20u);
    memcpy(&t, &t_, 4);
    if (n < 1 || n > PW_ROWS || !rows) { s_hush = 0; return; }
    PauseView v = {.at = (uint32_t)(rt_now_us() / 1000u), .n = n, .sel = rd16(m, a + 8u), .after = (rd16(m, w + 0x10c6u) & 3u) == 1, .who = (int16_t)rd16(m, w + 0x10c2u)};
    v.up = t < 18000.f && (second || rd32(m, a + 4u) <= 1u);
    for (int i = 0; i < n; i++) v.row[i] = (uint8_t)(rd32(m, rows + 12u * (uint32_t)i + 8u) % PW_N);
    if (second && v.sel < n) {
        v.ask = rd32(m, rows + 12u * (uint32_t)v.sel + 4u) == 1 ? TA_MOVES : TA_SURE;
        v.ask_row = v.row[v.sel], v.ask_no = rd16(m, a + 0xau) != 0;
        if (v.ask == TA_MOVES && (v.mv_n = (int)rd32(m, a + 0x18u)) > 0) {
            v.mv_at = (int)((rd32(m, a + 0x14u) + rd16(m, a + 0xau)) % (uint32_t)v.mv_n);
            moves_seen(m, v.mv_n, v.mv_at, &top, v.mv), v.mv_top = top;
        }
    } else top = 0;
    pthread_mutex_lock(&s_mx);
    s_pause = v;
    pthread_mutex_unlock(&s_mx);
}
static void pause_test(uint8_t *m) {                      /* (tests) the game's own pause, with another mode's rows */
#ifdef IW_PC_DEBUG
    const char *k = getenv("IW_PAUSE_KIND");
    if (k) wr16(m, pause_menus(m) + 0x1070u, (uint16_t)atoi(k)), s_hush = getenv("IW_PAUSE_OLD") ? 0 : s_hush;
#else
    (void)m;
#endif
}
void F_0024c950(CPU *restrict c, uint8_t *restrict m);
void hle_pause_draw(CPU *restrict c, uint8_t *restrict m) {
    pause_see(m, rd32(m, c->r[4].w[0] + 0x30u), 0), pause_test(m);
    F_0024c950(c, m);
    s_hush = 0;
}
void F_0024c4d0(CPU *restrict c, uint8_t *restrict m);
void hle_pause_ask_draw(CPU *restrict c, uint8_t *restrict m) {
    pause_see(m, rd32(m, c->r[4].w[0] + 0x30u), 1), pause_test(m);
    F_0024c4d0(c, m);
    s_hush = 0;
}
