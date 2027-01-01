/* libpad, high level: one DualShock 2 in port 0, read from the host's controls. */
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "netplay.h"
#include "target.h"
#include "trainhud.h"

#define A0 gpr(c, 4)
#define A1 gpr(c, 5)
#define A2 gpr(c, 6)
#define A3 gpr(c, 7)
#define HLE(name) void name(CPU *restrict c, uint8_t *restrict m)

static int s_pressure;
#ifdef IW_PC_DEBUG
int lab_on(void);                       /* (lab.h, the test bench) */
uint32_t lab_pad(int port, int run);
#else
#define lab_on() 0
#define lab_pad(p, r) 0u
#endif
void plat_rumble(int small, int large);    /* (the app) */

HLE(hle_scePadInit) { (void)m; set_ret(c, 1); }
HLE(hle_scePadEnd) { (void)m; set_ret(c, 1); }
HLE(hle_scePadPortOpen) {
    (void)m;
    rt_log("pad: open port %u slot %u buffer %08x", A0, A1, A2);
    set_ret(c, 1);
}
HLE(hle_scePadPortClose) { (void)m; set_ret(c, 1); }

/* Dragon Mission's third-person fields: the field's task "[MSNF] MAIN" on the game's list (tasks.c) and no fight's
   "[BTL] MAIN" (by their names: the tasks' functions change with their states). There the Vita's shoulder buttons
   and its rear touch pad trade places (plat_vita.c plat_pad_buttons): the field's L2 / R2 on L / R. */
static int task_named(const char *nm, const char *s) {
    size_t l = strlen(s);
    return !strncmp(nm, s, l) && (nm[l] == 0 || nm[l] == ' ');
}
int pad_dm_field(void) {
    int field = 0;
    uint32_t n;
    memcpy(&n, g_ram + 0x4acd58u, 4);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u; k++) {
        const char *nm = (const char *)g_ram + (n & 0x1FFFFFFu);
        if (task_named(nm, "[BTL] MAIN")) {
            field = 0;
            break;
        }
        if (task_named(nm, "[MSNF] MAIN"))
            field = 1;
        memcpy(&n, g_ram + ((n + 0x28u) & 0x1FFFFFFu), 4);
    }
    static int last = -1;
    if (field != last && getenv("IW_PAD_LOG")) {
        extern volatile uint32_t g_task_steps;
        rt_log("pad: step %u: %s", g_task_steps,
               field ? "Dragon Mission's field (the Vita's L / R and rear pad trade places)" : "not a Dragon Mission field");
    }
    last = field;
    return field;
}

/* a fight goes on: its task is there, and its work (at gp - 0x7380, as in panel.c) has 0 at + 0x8b7c (1: the pause) and
   at + 0x8c15 (1: the entrance, where START pauses nothing) */
static int fight_runs(int *paused) {
    uint32_t n, w, run;
    int there = 0;
    *paused = 0;
    memcpy(&n, g_ram + 0x4acd58u, 4);
    for (int k = 0; k < 256 && n && (n & 0x1FFFFFFu) != 0x4acd70u && !there; k++) {
        there = task_named((const char *)g_ram + (n & 0x1FFFFFFu), "[BTL] MAIN");
        memcpy(&n, g_ram + ((n + 0x28u) & 0x1FFFFFFu), 4);
    }
    memcpy(&w, g_ram + IW_GP - 0x7380u, 4);
    if (!there || w < 0x100000u || w > IW_RAM_SIZE - 0x20000u) return 0;
    memcpy(&run, g_ram + w + 0x8b7cu, 4);
    *paused = run == 1;
    return run == 0 && !g_ram[w + 0x8c15u];
}

/* scePadGetState: 6 = stable, 0 = disconnected */
HLE(hle_scePadGetState) {
    (void)m;
    set_ret(c, (A1 == 0 && (A0 == 0 || (A0 == 1 && (netplay_active() || np_left() || lab_on())))) ? 6 : 0);
}
HLE(hle_scePadGetReqState) { (void)m; set_ret(c, 0); }
HLE(hle_scePadSetReqState) { (void)m; set_ret(c, 0); }

