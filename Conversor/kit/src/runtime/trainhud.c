/* Training mode: hide the fight's status text and keep the input history and the frame meter. */
#include "trainhud.h"
#include "rt.h"
#include "target.h"
#include <pthread.h>
#include <string.h>

#define F_BASE 0x800u
#define F_SIZE 0x20d0u
#define F_STATE 0xcbcu
#define F_HITBOX 0x187cu
#define F_ARMED 0x1884u
#define F_HEALTH 0x1850u
#define F_POS 0x40u
#define F_PAD 0x13d4u
#define F_CTRL 0x1d74u
#define F_INV 0x207eu
#define TH_REC 1200
#define TH_ITEMS 6

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static ThView s_view;
static uint16_t s_held[2];
static uint8_t s_stick[2];
static uint8_t s_hold_n[2];
static uint8_t s_pip[2][TH_PIPS];
static int s_pip_n[2];
static uint8_t s_box[2], s_shot[2], s_guard[2];
static int s_phase[2];
static int s_start_n[2], s_act_n[2], s_rec_n[2];
static int s_busy_end[2];
static int s_step;
static float s_hp[2];
static uint16_t s_state[2];
static int s_live;
static int s_page, s_sel, s_invuln = 1, s_recording, s_playing, s_reversal, s_block, s_resume;
static uint16_t s_menu_prev;
static int s_take_n, s_play_i, s_play_once, s_rev_n, s_block_hold, s_free_n, s_was_stun;
static uint16_t s_prev, s_rec_b[TH_REC], s_dummy_b;
static uint8_t s_rec_st[TH_REC][4], s_dummy_st[4] = {0x80, 0x80, 0x80, 0x80}, s_phys_st[4] = {0x80, 0x80, 0x80, 0x80};
static int16_t s_pad_was;
static int s_pad_saved;
static uint32_t s_ctrl;
static float s_home[2][3];
static int s_home_ok;
static volatile int s_drive, s_eat;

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