/* int scePadRead(int port, int slot, unsigned char *rdata) */
extern uint32_t intro_pad(uint32_t b);
#include "select.h"
HLE(hle_scePadRead) {
    (void)m;
    int port = (int)A0;
    uint8_t *p = gptr(A2);
    if (!p || A1 != 0 || (port != 0 && !(port == 1 && (netplay_active() || np_left() || lab_on())))) {
        if (p) {   /* no controller there: a failed read, and nothing pressed (the buttons are active low: all zeros
                      would be every button held, the guard and the ki charge with them, for a game that reads it) */
            memset(p, 0, 32);
            p[0] = 0xFF;
            p[2] = p[3] = 0xFF;
            p[4] = p[5] = p[6] = p[7] = 0x80;
        }
        set_ret(c, 0);
        return;
    }
    uint32_t b;
    uint8_t sticks[4];
    if (port == 0) netplay_step();   /* (nothing unless a match goes on) */
    if (port == 0) np_presence_tick();   /* (Discord Rich Presence; Windows only) */
    if (netplay_active()) {
        b = netplay_buttons(port);
        netplay_sticks(port, sticks);
    } else {
        b = port == 0 ? plat_pad_buttons() : 0;   /* active high, PS2 bit order */
        if (port == 0) plat_pad_sticks(sticks);
        else memset(sticks, 0x80, 4);
        if (port == 0) b = select_pad(b, sticks);
        if (port == 0 && trainhud_lent()) b &= 0x0900u, memset(sticks, 0x80, 4);      /* (the buttons are the dummy's: it is being recorded) */
        if (lab_on()) { int paused, run = fight_runs(&paused); if (run) b = lab_pad(port, !paused); }
        if (port == 0) {                             /* (a rival came: out of the training) */
            extern int om_train_out(void);
            static uint32_t step;
            int paused;
            if (!om_train_out()) step = 0; else { const int run = fight_runs(&paused); b = trainhud_leave(run, step++), memset(sticks, 0x80, 4); }
        }
        if (port == 0 && np_left()) {                /* the other player is gone: START, until the fight waits */
            int paused, run = fight_runs(&paused);
            if (rematch_up()) b = 0;                                      /* (rematch.c takes the way out) */
            else if (np_leaving() && !select_on()) b = np_leave_buttons(np_fight_over());      /* (a single fight: back to the main menu; select.c leaves its own screens) */
            else if (np_pause(run, paused)) b |= 0x0800u;
        }
    }
    if (port == 0) b = intro_pad(b);   /* (tasks.c: Cross or START at the start skips to the title) */
    if (getenv("IW_PAD_LOG") && port == 0)
        pad_dm_field();   /* (logs the Dragon Mission field coming and going) */
    uint8_t d[32];
    memset(d, 0, sizeof d);
    d[0] = 0;
    d[1] = s_pressure ? 0x79 : 0x73;
    uint16_t lowact = (uint16_t)~b;
    d[2] = (uint8_t)(lowact >> 8);
    d[3] = (uint8_t)lowact;

    d[4] = sticks[0];   /* right x */
    d[5] = sticks[1];   /* right y */
    d[6] = sticks[2];   /* left x */
    d[7] = sticks[3];   /* left y */
    {   /* IW_DPAD_STICK=1 (PC): the d-pad (a test script's presses) as the left stick too (the story's fields move
           by the stick only) */
        static int on = -1;
        if (on < 0) on = getenv("IW_DPAD_STICK") != NULL;
        if (on) {
            if (b & 0x8000) d[6] = 0x00;
            if (b & 0x2000) d[6] = 0xFF;
            if (b & 0x1000) d[7] = 0x00;
            if (b & 0x4000) d[7] = 0xFF;
        }
    }
#ifdef __ANDROID__
    /* the story's fields move by the stick only, and the one on the glass is a d-pad: there it is the left stick too */
    if (port == 0 && (b & 0xf000u) && d[6] == 0x80 && d[7] == 0x80 && !netplay_active() && pad_dm_field()) {
        d[6] = b & 0x8000 ? 0x00 : b & 0x2000 ? 0xFF : 0x80;
        d[7] = b & 0x1000 ? 0x00 : b & 0x4000 ? 0xFF : 0x80;
    }
#endif
    /* pressure: right left up down triangle circle cross square L1 R1 L2 R2 */
    static const uint16_t pb[12] = {0x2000, 0x8000, 0x1000, 0x4000, 0x0010, 0x0020, 0x0040, 0x0080,
                                    0x0004, 0x0008, 0x0001, 0x0002};
    for (int i = 0; i < 12; i++)
        d[8 + i] = (b & pb[i]) ? 0xFF : 0;
    {   /* IW_PAD_TRACE=1: what the game reads, each time it changes (buttons, or a stick by more than 8) */
        static int on = -1;
        static uint8_t last[8];
        if (on < 0) on = getenv("IW_PAD_TRACE") != NULL;
        int moved = 0;
        for (int i = 2; on && i < 8; i++) moved |= abs((int)d[i] - (int)last[i]) > (i < 4 ? 0 : 8);
        if (moved) {
            rt_log("pad trace: frame %u buttons %04x sticks R %02x,%02x L %02x,%02x", g_frame_count, b, d[4], d[5], d[6], d[7]);
            memcpy(last, d, 8);
        }
    }
    memcpy(p, d, 32);
    set_ret(c, 32);
}

/* scePadInfoMode(port, slot, term, offs) */
HLE(hle_scePadInfoMode) {
    (void)m;
    int term = (int)A2, offs = (int)A3;
    uint32_t r = 0;
    switch (term) {
    case 1: r = 7; break;    /* current ID: DualShock */
    case 2: r = 7; break;    /* current extended ID */
    case 3: r = 1; break;    /* current offset */
    case 4: r = offs == -1 ? 2 : (offs == 0 ? 4 : 7); break;   /* ID table */
    }
    set_ret(c, r);
}

HLE(hle_scePadInfoAct) {
    (void)m;
    int act = (int)A2, term = (int)A3;
    if (act == -1)
        set_ret(c, 2);
    else
        set_ret(c, act == 0 ? (term == 0 ? 0 : term == 1 ? 1 : term == 2 ? 1 : 1) : (term == 0 ? 1 : term == 1 ? 1 : term == 2 ? 8 : 1));
}

HLE(hle_scePadInfoComb) { (void)m; set_ret(c, 0); }
HLE(hle_scePadSetMainMode) { (void)m; set_ret(c, 1); }
HLE(hle_scePadSetActAlign) { (void)m; set_ret(c, 1); }
HLE(hle_scePadSetActDirect) {              /* the motors: the small one on or off, the large one 0 to 255 */
    uint32_t a = A2 & (IW_RAM_SIZE - 1u);
    if (A0 == 0 && !netplay_active()) plat_rumble(m[a] & 1, m[a + 1]);
    set_ret(c, 1);
}
HLE(hle_scePadInfoPressMode) { (void)m; set_ret(c, 1); }
HLE(hle_scePadEnterPressMode) { (void)m; s_pressure = 1; set_ret(c, 1); }
HLE(hle_scePadExitPressMode) { (void)m; s_pressure = 0; set_ret(c, 1); }
HLE(hle_scePadGetFrameCount) { (void)m; set_ret(c, g_frame_count); }
HLE(hle_scePadGetPortMax) { (void)m; set_ret(c, 2); }
HLE(hle_scePadGetSlotMax) { (void)m; set_ret(c, 1); }
HLE(hle_scePadGetModVersion) { (void)m; set_ret(c, 0x0400); }
HLE(hle_scePadSetVrefParam) { (void)m; set_ret(c, 1); }
HLE(hle_scePadGetButtonMask) { (void)m; set_ret(c, 0xFFFFF); }
HLE(hle_scePadSetButtonInfo) { (void)m; set_ret(c, 1); }
HLE(hle_scePadSetWarningLevel) { (void)m; set_ret(c, 0); }
HLE(hle_scePadGetDmaStr) { (void)m; set_ret(c, 0); }
HLE(hle_scePadStateIntToStr) {
    (void)m;
    uint8_t *p = gptr(A1);
    if (p)
        strcpy((char *)p, A0 == 6 ? "STABLE" : "DISCONNECT");
    set_ret(c, 0);
}