static uint8_t stick_bits(uint8_t x, uint8_t y) {
    uint8_t d = 0;
    if (y < 0x50) d |= 1;
    if (x > 0xb0) d |= 2;
    if (y > 0xb0) d |= 4;
    if (x < 0x50) d |= 8;
    return d;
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

static uint8_t pad_stick(int side) {
    uint8_t st[4] = {0x80, 0x80, 0x80, 0x80};
    if (side == 0) plat_pad_sticks(st);
    return (uint8_t)(stick_bits(st[2], st[3]) | stick_bits(st[0], st[1]) << 4);
}

static void push_row(int side, uint16_t buttons, uint8_t stick, uint8_t frames) {
    ThView *v = &s_view;
    int n = v->rows[side];
    if (n < TH_ROWS) n++;
    memmove(&v->row[side][1], &v->row[side][0], (size_t)(n - 1) * sizeof v->row[side][0]);
    v->row[side][0].buttons = buttons;
    v->row[side][0].stick = stick;
    v->row[side][0].frames = frames;
    v->rows[side] = n;
}

static void note_input(int side, uint16_t buttons, uint8_t stick) {
    if (!s_view.rows[side]) {
        s_held[side] = buttons;
        s_stick[side] = stick;
        s_hold_n[side] = 1;
        push_row(side, buttons, stick, 1);
        return;
    }
    if (buttons == s_held[side] && stick == s_stick[side]) {
        if (s_hold_n[side] < 99) s_hold_n[side]++;
        s_view.row[side][0].frames = s_hold_n[side];
        return;
    }
    s_held[side] = buttons;
    s_stick[side] = stick;
    s_hold_n[side] = 1;
    push_row(side, buttons, stick, 1);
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
    s_drive = s_eat = 0;
    s_home_ok = 0;
    s_invuln = 1;
    memset(s_dummy_st, 0x80, 4);
}

static void menu_act(uint8_t *m) {
    if (s_sel == 0) s_invuln = !s_invuln;
    else if (s_sel == 1) {
        s_recording = 1;
        s_playing = 0;
        s_take_n = 0;
        s_page = 0;
        s_resume = 1;
        rt_log("treino: gravando dummy");
    } else if (s_sel == 2) {
        if (s_playing) {
            s_playing = 0;
            s_play_once = 0;
        } else if (s_take_n) {
            s_playing = 1;
            s_play_i = 0;
            s_play_once = 0;
            s_recording = 0;
            s_page = 0;
            s_resume = 1;
            rt_log("treino: reproduzindo %d", s_take_n);
        }
    } else if (s_sel == 3) s_reversal = (s_reversal + 1) % 3;
    else if (s_sel == 4) s_block = !s_block;
    else if (s_sel == 5) reset_home(m);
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

static void tools_step(uint8_t *m, uint16_t state[2], float hp[2], float hp0[2]) {
    uint16_t now = (uint16_t)plat_pad_buttons();
    uint16_t hit = (uint16_t)(now & ~s_prev);
    int stun = stun_state(state[1]) || s_guard[1] || (hp0[1] > 0 && hp[1] < hp0[1] - 0.5f);
    plat_pad_sticks(s_phys_st);
    save_home(m);
    if (!pause_node(m)) s_page = 0;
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
    s_eat = 0;
    dummy_own(m, s_drive);
    pthread_mutex_lock(&s_mx);
    s_view.menu = s_page;
    s_view.sel = s_sel;
    s_view.invuln = s_invuln;
    s_view.recording = s_recording;
    s_view.playing = s_playing;
    s_view.reversal = s_reversal;
    s_view.block = s_block;
    s_view.rec_len = s_take_n;
    pthread_mutex_unlock(&s_mx);
}

static void push_pip(int side, uint8_t kind) {
    if (s_pip_n[side] < TH_PIPS) s_pip[side][s_pip_n[side]++] = kind;
    else {
        memmove(s_pip[side], s_pip[side] + 1, TH_PIPS - 1);
        s_pip[side][TH_PIPS - 1] = kind;
    }
}

static void finish_action(int side) {
    if (s_phase[side] == TH_NONE || s_phase[side] == TH_STUN || s_phase[side] == TH_INVULN) return;
    s_view.startup[side] = s_start_n[side];
    s_view.total[side] = s_start_n[side] + s_act_n[side] + s_rec_n[side];
    s_phase[side] = TH_NONE;
    s_start_n[side] = s_act_n[side] = s_rec_n[side] = 0;
}

static void note_box(const uint8_t *m, uint32_t who, int shot) {
    int side = side_of_who(m, who);
    if (side < 0 || !s_live) return;
    if (rd32(m, who + F_HITBOX) || rd16(m, who + F_ARMED)) {
        if (shot) s_shot[side] = 1;
        else s_box[side] = 1;
    }
}

void trainhud_blow(const uint8_t *m, uint32_t who) {
    note_box(m, who, 0);
}

void trainhud_boxes(const uint8_t *m, uint32_t who, int shot) {
    note_box(m, who, shot);
}

void trainhud_guard(int side) {
    if (side == 0 || side == 1) s_guard[side] = 1;
}

void trainhud_step(uint8_t *m, int fight) {
    int on = training_fight(m, fight);
    if (!on) {
        pthread_mutex_lock(&s_mx);
        if (s_view.on) memset(&s_view, 0, sizeof s_view);
        pthread_mutex_unlock(&s_mx);
        s_live = 0;
        tools_clear(m);
        s_prev = 0;
        memset(s_held, 0, sizeof s_held);
        memset(s_stick, 0, sizeof s_stick);
        memset(s_hold_n, 0, sizeof s_hold_n);
        memset(s_pip_n, 0, sizeof s_pip_n);
        memset(s_phase, 0, sizeof s_phase);
        memset(s_box, 0, sizeof s_box);
        memset(s_shot, 0, sizeof s_shot);
        memset(s_guard, 0, sizeof s_guard);
        memset(s_busy_end, 0, sizeof s_busy_end);
        memset(s_state, 0, sizeof s_state);
        return;
    }
    if (!s_live) {
        memset(&s_view, 0, sizeof s_view);
        memset(s_pip, 0, sizeof s_pip);
        memset(s_start_n, 0, sizeof s_start_n);
        memset(s_act_n, 0, sizeof s_act_n);
        memset(s_rec_n, 0, sizeof s_rec_n);
        s_live = 1;
        s_step = 0;
        s_invuln = 1;
        s_prev = (uint16_t)plat_pad_buttons();
        rt_log("treino: historico e barra de frames");
    }
    s_step++;
    pthread_mutex_lock(&s_mx);
    s_view.on = 1;
    uint16_t state[2] = {0, 0}, st0[2] = {s_state[0], s_state[1]};
    float hp[2] = {0, 0}, hp0[2] = {s_hp[0], s_hp[1]};
    for (int side = 0; side < 2; side++) {
        uint32_t who = fighter(m, side);
        state[side] = who ? rd16(m, who + F_STATE) : 0;
        hp[side] = who ? rdf(m, who + F_HEALTH) : 0;
        if (who) s_view.wx[side] = rdf(m, who + F_POS);
        note_input(side, pad_held(m, side), pad_stick(side));
    }
    pthread_mutex_unlock(&s_mx);
    tools_step(m, state, hp, hp0);
    pthread_mutex_lock(&s_mx);
    for (int side = 0; side < 2; side++) {
        int other = 1 - side;
        int box = s_box[side], shot = s_shot[side], guarded = s_guard[side];
        int connected = (hp0[other] > 0 && hp[other] < hp0[other] - 0.5f)
            || (stun_state(state[other]) && !stun_state(st0[other]))
            || s_guard[other];
        uint8_t kind = TH_NONE;
        s_box[side] = s_shot[side] = 0;
        if (s_invuln && invuln_now(m, fighter(m, side), state[side])) kind = TH_INVULN;
        else if (stun_state(state[side]) || guarded || (hp0[side] > 0 && hp[side] < hp0[side] - 0.5f)) kind = TH_STUN;
        else if (shot) kind = TH_SHOT;
        else if (box || (connected && !free_state(state[side]))) kind = TH_ACTIVE;
        else if (!free_state(state[side])) {
            if (s_phase[side] == TH_ACTIVE || s_phase[side] == TH_SHOT || s_phase[side] == TH_RECOVER) kind = TH_RECOVER;
            else kind = TH_START;
        }
        if (guarded && free_state(state[side]) && kind == TH_STUN) s_guard[side] = 0;
        if (kind == TH_INVULN) s_start_n[side] = s_act_n[side] = s_rec_n[side] = 0;
        else if (kind == TH_START) s_start_n[side]++;
        else if (kind == TH_ACTIVE || kind == TH_SHOT) s_act_n[side]++;
        else if (kind == TH_RECOVER) s_rec_n[side]++;
        if (kind != TH_NONE && kind != TH_STUN && kind != TH_INVULN) {
            s_view.startup[side] = s_start_n[side];
            s_view.total[side] = s_start_n[side] + s_act_n[side] + s_rec_n[side];
        }
        if ((kind == TH_NONE || kind == TH_STUN || kind == TH_INVULN) && s_phase[side] != TH_NONE && s_phase[side] != TH_STUN && s_phase[side] != TH_INVULN) finish_action(side);
        if (kind != TH_NONE) s_busy_end[side] = 0;
        else if (!s_busy_end[side]) s_busy_end[side] = s_step;
        s_phase[side] = kind;
        if (kind == TH_STUN) s_start_n[side] = s_act_n[side] = s_rec_n[side] = 0;
        push_pip(side, kind);
        s_hp[side] = hp[side];
        s_state[side] = state[side];
        memcpy(s_view.pip[side], s_pip[side], TH_PIPS);
        if (s_pip_n[side] < TH_PIPS) {
            memmove(s_view.pip[side] + (TH_PIPS - s_pip_n[side]), s_view.pip[side], (size_t)s_pip_n[side]);
            memset(s_view.pip[side], TH_NONE, (size_t)(TH_PIPS - s_pip_n[side]));
        }
    }
    if (s_busy_end[0] && s_busy_end[1] && s_phase[0] == TH_NONE && s_phase[1] == TH_NONE) {
        int adv = s_busy_end[1] - s_busy_end[0];
        if (adv > 99) adv = 99;
        if (adv < -99) adv = -99;
        s_view.advantage = adv;
        s_view.have_adv = 1;
    }
    pthread_mutex_unlock(&s_mx);
}

int trainhud_on(void) {
    int on;
    pthread_mutex_lock(&s_mx);
    on = s_view.on;
    pthread_mutex_unlock(&s_mx);
    return on;
}

int trainhud_hide(const uint8_t *m) {
    extern int g_in_fight;
    return training_fight(m, g_in_fight);
}

void trainhud_view(ThView *out) {
    pthread_mutex_lock(&s_mx);
    *out = s_view;
    pthread_mutex_unlock(&s_mx);
}

uint32_t trainhud_port0(uint32_t b) {
    return b;
}

int trainhud_port1(void) {
    return 0;
}

uint32_t trainhud_port1_buttons(void) {
    return 0;
}

void trainhud_sticks(int port, uint8_t st[4]) {
    (void)port;
    (void)st;
}

int trainhud_pause_page(void) {
    return s_page;
}

int trainhud_pause_up(void) {
    return pause_node(g_ram) != 0;
}

int trainhud_pause_sel(void) {
    return s_sel;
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

void F_00231740(CPU *restrict c, uint8_t *restrict m);
void hle_punch_boxes(CPU *restrict c, uint8_t *restrict m) {
    uint32_t who = c->r[4].w[0];
    F_00231740(c, m);
    trainhud_boxes(m, who, 0);
}

void F_00231eb0(CPU *restrict c, uint8_t *restrict m);
void hle_grab_boxes(CPU *restrict c, uint8_t *restrict m) {
    F_00231eb0(c, m);
    trainhud_boxes(m, c->r[4].w[0], 0);
}

void F_00225560(CPU *restrict c, uint8_t *restrict m);
void hle_shot_boxes(CPU *restrict c, uint8_t *restrict m) {
    F_00225560(c, m);
    trainhud_boxes(m, c->r[4].w[0], 1);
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
