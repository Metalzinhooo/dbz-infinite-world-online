/*
 * Online play.
 *
 * Rooms. The host listens on a TCP port (7777) and answers, on UDP port 7776, the questions other players' games
 * broadcast on the local network. A room on another network is reached by its address (its port forwarded there).
 *
 * The server, if one is set (Servidor/salas.py), has rooms, queues, ranked fights, lobbies and the players' accounts.
 * A room opened here is told to it as well; who joins through it talks to the host by way of it, so nobody's router has
 * to let anyone in. From then on it is the same conversation as a direct one, and the server reads it: it compares both
 * games' states and results, keeps the score, and lets a player whose connection fell come back (M_RESUME: the pads
 * since are said again). It also passes both players' pads on to who watches (M_SPADS): a watcher's game runs the same
 * steps from the same state with those pads, compares its state with the host's as the players do, and has no pad of its
 * own. One who comes late has the whole match from its start, run as fast as the machine can until it is level.
 *
 * A server given as wss://name is reached through HTTPS (free tunnels carry nothing else): the same bytes inside a
 * WebSocket, which Windows itself speaks (WinHTTP). ws_dial gives a socket like any other, so nobody else notices.
 *
 * The match. Lockstep: the two games run the same steps from the same state and only the pads travel. What a player
 * presses at step n is sent at once and takes effect in both games at step n + delay; a game that has not got the
 * other's pad for a step waits for it. No position, hit or health is sent: both games work them out. A fight's state
 * is hashed every 60 steps and compared, so a difference is found and told (np_desync_step), not hidden.
 *
 * By way of the server a pad goes two ways: through it, as always (it checks every one, and keeps them for who watches),
 * and straight to the other player by UDP, with the last ones not known to have got there. Whichever comes first is
 * played. A byte lost on TCP holds up all that comes after it for as long as a third of a second; here the next packet
 * has it. Where the two routers do not let them meet, the server's way is there as before. (the direct way, below)
 *
 * After a fight both players choose in one menu (rematch.c). Each says only its own arrow (M_VOTE), the judge (the
 * server; the host where there is none) says where both are (M_BOARD) and, once, what was decided (M_DECIDE) and the
 * step it takes effect in both games: one that neither can have come to yet, for want of the other's pads.
 *
 * Threads: one of ours talks to the server until it hands a socket over (its waits hold nobody up); another owns the
 * sockets' reading, the rooms and the timeouts; the game's thread only queues its pad
 * and waits, at most LOST_MS, for the other's.
 */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <windows.h>
#endif
#include <ctype.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "rt.h"
#include "tune.h"
#include "netplay.h"
#include "skins.h"
#include "replay.h"
#include "stagevote.h"
#include "select.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __ANDROID__
#include "android/android.h"
#endif
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define closesocket close
static int net_err(void) { return errno; }
static int would_block(int e) { return e == EAGAIN || e == EWOULDBLOCK || e == EINPROGRESS; }
static void no_block(SOCKET s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#else
static int net_err(void) { return WSAGetLastError(); }
static int would_block(int e) { return e == WSAEWOULDBLOCK; }
static void no_block(SOCKET s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
#endif

#define FIND_PORT 7776
#define NP_VERSION 6u
#define MAGIC 0x4f4e4944u     /* "DINO" */
#define JOIN_MS 8000u         /* a room that does not answer */
#define LOST_MS 8000u         /* the other player says nothing */
#define SERVER_LOST_MS 6000u  /* the server says nothing (while the other player is away, it does) */
#define AWAY_MS 21000u        /* tries to come back (Servidor/config.json: reconectar_s) */
#define RING 256u             /* steps of pads kept */

enum { M_HELLO = 1, M_PING, M_PONG, M_READY, M_REGION, M_GO, M_PAD, M_HASH, M_BYE, M_RESULT, M_FIGHT, M_RESUME, M_SPADS, M_VOTE, M_BOARD, M_DECIDE, M_PEER, M_PADS, M_SAY = 64 };
typedef struct { uint32_t buttons; uint8_t sticks[4]; } Pad;
typedef struct { uint32_t magic, version, delay; char name[NP_NAME]; } Hello;
typedef struct { uint32_t step; Pad pad; } PadMsg;
typedef struct { uint32_t step, hash; } HashMsg;
typedef struct { uint32_t magic, version, id, port; char name[NP_NAME]; uint8_t ask, quick, pad[2]; } Find;

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER, s_tx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_cv = PTHREAD_COND_INITIALIZER;
static int s_started, s_state, s_hosting, s_peer_ready, s_go, s_hello_in;
static volatile int s_active;
static SOCKET s_listen = INVALID_SOCKET, s_sock = INVALID_SOCKET, s_find = INVALID_SOCKET;
static char s_error[96], s_name[NP_NAME] = "PLAYER", s_peer[NP_NAME], s_ip[16] = "127.0.0.1";
static uint64_t s_since, s_heard, s_pinged, s_asked;
static int s_ping = -1, s_connecting, s_browse, s_visible, s_quick, s_quick_port;
static char s_server[64];
static int s_server_ok;
static uint32_t s_my_delay = 3, s_delay, s_id;
static int s_by_server;                       /* the match goes by way of the server */
/* what is asked of the server: one thing at a time, on a connection of its own, that becomes the match's */
enum { J_NONE, J_HOST, J_JOIN, J_QUEUE, J_RESUME, J_WATCH };
static struct { int kind; char cmd[96]; } s_job;
static uint32_t s_job_n;                /* (each request's number: an answer to an old one is dropped) */
static char s_mid[12], s_token[20], s_names[2][NP_NAME], s_code[8], s_title[16], s_pass[12];
static int s_near, s_srv_delay, s_flags, s_watch, s_wait_s, s_wait_n, s_peer_away, s_watchers;
static uint64_t s_away_since, s_asked_again, s_wait_at;
/* a match's fights (np_fight) */
typedef struct { uint32_t step, steps, hash; float hp[2]; int16_t chars[2]; int8_t winner; uint8_t kind; int16_t stage; } MatchResult;
/* (these three as Servidor/decisao.py has them) */
typedef struct { uint32_t id; uint16_t seq; uint8_t row, ok; } VoteMsg;
typedef struct { uint32_t id; uint8_t fight, row[2], ok, secs, left, allowed, open; } Board;
typedef struct { uint32_t id; uint8_t fight, flow, choice[2]; uint32_t step; } Decision;
typedef char vote_sizes[sizeof(VoteMsg) == 8 && sizeof(Board) == 12 && sizeof(Decision) == 12 ? 1 : -1];
static Board s_board;
static Decision s_decision[256];        /* by the fight's number: who watches from behind has them before their time */
static VoteMsg s_vote;                  /* what we said last */
static int s_votes, s_menu_up, s_over;  /* the match has that menu (king of the hill has not: the next one waits); the menu is on the screen; the match was ended in it */
/* the host as the judge, in a room of the local network: casual fights, no limit */
#define JUDGE_MS 45000u
#define JUDGE_EXIT_MS 15000u            /* (who leaves does not wait for all of it) */
#define SHOW_STEPS 50u                  /* what was decided is on the screen before it happens */
static struct { int on; uint32_t id; uint8_t fight, row[2], ok[2], open[2]; uint16_t seq[2]; uint64_t end, said; } s_judge;
typedef char result_size[sizeof(MatchResult) == 28 ? 1 : -1];   /* (as Servidor/partida.py has it) */
static MatchResult s_result;
static int s_results, s_fight_on, s_start_held;
static uint32_t s_leave_from, s_leave_at;     /* the step the game's menu after a single fight came up; the same, once the match is gone */
static uint32_t s_fight_from;
/* what a watcher has been sent: both players' pads from step 0 on, the host's states */
static Pad (*s_spec)[2], s_spec_last[2];
static uint32_t s_spec_n, s_spec_cap, s_spec_hash[4096], s_spec_same;
static int s_spec_end;
static struct { uint8_t *b; uint32_t n, at; int on, fast; } s_rp;     /* a replay being seen: its frames, the next one */
#define SPEC_CUSHION 18u                /* steps kept in hand, so that a late message does not stop the picture */
extern volatile int g_start_fast;       /* (tasks.c) 1: steps as fast as they come; 2: and not drawn */
static struct { NpRoom r; uint64_t seen; uint8_t quick; } s_room[NP_ROOMS];
/* the match */
static uint32_t s_step, s_desync;
static volatile int s_pause, s_left;
static Pad s_mine[RING], s_theirs[RING], s_now[2];
static uint32_t s_got;        /* the other's pads are here for the steps before this one */
static uint32_t s_tcp_got;    /* those that came by the connection: the server has them too */
static struct { uint32_t n, ms, worst, steps, direct; } s_late;       /* (the log) the steps that waited for the other's pad */
/* The two games keep level (the direct way): one that is ahead waits for pads the other has time to spare for, and the
   delay has to cover it. Each moves its own blank by up to NUDGE_US a step (kernel.c) until neither is ahead. */
#define NUDGE_US 500
volatile int g_net_nudge_us;
static uint64_t s_step_us;              /* when this step began */
static float s_lead;                    /* steps this game is ahead of the other's packets */
static uint32_t s_leads;
static struct { uint32_t step, hash; } s_my_hash[16], s_their_hash[16];
static uint8_t *s_in;
static uint32_t s_in_n, s_in_cap;
static uint32_t s_regions_in;
static const NpRegion *s_want;
static int s_want_n;

#define LOCK pthread_mutex_lock(&s_mx)
#define UNLOCK pthread_mutex_unlock(&s_mx)
static uint64_t now_ms(void) { return plat_time_us() / 1000u; }

/* (s_mx held) */
static void direct_close(void);
static uint32_t s_held_n;
static void close_all(void) {
    if (s_sock != INVALID_SOCKET) closesocket(s_sock);
    if (s_listen != INVALID_SOCKET) closesocket(s_listen);
    s_sock = s_listen = INVALID_SOCKET;
    s_connecting = s_peer_ready = s_go = s_hello_in = s_active = 0;
    s_in_n = s_regions_in = s_got = s_tcp_got = s_held_n = 0;
    direct_close();
    s_by_server = s_peer_away = 0;
    s_away_since = 0;
    s_job.kind = J_NONE, s_job_n++;
    if (s_watch) g_start_fast = 0;
    match_log_end();
    rp_end();
    free(s_rp.b), s_rp.b = NULL;
    memset(s_theirs, 0, sizeof s_theirs);
    s_ping = -1;
}
static void fail(int state, const char *fmt, ...) {
    if (s_active) s_left = s_pause = 1;       /* (the fight does not go on against nobody: pad.c presses START) */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_error, sizeof s_error, fmt, ap);
    va_end(ap);
    close_all();
    s_quick = 0;
    s_state = state;
    rt_log("online: %s", s_error);
    pthread_cond_broadcast(&s_cv);
}

static void job(int kind, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_job.cmd, sizeof s_job.cmd, fmt, ap);
    va_end(ap);
    s_job.kind = kind, s_job_n++;
}
/* the connection fell: by way of the server there is a way back, for some seconds */
static void lost(const char *why) {
    if (!s_active || !s_by_server || s_watch) { fail(s_state == NP_JOINING ? NP_FAILED : NP_LOST, "%s", why); return; }
    if (s_sock != INVALID_SOCKET) closesocket(s_sock);
    s_sock = INVALID_SOCKET;
    s_in_n = s_held_n = 0;
    if (!s_away_since) { s_away_since = now_ms(); rt_log("online: the connection fell at step %u: trying again", s_step); }
    if (s_job.kind != J_RESUME) job(J_RESUME, "RESUME %s %s\n", s_mid, s_token);
    pthread_cond_broadcast(&s_cv);
}

/* (s_mx held) a whole message to the other player; 0: the connection is gone. It goes in one piece, a tunnel's message.
   While the direct way brings the other our pads, the server, that only checks and keeps them, has them s_hold at a time
   (HOLD_STEPS, well under AHEAD): a sixth of the messages, and as M_PADS (flag 32 of its GO) a quarter of the bytes. Any other message takes with it the ones held, before it. */
#define HOLD_STEPS 6u
#define HOLD_MAX 16u
static uint8_t s_held[HOLD_MAX * (4u + sizeof(PadMsg))];
static uint32_t s_hold = 1;             /* pads a message; s_held_n: the bytes waiting */
/* the pads held, into out, as one M_PADS if they follow one another: the first step, how many, and of each a byte, 1 and
   the pad if it is not the one before it in the message. Else, and for a server of before, as they are. (never longer) */
static uint32_t pack_held(uint8_t *out) {
    const uint32_t each = 4u + sizeof(PadMsg), n = s_held_n / each;
    PadMsg q, last = {0};
    uint32_t at = 9;
    int ok = n > 1 && s_by_server && (s_flags & 32);
    for (uint32_t i = 0, first = 0; ok && i < n; i++) {
        memcpy(&q, s_held + i * each + 4u, sizeof q);
        if (!i) first = q.step, memcpy(out + 4, &first, 4);
        ok = q.step == first + i;
        const int same = i && !memcmp(&q.pad, &last.pad, sizeof q.pad);
        out[at++] = !same;
        if (!same) memcpy(out + at, &q.pad, sizeof q.pad), at += sizeof q.pad;
        last = q;
    }
    if (!ok) { memcpy(out, s_held, s_held_n); return s_held_n; }
    out[0] = M_PADS, out[1] = (uint8_t)(at - 4u), out[2] = (uint8_t)((at - 4u) >> 8), out[3] = 0, out[8] = (uint8_t)n;
    return at;
}
static int send_msg(uint8_t type, const void *p, uint32_t n) {
    uint8_t b0[sizeof s_held + 4u + 256u];
    uint32_t n0;
    SOCKET s = s_sock;
    if (s == INVALID_SOCKET) return 0;
    int ok = 1;
    uint64_t t0 = now_ms();
    if (type) {
        const uint8_t head[4] = {type, (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16)};
        if (type == M_PAD) {
            memcpy(s_held + s_held_n, head, 4), memcpy(s_held + s_held_n + 4, p, n);
            s_held_n += 4u + n, n = 0;
            if (s_held_n < s_hold * (4u + sizeof(PadMsg))) return 1;
        }
        n0 = pack_held(b0);
        if (type != M_PAD) memcpy(b0 + n0, head, 4), n0 += 4;
    } else n0 = pack_held(b0);               /* (0: only those held) */
    s_held_n = 0;
    if (n && n <= 256u) memcpy(b0 + n0, p, n), n0 += n, n = 0;
    pthread_mutex_lock(&s_tx);
    for (int part = 0; part < 2 && ok; part++) {
        const char *b = part ? (const char *)p : (const char *)b0;
        uint32_t left = part ? n : n0;
        while (left) {
            int k = (int)send(s, b, left, 0);
            if (k > 0) { b += k; left -= (uint32_t)k; continue; }
            if (k < 0 && would_block(net_err()) && now_ms() - t0 < LOST_MS) { plat_sleep_us(500); continue; }
            ok = 0;
            break;
        }
    }
    pthread_mutex_unlock(&s_tx);
    return ok;
}

/* Games from 1.4 on give both players every skill to choose from (secret.c, 0x2b81f0); one of before has its own lists,
   and the two would part. A game says it can in the last byte of its name, always 0 before; the host, when both can, in
   the last word of the first region it sends (0 there), which is how who watches and a replay know too. */
#define CAN_FULL 1
#define FULL_MARK 0x4c4c5546u
static int s_peer_can, s_full;
/* skins are changed as costumes are, while fighters are chosen, and a costume is part of what both games must agree on.
   So each knows what both accounts have (the server says it: SKINS), and works out both sides' choices from the pads.
   Only when both games can: the guest says so in its hello (over the delay, that nobody reads of it: SKINS_BIT and how many
   skins it knows), the host in the first region's last word, that who watches and the replays have as well */
#define SKINS_BIT 0x80000000u
static int s_skins_on, s_peer_skins, s_srv_skins, s_wears[2], s_srv_magic, s_magics[2];
static uint32_t s_has[2], s_srv_has[2];     /* bit n: skin n */
/* a skin for every fighter may be had for some of them alone: bit n, fighter n (OWN, of the server's). And the skins after the
   15th, that the flags' and the mark's four bits cannot tell (LOOK; -1: as the flags say). The host says both again in a
   region that is none, as the vote's, for who watches and the replays */
#define OWN_MARK 0xffffffe0u
static uint64_t s_some[2][SKINS + 1], s_srv_some[2][SKINS + 1], s_own_some[SKINS + 1];
static int s_look[2] = {-1, -1}, s_srv_look[2] = {-1, -1};
/* each fighter's own skin (SUIT, of the server's; 0: the game's clothes): after the others in that region, eight fighters to a
   pair of words, with a side of 2 or 3 that the games before it pass by */
enum { SUITS = 48 };
static uint8_t s_suit[2][SUITS], s_srv_suit[2][SUITS], s_own_suit[SUITS];
static int s_suited, s_srv_suited;
static int own_words(uint32_t *w) {
    int n = 4;
    w[0] = OWN_MARK, w[1] = (uint32_t)s_look[0], w[2] = (uint32_t)s_look[1], w[3] = 0;
    for (int i = 0; i < 2; i++) for (int k = 1; k <= SKINS; k++) if (s_some[i][k]) w[n++] = (uint32_t)(i << 8 | k), w[n++] = (uint32_t)s_some[i][k], w[n++] = (uint32_t)(s_some[i][k] >> 32), w[3]++;
    for (int i = 0; s_suited && i < 2; i++) for (int k = 0; k < SUITS / 8; k++) w[n++] = (uint32_t)((2 + i) << 8 | k), memcpy(&w[n], &s_suit[i][8 * k], 8), n += 2, w[3]++;
    return n * 4;
}
enum { OWN_WORDS = 4 + 2 * SKINS * 3 + 2 * SUITS / 8 * 3 };
/* "0a0b...": two digits for each fighter */
void np_suits_read(const char *l, uint8_t *suit) {
    memset(suit, 0, SUITS);
    for (int i = 0, v; i < SUITS && isxdigit((unsigned char)l[2 * i]) && isxdigit((unsigned char)l[2 * i + 1]) && sscanf(l + 2 * i, "%2x", (unsigned *)&v) == 1; i++) suit[i] = v <= SKINS ? (uint8_t)v : 0;
}
static int s_peer_sv, s_sv_on;              /* the vote for the stage (stagevote.c): the guest knows it; this match has it */
/* the competitive rules (comp.h), of any match between two games that know them: as with the vote, the guest says so in its
   hello, and the host answers in a region that is none, for who watches and the replays as well */
/* which rules they are has a number, 1 to 7, raised with any change that a fight would show: with another number there are
   none, and both games play the disc's. The host's answer has it as well, and which of the two sets this match has (they
   who watch are not told that a fight is ranked) */
#define RULES 5u
int np_is_ranked(void);
#ifdef IW_PC_DEBUG                  /* (the test build may say it has others) */
static uint32_t try_rules(void) { const char *e = getenv("IW_RULES"); return e ? (uint32_t)atoi(e) : 5u; }
#undef RULES
#define RULES try_rules()
#endif
#define COMP_CAN ((RULES & 3u) << 4 | (RULES & 4u) << 5)      /* (of the low byte: 0x40 is the stages' vote) */
#define COMP_MARK 0xffffffd0u
/* 3: a tournament's, but the two capsules that bring a fighter back to life count: any match but a ranked one, when both games know
   of it. The guest says so in a ping of four bytes after its hello, that a game of before sends back and thinks no more of */
#define AGAIN_CAN 0x4e494741u
static int s_peer_comp, s_peer_again, s_comp_on;
int np_again(void) { return s_active && s_comp_on == 3; }
int np_comp(void) { return s_comp_on == 3 ? 2 : s_comp_on; }                        /* 0 none, 1 the mod's (not in use), 2 a tournament's (comp.h) */
/* a room's own rules (netplay.h, NR_): the server gives them to both, the host says them to who watches and to the replay */
#define RULE_MARK 0xffffffc0u
static uint32_t s_srv_rules, s_rules;
#define TUNE_MARK 0xffffffb0u
static struct { uint32_t mark; Tune t; } s_srv_tune, s_tune;        /* (.mark: set when there is one) */
const Tune *np_tune(void) { return s_active && s_tune.mark ? &s_tune.t : NULL; }
/* "TUNE n,n,..." begins it; "TUNE+ a-b,c" and "TUNE- a-b,c" add to the two sets */
static void tune_read(const char *p) {
    char *end;
    if (*p == ' ') {
        Tune t;
        memset(&t, 0, sizeof t);
        static const int16_t first[T_N] = TUNE_DEFAULTS;
        memcpy(t.v, first, sizeof first);
        for (int i = 0; i < T_N; i++, p = end + (*end == ',')) {
            const long v = strtol(p, &end, 10);
            if (end == p) { if (i < T_FIRST) return; break; }
            t.v[i] = (int16_t)v;
        }
        s_srv_tune.t = t, s_srv_tune.mark = TUNE_MARK;
        return;
    }
    if (s_srv_tune.mark && *p == '*') {
        Tune *t = &s_srv_tune.t;
        for (p++; t->nh < TUNE_HITS; p = end + 1) {
            const long who = strtol(p, &end, 10);
            if (end == p || *end != ':') return;
            const long act = strtol(end + 1, &end, 16);
            if (*end != ':') return;
            const long blow = strtol(end + 1, &end, 10);
            if (*end != ':') return;
            const long v = strtol(end + 1, &end, 10);
            t->h[t->nh++] = (TuneHit){(uint8_t)who, (uint8_t)blow, (uint16_t)act, (int16_t)v};
            if (*end != ',') return;
        }
        return;
    }
    if (!s_srv_tune.mark || (*p != '+' && *p != '-')) return;
    uint8_t *set = *p == '+' ? s_srv_tune.t.on : s_srv_tune.t.off;
    for (p++; ; p = end + 1) {
        const long a = strtol(p, &end, 10);
        if (end == p) return;
        long b = a;
        if (*end == '-') b = strtol(end + 1, &end, 10);
        for (long id = a > 0 ? a : 0; id <= b && id < TUNE_CAPS; id++) set[id >> 3] |= (uint8_t)(1 << (id & 7));
        if (*end != ',') return;
    }
}
static int s_set[3], s_pts[7], s_pts_in;
uint32_t np_rules(void) { return s_active ? s_rules : 0; }
int np_points(int p[7]) { LOCK; const int has = s_pts_in; memcpy(p, s_pts, sizeof s_pts); UNLOCK; return has; }
int np_score(int won[2]) { won[0] = s_set[0], won[1] = s_set[1]; return s_active ? s_set[2] : 0; }
static uint32_t start_mark(void) {
    return s_skins_on ? SKINS_BIT | (uint32_t)s_full << 30 | (s_has[0] >> 1 & 0x7FFF) << 15 | (s_has[1] >> 1 & 0x7FFF) : s_full ? FULL_MARK : 0;
}
int np_full(void) { return s_active && s_full; }

static uint32_t my_delay(void) { return s_by_server ? (uint32_t)s_srv_delay : s_my_delay; }
static void say_hello(void) {
    Hello h = {MAGIC, NP_VERSION, my_delay(), ""};
    memcpy(h.name, s_name, NP_NAME);
    h.name[NP_NAME - 1] = CAN_FULL;
    if (!s_hosting && s_by_server) h.delay |= SKINS_BIT | (uint32_t)SKINS << 8;
    if (!s_hosting) h.delay |= SV_CAN | COMP_CAN;
    send_msg(M_HELLO, &h, sizeof h);
    if (!s_hosting && !getenv("IW_NO_AGAIN")) send_msg(M_PING, &(uint32_t){AGAIN_CAN}, 4);
    if (s_by_server && (s_flags & 32)) send_msg(M_PADS, (const uint8_t[5]){0}, 5);     /* (none: the server knows we can read them) */
    s_heard = now_ms();
}

static void compare_hashes(void) {
    for (int i = 0; i < 16; i++)
        for (int k = 0; k < 16; k++)
            if (s_my_hash[i].step && s_my_hash[i].step == s_their_hash[k].step && s_my_hash[i].hash != s_their_hash[k].hash && !s_desync) {
                s_desync = s_my_hash[i].step;
                rt_log("online: the two games differ from step %u on (or up to 60 before): %08x here, %08x there", s_desync, s_my_hash[i].hash, s_their_hash[k].hash);
                fail(NP_LOST, "The two games went apart.\nLet's start again!");      /* (two different fights are no match) */
                return;
            }
}

/* the pads of ours that the other may not have got, said again */
static void say_pads(uint32_t from) {
    if (s_step > from + RING) from = s_step - RING;
    const uint32_t hold = s_hold;
    s_hold = HOLD_MAX;
    for (; from < s_step; from++) {
        PadMsg q = {from, s_mine[from % RING]};
        if (!send_msg(M_PAD, &q, sizeof q)) break;
    }
    s_hold = hold;
    if (s_held_n) send_msg(0, NULL, 0);
}

/* the server's own words, in a match */
static void server_says(const char *t) {
    int n, m;
    if (sscanf(t, "AWAY %d", &n) == 1) s_peer_away = n;
    else if (!strcmp(t, "BACK")) s_peer_away = 0;
    else if (sscanf(t, "SPEC %d %d", &n, &m) == 2) s_watchers = n;
    else if (!strncmp(t, "PTS ", 4)) { int w[7]; if (sscanf(t + 4, "%d %d %d %d %d %d %d", &w[0], &w[1], &w[2], &w[3], &w[4], &w[5], &w[6]) == 7) memcpy(s_pts, w, sizeof s_pts), s_pts_in = 1; }
    else if (!strncmp(t, "SET ", 4)) { int w[3]; if (sscanf(t + 4, "%d %d %d", &w[0], &w[1], &w[2]) == 3) memcpy(s_set, w, sizeof s_set); }
    else if (!strncmp(t, "END ", 4)) {
        if (s_watch) { s_spec_end = 1; return; }
        const char *w = t + 4;
        fail(NP_LOST, !strcmp(w, "divergiu") ? "The two games went apart.\nThis fight does not count."
                      : !strcmp(w, "servidor") ? "The server is restarting.\nThis fight does not count."
                      : !strcmp(w, "comando") ? "A forbidden button was used.\nThe server ended this fight."
                      : !strcmp(w, "queda") ? "The connection was lost.\nThis fight does not count."
                      : !strcmp(w, "demora") ? "The selection took too long.\nThis fight does not count."
                      : !strcmp(w, "parado") ? "The fight stopped.\nThis fight does not count."
                      : !strcmp(w, "tempo") ? "The match took too long.\nThis fight does not count."
                      : !strcmp(w, "ausente") ? "A player did not arrive.\nThis fight does not count."
                      : "%s left.", s_names[1]);
    }
}

static int votes(void) { return s_votes; }
static void judge_say(void) {
    uint64_t t = now_ms();
    uint32_t left = s_judge.end > t ? (uint32_t)((s_judge.end - t + 999u) / 1000u) : 0;
    s_board = (Board){s_judge.id, s_judge.fight, {s_judge.row[0], s_judge.row[1]}, (uint8_t)(s_judge.ok[0] | s_judge.ok[1] << 1), (uint8_t)(left > 250 ? 250 : left),
                      NV_NONE, 15, (uint8_t)(s_judge.open[0] | s_judge.open[1] << 1)};
    s_judge.said = t;
    rp_put(M_BOARD, &s_board, sizeof s_board);
    send_msg(M_BOARD, &s_board, sizeof s_board);
}
static void judge_open(uint8_t fight) {
    memset(&s_judge, 0, sizeof s_judge);
    s_judge.on = 1, s_judge.fight = fight;
    s_judge.id = (uint32_t)(plat_time_us() * 2654435761u) | 1u;
    s_judge.end = now_ms() + 40000u + JUDGE_MS;
    judge_say();
}
/* (decided once both have chosen or the time is up; the same rules as the server's) */
static void judge_look(void) {
    if (!s_judge.on) return;
    if (!(s_judge.ok[0] && s_judge.ok[1]) && now_ms() < s_judge.end) {
        if (now_ms() - s_judge.said >= 1000u) judge_say();
        return;
    }
    uint8_t a = s_judge.ok[0] ? s_judge.row[0] : NV_NONE, b = s_judge.ok[1] ? s_judge.row[1] : NV_NONE;
    uint8_t flow = a == NV_MAIN || b == NV_MAIN ? NV_MAIN : a == NV_LOBBY || b == NV_LOBBY || a == NV_NONE || b == NV_NONE ? NV_LOBBY
                   : a == NV_REMATCH && b == NV_REMATCH ? NV_REMATCH : NV_CHANGE;
    Decision d = {s_judge.id, s_judge.fight, flow, {a, b}, (s_step > s_got ? s_step : s_got) + s_delay + 2u + SHOW_STEPS};
    s_judge.on = 0;
    s_decision[d.fight] = d;
    rp_put(M_DECIDE, &d, sizeof d);
    send_msg(M_DECIDE, &d, sizeof d);
    rt_log("online: menu %08x decided here: %d and %d: %d at step %u", d.id, a, b, flow, d.step);
}
static void judge_hear(int side, const VoteMsg *q) {
    if (!s_judge.on || q->id != s_judge.id || q->seq <= s_judge.seq[side] || q->row > NV_MAIN || q->ok > 1) return;
    s_judge.seq[side] = q->seq;
    uint64_t t = now_ms();
    if (!s_judge.open[side]) {
        s_judge.open[side] = 1;
        if (s_judge.open[0] && s_judge.open[1] && s_judge.end > t + JUDGE_MS) s_judge.end = t + JUDGE_MS;
    }
    if (!s_judge.ok[side]) s_judge.row[side] = q->row;       /* (confirmed: it can only be undone) */
    s_judge.ok[side] = q->ok;
    if (q->ok && s_judge.row[side] >= NV_LOBBY && s_judge.end > t + JUDGE_EXIT_MS) s_judge.end = t + JUDGE_EXIT_MS;
    judge_say();
    judge_look();
}

/* ---- the direct way (s_mx held in all of it but direct_find) ----
   Each game asks a STUN server by what address the internet sees its UDP socket, tells it to the other through the
   match's connection (M_PEER, if the server passes it on: flag 8 of its GO) with a key made for this match, and both
   send to each other's addresses until something comes: a router lets in what answers what went out. A packet without
   our key is nobody's. No step depends on this way: what it does not bring, the connection does.
   IPv6 too, by a socket of its own: no router gives a house's IPv6 address to somebody else, so it opens where many
   houses share one IPv4 address (CGNAT). Its address is a second M_PEER, a Peer6: other in size than a Peer, so a game
   of before does not look at it, and small enough for the servers of before to pass on. */
#define DIRECT_MAX 48u                  /* pads in a packet, at most */
#define AHEAD 30u                       /* steps a game may go beyond the pads the server has: less than SHOW_STEPS, so that what it decides still comes in time */
typedef struct { uint8_t key[8]; uint32_t ip[2]; uint16_t port[2]; } Peer;       /* (in the network's order) the local network's address, the internet's */
typedef struct { uint8_t ip[16]; uint16_t port; } Peer6;
typedef union { struct sockaddr a; struct sockaddr_in v4; struct sockaddr_in6 v6; } DirectAddr;
typedef struct { uint8_t key[8]; uint32_t sent, echo, ack, first; uint8_t n, hears, pad[2]; } DirectHead;     /* echo: the other's clock as it was sent, what passed since added; hears: this game hears the other (0 from a game of before) */
typedef char direct_sizes[sizeof(Peer) == 20 && sizeof(DirectHead) == 28 && sizeof(Peer6) == 18 ? 1 : -1];
static struct { SOCKET s, s6; Peer me, them; Peer6 me6, them6; DirectAddr at; uint64_t at_heard; uint8_t ask[12]; uint32_t ack, echo; uint64_t born, since, sent, asked, heard, told, echoed; int known, up; uint32_t tries, round, rtts; uint16_t rtt[64]; } s_dir = {.s = INVALID_SOCKET, .s6 = INVALID_SOCKET};
static struct sockaddr_in s_stun[2];
static volatile int s_stun_n;
static int s_direct = 1;
static const char *const k_stun[2] = {"stun.cloudflare.com:3478", "stun.l.google.com:19302"};

static void chance(uint8_t *p, uint32_t n) {
#ifdef _WIN32
    extern BOOLEAN NTAPI SystemFunction036(PVOID, ULONG);      /* (RtlGenRandom) */
    SystemFunction036(p, n);
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) { if (fread(p, 1, n, f) != n) {} fclose(f); }
#endif
}
static void *direct_find(void *arg) {    /* (a thread of its own: a name may take seconds) */
    (void)arg;
    for (int i = 0; i < 2; i++) {
        char h[64];
        snprintf(h, sizeof h, "%s", k_stun[i]);
        char *port = strchr(h, ':');
        *port++ = 0;
        struct addrinfo hint = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM}, *r = NULL;
        if (getaddrinfo(h, port, &hint, &r) || !r) continue;
        memcpy(&s_stun[s_stun_n], r->ai_addr, sizeof *s_stun);
        freeaddrinfo(r);
        __atomic_add_fetch(&s_stun_n, 1, __ATOMIC_RELEASE);
    }
    return NULL;
}
static int direct_up(void) { return s_dir.up && now_ms() - s_dir.heard < 1000u; }
static void direct_close(void) {
    if (s_late.steps) rt_log("online: %u of %u steps waited for the other's pad: %u ms in all, %u at worst; the direct way was open in %u; delay %u, ping %d ms, this game ahead by %.1f ms", s_late.n, s_late.steps, s_late.ms, s_late.worst, s_late.direct, s_delay, s_ping, s_leads > 60 ? s_lead * 16.683f - s_ping * .5f : 0.f);
    g_net_nudge_us = 0, s_lead = 0, s_leads = 0, s_hold = 1;
    memset(&s_late, 0, sizeof s_late);
    if (s_dir.s != INVALID_SOCKET) closesocket(s_dir.s);
    if (s_dir.s6 != INVALID_SOCKET) closesocket(s_dir.s6);
    memset(&s_dir, 0, sizeof s_dir);
    s_dir.s = s_dir.s6 = INVALID_SOCKET;
}
/* a socket and the address the internet knows this device by, if it has IPv6 at all */
static void direct_socket6(void) {
#ifndef __SWITCH__
    struct sockaddr_in6 any = {.sin6_family = AF_INET6}, out = {.sin6_family = AF_INET6, .sin6_port = htons(53)}, me = {0};
    socklen_t n = sizeof any, k = sizeof me;
    int on = 1;
    if (getenv("IW_NET_NO_IPV6")) return;
    /* (which address goes out: asked of the system, nothing is sent) */
    SOCKET s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return;
    inet_pton(AF_INET6, "2606:4700:4700::1111", &out.sin6_addr);
    const int no = connect(s, (struct sockaddr *)&out, sizeof out) || getsockname(s, (struct sockaddr *)&me, &k);
    closesocket(s);
    const uint8_t *ip = (const uint8_t *)&me.sin6_addr;
    if (no || (ip[0] & 0xE0) != 0x20 || (ip[0] == 0x20 && (ip[1] == 2 || (ip[1] == 1 && !ip[2] && !ip[3])))) return;     /* (only a real one: no 6to4, no Teredo) */
    if ((s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP)) == INVALID_SOCKET) return;
    setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&on, sizeof on);
    if (bind(s, (struct sockaddr *)&any, sizeof any) || getsockname(s, (struct sockaddr *)&any, &n)) { closesocket(s); return; }
    no_block(s);
    memcpy(s_dir.me6.ip, ip, 16);
    s_dir.me6.port = any.sin6_port;
    s_dir.s6 = s;
#endif
}
static int direct_same(const DirectAddr *a, const DirectAddr *b) {
    if (a->a.sa_family != b->a.sa_family) return 0;
    if (a->a.sa_family == AF_INET6) return a->v6.sin6_port == b->v6.sin6_port && !memcmp(&a->v6.sin6_addr, &b->v6.sin6_addr, 16);
    return a->v4.sin_port == b->v4.sin_port && a->v4.sin_addr.s_addr == b->v4.sin_addr.s_addr;
}
static SOCKET direct_socket(void) {
    struct sockaddr_in a = {.sin_family = AF_INET};
    socklen_t n = sizeof a;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return s;
    if (bind(s, (struct sockaddr *)&a, sizeof a) || getsockname(s, (struct sockaddr *)&a, &n)) { closesocket(s); return INVALID_SOCKET; }
    no_block(s);
    s_dir.since = now_ms();
    s_dir.asked = s_dir.told = 0;
    chance(s_dir.ask, 12);
    inet_pton(AF_INET, s_ip, &s_dir.me.ip[0]);
    s_dir.me.port[0] = a.sin_port, s_dir.me.port[1] = 0, s_dir.me.ip[1] = 0;
    return s;
}
static void direct_open(void) {
    if (!s_direct || !s_by_server || !(s_flags & 8) || s_watch || s_dir.s != INVALID_SOCKET || getenv("IW_NET_NO_DIRECT")) return;
    s_dir.s = direct_socket();
    s_dir.born = now_ms();
    chance(s_dir.me.key, 8);
    direct_socket6();
}
/* The same two houses meet in one match and not in the next: it goes by the door the router happened to give this socket.
   So another socket, another door, some times; the other is told of it, and the key is the same. */
static void direct_again(void) {
    SOCKET s = direct_socket();
    if (s == INVALID_SOCKET) { s_dir.since = now_ms(); return; }
    closesocket(s_dir.s);
    s_dir.s = s, s_dir.tries++;
}
static void direct_heard(const uint8_t *p, uint32_t n) {
    if (n == sizeof s_dir.them6) { memcpy(&s_dir.them6, p, n); return; }
    if (n != sizeof s_dir.them) return;
    memcpy(&s_dir.them, p, sizeof s_dir.them);
    s_dir.known = 1;
}
/* what the other has not said it has, and what we have of theirs */
static void direct_send(const DirectAddr *to) {
    struct { DirectHead h; Pad pad[DIRECT_MAX]; } q;
    uint32_t n = s_active && s_step > s_dir.ack ? s_step - s_dir.ack : 0;
    uint64_t t = now_ms();
    memcpy(q.h.key, s_dir.them.key, 8);
    q.h.sent = (uint32_t)t;
    q.h.echo = s_dir.echoed ? s_dir.echo + (uint32_t)(t - s_dir.echoed) : 0;
    q.h.ack = s_got, q.h.first = s_dir.ack, q.h.n = (uint8_t)(n > DIRECT_MAX ? DIRECT_MAX : n);
    memset(q.h.pad, 0, sizeof q.h.pad);
    q.h.hears = (uint8_t)direct_up();
    for (uint32_t i = 0; i < q.h.n; i++) q.pad[i] = s_mine[(s_dir.ack + i) % RING];
    s_dir.sent = t;
    static int loss = -1;                /* (tests: so many of a hundred do not arrive) */
    if (loss < 0) loss = getenv("IW_NET_LOSS") ? atoi(getenv("IW_NET_LOSS")) : 0;
    if (loss && rand() % 100 < loss) return;
    const int six = to->a.sa_family == AF_INET6;
    if (six && s_dir.s6 == INVALID_SOCKET) return;
    sendto(six ? s_dir.s6 : s_dir.s, (const char *)&q, (int)(sizeof q.h + q.h.n * sizeof(Pad)), 0, &to->a, six ? sizeof to->v6 : sizeof to->v4);
}
static void direct_read(SOCKET s) {
    if (s == INVALID_SOCKET) return;
    union { DirectHead h; uint8_t b[1500]; } q;
    for (int k = 0; k < 64; k++) {
        DirectAddr from;
        socklen_t fl = sizeof from;
        int n = (int)recvfrom(s, (char *)q.b, sizeof q.b, 0, &from.a, &fl);
        if (n < 0) { if (would_block(net_err())) return; continue; }   /* (Windows tells of a packet of ours nobody took) */
        if (n >= 20 && q.b[0] == 1 && q.b[1] == 1 && !memcmp(q.b + 8, s_dir.ask, 12)) {           /* STUN: how we are seen */
            for (int i = 20; i + 12 <= n; i += 4 + ((q.b[i + 2] << 8 | q.b[i + 3]) + 3) / 4 * 4) {
                int type = q.b[i] << 8 | q.b[i + 1], x = type == 0x0020;                          /* (XORed with the cookie, or plain) */
                if ((!x && type != 0x0001) || q.b[i + 5] != 1 || s_dir.me.port[1]) continue;
                static const uint8_t cookie[4] = {0x21, 0x12, 0xA4, 0x42};
                uint8_t v[6];
                for (int j = 0; j < 6; j++) v[j] = q.b[i + 6 + j] ^ (x ? cookie[j < 2 ? j : j - 2] : 0);
                memcpy(&s_dir.me.port[1], v, 2), memcpy(&s_dir.me.ip[1], v + 2, 4);
                s_dir.told = 0;
            }
            continue;
        }
        if (n < (int)sizeof q.h || memcmp(q.h.key, s_dir.me.key, 8) || q.h.n > DIRECT_MAX || n != (int)(sizeof q.h + q.h.n * sizeof(Pad))) continue;
        uint64_t t = now_ms();
        if (!s_dir.up) rt_log("online: the direct way to the other player is open by %s, after %u ms (try %u)", from.a.sa_family == AF_INET6 ? "IPv6" : "IPv4", (unsigned)(t - s_dir.born), s_dir.tries + 1);
        /* (two ways may be open: both games by the same one, the host's, for as long as the other hears it there) */
        const int same = s_dir.up && direct_same(&from, &s_dir.at);
        if (same || !s_dir.up || !s_hosting || !q.h.hears || t - s_dir.at_heard >= 1000u) s_dir.at = from, s_dir.at_heard = t;
        s_dir.up = 1, s_dir.heard = t;
        s_dir.echo = q.h.sent, s_dir.echoed = t;
        if (q.h.echo) { int d = (int)((uint32_t)t - q.h.echo); if (d >= 0 && d < 5000) { s_ping = s_ping < 0 ? d : (s_ping * 7 + d + 4) / 8; s_dir.rtt[s_dir.rtts++ % 64u] = (uint16_t)d; } }
        if (!s_active && s_state != NP_CONNECTED) continue;
        if (q.h.ack > s_dir.ack && q.h.ack <= s_step) s_dir.ack = q.h.ack;
        if (s_active && q.h.n && q.h.n < DIRECT_MAX && s_step > 60) {        /* (first + n: the step the other was at) */
            float in = (float)(plat_time_us() - s_step_us) / 16683.f, lead = (float)(int32_t)(s_step - q.h.first - q.h.n) + (in < 2.f ? in : 2.f);
            if (lead > -30.f && lead < 60.f) s_lead += (lead - s_lead) / (s_leads < 16u ? (float)(s_leads + 1u) : 16.f), s_leads++;
        }
        if (q.h.first > s_got) continue;
        for (uint32_t i = s_got - q.h.first; i < q.h.n && s_got < s_step + RING / 2; i++) memcpy(&s_theirs[s_got++ % RING], q.b + sizeof q.h + i * sizeof(Pad), sizeof(Pad));
        pthread_cond_broadcast(&s_cv);
    }
}
/* (every 20 ms at most) */
static void direct_look(uint64_t t) {
    if (s_dir.s == INVALID_SOCKET) return;
    direct_read(s_dir.s), direct_read(s_dir.s6);
    t = now_ms();                        /* (what was just read was heard after the t given) */
    if (!s_dir.me.port[1] && t - s_dir.since < 6000 && t - s_dir.asked >= 300) {
        uint8_t q[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42};
        memcpy(q + 8, s_dir.ask, 12);
        s_dir.asked = t;
        for (int i = 0, n = __atomic_load_n(&s_stun_n, __ATOMIC_ACQUIRE); i < n; i++) sendto(s_dir.s, (const char *)q, sizeof q, 0, (struct sockaddr *)&s_stun[i], sizeof s_stun[i]);
    }
    if (s_sock != INVALID_SOCKET && !s_dir.up && t - s_dir.since < 30000 && (!s_dir.told || t - s_dir.told > 2000)) {
        s_dir.told = t;
        send_msg(M_PEER, &s_dir.me, sizeof s_dir.me);
        if (s_dir.s6 != INVALID_SOCKET) send_msg(M_PEER, &s_dir.me6, sizeof s_dir.me6);
    }
    if (!s_dir.known) return;
    if (s_dir.up && t - s_dir.heard > 3000) {
        rt_log("online: the direct way closed at step %u: trying again", s_step);
        s_dir.up = 0, s_dir.tries = 0, s_dir.since = t, s_dir.told = 0;
    }
    if (!s_dir.up && s_dir.tries < 12 && t - s_dir.since > (s_hosting ? 5000u : 8000u)) { direct_again(); return; }
    if (direct_up()) { if (t - s_dir.sent >= 20) direct_send(&s_dir.at); }
    else if (t - s_dir.sent >= (t - s_dir.since < 20000 ? 100u : 1000u)) {
        /* (the third: some routers give each new way the next port) */
        static int s_no4 = -1;                /* (tests: as if no router let IPv4 through) */
        if (s_no4 < 0) s_no4 = getenv("IW_NET_NO_IPV4") != NULL;
        const uint16_t next = (uint16_t)(ntohs(s_dir.them.port[1]) + 1u + s_dir.round++ % 8u);
        for (int i = 0; i < 3; i++)
            if (s_dir.them.port[i > 0] && (i < 2 || next > 1024)) {
                DirectAddr a = {.v4 = {.sin_family = AF_INET, .sin_port = i < 2 ? s_dir.them.port[i] : htons(next)}};
                a.v4.sin_addr.s_addr = s_dir.them.ip[i > 0];
                if (!s_no4) direct_send(&a);
            }
        if (s_dir.them6.port) {
            DirectAddr a = {.v6 = {.sin6_family = AF_INET6, .sin6_port = s_dir.them6.port}};
            memcpy(&a.v6.sin6_addr, s_dir.them6.ip, 16);
            direct_send(&a);
        }
    }
}
void np_direct(int on) { LOCK; s_direct = on != 0; UNLOCK; }

static void got(uint8_t type, const uint8_t *p, uint32_t n) {
    s_heard = now_ms();
    switch (type) {
    case M_HELLO: {
        Hello h;
        if (n != sizeof h) { fail(NP_FAILED, "That is not a room of this game."); return; }
        memcpy(&h, p, sizeof h);
        if (h.magic != MAGIC || h.version != NP_VERSION) { fail(NP_FAILED, "The other player has\nanother version of the game."); return; }
        memcpy(s_peer, h.name, NP_NAME);
        s_peer[NP_NAME - 1] = 0;
        s_peer_can = h.name[NP_NAME - 1] == CAN_FULL;
        s_peer_skins = s_hosting && h.delay >> 8 == (SKINS_BIT >> 8 | (uint32_t)SKINS);
        s_peer_sv = s_hosting && (h.delay & SV_CAN);
        s_peer_comp = s_hosting && (h.delay & 0xB0u) == COMP_CAN, s_peer_again = 0;
        if (s_hosting && !s_peer_comp) rt_log("online: the other game has other rules (%x): the disc's for both", h.delay & 0xB0u);
        s_delay = s_hosting ? my_delay() : h.delay;
        if (s_delay < 1 || s_delay > 15) s_delay = 3;
        s_hello_in = 1;
        s_state = NP_CONNECTED;
        s_quick = 0;
        rt_log("online: connected with %s (%s), delay %u", s_peer, s_hosting ? "host here" : "host there", s_delay);
        direct_open();
        break;
    }
    case M_PING: {
        uint32_t w = 0;
        if (n == 4) memcpy(&w, p, 4);
        if (w == AGAIN_CAN) s_peer_again = 1;
        send_msg(M_PONG, p, n);
        break;
    }
    case M_PONG: {
        uint64_t t;
        if (n == 8 && !direct_up()) { memcpy(&t, p, 8); s_ping = (int)(now_ms() - t); }
        break;
    }
    case M_READY: s_peer_ready = 1; break;
    case M_REGION: {                     /* (only while our game's thread waits in np_begin: nothing else runs the game) */
        uint32_t at;
        if (n < 4) break;
        memcpy(&at, p, 4);
        n -= 4;
        if (s_hosting || s_go) break;
        if (at == SV_MARK) { s_sv_on = n == 4; break; }      /* (games of before it pass it by) */
        if (at == OWN_MARK) {
            uint32_t w[OWN_WORDS];
            if (!s_watch || n < 12 || n > sizeof w || n % 4) break;      /* (who plays has it from the server) */
            memcpy(w, p + 4, n);
            for (int i = 0; i < 2; i++) s_look[i] = (int)w[i] > 0 && (int)w[i] <= SKINS ? (int)w[i] : -1;
            for (uint32_t i = 0; i < w[2] && 12 * i + 24 <= n; i++) { const uint32_t *q = &w[3 + 3 * i]; if ((q[0] >> 8) < 2 && (q[0] & 255) <= SKINS) s_some[q[0] >> 8][q[0] & 255] = q[1] | (uint64_t)q[2] << 32; else if ((q[0] >> 9) == 1 && (q[0] & 255) < SUITS / 8) memcpy(&s_suit[q[0] >> 8 & 1][8 * (q[0] & 255)], &q[1], 8), s_suited = 1; }
            break;
        }
        if (at == RULE_MARK) { if (n == 4) memcpy(&s_rules, p + 4, 4); break; }
        if (at == TUNE_MARK) { if (n + 4u == sizeof s_tune) memcpy(&s_tune, p, sizeof s_tune); break; }
        if (at == COMP_MARK) {
            uint32_t v = 0;
            if (n == 4) memcpy(&v, p + 4, 4);
            s_comp_on = (v & 255u) == RULES && (v >> 8 >= 1u && v >> 8 <= 3u) ? (int)(v >> 8) : 0;
            if (!s_comp_on) fail(NP_FAILED, "The other player has\nanother version of the game.");
            break;
        }
        for (int i = 0; i < s_want_n; i++)          /* (only what this game asked for: the other may be anybody) */
            if (s_want[i].addr == at && s_want[i].len == n) {
                memcpy(g_ram + at, p + 4, n);
                if (!i) {
                    uint32_t last;
                    memcpy(&last, p + n, 4);            /* (the data's last word: it begins at p + 4) */
                    s_full = last == FULL_MARK, s_skins_on = 0;
                    if (last & SKINS_BIT) {
                        const uint32_t a = (last >> 15 & 0x7FFF) << 1, b = (last & 0x7FFF) << 1;
                        if (s_watch || (s_srv_skins && a == s_srv_has[0] && b == s_srv_has[1])) s_skins_on = 1, s_has[0] = a, s_has[1] = b, s_full = last >> 30 & 1;
                    }
                    if (s_full || s_skins_on) memset(g_ram + at + n - 4, 0, 4);
                }
                s_regions_in++;
                break;
            }
        break;
    }
    case M_GO:
        if (s_rp.on && n == 3) s_flags = (s_flags & 255) | p[0] << 8 | p[1] << 16, s_srv_magic = p[2];      /* (a replay's: what they wore) */
        s_go = 1;
        break;
    case M_PAD: {
        PadMsg q;
        if (n != sizeof q) break;
        memcpy(&q, p, sizeof q);
        if (q.step < s_tcp_got) break;              /* (said again after a fall) */
        if (q.step > s_tcp_got) {
            if (!s_by_server) { fail(NP_LOST, "The connection lost a step."); return; }
            if (now_ms() - s_asked_again > 500) { uint32_t w[2] = {s_tcp_got, 0}; s_asked_again = now_ms(); send_msg(M_RESUME, w, sizeof w); }
            break;
        }
        s_tcp_got++;
        if (q.step == s_got) s_theirs[s_got++ % RING] = q.pad;      /* (or it had come by the direct way) */
        break;
    }
    case M_PADS: {
        PadMsg q = {0};
        SOCKET was = s_sock;
        if (n < 5) break;
        memcpy(&q.step, p, 4);
        for (uint32_t i = 0, at = 5; i < p[4] && at < n; i++, q.step++) {
            if (p[at++]) {
                if (at + sizeof q.pad > n) break;
                memcpy(&q.pad, p + at, sizeof q.pad), at += sizeof q.pad;
            }
            got(M_PAD, (const uint8_t *)&q, sizeof q);
            if (s_sock != was || s_tcp_got <= q.step) return;       /* (gone; or a step is missing, and was asked for) */
        }
        break;
    }
    case M_HASH: {
        HashMsg q;
        if (n != sizeof q) break;
        memcpy(&q, p, sizeof q);
        if (s_watch) { if (q.step / 60u < 4096u) s_spec_hash[q.step / 60u] = q.hash; break; }
        s_their_hash[(q.step / 60u) & 15].step = q.step;
        s_their_hash[(q.step / 60u) & 15].hash = q.hash;
        compare_hashes();
        break;
    }
    case M_VOTE:                         /* (the other player's, where this game is the judge: always side 1) */
        if (n == sizeof(VoteMsg) && s_hosting && !s_by_server) { VoteMsg q; memcpy(&q, p, sizeof q); judge_hear(1, &q); }
        break;
    case M_BOARD:
        if (n == sizeof s_board && (s_by_server || !s_hosting)) memcpy(&s_board, p, sizeof s_board), rp_put(type, p, n);
        break;
    case M_DECIDE: {
        Decision d;
        if (n != sizeof d || (!s_by_server && s_hosting)) break;
        memcpy(&d, p, sizeof d);
        if (d.flow > NV_MAIN || d.id == s_decision[d.fight].id) break;      /* (said again) */
        s_decision[d.fight] = d;
        rp_put(type, p, n);
        rt_log("online: menu %08x: the decision is %d (chosen %d and %d), from step %u on (now %u)", d.id, d.flow, d.choice[0], d.choice[1], d.step, s_step);
        if (d.step <= s_step) rt_log("online: ... too late for this game");
        break;
    }
    case M_RESUME: {                     /* the other came back: what they missed, and what we missed */
        uint32_t w[2];
        if (n != sizeof w || !s_active) break;
        memcpy(w, p, sizeof w);
        if (!w[1]) { uint32_t b[2] = {s_tcp_got, 1}; send_msg(M_RESUME, b, sizeof b); }
        say_pads(w[0]);
        break;
    }
    case M_SPADS: {                      /* steps of both players, only what changed */
        uint32_t first, at = 5;
        if (!s_watch || n < 5) break;
        memcpy(&first, p, 4);
        if (first != s_spec_n) { fail(NP_LOST, "The broadcast was lost."); return; }
        if (s_spec_n + p[4] > s_spec_cap) {
            uint32_t cap = s_spec_cap + 16384u;
            void *b = realloc(s_spec, cap * sizeof *s_spec);
            if (!b) { fail(NP_LOST, "Not enough memory."); return; }
            s_spec = b, s_spec_cap = cap;
        }
        for (int i = 0; i < p[4] && at < n; i++) {
            uint8_t f = p[at++];
            for (int k = 0; k < 2; k++) if ((f >> k & 1) && at + 8 <= n) { memcpy(&s_spec_last[k], p + at, 8); at += 8; }
            memcpy(s_spec[s_spec_n++], s_spec_last, sizeof s_spec_last);
        }
        break;
    }
    case M_PEER: direct_heard(p, n); break;
    case M_SAY: {
        char t[96];
        snprintf(t, sizeof t, "%.*s", (int)n, (const char *)p);
        server_says(t);
        if (s_sock == INVALID_SOCKET) return;
        break;
    }
    case M_BYE: fail(NP_LOST, "%s left.", s_peer[0] ? s_peer : "The other player"); return;
    }
    pthread_cond_broadcast(&s_cv);
}

/* (s_mx held) a replay's frames, until it has the pads of so many steps (0: what comes before them) */
static void replay_feed(uint32_t steps) {
    while (s_rp.b && s_spec_n < steps + !steps && !s_spec_end) {
        const uint8_t *p = s_rp.b + s_rp.at;
        uint32_t left = s_rp.n - s_rp.at, n = left < 4 ? 0 : p[1] | (uint32_t)p[2] << 8 | (uint32_t)p[3] << 16;
        if (left < 4 || left - 4 < n) { s_spec_end = 1; break; }
        s_rp.at += 4 + n;
        uint8_t t = p[0];
        if (t == M_REGION || t == M_GO || t == M_SPADS || t == M_HASH || t == M_BOARD || t == M_DECIDE) got(t, p + 4, n);
        if (!steps && t == M_GO) break;
    }
}

static void read_sock(void) {
    for (;;) {
        if (s_in_cap - s_in_n < 65536u) {
            uint8_t *b = realloc(s_in, s_in_cap + (1u << 20));
            if (!b) { fail(NP_LOST, "Not enough memory."); return; }
            s_in = b, s_in_cap += 1u << 20;
        }
        int k = (int)recv(s_sock, (char *)s_in + s_in_n, 65536, 0);
        if (k == 0 || (k < 0 && !would_block(net_err()))) {
            lost("The connection was lost.");
            return;
        }
        if (k < 0) return;
        s_in_n += (uint32_t)k;
        uint32_t at = 0;
        while (s_in_n - at >= 4) {
            uint32_t n = s_in[at + 1] | (uint32_t)s_in[at + 2] << 8 | (uint32_t)s_in[at + 3] << 16;
            if (s_in_n - at - 4 < n) break;
            SOCKET was = s_sock;
            got(s_in[at], s_in + at + 4, n);
            if (s_sock != was) return;
            at += 4 + n;
        }
        memmove(s_in, s_in + at, s_in_n - at);
        s_in_n -= at;
    }
}

static void open_room(int port, int visible) {
    close_all();
    s_hosting = 1;
    s_visible = visible;
    s_state = NP_HOSTING;
    s_since = now_ms();
    s_id = (uint32_t)(plat_time_us() * 2654435761u) | 1u;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    s_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    s_quick_port = port;
    if (s_listen == INVALID_SOCKET || bind(s_listen, (struct sockaddr *)&a, sizeof a) || listen(s_listen, 1)) {
        fail(NP_FAILED, "Port %d is already in use.", port);
        return;
    }
    no_block(s_listen);
    rt_log("online: a room open on port %d%s", port, visible ? "" : " (not shown on the network)");
}

/* (s_mx held) our room, told to the server too */
static void host_job(void) {
    if (*s_server) job(J_HOST, "HOST %08X|%d|%u|%s|%s\n", s_id, s_visible, s_my_delay, s_title, s_pass);
}

static void open_join(const char *addr, int port) {
    close_all();
    s_hosting = 0;
    s_state = NP_JOINING;
    s_since = now_ms();
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    if (inet_pton(AF_INET, addr, &a.sin_addr) != 1) { fail(NP_FAILED, "That is not an address."); return; }
    s_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s_sock == INVALID_SOCKET) { fail(NP_FAILED, "The network is not available."); return; }
    no_block(s_sock);
    s_connecting = 1;
    if (connect(s_sock, (struct sockaddr *)&a, sizeof a) && !would_block(net_err())) { fail(NP_FAILED, "The room could not be reached."); return; }
    rt_log("online: asking for the room at %s:%d", addr, port);
}

static void use_sock(void) {
    int on = 1;
    setsockopt(s_sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on);
    no_block(s_sock);
}

/* the addresses of this computer, the first one for showing */
static int local_addrs(struct in_addr *out, int max) {
    char host[256];
    struct addrinfo hint = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM}, *r = NULL;
    int n = 0;
#ifdef __ANDROID__                       /* (its name is "localhost"; the address of the way out: start) */
    (void)host, (void)hint;
    if (inet_pton(AF_INET, s_ip, out) == 1) return 1;
#endif
    if (!gethostname(host, sizeof host) && !getaddrinfo(host, NULL, &hint, &r))
        for (struct addrinfo *p = r; p && n < max; p = p->ai_next) out[n++] = ((struct sockaddr_in *)p->ai_addr)->sin_addr;
    if (r) freeaddrinfo(r);
    return n;
}

/* The questions go out of each of this computer's networks (a broadcast takes the main one only), each from a socket of
   its own that the answers come back to: port 7776 may be another game's on this same computer. */
static SOCKET s_ask[8];
static int s_asks;
static void close_asks(void) {
    while (s_asks > 0) closesocket(s_ask[--s_asks]);
}
static void ask_rooms(void) {
    Find q = {MAGIC, NP_VERSION, 0, 0, "", 1, 0, {0}};
    struct sockaddr_in to = {.sin_family = AF_INET, .sin_port = htons(FIND_PORT)};
    to.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    if (!s_asks) {
        struct in_addr me[8];
        int n = local_addrs(me, 8), on = 1;
        for (int i = 0; i < n; i++) {
            struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr = me[i]};
            SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (s == INVALID_SOCKET) break;
            setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
            no_block(s);
            if (bind(s, (struct sockaddr *)&a, sizeof a)) closesocket(s);
            else s_ask[s_asks++] = s;
        }
    }
    for (int i = 0; i < s_asks; i++) sendto(s_ask[i], (const char *)&q, sizeof q, 0, (struct sockaddr *)&to, sizeof to);
}

static void read_find(SOCKET sock) {
    for (;;) {
        Find q;
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int k = (int)recvfrom(sock, (char *)&q, sizeof q, 0, (struct sockaddr *)&from, &fl);
        if (k < 0) return;
        if (k != sizeof q || q.magic != MAGIC || q.version != NP_VERSION) continue;
        if (q.ask) {
            if (s_state != NP_HOSTING || !s_visible) continue;
            Find a = {MAGIC, NP_VERSION, s_id, (uint32_t)s_quick_port, "", 0, (uint8_t)s_quick, {0}};
            memcpy(a.name, s_name, NP_NAME);
            sendto(sock, (const char *)&a, sizeof a, 0, (struct sockaddr *)&from, fl);
        } else if (q.id && q.id != s_id) {
            int at = -1;
            for (int i = 0; i < NP_ROOMS && at < 0; i++) if (s_room[i].seen && s_room[i].r.id == q.id) at = i;
            for (int i = 0; i < NP_ROOMS && at < 0; i++) if (!s_room[i].seen) at = i;
            if (at < 0) continue;
            q.name[NP_NAME - 1] = 0;
            for (char *c = q.name; *c; c++) if ((uint8_t)*c < 32 || (uint8_t)*c > 126) *c = '?';
            s_room[at].r.id = q.id;
            s_room[at].r.port = (int)(q.port & 0xffffu);
            memcpy(s_room[at].r.name, q.name, NP_NAME);
            inet_ntop(AF_INET, &from.sin_addr, s_room[at].r.addr, sizeof s_room[at].r.addr);
            s_room[at].seen = now_ms();
            s_room[at].quick = q.quick;
        }
    }
}

static void open_find(void) {
    int on = 1;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(FIND_PORT)};
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    s_find = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_find == INVALID_SOCKET) return;
    setsockopt(s_find, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on);
    setsockopt(s_find, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
    if (bind(s_find, (struct sockaddr *)&a, sizeof a)) {
        rt_log("online: UDP port %d is in use: rooms of the local network cannot be found", FIND_PORT);
        closesocket(s_find);
        s_find = INVALID_SOCKET;
        return;
    }
    no_block(s_find);
}

static void *net_thread(void *arg) {
    (void)arg;
    plat_thread_pin("net");
    int lan = !getenv("IW_NET_NO_LAN");      /* (tests: the server's rooms only) */
    for (;;) {
        pthread_mutex_lock(&s_mx);
        int want_find = s_state == NP_HOSTING && s_visible, want_ask = s_browse || s_quick;
        if (want_find && s_find == INVALID_SOCKET) open_find();
        if (!want_find && s_find != INVALID_SOCKET) { closesocket(s_find); s_find = INVALID_SOCKET; }
        if (!want_ask) close_asks();
        fd_set rd, wr, ex;
        FD_ZERO(&rd); FD_ZERO(&wr); FD_ZERO(&ex);
        SOCKET top = 0, ls = s_listen, sk = s_sock, fd = s_find, ds = s_dir.s, d6 = s_dir.s6;
        int conn = s_connecting;
        if (ls != INVALID_SOCKET) { FD_SET(ls, &rd); if (ls > top) top = ls; }
        if (fd != INVALID_SOCKET) { FD_SET(fd, &rd); if (fd > top) top = fd; }
        if (sk != INVALID_SOCKET) { if (conn) { FD_SET(sk, &wr); FD_SET(sk, &ex); } else FD_SET(sk, &rd); if (sk > top) top = sk; }
        if (ds != INVALID_SOCKET) { FD_SET(ds, &rd); if (ds > top) top = ds; }
        if (d6 != INVALID_SOCKET) { FD_SET(d6, &rd); if (d6 > top) top = d6; }
        pthread_mutex_unlock(&s_mx);
        struct timeval tv = {0, 20000};
        int some = 0;
        if (top) some = select((int)top + 1, &rd, &wr, &ex, &tv);
        else plat_sleep_us(20000);
        pthread_mutex_lock(&s_mx);
        uint64_t t = now_ms();
        if (some > 0 && fd != INVALID_SOCKET && fd == s_find && FD_ISSET(fd, &rd)) read_find(fd);
        for (int i = 0; i < s_asks; i++) read_find(s_ask[i]);      /* (they do not block) */
        if (some > 0 && ls != INVALID_SOCKET && ls == s_listen && FD_ISSET(ls, &rd)) {
            SOCKET s = accept(ls, NULL, NULL);
            if (s != INVALID_SOCKET) {
                s_sock = s;
                closesocket(s_listen);        /* (a room is for two) */
                s_listen = INVALID_SOCKET;
                use_sock();
                say_hello();
            }
        }
        if (some > 0 && sk != INVALID_SOCKET && sk == s_sock) {
            if (conn) {
                int e = 0;
                socklen_t el = sizeof e;
                getsockopt(sk, SOL_SOCKET, SO_ERROR, (char *)&e, &el);
                if (FD_ISSET(sk, &ex) || e) fail(NP_FAILED, "The room could not be reached.");
                else if (FD_ISSET(sk, &wr)) { s_connecting = 0; use_sock(); say_hello(); }
            } else if (FD_ISSET(sk, &rd)) read_sock();
        }
        direct_look(now_ms());
        t = now_ms();                     /* (after the reads above: they note when they heard the other) */
        if (s_state == NP_JOINING && !s_job.kind && !s_quick && t - s_since > JOIN_MS) fail(NP_FAILED, "The room does not answer.");
        if (s_sock != INVALID_SOCKET && !s_connecting) {
            if (t - s_heard > (s_by_server ? SERVER_LOST_MS : LOST_MS)) lost("The connection was lost.");
            else if (t - s_pinged > 1000) { s_pinged = t; send_msg(M_PING, &t, sizeof t); }
        }
        if (s_away_since && t - s_away_since > AWAY_MS) fail(NP_LOST, "The connection was lost.");
        if (lan && (s_browse || s_quick) && t - s_asked > 700) { s_asked = t; ask_rooms(); }
        for (int i = 0; i < NP_ROOMS; i++) if (s_room[i].seen && t - s_room[i].seen > 3000u) s_room[i].seen = 0;
        if (s_quick && (s_state == NP_HOSTING || s_state == NP_JOINING) && s_sock == INVALID_SOCKET)
            for (int i = 0; i < NP_ROOMS; i++) {
                /* (two quick matches waiting for each other: the one with the lower number goes to the other's) */
                if (!s_room[i].seen || (s_listen != INVALID_SOCKET && s_room[i].quick && s_room[i].r.id < s_id)) continue;
                NpRoom r = s_room[i].r;
                s_room[i].seen = 0;
                int quick = s_quick;
                open_join(r.addr, r.port);
                s_quick = quick;
                if (*s_server) job(J_QUEUE, "QUEUE C %d\n", s_near);
                break;
            }
        if (s_quick && s_state == NP_JOINING && s_sock == INVALID_SOCKET && t - s_since > 2500) {
            open_room(s_quick_port, 1);
            if (*s_server) job(J_QUEUE, "QUEUE C %d\n", s_near);
        }
        pthread_mutex_unlock(&s_mx);
    }
    return NULL;
}

/* ---- the server of rooms ---- (lines of text: Servidor/salas.py has them all) */
#define SERVER_MS 5000u
/* waits for the socket; 0: not in that time */
static int wait_sock(SOCKET s, int write, uint32_t ms) {
    fd_set f, e;
    FD_ZERO(&f); FD_ZERO(&e);
    FD_SET(s, &f); FD_SET(s, &e);
    struct timeval tv = {(long)(ms / 1000u), (long)(ms % 1000u) * 1000L};
    return select((int)s + 1, write ? NULL : &f, write ? &f : NULL, &e, &tv) > 0;
}
#ifdef _WIN32
typedef struct { HINTERNET net, con, ws; SOCKET s; } Bridge;
static void bridge_free(Bridge *b) {
    if (b->ws) WinHttpCloseHandle(b->ws);
    if (b->con) WinHttpCloseHandle(b->con);
    if (b->net) WinHttpCloseHandle(b->net);
    if (b->s != INVALID_SOCKET) closesocket(b->s);
    free(b);
}
static void *bridge_down(void *arg) {        /* the server's bytes to the game */
    Bridge *b = arg;
    static _Thread_local char p[65536];
    DWORD n;
    WINHTTP_WEB_SOCKET_BUFFER_TYPE t;
    while (!WinHttpWebSocketReceive(b->ws, p, sizeof p, &n, &t) && t != WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
        DWORD at = 0;
        int k = 0;
        while (at < n && (k = send(b->s, p + at, (int)(n - at), 0)) > 0) at += (DWORD)k;
        if (k < 0) break;
    }
    shutdown(b->s, SD_BOTH);                 /* (wakes bridge_up) */
    return NULL;
}
static void *bridge_up(void *arg) {          /* the game's bytes to the server; owns the bridge */
    Bridge *b = arg;
    static _Thread_local char p[65536];
    pthread_t down;
    if (!pthread_create(&down, NULL, bridge_down, b)) {
        int k;
        while ((k = recv(b->s, p, sizeof p, 0)) > 0 && !WinHttpWebSocketSend(b->ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, p, (DWORD)k)) {}
        shutdown(b->s, SD_BOTH);
        WinHttpWebSocketShutdown(b->ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, NULL, 0);
        plat_sleep_us(300000);               /* (what was sent leaves before the connection goes) */
        WinHttpCloseHandle(b->ws);           /* (and a receive still waiting ends) */
        b->ws = NULL;
        pthread_join(down, NULL);
    }
    bridge_free(b);
    return NULL;
}
/* two sockets of this machine joined to each other */
static int sock_pair(SOCKET out[2]) {
#ifdef __SWITCH__
    int sv[2] = {-1, -1};
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0) { out[0] = (SOCKET)sv[0]; out[1] = (SOCKET)sv[1]; return 1; }
    /* fallback below */
#endif
    struct sockaddr_in a = {.sin_family = AF_INET}, me, peer;
    int n = sizeof a, m = sizeof me, q = sizeof peer;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0);
    out[0] = socket(AF_INET, SOCK_STREAM, 0), out[1] = INVALID_SOCKET;
    if (l != INVALID_SOCKET && out[0] != INVALID_SOCKET && !bind(l, (void *)&a, sizeof a) && !getsockname(l, (void *)&a, &n) && !listen(l, 1) &&
        !connect(out[0], (void *)&a, sizeof a)) out[1] = accept(l, (void *)&peer, &q);
    if (l != INVALID_SOCKET) closesocket(l);
    int on = 1;
    if (out[1] != INVALID_SOCKET && !getsockname(out[0], (void *)&me, &m) && me.sin_port == peer.sin_port) {
        for (int i = 0; i < 2; i++) setsockopt(out[i], IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on);
        return 1;
    }
    for (int i = 0; i < 2; i++) if (out[i] != INVALID_SOCKET) closesocket(out[i]);
    return 0;
}
static SOCKET ws_dial(const char *name) {
    Bridge *b = calloc(1, sizeof *b);
    WCHAR host[64];
    SOCKET pair[2];
    HINTERNET q = NULL;
    DWORD code = 0, n = sizeof code;
    pthread_t up;
    if (!b) return INVALID_SOCKET;
    b->s = INVALID_SOCKET;
    for (int i = 0; i < 64; i++) if (!(host[i] = name[i] == '/' ? 0 : (uint8_t)name[i])) break;
    b->net = WinHttpOpen(L"InfiniteWorld", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (b->net) WinHttpSetTimeouts(b->net, SERVER_MS, SERVER_MS, SERVER_MS, SERVER_MS);
    if (b->net) b->con = WinHttpConnect(b->net, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (b->con) q = WinHttpOpenRequest(b->con, L"GET", L"/", NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
    if (q && WinHttpSetOption(q, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, NULL, 0) &&
        WinHttpSendRequest(q, L"ngrok-skip-browser-warning: 1", (DWORD)-1, NULL, 0, 0, 0) && WinHttpReceiveResponse(q, NULL) &&
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &n, NULL) && code == 101)
        b->ws = WinHttpWebSocketCompleteUpgrade(q, 0);
    if (!b->ws) rt_log("online: the rooms' server: HTTP %lu, error %lu", (unsigned long)code, (unsigned long)GetLastError());
    if (q) WinHttpCloseHandle(q);
    if (!b->ws || !sock_pair(pair)) { bridge_free(b); return INVALID_SOCKET; }
    DWORD never = 0;                         /* (a room may wait for hours) */
    WinHttpSetOption(b->ws, WINHTTP_OPTION_RECEIVE_TIMEOUT, &never, sizeof never);
    b->s = pair[1];
    if (pthread_create(&up, NULL, bridge_up, b)) { closesocket(pair[0]); bridge_free(b); return INVALID_SOCKET; }
    pthread_detach(up);
    no_block(pair[0]);
    return pair[0];
}
#endif
#ifdef __SWITCH__
#include <switch.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

static int s_ssl_inited_sw;
static void sw_ssl_init(void) {
    if (s_ssl_inited_sw) return;
    Result rc = sslInitialize(0x1);
    if (R_SUCCEEDED(rc)) s_ssl_inited_sw = 1;
    else rt_log("net: sslInitialize failed: %x", (unsigned)rc);
}

static void sw_b64(const unsigned char *in, int n, char *out) {
    static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int o = 0;
    for (int i = 0; i < n; i += 3) {
        int b0 = in[i], b1 = (i + 1 < n) ? in[i + 1] : 0, b2 = (i + 2 < n) ? in[i + 2] : 0;
        out[o++] = t[(b0 >> 2) & 63];
        out[o++] = t[((b0 & 3) << 4) | ((b1 >> 4) & 15)];
        out[o++] = (i + 1 < n) ? t[((b1 & 15) << 2) | ((b2 >> 6) & 3)] : '=';
        out[o++] = (i + 2 < n) ? t[b2 & 63] : '=';
    }
    out[o] = 0;
}

typedef struct {
    int game_fd;
    int tcp_fd;
    SslContext ctx;
    SslConnection conn;
    int has_ctx;
    int has_conn;
} SwWs;

static void sw_ws_close(SwWs *b) {
    if (!b) return;
    if (b->has_conn) sslConnectionClose(&b->conn);
    if (b->has_ctx) sslContextClose(&b->ctx);
    if (b->game_fd >= 0) close(b->game_fd);
    if (b->tcp_fd >= 0) close(b->tcp_fd);
    free(b);
}

static int sw_ssl_readn(SslConnection *c, void *buf, size_t n) {
    unsigned char *p = (unsigned char *)buf;
    size_t got = 0;
    while (got < n) {
        u32 out = 0;
        Result rc = sslConnectionRead(c, p + got, (u32)(n - got), &out);
        if (R_FAILED(rc) || out == 0) return -1;
        got += out;
    }
    return 0;
}
static int sw_ssl_writen(SslConnection *c, const void *buf, size_t n) {
    const unsigned char *p = (const unsigned char *)buf;
    size_t sent = 0;
    while (sent < n) {
        u32 out = 0;
        Result rc = sslConnectionWrite(c, p + sent, (u32)(n - sent), &out);
        if (R_FAILED(rc) || out == 0) return -1;
        sent += out;
    }
    return 0;
}

/* one game message -> one masked binary frame */
static int sw_ws_send(SwWs *b, const unsigned char *buf, int k) {
    unsigned char f[4096 + 8], mask[4] = {0x5a, 0xa5, 0x12, 0x34};
    int h = 0;
    f[h++] = 0x82;
    if (k <= 125) f[h++] = (unsigned char)(0x80 | k);
    else { f[h++] = 0x80 | 126; f[h++] = (unsigned char)(k >> 8); f[h++] = (unsigned char)k; }
    memcpy(f + h, mask, 4); h += 4;
    for (int i = 0; i < k; i++) f[h + i] = (unsigned char)(buf[i] ^ mask[i & 3]);
    return sw_ssl_writen(&b->conn, f, (size_t)(h + k));
}
/* one frame from the server, passed to the game */
static int sw_ws_recv(SwWs *b) {
    unsigned char h[2], e[8], mask[4] = {0}, data[4096];
    if (sw_ssl_readn(&b->conn, h, 2) != 0) return -1;
    const int op = h[0] & 0x0f, masked = h[1] & 0x80;
    uint64_t len = h[1] & 0x7f;
    if (len == 126) { if (sw_ssl_readn(&b->conn, e, 2) != 0) return -1; len = ((uint64_t)e[0] << 8) | e[1]; }
    else if (len == 127) { if (sw_ssl_readn(&b->conn, e, 8) != 0) return -1; len = 0; for (int i = 0; i < 8; i++) len = (len << 8) | e[i]; }
    if (masked && sw_ssl_readn(&b->conn, mask, 4) != 0) return -1;
    if (op == 0x8) return -1;
    for (uint64_t done = 0; done < len;) {
        const size_t n = len - done > sizeof data ? sizeof data : (size_t)(len - done);
        if (sw_ssl_readn(&b->conn, data, n) != 0) return -1;
        if (masked) for (size_t i = 0; i < n; i++) data[i] ^= mask[(done + i) & 3];
        if (op <= 0x2)
            for (size_t off = 0; off < n;) {
                const ssize_t w = send(b->game_fd, data + off, n - off, 0);
                if (w <= 0) return -1;
                off += (size_t)w;
            }
        done += n;
    }
    if (op == 0x9) { const unsigned char pong[6] = {0x8a, 0x80, 0, 0, 0, 0}; if (sw_ssl_writen(&b->conn, pong, sizeof pong) != 0) return -1; }
    return 0;
}
/* BOTH directions on one thread: the console's ssl service answers one request per connection at a time, so a
   thread waiting in a read would hold back the write (the login never left) */
static void *sw_ws_pump(void *arg) {
    SwWs *b = (SwWs *)arg;
    unsigned char buf[4096];
    plat_thread_pin("net");
    for (;;) {
        const ssize_t k = recv(b->game_fd, buf, sizeof buf, MSG_DONTWAIT);
        if (k == 0 || (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) break;
        if (k > 0 && sw_ws_send(b, buf, (int)k) != 0) { rt_log("net: ws write failed"); break; }
        s32 pending = 0;
        sslConnectionPending(&b->conn, &pending);
        if (pending <= 0) {
            u32 ev = 0;
            if (R_FAILED(sslConnectionPoll(&b->conn, SslPollEvent_Read, &ev, k > 0 ? 0 : 5))) ev = 0;
            if (!(ev & SslPollEvent_Read)) continue;
        }
        if (sw_ws_recv(b) != 0) { rt_log("net: ws closed"); break; }
    }
    shutdown(b->game_fd, SHUT_RDWR);
    sw_ws_close(b);
    return NULL;
}

/* libnx has no socketpair: two sockets joined over this machine's own address */
static int sw_loop_pair(int out[2]) {
    struct sockaddr_in a = {0}, me;
    socklen_t n = sizeof a, m = sizeof me;
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int l = socket(AF_INET, SOCK_STREAM, 0);
    out[0] = socket(AF_INET, SOCK_STREAM, 0), out[1] = -1;
    if (l >= 0 && out[0] >= 0 && bind(l, (struct sockaddr *)&a, n) == 0 && getsockname(l, (struct sockaddr *)&a, &n) == 0 && listen(l, 1) == 0 &&
        connect(out[0], (struct sockaddr *)&a, n) == 0) out[1] = accept(l, (struct sockaddr *)&me, &m);
    if (l >= 0) close(l);
    if (out[1] >= 0) return 1;
    if (out[0] >= 0) close(out[0]);
    return 0;
}

static SOCKET switch_wss_dial(const char *name) {
    char host[128];
    snprintf(host, sizeof host, "%s", name);
    char *slash = strchr(host, '/');
    if (slash) *slash = 0; /* host only for SNI/connect */

    sw_ssl_init();
    if (!s_ssl_inited_sw) return INVALID_SOCKET;

    struct addrinfo hint = {0}, *res = NULL;
    hint.ai_family = AF_UNSPEC;
    hint.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, "443", &hint, &res) != 0 || !res) { rt_log("net: dns failed: %s", host); return INVALID_SOCKET; }
    int fd = -1;
    for (struct addrinfo *p = res; p; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0) continue;
        struct timeval tv; tv.tv_sec = 8; tv.tv_usec = 0;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
        close(fd); fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) { rt_log("net: tcp connect failed: %s:443", host); return INVALID_SOCKET; }

    SwWs *b = (SwWs *)calloc(1, sizeof *b);
    if (!b) { close(fd); return INVALID_SOCKET; }
    b->tcp_fd = fd; b->game_fd = -1;

    Result rc = sslCreateContext(&b->ctx, SslVersion_Auto);
    if (R_FAILED(rc)) { rt_log("net: sslCreateContext %x", (unsigned)rc); free(b); close(fd); return INVALID_SOCKET; }
    b->has_ctx = 1;
    rc = sslContextCreateConnection(&b->ctx, &b->conn);
    if (R_FAILED(rc)) { rt_log("net: sslContextCreateConnection %x", (unsigned)rc); sw_ws_close(b); return INVALID_SOCKET; }
    b->has_conn = 1;

    u64 verify = SslVerifyOption_DateCheck | SslVerifyOption_PeerCa | SslVerifyOption_HostName;
    (void)sslConnectionSetVerifyOption(&b->conn, (u32)verify);
    (void)sslConnectionSetHostName(&b->conn, host, (u32)strlen(host));
    errno = 0;
    int outfd = socketSslConnectionSetSocketDescriptor(&b->conn, b->tcp_fd);
    if (outfd >= 0) {
        b->tcp_fd = outfd;
    } else if (errno == ENOENT) {
        /* no replacement fd returned; keep original */
    } else {
        Result lrc = socketGetLastResult();
        rt_log("net: sslSetSocketDescriptor failed lrc=%x errno=%d", (unsigned)lrc, (int)errno);
        sw_ws_close(b);
        return INVALID_SOCKET;
    }
    rc = sslConnectionDoHandshake(&b->conn, NULL, NULL, NULL, 0);
    if (R_FAILED(rc)) { rt_log("net: ssl handshake %x host=%s", (unsigned)rc, host); sw_ws_close(b); return INVALID_SOCKET; }

    unsigned char rnd[16];
    FILE *ur = fopen("/dev/urandom", "rb");
    if (ur) { fread(rnd, 1, 16, ur); fclose(ur); }
    else { for (int i = 0; i < 16; i++) rnd[i] = (unsigned char)(rand() ^ (i * 37)); }
    char key[32]; sw_b64(rnd, 16, key);
    char req[512];
    int rn = snprintf(req, sizeof req,
        "GET / HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\nngrok-skip-browser-warning: 1\r\n\r\n",
        host, key);
    if (sw_ssl_writen(&b->conn, req, (size_t)rn) != 0) { rt_log("net: ws send failed"); sw_ws_close(b); return INVALID_SOCKET; }

    char resp[2048]; int rp = 0; resp[0] = 0;
    while (rp < (int)sizeof resp - 1) {
        u32 out = 0; Result rr = sslConnectionRead(&b->conn, resp + rp, 1, &out);
        if (R_FAILED(rr) || out == 0) { rt_log("net: ws recv failed"); sw_ws_close(b); return INVALID_SOCKET; }
        rp += (int)out; resp[rp] = 0;
        if (rp >= 4 && strstr(resp, "\r\n\r\n")) break;
    }
    if (strncmp(resp, "HTTP/1.1 101", 12) != 0 && strncmp(resp, "HTTP/1.0 101", 12) != 0) {
        char line[128]; snprintf(line, sizeof line, "%.120s", resp);
        for (char *q=line; *q; q++) if (*q=='\r'||*q=='\n') { *q=0; break; }
        rt_log("net: ws upgrade rejected: %s", line);
        sw_ws_close(b);
        return INVALID_SOCKET;
    }

    int sv[2] = {-1, -1};
    { int p[2]; if (!sw_loop_pair(p)) { rt_log("net: socket pair failed errno=%d", (int)errno); sw_ws_close(b); return INVALID_SOCKET; } sv[0] = (int)p[0], sv[1] = (int)p[1]; }   /* (libnx has no socketpair: two over loopback) */
    b->game_fd = sv[1];

    pthread_t th;
    if (pthread_create(&th, NULL, sw_ws_pump, b) != 0) { close(sv[0]); sw_ws_close(b); return INVALID_SOCKET; }
    pthread_detach(th);

    no_block(sv[0]);
    rt_log("net: wss connected: %s", host);
    return (SOCKET)sv[0];
}
#endif

static SOCKET server_dial(void) {
    char host[64], *port;
    LOCK;
    snprintf(host, sizeof host, "%s", s_server);
    UNLOCK;
#ifdef _WIN32
    if (!strncmp(host, "wss://", 6)) return ws_dial(host + 6);
#elif defined __ANDROID__
    if (!strncmp(host, "wss://", 6)) {
        SOCKET w;
        host[6 + strcspn(host + 6, "/")] = 0;
        if ((w = android_wss(host + 6)) != INVALID_SOCKET) no_block(w);
        return w;
    }
#elif defined __SWITCH__
    if (!strncmp(host, "wss://", 6)) {
        const char *h = host + 6;
        while (*h == '/') h++;
        return switch_wss_dial(h);
    }
#endif
    /* Avoid misparsing wss:// on platforms without WS support. */
    if (!strncmp(host, "wss://", 6) || !strncmp(host, "ws://", 5)) {
        rt_log("net: wss not supported on this platform");
        return INVALID_SOCKET;
    }
    port = strrchr(host, ':');
    if (port) *port++ = 0;
    struct addrinfo hint = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *r = NULL;
    SOCKET s = INVALID_SOCKET;
    if (getaddrinfo(host, port ? port : "7780", &hint, &r)) return s;
    for (struct addrinfo *p = r; p && s == INVALID_SOCKET; p = p->ai_next) {
        s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        no_block(s);
        int ok = !connect(s, p->ai_addr, (socklen_t)p->ai_addrlen), e = 0;
        if (!ok && would_block(net_err()) && wait_sock(s, 1, SERVER_MS)) {
            socklen_t n = sizeof e;
            ok = !getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&e, &n) && !e;
        }
        if (!ok) { closesocket(s); s = INVALID_SOCKET; }
    }
    freeaddrinfo(r);
    return s;
}
static int server_say(SOCKET s, const char *t) { return send(s, t, (int)strlen(t), 0) == (int)strlen(t); }
/* a line, one byte at a time: what follows GO is the other player's. 1: a line, 0: nothing in that time, -1: gone */
static int server_line(SOCKET s, char *out, int max, uint32_t ms) {
    int n = 0;
    uint64_t until = now_ms() + ms;
    for (;;) {
        char c;
        int k = (int)recv(s, &c, 1, 0);
        if (k == 1) {
            if (c == '\n') { out[n] = 0; return 1; }
            if (n >= max - 1) return -1;
            out[n++] = c;
            continue;
        }
        if (k == 0 || !would_block(net_err())) return -1;
        uint64_t t = now_ms();
        if (t >= until) return n ? -1 : 0;
        wait_sock(s, 0, (uint32_t)(until - t));
    }
}

/* ---- the account ---- a name and a password at the server (its phone is the data base). The password is never kept
   here: entering gives this computer a key of its own, one line for each server in online-id.txt ("server|id|key"), and
   the key is written as Windows ciphers it for this user (DPAPI; on Android, its key store): the file is of no use copied to another computer.
   (Lines with the key itself are of before that: read, and written again ciphered.) */
static pthread_mutex_t s_login_mx = PTHREAD_MUTEX_INITIALIZER;
static void id_path(char *p, size_t n, const char *end) { snprintf(p, n, "%s/online-id.txt%s", plat_data_dir(), end); }
static int seal(const char *key, char *out, size_t max) {      /* "*" and the ciphered key in hexadecimal */
#ifdef _WIN32
    DATA_BLOB in = {(DWORD)strlen(key), (BYTE *)(uintptr_t)key}, o;
    if (!CryptProtectData(&in, L"online", NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &o)) return 0;
    int ok = 2u * o.cbData + 2u <= max;
    *out = '*';
    for (DWORD i = 0; ok && i < o.cbData; i++) sprintf(out + 1 + 2 * i, "%02x", o.pbData[i]);
    LocalFree(o.pbData);
    return ok;
#elif defined __ANDROID__
    *out = '*';
    return android_seal(key, out + 1, max - 1);
#else
    (void)key, (void)out, (void)max;
    return 0;
#endif
}
static int unseal(const char *hex, char key[40]) {
#ifdef _WIN32
    BYTE b[700];
    unsigned v;
    DATA_BLOB in = {0, b}, o;
    while (in.cbData < sizeof b && sscanf(hex + 2 * in.cbData, "%2x", &v) == 1) b[in.cbData++] = (BYTE)v;
    if (!CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &o)) return 0;
    int ok = o.cbData < 40;
    if (ok) memcpy(key, o.pbData, o.cbData), key[o.cbData] = 0;
    SecureZeroMemory(o.pbData, o.cbData);
    LocalFree(o.pbData);
    return ok;
#elif defined __ANDROID__
    return android_unseal(hex, key, 40);
#else
    (void)hex, (void)key;
    return 0;
#endif
}
enum { ID_LINE = 1600 };
static int id_line(const char *l, const char *server) { size_t n = strlen(server); return !strncmp(l, server, n) && l[n] == '|'; }
/* this server's key set (NULL: forgotten), the other servers' lines as they are */
static void id_write(const char *server, const char *id, const char *key) {
    char p[300], q[300], l[ID_LINE], hex[ID_LINE - 100];
    id_path(p, sizeof p, ""), id_path(q, sizeof q, ".new");
    FILE *in = fopen(p, "r"), *f = fopen(q, "w");
    while (in && f && fgets(l, sizeof l, in)) if (!id_line(l, server)) fputs(l, f);
    if (in) fclose(in);
    if (f && key) fprintf(f, "%s|%s|%s\n", server, id, seal(key, hex, sizeof hex) ? hex : key);
    int ok = f && !ferror(f);
    if (f) ok = !fclose(f) && ok;
    if (ok) { remove(p); ok = !rename(q, p); }
    if (!ok) rt_log("online: %s could not be written: the account will not be kept", p);
}
static int id_read(const char *server, char id[8], char key[40]) {
    char p[300], l[ID_LINE], hex[ID_LINE - 100];
    int ok = 0;
    id_path(p, sizeof p, "");
    FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f))
        if (id_line(l, server) && sscanf(l + strlen(server), "|%7[^|]|%1499[*0-9a-f]", id, hex) == 2) {
            if (hex[0] == '*') ok = unseal(hex + 1, key);
            else { snprintf(key, 40, "%.39s", hex); ok = 2; }
        }
    if (f) fclose(f);
    if (ok == 2) id_write(server, id, key);
    return ok;
}
static void server_name(char out[64]) { LOCK; snprintf(out, 64, "%s", s_server); UNLOCK; }
/* 1: this computer has a key to an account at the server; 0: not, or there is no server set: np_has_server */
int np_has_server(void) { return s_server[0] != 0; }
int np_has_account(void) {
    char server[64], id[8], key[40];
    server_name(server);
    pthread_mutex_lock(&s_login_mx);
    int ok = server[0] && id_read(server, id, key);
    pthread_mutex_unlock(&s_login_mx);
    return ok;
}
int np_account_id(char id[8]) {
    char server[64], key[40];
    server_name(server);
    pthread_mutex_lock(&s_login_mx);
    int ok = server[0] && id_read(server, id, key);
    pthread_mutex_unlock(&s_login_mx);
    memset(key, 0, sizeof key);
    return ok;
}
void np_forget_account(void) {
    char server[64];
    server_name(server);
    pthread_mutex_lock(&s_login_mx);
    id_write(server, "", NULL);
    pthread_mutex_unlock(&s_login_mx);
}
/* the newest version there is: the server tells who asks (LATEST), and who it turns away (ERR VERSION 6 1.8) */
static volatile int s_must;
static char s_latest[2][16];
static volatile int s_latest_now;
static int version_number(const char *v) {
    int a = 0, b = 0, c = 0;
    return sscanf(v, "%d.%d.%d", &a, &b, &c) >= 1 ? a * 1000000 + b * 1000 + c : 0;
}
static void latest_is(const char *v, int must) {
    const int newer = version_number(v) > version_number(GAME_VERSION);
    LOCK;
    if (strcmp(s_latest[s_latest_now], newer ? v : "")) {
        const int to = !s_latest_now;
        snprintf(s_latest[to], sizeof s_latest[to], "%s", newer ? v : "");
        s_latest_now = to;
        if (newer) rt_log("online: version %s is out, this is %s%s", v, GAME_VERSION, must ? ": online only with that one" : "");
    }
    s_must = newer && must;
    UNLOCK;
}
const char *np_latest(void) {
#ifdef IW_PC_DEBUG
    if (getenv("IW_LATEST")) return getenv("IW_LATEST");       /* (the test build: as if a new version were out) */
#endif
    return s_latest[s_latest_now];
}
int np_must_update(void) { return s_must; }
int np_turned_away(const char *l) {
    char v[16];
    if (strncmp(l, "ERR VERSION", 11)) return 0;
    if (sscanf(l, "ERR VERSION %*d %15[0-9.]", v) == 1) latest_is(v, 1);
    return 1;
}
static void *latest_thread(void *arg) {
    (void)arg;
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w)) return NULL;
#endif
    for (;;) {
        char l[64], v[16];
        int must, ok = 0;
        SOCKET s = s_server[0] ? server_dial() : INVALID_SOCKET;
        if (s != INVALID_SOCKET) {
            if (server_say(s, "LATEST\n") && server_line(s, l, sizeof l, SERVER_MS) > 0 && sscanf(l, "LATEST %15[0-9.] %d", v, &must) == 2) latest_is(v, must), ok = 1;
            closesocket(s);
        }
        plat_sleep_us((ok ? 600u : 120u) * 1000000u);
    }
    return NULL;
}
void np_look_latest(void) {
    static int on;
    pthread_t t;
    if (!on && !pthread_create(&t, NULL, latest_thread, NULL)) pthread_detach(t);
    on = 1;
}
static const char *login_no(const char *l) {
    static const struct { const char *word, *say; } k[] = {
        {"VERSION", "Your game is out of date.\nUpdate it in the launcher."}, {"BANNED", "This account is banned."}, {"MANY", "Too many new accounts.\nTry again in an hour."},
        {"TAKEN", "Somebody already has\nthat name."}, {"NAME", "That name won't do."}, {"WEAK", "That password is too easy:\n4 to 24, no spaces."},
        {"WRONG", "Wrong name or password."}, {"LOGIN", "Log in to your account."}, {"BUSY", "The server is full.\nTry again soon."}};
    static char t[64];
    int secs;
    if (strncmp(l, "ERR ", 4)) return "That is not a server\nof this game.";
    if (sscanf(l, "ERR VERSION %d", &secs) == 1 && secs < (int)NP_VERSION) return "The server was not updated\nto this version yet.";
    if (sscanf(l, "ERR WAIT %d", &secs) == 1) { snprintf(t, sizeof t, "Too many wrong passwords.\nWait %d min.", (secs + 59) / 60); return t; }
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strncmp(l + 4, k[i].word, strlen(k[i].word))) return k[i].say;
    return "The server said no.";
}
/* what the fighters wear (skins.h: a skin, and an aura 8 bits on), only for the eyes: this account's own, by what the server
   says it has; in a match of the server's, each side's by what it says of both, and what they chose since (np_skin_pick). What was chosen away from the server is held until it knows */
static volatile int s_own_look, s_own_held;
static volatile uint64_t s_own_has;
void np_own_look(int look) { s_own_look = s_own_held ? (look & 0xFF00) | (s_own_look & 255) : look & 0xFFFF; }
void np_own_skin(int skin, int held) { s_own_look = (s_own_look & 0xFF00) | (skin & 255), s_own_held = held; }
void np_own_has(uint64_t skins, const uint64_t *some) { s_own_has = skins, memcpy(s_own_some, some, sizeof s_own_some); }
int np_own_look_now(void) { return s_own_look; }
void np_own_suits(const uint8_t *suit) { memcpy(s_own_suit, suit, SUITS); }
/* the same of the colour of their magic (skins.h): the server says it in WELCOME, and of both sides in MAGIC before START */
static volatile int s_own_magic;
void np_own_magic(int magic) { s_own_magic = magic & 15; }
int np_magic(int side) {
    if (s_active && (s_by_server || s_rp.on)) return s_magics[side & 1];
    return !s_rp.on && side == (s_active && !s_hosting) ? s_own_magic : 0;
}
/* the skins this side may be given in its choice of this fighter, and the one it has: 0, none may (its costumes are the game's) */
int np_skins(int side, int chr, uint64_t *has, int *skin) {
    if (s_active ? !s_skins_on : side) return 0;
    const uint64_t *some = s_active ? s_some[side & 1] : s_own_some;
    *has = s_active ? s_has[side & 1] : s_own_has, *skin = chr < 0 || chr >= SUITS ? 0 : (s_active ? s_suit[side & 1] : s_own_suit)[chr];
    for (int k = 1; k <= SKINS && chr >= 0 && chr < 64; k++) *has |= (some[k] >> chr & 1) << k;
    return 1;
}
/* 1: it is this account's own choice */
int np_skin_pick(int side, int chr, int skin) {
    if (s_active && chr >= 0 && chr < SUITS) s_suit[side & 1][chr] = (uint8_t)skin;
    return !s_active || (!s_watch && !s_rp.on && side == !s_hosting);
}
int np_look(int side) {
    const int there = s_active && (s_by_server || s_rp.on), mine = !s_rp.on && side == (s_active && !s_hosting);
    const uint8_t *who = g_ram + 0x5d7f84u + 2 * (side & 1);       /* (each fighter has his; only one that is had for him) */
    const int chr = who[0] | who[1] << 8, skin = chr >= SUITS ? 0 : there ? s_suit[side & 1][chr] : mine ? s_own_suit[chr] : 0;
    const int look = ((there ? s_wears[side & 1] : mine ? s_own_look : 0) & 0xFF00) | skin;
    if (!skin || skin > SKINS || (there && !s_skins_on)) return look;
    const uint64_t some = there ? s_some[side & 1][skin] : s_own_some[skin];
    return (there ? (uint64_t)s_has[side & 1] : s_own_has) >> skin & 1 || (chr < 64 && some >> chr & 1) ? look : look & 0xFF00;
}
/* (s_login_mx held) dials and says who it is: a connection this player is known in, or INVALID_SOCKET and err */
static SOCKET enter(const char *server, const char *hello, char name[NP_NAME], char *err, size_t n, int *refused) {
    char id[8], key[40], l[256];
    snprintf(err, n, "The server could not\nbe reached.");
    char said[160];
    const char *after = strchr(strchr(hello, ' ') + 1, ' ');      /* (WORD protocol:version ...) */
    snprintf(said, sizeof said, "%.*s:%s%s", (int)(after - hello), hello, GAME_VERSION, after);
    int plain = 0;
again:;
    SOCKET s = server_dial();
    if (s == INVALID_SOCKET) { s_server_ok = -1; return s; }
    int on = 1, ok = server_say(s, plain ? hello : said), k = 0;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on);
    while (ok && (k = server_line(s, l, sizeof l, SERVER_MS)) > 0) {
        if (sscanf(l, "ID %7s %39s", id, key) == 2) id_write(server, id, key);
        else if (!strncmp(l, "WELCOME ", 8)) {
            snprintf(name, NP_NAME, "%.*s", (int)strcspn(l + 8, "|") < NP_NAME ? (int)strcspn(l + 8, "|") : NP_NAME - 1, l + 8);
            const char *p = l + 8;                                      /* (name, rank, level, season, what the account wears) */
            for (int i = 0; p && i < 4; i++) p = strchr(p, '|'), p = p ? p + 1 : p;
            int skin = 0, aura = 0, magic = 0;
            if (p && sscanf(p, "%d|%d|%d", &skin, &aura, &magic) >= 2) np_own_look((skin & 255) | (aura & 15) << 8), np_own_magic(magic);
            memset(said, 0, sizeof said);
            s_server_ok = 2;
            return s;
        } else break;
    }
    closesocket(s);
    if (ok && k > 0 && !plain && sscanf(l, "ERR VERSION %d", &on) == 1 && on == (int)NP_VERSION) { plain = 1; goto again; }      /* (a server of before 1.7: it takes the protocol alone) */
    memset(said, 0, sizeof said);
    if (ok && k > 0) { snprintf(err, n, "%s", login_no(l)); *refused = !strncmp(l, "ERR LOGIN", 9); }
    s_server_ok = -1;
    return INVALID_SOCKET;
}
/* a connection to the server with this player known to it by the key kept here; err: why not */
static int send_all(SOCKET s, const char *p, int n) {
    while (n > 0) {
        int k = (int)send(s, p, n, 0);
        if (k > 0) { p += k, n -= k; continue; }
        if (k < 0 && would_block(net_err())) { plat_sleep_us(1000); continue; }
        return 0;
    }
    return 1;
}
/* o log da partida que acabou, se ainda nao foi: o servidor guarda 7 dias */
static void send_match_log(SOCKET s) {
    char mid[12], head[40], line[80], *data = NULL;
    unsigned n = 0;
    if (!match_log_take(mid, &data, &n)) return;
    snprintf(head, sizeof head, "LOG %s %u\n", mid, n);
    int ok = send_all(s, head, (int)strlen(head)) && send_all(s, data, (int)n);
    free(data);
    if (!ok) return;
    for (int i = 0; i < 40; i++) {
        int k = server_line(s, line, sizeof line, 250);
        if (k < 0) return;
        if (!k) continue;
        if (!strcmp(line, "OK LOG")) {
            match_log_drop(mid), rt_log("online: the match log was sent");
            send_match_log(s);
        }
        return;
    }
}
static SOCKET login(char *err, size_t n) {
    char server[64], name[NP_NAME], id[8], key[40], l[96];
    int refused = 0;
    SOCKET s = INVALID_SOCKET;
    server_name(server);
    pthread_mutex_lock(&s_login_mx);
    if (!id_read(server, id, key)) snprintf(err, n, "Log in to your account.");
    else {
        snprintf(l, sizeof l, "HELLO %u %s %s\n", NP_VERSION, id, key);
        s = enter(server, l, name, err, n, &refused);
        if (refused) { rt_log("online: the server does not take this computer's key any more"); id_write(server, "", NULL); }
        if (s != INVALID_SOCKET) send_match_log(s);
    }
    pthread_mutex_unlock(&s_login_mx);
    return s;
}
/* (waits for the server) makes an account, or enters one; its name at the server comes back in name. 0: err */
int np_account(int make, char name[NP_NAME], const char *password, char *err, int n) {
    char server[64], l[128];
    int refused;
    server_name(server);
    snprintf(l, sizeof l, "%s %u %s|%s\n", make ? "REG" : "LOGIN", NP_VERSION, name, password);
    pthread_mutex_lock(&s_login_mx);
    SOCKET s = enter(server, l, name, err, (size_t)n, &refused);
    pthread_mutex_unlock(&s_login_mx);
    memset(l, 0, sizeof l);
    if (s == INVALID_SOCKET) return 0;
    closesocket(s);
    return 1;
}
int64_t np_login(char *err, int n) { SOCKET s = login(err, (size_t)n); return s == INVALID_SOCKET ? -1 : (int64_t)s; }
unsigned np_version(void) { return NP_VERSION; }
int np_say(int64_t s, const char *t) { return server_say((SOCKET)s, t); }
int np_line(int64_t s, char *out, int max, uint32_t ms) { return server_line((SOCKET)s, out, max, ms); }
void np_hang_up(int64_t s) { closesocket((SOCKET)s); }

static const char *why_not(const char *w, int arg) {
    static char t[96];
    if (!strcmp(w, "LOCKED")) {
        snprintf(t, sizeof t, "You left ranked fights.\nWait %d min %02d s.", arg / 60, arg % 60);
        return t;
    }
    static const char *const hunt[][2] = {{"HUNTOFF", "The Sphere Hunt is resting.\nTry again soon."}, {"NOLINK", "Link your account\non Discord first."}, {"SEVEN", "You have the seven!\nMake your wish on Discord."},
                                          {"FEWBALLS", "You don't have that many\ndragon balls."}, {"MANYBALLS", "That is more than you need\nto have the seven."}};
    for (int i = 0; i < 5; i++) if (!strcmp(w, hunt[i][0])) return hunt[i][1];
    if (!strcmp(w, "VERSION")) return "Your game is out of date.\nUpdate it in the launcher.";
    return !strcmp(w, "FULL") ? "The room is full." : !strcmp(w, "PASS") ? "Wrong password." : !strcmp(w, "SELF") ? "That room is yours."
           : !strcmp(w, "BUSY") ? "You are already in a\nroom, station or fight." : "The room is not there\nanymore.";
}
static void job_fail(uint32_t n, const char *why) {
    LOCK;
    if (n == s_job_n) {
        if (s_quick) { s_job.kind = J_NONE; rt_log("online: no server: the local network only"); }     /* (it still has the local network) */
        else fail(s_active ? NP_LOST : NP_FAILED, "%s", why);
    }
    UNLOCK;
}

static void watch_fresh(void) {
    s_spec_n = s_spec_same = 0, s_spec_end = 0;
    memset(s_spec_hash, 0, sizeof s_spec_hash);
    s_spec_last[0] = s_spec_last[1] = (Pad){0, {0x80, 0x80, 0x80, 0x80}};
}
/* (s_mx held) the server's connection becomes the match's */
static void take_sock(SOCKET c, int side) {
    int back = s_job.kind == J_RESUME && s_active;
    s_job.kind = J_NONE, s_job_n++;
    s_sock = c;
    s_held_n = 0, s_hold = 1;
    s_by_server = 1;
    s_connecting = s_quick = s_peer_away = 0;
    s_in_n = 0;
    s_heard = s_since = now_ms();
    use_sock();
    if (back) {                              /* (what the server and the other may have missed; they drop what they have) */
        uint32_t w[2] = {s_tcp_got, 0};
        s_away_since = 0;
        rt_log("online: back in the match at step %u", s_step);
        say_pads(0);
        send_msg(M_RESUME, w, sizeof w);
        if (s_results) send_msg(M_RESULT, &s_result, sizeof s_result);
        return;
    }
    s_watch = side == 2;
    s_hosting = side == 0;
    watch_fresh();
    if (s_watch) s_peer_ready = 1;
    else say_hello();
}

static void *server_thread(void *arg) {
    (void)arg;
    plat_thread_pin("session");
    SOCKET c = INVALID_SOCKET;
    uint32_t mine = 0;
    uint64_t dialed = 0, said = 0;
    int ready = 0, side = 0;
    char l[256], cmd[96], err[96];
    for (;;) {
        LOCK;
        int kind = s_server[0] ? s_job.kind : J_NONE;
        uint32_t n = s_job_n;
        if (kind == J_HOST && s_listen == INVALID_SOCKET && !ready) kind = J_NONE;       /* (they came the straight way) */
        if (kind != J_RESUME && s_sock != INVALID_SOCKET && !s_connecting) kind = J_NONE;
        memcpy(cmd, s_job.cmd, sizeof cmd);
        UNLOCK;
        if (n != mine || !kind) {
            if (c != INVALID_SOCKET) closesocket(c);
            c = INVALID_SOCKET;
            if (n != mine) dialed = 0;
            mine = n, ready = 0;
        }
        if (!kind) { plat_sleep_us(30000); continue; }
        if (c == INVALID_SOCKET) {
            if (dialed && now_ms() - dialed < (kind == J_RESUME ? 800u : 5000u)) { plat_sleep_us(30000); continue; }
            dialed = now_ms(), ready = 0;
            c = login(err, sizeof err);
            if (c != INVALID_SOCKET && !server_say(c, cmd)) { closesocket(c); c = INVALID_SOCKET; }
            if (c == INVALID_SOCKET && kind != J_HOST && kind != J_RESUME) job_fail(n, err);
            said = now_ms();
            continue;
        }
        int k = server_line(c, l, sizeof l, 30);
        if (k < 0) {
            closesocket(c);
            c = INVALID_SOCKET, ready = 0;
            if (kind == J_JOIN || kind == J_WATCH) job_fail(n, "The connection was lost.");
            continue;
        }
        if (now_ms() - said > 10000 && !ready) { said = now_ms(); server_say(c, "P\n"); }
        if (!k) continue;
        char word[16], mid[12], token[20], names[2][NP_NAME];
        int a = 0, b = 0, delay, flags;
        if (!strncmp(l, "T ", 2) && strlen(l) < 40) { strcat(l, "\n"); server_say(c, l); }
        else if (sscanf(l, "WAIT %d %d", &a, &b) == 2) { LOCK; if (n == s_job_n) s_wait_s = a, s_wait_n = b, s_wait_at = now_ms(), ready = 0; UNLOCK; }
        else if (sscanf(l, "OK %7s", s_code) == 1) rt_log("online: the server shows this room");
        else if (sscanf(l, "GO %d %11s %19s %d %d %n", &a, mid, token, &delay, &flags, &b) == 5) {
            char *sep = strchr(l + b, '|');
            names[0][0] = names[1][0] = 0;
            if (sep) *sep++ = 0, snprintf(names[0], NP_NAME, "%.11s", l + b), snprintf(names[1], NP_NAME, "%.11s", sep);
            LOCK;
            if (n == s_job_n && (kind == J_RESUME || s_sock == INVALID_SOCKET || s_connecting) && server_say(c, "READY\n")) {
                ready = 1, side = a;
                strcpy(s_mid, mid), strcpy(s_token, token);
                if (side != 2 && kind != J_RESUME) match_log_begin(mid);
                memcpy(s_names, names, sizeof names);
                s_srv_delay = delay, s_flags = flags;
                if (kind != J_RESUME) s_srv_rules = 0, s_srv_tune.mark = 0, memset(s_set, 0, sizeof s_set), s_pts_in = 0, s_srv_skins = s_srv_magic = 0, memset(s_srv_some, 0, sizeof s_srv_some), s_srv_look[0] = s_srv_look[1] = -1, memset(s_srv_suit, 0, sizeof s_srv_suit), s_srv_suited = 0;
                if (s_listen != INVALID_SOCKET) { closesocket(s_listen); s_listen = INVALID_SOCKET; }
                if (s_sock != INVALID_SOCKET) { closesocket(s_sock); s_sock = INVALID_SOCKET; s_connecting = 0; }
            }
            UNLOCK;
            if (!ready) { closesocket(c); c = INVALID_SOCKET; }
        } else if (ready && sscanf(l, "SKINS %d %d", &a, &b) == 2) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) s_srv_skins = 1, s_srv_has[0] = (uint32_t)a & 0xFFFE, s_srv_has[1] = (uint32_t)b & 0xFFFE;
            UNLOCK;
        } else if (ready && !strncmp(l, "OWN ", 4)) {
            unsigned long long some;
            LOCK;
            if (n == s_job_n && kind != J_RESUME && sscanf(l + 4, "%d %d %llx", &a, &b, &some) == 3 && (a & ~1) == 0 && b > 0 && b <= SKINS) s_srv_some[a][b] = some;
            UNLOCK;
        } else if (ready && !strncmp(l, "SUIT ", 5) && (l[5] == '0' || l[5] == '1')) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) np_suits_read(l + 7, s_srv_suit[l[5] - '0']), s_srv_suited = 1;
            UNLOCK;
        } else if (ready && !strncmp(l, "RULES ", 6)) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) s_srv_rules = (uint32_t)strtoul(l + 6, NULL, 16);
            UNLOCK;
        } else if (ready && !strncmp(l, "TUNE", 4)) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) tune_read(l + 4);
            UNLOCK;
        } else if (ready && sscanf(l, "LOOK %d %d", &a, &b) == 2) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) s_srv_look[0] = a, s_srv_look[1] = b;
            UNLOCK;
        } else if (ready && sscanf(l, "MAGIC %d %d", &a, &b) == 2) {
            LOCK;
            if (n == s_job_n && kind != J_RESUME) s_srv_magic = (a & 15) | (b & 15) << 4;
            UNLOCK;
        } else if (!strcmp(l, "START") && ready) {
            LOCK;
            if (n == s_job_n) { take_sock(c, side); c = INVALID_SOCKET; mine = s_job_n; ready = 0; }
            UNLOCK;
        } else if ((a = 0, sscanf(l, "NO %15s %d", word, &a)) >= 1 || sscanf(l, "ERR %15s", word) == 1) {
            np_turned_away(l);
            closesocket(c);
            c = INVALID_SOCKET;
            int was = ready;
            ready = 0;
            if (kind == J_HOST && strcmp(word, "BUSY") && strcmp(word, "VERSION")) {
                LOCK;                        /* (who was coming did not: the room opens again) */
                if (was && n == s_job_n) { int vis = s_visible; open_room(s_quick_port, vis && !*s_pass); s_visible = vis; host_job(); }
                UNLOCK;
            } else job_fail(n, why_not(word, a));
        }
    }
    return NULL;
}

/* (s_mx held) */
static void start(void) {
    if (s_started) return;
    s_started = 1;
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w)) { fail(NP_FAILED, "The network is not available."); return; }
#endif
    /* the address to show: the one the way out to the internet has (connecting a UDP socket sends nothing), not a
       virtual machine's network's */
    struct sockaddr_in out = {.sin_family = AF_INET, .sin_port = htons(53)}, me;
    socklen_t ml = sizeof me;
    inet_pton(AF_INET, "192.0.2.1", &out.sin_addr);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s != INVALID_SOCKET) {
        if (!connect(s, (struct sockaddr *)&out, sizeof out) && !getsockname(s, (struct sockaddr *)&me, &ml))
            inet_ntop(AF_INET, &me.sin_addr, s_ip, sizeof s_ip);
        closesocket(s);
    }
    pthread_t t;
    pthread_create(&t, NULL, net_thread, NULL);
    pthread_detach(t);
    pthread_create(&t, NULL, server_thread, NULL);
    pthread_detach(t);
    if (!pthread_create(&t, NULL, direct_find, NULL)) pthread_detach(t);
}

void np_name(const char *name) {
    LOCK;
    memset(s_name, 0, sizeof s_name);
    snprintf(s_name, sizeof s_name, "%s", name && *name ? name : "PLAYER");
    UNLOCK;
}
void np_delay(int steps) { LOCK; s_my_delay = steps < 1 ? 1u : steps > 8 ? 8u : (uint32_t)steps; UNLOCK; }
static void vote_clear(void) {
    memset(&s_board, 0, sizeof s_board), memset(s_decision, 0, sizeof s_decision), memset(&s_vote, 0, sizeof s_vote);
    memset(&s_judge, 0, sizeof s_judge);
    s_menu_up = s_over = 0;
}
/* (s_mx held) nothing left of the match before */
static void fresh(void) {
    start();
    close_all();
    s_rp.on = s_quick = s_watch = s_flags = s_results = s_fight_on = s_left = s_pause = s_start_held = 0, s_leave_from = s_leave_at = 0;
    s_wait_s = s_wait_n = s_watchers = 0;
    s_wait_at = now_ms();
    vote_clear();
    s_mid[0] = s_code[0] = s_peer[0] = s_names[0][0] = s_names[1][0] = 0;
    s_since = now_ms();
}
void np_host(int port, int visible, const char *title, const char *pass) {
    LOCK;
    fresh();
    snprintf(s_title, sizeof s_title, "%s", title);
    snprintf(s_pass, sizeof s_pass, "%s", pass);
    open_room(port, visible && !*pass);      /* (a password is the server's to ask: not on the local network) */
    if (s_state == NP_HOSTING) { s_visible = visible; host_job(); s_visible = visible && !*pass; }
    UNLOCK;
}
void np_join(const char *addr, int port) { LOCK; fresh(); open_join(addr, port); UNLOCK; }
int np_replay(const char *file) {
    RpHead h;
    uint32_t n;
    uint8_t *b = rp_read(file, &h, &n);
    if (!b) return 0;
    if (h.version != NP_VERSION || h.delay < 1 || h.delay > 15) { free(b); return 0; }
    LOCK;
    fresh();
    s_rp.b = b, s_rp.n = n, s_rp.at = 0, s_rp.on = s_watch = s_peer_ready = 1, s_rp.fast = s_hosting = 0;
    s_by_server = h.by_server != 0, s_flags = (h.flags & (3 | 64)) | (h.votes ? 4 : 0) | (h.skins & 15) << 8 | (h.skins >> 4) << 16, s_delay = h.delay;
    s_srv_magic = 0;
    memcpy(s_names, h.names, sizeof s_names);
    watch_fresh();
    s_state = NP_CONNECTED;
    UNLOCK;
    return 1;
}
uint32_t rp_version(void) { return NP_VERSION; }
int np_replaying(void) { return s_rp.on; }
int np_replay_fast(void) { return s_rp.fast; }
static volatile int s_rp_show = 3;
int np_replay_show(void) { return s_rp_show; }
static void ask_server(int kind, const char *fmt, const char *a, const char *b) {
    LOCK;
    fresh();
    s_hosting = 0;
    s_state = NP_JOINING;
    if (!*s_server) fail(NP_FAILED, "No server is set.\nSee the launcher.");
    else job(kind, fmt, a, b);
    UNLOCK;
}
void np_join_net(const char *room, const char *pass) { ask_server(J_JOIN, "JOIN %s|%s\n", room, pass); }
void np_ranked(void) { ask_server(J_QUEUE, "QUEUE R %s%s\n", s_near ? "1" : "0", ""); }
void np_hunt(int balls) { ask_server(J_QUEUE, "QUEUE E%s%s\n", balls == 3 ? "3" : balls == 2 ? "2" : "1", ""); }
void np_enter(const char *mid, const char *token) { ask_server(J_JOIN, "RESUME %s %s\n", mid, token); }
void np_watch(const char *mid) { ask_server(J_WATCH, "WATCH %s\n", mid, ""); }
void np_server(const char *host_port) {
    LOCK;
    if (strcmp(s_server, host_port)) { snprintf(s_server, sizeof s_server, "%s", host_port); s_server_ok = 0; }
    UNLOCK;
}
int np_server_state(void) { return !s_server[0] ? 0 : s_server_ok ? s_server_ok : 1; }
void np_quick(int port) {
    LOCK;
    fresh();
    s_quick = 1, s_quick_port = port, s_hosting = 0, s_visible = 1;
    s_state = NP_JOINING;
    s_since = now_ms();
    s_id = 0;
    memset(s_room, 0, sizeof s_room);
    if (*s_server) job(J_QUEUE, "QUEUE C %d\n", s_near);
    UNLOCK;
}
void np_cancel(void) {
    LOCK;
    if (s_sock != INVALID_SOCKET && !s_connecting) send_msg(M_BYE, NULL, 0);
    close_all();
    s_quick = s_left = 0;
    s_state = NP_IDLE;
    pthread_cond_broadcast(&s_cv);
    UNLOCK;
}
int np_state(void) { return s_state; }
int np_is_host(void) { return s_hosting; }
int np_searching(void) {
    int on;
    LOCK;
    on = s_job.kind == J_QUEUE || (s_quick && (s_state == NP_JOINING || s_state == NP_HOSTING));
    UNLOCK;
    return on;
}
int np_search_ranked(void) {
    int on;
    LOCK;
    on = s_job.kind == J_QUEUE && !strncmp(s_job.cmd, "QUEUE R", 7);
    UNLOCK;
    return on;
}
const char *np_error(void) { return s_error; }
const char *np_peer(void) { return s_by_server && s_names[1][0] && !s_watch ? s_names[1] : s_peer; }
const char *np_player(int i) { return s_names[i & 1]; }
const char *np_side_name(int side) { return s_watch ? s_names[side & 1] : side == !s_hosting ? s_name : np_peer(); }
const char *np_code(void) { return s_code; }
int np_waited(int *others) { *others = s_wait_n; return s_wait_s + (int)((now_ms() - s_wait_at) / 1000u); }
void np_near(int on) { s_near = on != 0; }
const char *np_mid(void) { return s_mid; }
int np_watching(void) { return s_watch; }
int np_watchers(void) { return s_watchers; }
int np_by_server(void) { return s_by_server; }
int np_one_fight(void) { return s_flags & 1; }
int np_is_ranked(void) {
#ifdef IW_PC_DEBUG
    if (getenv("IW_RANKED")) return 1;                         /* (the test build: a ranked fight without a server) */
#endif
    return s_flags >> 1 & 1;
}
int np_quick_match(void) { return s_flags >> 7 & 1; }
int np_finished(void) { return s_over || (s_results && (s_flags & 1) && !votes()); }
int np_votes(void) { return (s_active || s_left) && votes(); }
void np_vote(NpVote *v) {
    LOCK;
    uint8_t k = (uint8_t)(s_results - 1);
    const Decision *d = &s_decision[k];
    memset(v, 0, sizeof *v);
    v->side = s_watch ? -1 : !s_hosting;
    v->known = s_results && s_board.id && s_board.fight == k;
    v->left = NV_NONE, v->allowed = v->other = 15, v->flow = -1;
    if (v->known) {
        for (int i = 0; i < 2; i++) v->row[i] = s_board.row[i] & 3, v->ok[i] = s_board.ok >> i & 1, v->open[i] = s_board.open >> i & 1;
        v->secs = s_board.secs, v->left = s_board.left, v->allowed = s_board.allowed & 15, v->other = s_board.allowed >> 4 ? s_board.allowed >> 4 : v->allowed;
    }
    if (s_results && d->id && d->fight == k) v->flow = d->flow, v->choice[0] = d->choice[0], v->choice[1] = d->choice[1], v->now = s_step >= d->step;
    UNLOCK;
}
void np_vote_set(int row, int ok) {
    LOCK;
    uint8_t k = (uint8_t)(s_results - 1);
    int fresh = s_board.id != s_vote.id;
    if (s_active && !s_watch && s_results && s_board.id && s_board.fight == k && (fresh || s_vote.row != row || s_vote.ok != ok)) {
        s_vote = (VoteMsg){s_board.id, (uint16_t)(fresh ? 1 : s_vote.seq + 1), (uint8_t)row, (uint8_t)ok};
        if (s_hosting && !s_by_server) judge_hear(0, &s_vote);
        else if (s_sock != INVALID_SOCKET) send_msg(M_VOTE, &s_vote, sizeof s_vote);
    }
    UNLOCK;
}
void np_vote_done(int flow) {
    LOCK;
    s_menu_up = s_pts_in = 0;
    s_fight_on = 0;                          /* (another fight may begin) */
    s_over = flow >= NV_LOBBY;
    UNLOCK;
}
int np_away(void) {
    if (!s_away_since) return s_peer_away;
    uint64_t t = now_ms() - s_away_since;
    return -(int)(1 + (AWAY_MS - (t < AWAY_MS ? t : AWAY_MS)) / 1000u);
}
int np_ping_ms(void) { return s_ping; }
void np_browse(int on) { LOCK; start(); if (on && !s_browse) memset(s_room, 0, sizeof s_room); s_browse = on; UNLOCK; }
int np_rooms(NpRoom *out, int max) {
    int n = 0;
    LOCK;
    for (int i = 0; i < NP_ROOMS && n < max; i++) if (s_room[i].seen) out[n++] = s_room[i].r;
    UNLOCK;
    return n;
}
const char *np_local_addr(void) { LOCK; start(); UNLOCK; return s_ip; }
uint32_t np_step(void) { return s_step; }
int np_desync_step(void) { return (int)s_desync; }

/* (s_mx held) waits for something from the net thread, at most until the time given */
static void wait_some(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 100000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_nsec -= 1000000000L; ts.tv_sec++; }
    pthread_cond_timedwait(&s_cv, &s_mx, &ts);
}

static int by_size(const void *a, const void *b) { return *(const uint16_t *)a - *(const uint16_t *)b; }
/* The delay the server chose is for the way through it, a longer one. If the direct way is open before the match begins,
   the host measures it and says the hello again, with a delay for that; the server (flag 16) keeps it for who watches.
   Half of what nine in ten round trips take, and 12 ms for the two games' steps not being quite level. */
static void tune_delay(void) {
    if (!s_by_server || !s_hosting || s_rp.on || !(s_flags & 16) || s_dir.s == INVALID_SOCKET) return;
    const uint64_t t0 = now_ms();
    while (s_state == NP_CONNECTED && s_dir.rtts < 40 && now_ms() - t0 < (direct_up() ? 2500u : 1500u)) wait_some();
    if (s_state != NP_CONNECTED || !direct_up() || s_dir.rtts < 20) return;
    uint16_t v[64];
    const uint32_t n = s_dir.rtts < 64u ? s_dir.rtts : 64u, least = s_my_delay > 3 ? s_my_delay : 2u;
    memcpy(v, s_dir.rtt, sizeof v);
    qsort(v, n, sizeof *v, by_size);
    uint32_t d = (uint32_t)((v[n * 9u / 10u] * .5f + 12.f) / 16.683f) + 1u;
    if (d < least) d = least;
    rt_log("online: the direct way's ping: %u ms, nine in ten under %u: a delay of %u is enough (the server's: %u)", v[n / 2u], v[n * 9u / 10u], d, s_delay);
    if (d >= s_delay) return;
    s_srv_delay = (int)d, s_delay = d;
    say_hello();
}

static int low_look(int side) { const int k = s_wears[side] & 255; return (k < 16 ? k : 0) | (s_wears[side] >> 8 & 15) << 4; }      /* (as the flags have it) */
int np_begin(const NpRegion *r, int n) {
    LOCK;
    uint64_t t0 = now_ms();
    s_want = r, s_want_n = n, s_full = s_skins_on = s_sv_on = s_comp_on = 0;
    s_rules = s_hosting && s_by_server && !s_rp.on ? s_srv_rules : 0;
    if (s_hosting && s_by_server && !s_rp.on) s_tune = s_srv_tune; else s_tune.mark = 0;
    if (s_rp.on) memset(s_set, 0, sizeof s_set), s_pts_in = 0;
    memcpy(s_some, s_srv_some, sizeof s_some), memcpy(s_look, s_srv_look, sizeof s_look), memcpy(s_suit, s_srv_suit, sizeof s_suit), s_suited = s_srv_suited;
    if (s_watch) memset(s_some, 0, sizeof s_some), s_look[0] = s_look[1] = -1, memset(s_suit, 0, sizeof s_suit), s_suited = 0;
    sv_reset();
    if (s_hosting && !s_rp.on) {
        uint32_t last;
        memcpy(&last, g_ram + r[0].addr + r[0].len - 4, 4);
        s_full = s_peer_can && !last;
        s_skins_on = s_by_server && s_srv_skins && s_peer_skins && !last;
        for (int i = 0; i < 2; i++) s_has[i] = s_srv_has[i];
        s_sv_on = s_peer_sv, s_comp_on = s_peer_comp ? 2 : 0;      /* (the same rules whatever the match: ranked, quick or a room) */
    }
    if (s_state == NP_CONNECTED) send_msg(M_READY, NULL, 0);
    while (s_state == NP_CONNECTED && !s_peer_ready && now_ms() - t0 < 2 * LOST_MS) wait_some();
    if (s_state == NP_CONNECTED && !s_peer_ready) fail(NP_LOST, "The other player's game\ndoes not answer.");
    if (s_state == NP_CONNECTED) tune_delay();
    if (s_hosting && s_comp_on == 2 && s_peer_again && !np_is_ranked()) s_comp_on = 3;
    if (s_state == NP_CONNECTED && s_hosting) {
        uint32_t most = 0;
        for (int i = 0; i < n; i++) if (r[i].len > most) most = r[i].len;
        uint8_t *b = malloc(most + 4u);
        for (int i = 0; b && i < n; i++) {
            memcpy(b, &r[i].addr, 4);
            memcpy(b + 4, g_ram + r[i].addr, r[i].len);
            if (!i && start_mark()) memcpy(b + r[i].len, &(uint32_t){start_mark()}, 4);
            if (!send_msg(M_REGION, b, r[i].len + 4u)) break;
        }
        if (s_sv_on) send_msg(M_REGION, (const uint32_t[2]){SV_MARK, 1}, 8);
        if (s_comp_on) send_msg(M_REGION, (const uint32_t[2]){COMP_MARK, RULES | (uint32_t)s_comp_on << 8}, 8);
        if (s_rules) send_msg(M_REGION, (const uint32_t[2]){RULE_MARK, s_rules}, 8);
        if (s_tune.mark) send_msg(M_REGION, &s_tune, sizeof s_tune);
        if (s_skins_on) { uint32_t w[OWN_WORDS]; const int k = own_words(w); send_msg(M_REGION, w, (uint32_t)k); }
        if (!b || !send_msg(M_GO, NULL, 0)) fail(NP_LOST, "The connection was lost.");
        else s_go = 1;
        free(b);
    }
    if (s_state == NP_CONNECTED && s_rp.on) {
        replay_feed(0);
        if (!s_go) fail(NP_LOST, "This replay is damaged.");
    }
    while (s_state == NP_CONNECTED && !s_go) wait_some();
    if (s_state == NP_CONNECTED && !s_hosting && s_regions_in != (uint32_t)n) fail(NP_LOST, "The other player has\nanother version of the game.");
    s_want_n = 0;
    int ok = s_state == NP_CONNECTED;
    if (ok) {
        memset(s_mine, 0, sizeof s_mine);
        memset(s_my_hash, 0, sizeof s_my_hash);
        memset(s_their_hash, 0, sizeof s_their_hash);
        for (uint32_t i = 0; i < RING; i++) memset(s_mine[i].sticks, 0x80, 4);
        s_step = s_desync = 0;
        vote_clear();
        s_votes = s_by_server || s_rp.on ? s_flags >> 2 & 1 : 1;
        s_pause = s_left = s_results = s_fight_on = s_start_held = 0, s_leave_from = s_leave_at = 0;
        for (int i = 0; i < 2; i++) {
            const int f = s_by_server || s_rp.on ? s_flags >> (i ? 16 : 8) & 255 : 0;
            s_wears[i] = (s_look[i] >= 0 && s_look[i] <= SKINS && (s_by_server || s_rp.on) ? s_look[i] : f & 15) | (f >> 4) << 8;
            if (!s_suited) memset(s_suit[i], s_wears[i] & 255, SUITS);      /* (a server or a replay of before: one for them all) */
            s_magics[i] = s_by_server || s_rp.on ? s_srv_magic >> (4 * i) & 15 : 0;
        }
        s_state = NP_PLAYING;
        s_active = 1;
        if (!s_rp.on) {
            RpHead h = {.version = NP_VERSION, .flags = (uint8_t)(s_flags & (3 | 64)), .delay = (uint8_t)s_delay, .votes = (uint8_t)s_votes, .by_server = (uint8_t)s_by_server, .skins = (uint8_t)((low_look(0) & 15) | (low_look(1) & 15) << 4), .chars = {-1, -1}};
            for (int i = 0; i < 2; i++) snprintf(h.names[i], sizeof h.names[i], "%s", np_side_name(i));
            rp_begin(&h);
            for (int i = 0; i < n; i++) {
                uint8_t *b = malloc(r[i].len + 4u);
                if (!b) break;
                memcpy(b, &r[i].addr, 4), memcpy(b + 4, g_ram + r[i].addr, r[i].len);
                if (!i && start_mark()) memcpy(b + r[i].len, &(uint32_t){start_mark()}, 4);
                rp_put(M_REGION, b, r[i].len + 4u);
                free(b);
            }
            if (s_sv_on) rp_put(M_REGION, (const uint32_t[2]){SV_MARK, 1}, 8);
            if (s_comp_on) rp_put(M_REGION, (const uint32_t[2]){COMP_MARK, RULES | (uint32_t)s_comp_on << 8}, 8);
            if (s_rules) rp_put(M_REGION, (const uint32_t[2]){RULE_MARK, s_rules}, 8);
            if (s_tune.mark) rp_put(M_REGION, &s_tune, sizeof s_tune);
            if (s_skins_on) { uint32_t w[OWN_WORDS]; const int k = own_words(w); rp_put(M_REGION, w, (uint32_t)k); }
            rp_put(M_GO, (const uint8_t[3]){(uint8_t)low_look(0), (uint8_t)low_look(1), (uint8_t)(s_magics[0] | s_magics[1] << 4)}, 3);
        }
        if (s_rules) rt_log("online: the room's own rules: %x", s_rules);
        rt_log("online: the match begins (%d regions %s%s)", s_hosting ? n : (int)s_regions_in, s_hosting ? "sent" : "received", s_full ? ", every skill" : "");
    }
    UNLOCK;
    return ok;
}

int netplay_active(void) { return s_active; }

static const Pad k_none = {0, {0x80, 0x80, 0x80, 0x80}};

/* (s_mx held) on the stages' screen what the pads do is the vote's to say */
static void stage_vote(void) {
    if (s_active && s_sv_on) sv_step(&s_now[0].buttons, s_now[0].sticks, &s_now[1].buttons, s_now[1].sticks, s_watch ? -1 : !s_hosting, s_step);
}
/* (s_mx held) a watcher's step: both pads from what came, as fast as it takes to be level with the players */
static void no_pause(void);
static void watch_step(uint32_t raw) {
    uint32_t n = s_step++, need = n >= s_delay ? n - s_delay + 1 : 0;
    s_now[0] = s_now[1] = k_none;
    if (s_rp.on) replay_feed(need + 30u);
    if (need > s_spec_n && !s_spec_end)
        while (s_active && !s_spec_end && s_spec_n < need + SPEC_CUSHION) wait_some();
    if (!s_active) return;
    if (need && need <= s_spec_n) { memcpy(s_now, s_spec[need - 1], sizeof s_now); if (!s_rp.on) rp_pads(s_now); }
    no_pause();
    stage_vote();
    uint32_t behind = s_spec_n > need ? s_spec_n - need : 0;
    g_start_fast = behind > 400 ? 2 : behind > SPEC_CUSHION + 40 ? 1 : behind > SPEC_CUSHION + 8 && g_start_fast ? 1 : 0;
    if (s_rp.on) {                           /* (R1 held: fast, one picture in so many steps) */
        s_rp.fast = (raw & 8u) != 0;
        g_start_fast = s_rp.fast && n % 6u;
        static uint32_t before;
        if (raw & ~before & 4u) s_rp_show = s_rp_show ? s_rp_show - 1 : 3;      /* (L1: both, the meter, the commands, neither) */
        before = raw;
    }
    s_start_held = raw & 0x0800u ? s_start_held + 1 : 0;
    if (s_start_held > 20) fail(NP_LOST, "You stopped watching.");
    else if (s_spec_end && need > s_spec_n) fail(NP_LOST, s_rp.on ? "The replay is over." : "The fight is over.");
}

static uint32_t leave_pad(uint32_t t) {
    if (t < 60) return 0;
    t = (t - 60) % 240;
    /* down, down, Cross; then "Quit the current battle?", on NO: up, Cross */
    return t < 4 || (t >= 20 && t < 24) ? 0x4000u : t >= 90 && t < 94 ? 0x1000u : (t >= 40 && t < 44) || (t >= 110 && t < 114) ? 0x0040u : 0;
}
/* (pad.c, tasks.c) a single fight, or one being watched, whose match is gone: there is nothing to go on with alone */
int np_leaving(void) { return np_left() && ((s_flags & 1) || s_watch); }
uint32_t np_leave_buttons(int menu) { if (!menu) { s_leave_at = 0; return 0; } return leave_pad(s_leave_at++); }

/* A single fight cannot be paused: the game never sees START in one. And when it is over nobody chooses in the game's
   "Continue" menu: Main Menu, its third row, is pressed for both. (the same steps in both games, and for who watches) */
static void no_pause(void) {
    if (s_menu_up) { s_now[0] = s_now[1] = k_none; return; }      /* (the arrows do not go by the pads) */
    if (!(s_flags & 1)) return;
    if (s_fight_on == 1) s_now[0].buttons &= ~0x0800u, s_now[1].buttons &= ~0x0800u;
    if (!s_leave_from) return;
    s_now[0] = s_now[1] = k_none;
    s_now[0].buttons = leave_pad(s_step - s_leave_from);
}

/* ---- the automatic performance mode, and telling of a slow rival (a single player's fight of a match) ----
   A game that cannot keep 60 steps a second holds the other one back. Its own time a step (the waits for the other's pad
   left out) says so: then the picture is made lighter, a level at a time, and back when it has had time to spare for a
   while. Only the picture: what is drawn and how many of them (gs.c's picture skip, gs_gles.c's targets), never the
   game's steps, so both games stay the same. The other way round, a game that keeps up and waits much and long for the
   other's pads over a good ping is told that the rival's game is slow. */
volatile int g_perf_skip, g_perf_res = 100;      /* (gs.c, gs_gles.c) pictures left out after each drawn, at least; % of the targets' size */
int ux_auto_perf(void);                          /* (ux.c: the setting) */
#define PERF_WINDOW 120u                         /* steps: two seconds */
#define PERF_LEVELS 4
static struct { uint64_t t0, last; uint32_t n, wait, late; int level, bad, good, need, since_down, settle;
    uint32_t plain; int heavy; uint64_t useless;   /* its own time before the first level; windows slow at the last; when it gave up */ uint32_t rn, rwait, rlate; int rbad; uint64_t rtime, told, until; } s_perf;
static const struct { int res, skip; } k_perf[PERF_LEVELS] = {{100, 0}, {70, 0}, {70, 1}, {70, 2}};
static void perf_apply(int level) { g_perf_res = k_perf[level].res, g_perf_skip = k_perf[level].skip; }
static volatile int s_perf_state = -1;           /* the fight's state (np_fight): 3 is the fighting itself (0 loading, 1 and 2 the entrances) */
static void perf_off(void) { perf_apply(0); s_perf.n = 0; s_perf.rn = 0; s_perf.last = 0; s_perf.settle = 0; }
int np_slow_rival(void) { return s_active && now_ms() < s_perf.until; }
/* (s_mx held) each step of a player's; waited: how long it was for the other's pad */
static void perf_step(uint32_t waited) {
    const uint64_t t = plat_time_us();
    if (s_fight_on != 1 || s_perf_state != 3) { perf_off(); return; }      /* (not while it loads, nor its scenes) */
    if (s_perf.settle < 180) { s_perf.settle++; return; }      /* (its first three seconds: things made for the first time) */
    if (s_perf.last && t - s_perf.last > 1000000u) { s_perf.n = 0; s_perf.rn = 0; }      /* (held, or out of sight: not the drawing's) */
    s_perf.last = t;
    static int env = -2;
    if (env == -2) env = getenv("IW_PERF_LEVEL") ? atoi(getenv("IW_PERF_LEVEL")) : -1;   /* (tests: held at that level) */
    const int on = ux_auto_perf();
    if (!s_perf.need) s_perf.need = 5;
    if (!on) s_perf.level = 0;
    if (env >= 0 && env < PERF_LEVELS) s_perf.level = env;
    perf_apply(s_perf.level);
    if (!s_perf.n) { s_perf.t0 = t; s_perf.n = 1; s_perf.wait = s_perf.late = 0; }
    else {
        s_perf.n++, s_perf.wait += waited, s_perf.late += waited != 0;
        if (s_perf.n > PERF_WINDOW) {
            const uint64_t all = t - s_perf.t0, w = (uint64_t)s_perf.wait * 1000u;
            const uint32_t own = (uint32_t)((all > w ? all - w : 0) / PERF_WINDOW);      /* microseconds a step */
            static uint32_t limit;                   /* under 57 a second of its own (tests: IW_PERF_SLOW_US) */
            if (!limit) limit = getenv("IW_PERF_SLOW_US") ? (uint32_t)atoi(getenv("IW_PERF_SLOW_US")) : 17550u;
            const int slow = own > limit;
            static int say = -1;
            if (say < 0) say = getenv("IW_PERF_LOG") != NULL;
            if (say) rt_log("desempenho: %.2f ms a step of its own, %u ms waited, level %d", own / 1000.0, s_perf.wait, s_perf.level);
            if (slow) s_perf.bad++, s_perf.good = 0; else s_perf.good++, s_perf.bad = 0;
            if (s_perf.since_down) s_perf.since_down++;
            /* a device whose processor is what is short gains nothing from a lighter picture: ten windows at the last level,
               still slow and hardly better than before the first, and it is given up for five minutes */
            s_perf.heavy = slow && s_perf.level == PERF_LEVELS - 1 ? s_perf.heavy + 1 : 0;
            if (env < 0 && s_perf.heavy >= 10 && own * 100u > s_perf.plain * 85u) {
                s_perf.useless = now_ms() + 300000u, s_perf.level = 0, s_perf.heavy = s_perf.bad = 0;
                rt_log("desempenho: a lighter picture does not help here (%.1f ms a step, %.1f before): the full one again", own / 1000.0, s_perf.plain / 1000.0);
            }
            if (on && env < 0 && s_perf.bad >= 2 && s_perf.level < PERF_LEVELS - 1 && now_ms() >= s_perf.useless) {
                if (!s_perf.level) s_perf.plain = own;
                if (s_perf.since_down && s_perf.since_down <= 6 && s_perf.need < 60) s_perf.need *= 2;   /* (back too soon: wait longer next time) */
                s_perf.level++, s_perf.bad = 0, s_perf.since_down = 0;
                rt_log("desempenho: level %d (its own %.1f ms a step): pictures at %d%%, %d left out after each drawn", s_perf.level, own / 1000.0, k_perf[s_perf.level].res, k_perf[s_perf.level].skip);
            } else if (on && env < 0 && s_perf.good >= s_perf.need && s_perf.level > 0) {
                s_perf.level--, s_perf.good = 0, s_perf.since_down = 1;
                rt_log("desempenho: back to level %d", s_perf.level);
            }
            /* the rival: five seconds and more in which this game, itself keeping up, stood waiting */
            if (!s_perf.rn) s_perf.rtime = t - all, s_perf.rwait = s_perf.rlate = 0;
            s_perf.rn += PERF_WINDOW, s_perf.rwait += s_perf.wait, s_perf.rlate += s_perf.late;
            if (slow) s_perf.rn = 0, s_perf.rbad = 0;
            else if (s_perf.rn >= 2 * PERF_WINDOW) {
                const uint64_t span = (t - s_perf.rtime) / 1000u;
                const int waits = s_ping >= 0 && s_ping <= 120 && s_perf.rlate * 5u > s_perf.rn && (uint64_t)s_perf.rwait * 100u > span * 18u;
                s_perf.rbad = waits ? s_perf.rbad + 1 : 0;
                if (s_perf.rbad >= 2 && (!s_perf.told || now_ms() - s_perf.told > 60000u)) {
                    s_perf.told = now_ms(), s_perf.until = s_perf.told + 7000u, s_perf.rbad = 0;
                    rt_log("desempenho: the other's game is slow: %u of %u steps waited, %u of %u ms, ping %d ms", s_perf.rlate, s_perf.rn, s_perf.rwait, (unsigned)span, s_ping);
                }
                s_perf.rn = 0;
            }
            s_perf.n = 0;
        }
    }
}

/* Steps 0 to delay - 1 have nobody's pads. After that each step takes what was pressed delay steps before it. */
void netplay_step(void) {
    if (!s_active) { g_net_nudge_us = 0; perf_off(); return; }
    s_step_us = plat_time_us();
    PadMsg q = {s_step, {plat_pad_buttons(), {0}}};
    plat_pad_sticks(q.pad.sticks);
    const uint32_t raw = q.pad.buttons;
    if (!s_watch) select_net(&q.pad.buttons, q.pad.sticks, (int)s_delay);      /* (select.c: the port's own choice of the fighter and the stage) */
    LOCK;
    /* What would stop the other player's game too never leaves this one: SELECT, the guide to a screen's buttons, and
       in a fight START, the pause, and L2, the Aura Burst that no longer exists (balance.c): the server takes one for a
       changed game's (Servidor/comandos.py). (as the pad is sent, not as it is used: games of before 1.4 stay level with this one) */
    if (s_fight_on == 1 && s_perf_state < 3 && q.pad.buttons & 0x0800u) q.pad.buttons |= 0x40u;      /* (START asks to leave out the entrances too: rematch.c) */
    if (!s_watch) q.pad.buttons &= ~(s_fight_on == 1 ? 0x0901u : 0x0100u);
    if (s_active && s_watch) watch_step(raw);
    else if (s_active) {
        uint32_t n = s_step++;
        s_mine[n % RING] = q.pad;
        const int up = s_dir.known && direct_up();
        s_hold = up ? HOLD_STEPS : 1u;
        float ahead = up && s_leads > 60 && s_ping >= 0 ? s_lead * 16683.f - (float)s_ping * 500.f : 0.f;       /* (microseconds) */
        ahead = ahead > -1000.f && ahead < 1000.f ? 0.f : ahead / 48.f;
        g_net_nudge_us = ahead > NUDGE_US ? NUDGE_US : ahead < -NUDGE_US ? -NUDGE_US : (int)ahead;
        if (s_sock != INVALID_SOCKET && !send_msg(M_PAD, &q, sizeof q)) lost("The connection was lost.");
        Pad me = k_none, them = k_none;
        uint32_t waited = 0;
        if (n >= s_delay) {
            uint32_t from = n - s_delay;
            const uint64_t t0 = now_ms();
            int late = 0;
            if (up) direct_send(&s_dir.at), s_late.direct++;
            while (s_active && (s_got <= from || (s_by_server && s_tcp_got + AHEAD <= from))) {
                late = 1;
                if (s_held_n && (now_ms() - t0 > 40 || !direct_up())) send_msg(0, NULL, 0);      /* (the other may be waiting for those) */
                wait_some();
            }
            s_late.steps++;
            if (late) {
                const uint32_t ms = (uint32_t)(now_ms() - t0);
                s_late.n++, s_late.ms += ms;
                waited = ms ? ms : 1;
                if (ms > s_late.worst) s_late.worst = ms;
            }
            static uint32_t n0, ms0;             /* (ten seconds at a time: what is the loading's and what the fight's) */
            if (n < 600u) n0 = ms0 = 0;
            if (n % 600u == 599u) {
                rt_log("online: step %u: %u of 600 steps waited, %u ms; ping %d ms, ahead by %.1f ms, %s", n + 1u, s_late.n - n0, s_late.ms - ms0, s_ping, s_leads > 60 ? s_lead * 16.683f - s_ping * .5f : 0.f, up ? "direct" : "by the server");
                n0 = s_late.n, ms0 = s_late.ms;
            }
            if (s_active) me = s_mine[from % RING], them = s_theirs[from % RING];
        }
        if (s_active) perf_step(waited);
        s_now[0] = s_hosting ? me : them;
        s_now[1] = s_hosting ? them : me;
        if (s_active && n >= s_delay) rp_pads(s_now);
        no_pause();
        stage_vote();
        /* (there is no pause: START held for three seconds gives the fight up) */
        s_start_held = s_fight_on == 1 && (raw & 0x0800u) ? s_start_held + 1 : 0;
        if (s_active && s_hosting && !s_by_server) judge_look();
        if (s_active && s_start_held > 180) { send_msg(M_BYE, NULL, 0); fail(NP_LOST, "You left the fight."); }
    }
    UNLOCK;
}

/* (tasks.c) a step of a fight, the game's own words of it. state: 4 and 5 decided (the jingle, the winner's scene).
   Both games come to the same end at the same step and tell the server, which compares what they say. */
static int s_state_now = -1;
int np_results(void) { return s_active ? s_results : 0; }
static int s_end[3] = {-1};
int np_fight_end(int chr[2]) { chr[0] = s_end[1], chr[1] = s_end[2]; return s_end[0] == 0 || s_end[0] == 1 ? s_end[0] : -1; }      /* (of any fight) who won it, once decided */
int np_can_skip(void) { return s_active && s_flags >> 6 & 1; }      /* (64: both games know that the entrances can be left out) */
int np_after_fight(void) { return !s_active || s_state_now == 6 || s_state_now < 0; }      /* the winner's scene is over */
void np_fight(int on, int state, int winner, int kind, int c0, int c1, int stage, float hp0, float hp1, uint32_t hash) {
    s_perf_state = on ? state : -1;
    s_end[0] = on && state >= 4 ? winner : -1, s_end[1] = c0, s_end[2] = c1;
    if (!s_active) return;
    static int last = -1;
    if (on && state != last) rt_log("online: step %u, fight state %d (winner %d, kind %d, health %.0f %.0f, fighters %d %d, stage %d)", s_step, state, winner, kind, hp0, hp1, c0, c1, stage);
    last = s_state_now = on ? state : -1;
    s_menu_up = on && votes() && s_results && state == 6;
    if (!on) { s_fight_on = 0; return; }
    if ((s_flags & 1) && !votes() && s_results && state == 6 && !s_leave_from) s_leave_from = s_step;
    LOCK;
    if (!s_fight_on && state < 4) {
        struct { uint32_t step; int16_t c[2]; } f = {s_step, {(int16_t)c0, (int16_t)c1}};
        s_fight_on = 1, s_fight_from = s_step;
        rp_fight(c0, c1);
        if (!s_watch && s_by_server && s_active && s_sock != INVALID_SOCKET) send_msg(M_FIGHT, &f, sizeof f);
    } else if (s_fight_on == 1 && state == 5) {
        s_result = (MatchResult){s_step, s_step - s_fight_from, hash, {hp0, hp1}, {(int16_t)c0, (int16_t)c1}, (int8_t)(winner < 0 || winner > 1 ? -1 : winner), (uint8_t)kind, (int16_t)stage};
        s_fight_on = 2, s_results++;
        rp_won(s_result.winner);
        rt_log("online: the fight's end at step %u: winner %d, health %.0f %.0f, state %08x", s_step, winner, hp0, hp1, hash);
        if (!s_watch && s_by_server && s_active && s_sock != INVALID_SOCKET) send_msg(M_RESULT, &s_result, sizeof s_result);
        if (s_hosting && !s_by_server) judge_open((uint8_t)(s_results - 1));
    }
    UNLOCK;
}
int np_winner(void) { return s_result.winner; }
int np_in_fight(void) { return s_fight_on == 1; }
int np_fight_state(void) { return s_fight_on ? s_perf_state : -1; }
int np_giving_up(void) { return s_start_held > 20 ? 3 - s_start_held / 60 : 0; }
uint32_t netplay_buttons(int port) { return s_active ? s_now[port & 1].buttons : 0; }
void netplay_sticks(int port, uint8_t out[4]) {
    if (s_active) memcpy(out, s_now[port & 1].sticks, 4);
    else memset(out, 0x80, 4);
}

int np_left(void) { return s_left; }
int np_pause(int running, int paused) {
    if (paused) s_pause = 0;                  /* (once: to go on alone is the player's choice) */
    return s_pause && running && s_pause++ % 30 < 4;
}

void np_note_state(uint32_t hash) {
    if (!s_active || s_step % 60u) return;
    if (!s_rp.on) { HashMsg q = {s_step, hash}; LOCK; rp_put(M_HASH, &q, sizeof q); UNLOCK; }
    if (s_watch) {
        uint32_t their = s_step / 60u < 4096u ? s_spec_hash[s_step / 60u] : 0;
        if (their && their != hash) {
            s_desync = s_step;
            LOCK;
            fail(NP_LOST, s_rp.on ? "This replay is from\nanother version." : "The broadcast went apart\nfrom the fight.");
            UNLOCK;
        } else if (their && ++s_spec_same % 10 == 0) rt_log("online: watching, %u states equal to the players' (step %u, %d steps in hand)", s_spec_same, s_step, (int)(s_spec_n - s_step));
        return;
    }
    LOCK;
    HashMsg q = {s_step, hash};
    s_my_hash[(q.step / 60u) & 15].step = q.step;
    s_my_hash[(q.step / 60u) & 15].hash = hash;
    if (s_active) send_msg(M_HASH, &q, sizeof q);
    compare_hashes();
    UNLOCK;
}

/* ---- Discord Rich Presence (Windows only: the Discord of Android has none) ----
   Each player's own Discord shows "Playing DBZ Infinite World Online", with the state of the online play: looking
   for a rival ("Puxando partida", quick or ranked) or in a fight ("Em luta"). Only the Discord app on this PC is
   talked to, on its local pipe (\\.\pipe\discord-ipc-N): nothing goes on the network. The name shown is the Discord
   application NP_DISCORD_ID points to (Developer Portal); "" = no presence. IW_DISCORD_ID / IW_DISCORD_PIPE: tests. */
#define NP_DISCORD_ID "1586460710555099360"
#define DC_TICK_MS 250u
#define DC_RETRY_MS 3000u
#ifdef _WIN32
static HANDLE s_dc_pipe = INVALID_HANDLE_VALUE;
static uint32_t s_dc_at, s_dc_try, s_dc_nonce;
static char s_dc_sent[512];
static int64_t s_dc_launch;
static uint8_t s_dc_rx[2048];
static uint32_t s_dc_rxn;
static int s_dc_ready;   /* Discord has said READY on this pipe: only then a SET_ACTIVITY counts */

static int dc_write(HANDLE h, uint32_t op, const char *data, uint32_t n) {
    uint8_t b[1024];
    DWORD wrote = 0;
    if (n > sizeof b - 8) return 0;
    memcpy(b, &op, 4), memcpy(b + 4, &n, 4);
    if (n) memcpy(b + 8, data, n);
    return WriteFile(h, b, n + 8, &wrote, NULL) && wrote == n + 8;
}
/* 1: the pipe is good; answers PING, logs what Discord sends, 0: it is gone (CLOSE or broken) */
static int dc_read(HANDLE h) {
    for (;;) {
        DWORD have = 0, got = 0;
        if (!PeekNamedPipe(h, NULL, 0, NULL, &have, NULL)) return 0;
        if (have && s_dc_rxn < sizeof s_dc_rx) {
            DWORD want = (DWORD)(sizeof s_dc_rx - s_dc_rxn);
            if (want > have) want = have;
            if (!ReadFile(h, s_dc_rx + s_dc_rxn, want, &got, NULL) || !got) return 0;
            s_dc_rxn += got;
        }
        uint32_t i = 0;
        while (s_dc_rxn - i >= 8) {
            uint32_t op, n;
            memcpy(&op, s_dc_rx + i, 4), memcpy(&n, s_dc_rx + i + 4, 4);
            if (n > s_dc_rxn - i - 8) break;
            if (op == 2) return 0;
            if (op == 3 && !dc_write(h, 4, (const char *)s_dc_rx + i + 8, n)) return 0;
            if (op == 1) {
                char say[512];
                uint32_t k = n < sizeof say - 1 ? n : (uint32_t)sizeof say - 1;
                memcpy(say, s_dc_rx + i + 8, k), say[k] = 0;
                if (strstr(say, "\"READY\"")) s_dc_ready = 1;
                if (getenv("IW_DISCORD_LOG")) rt_log("discord: resp %s", say);
            }
            i += 8 + n;
        }
        if (i) memmove(s_dc_rx, s_dc_rx + i, s_dc_rxn - i), s_dc_rxn -= i;
        if (s_dc_rxn >= sizeof s_dc_rx) return 0;   /* a frame too big for the buffer: start over */
        if (!have) return 1;
    }
}
static HANDLE dc_dial(const char *id) {
    const char *test = getenv("IW_DISCORD_PIPE");
    char path[64], msg[128];
    for (int i = 0; i < (test && *test ? 1 : 10); i++) {
        HANDLE h;
        if (test && *test) snprintf(path, sizeof path, "%s", test);
        else snprintf(path, sizeof path, "\\\\.\\pipe\\discord-ipc-%d", i);
        h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;
        int n = snprintf(msg, sizeof msg, "{\"v\":1,\"client_id\":\"%s\"}", id);
        if (dc_write(h, 0, msg, (uint32_t)n)) return h;
        CloseHandle(h);
    }
    return INVALID_HANDLE_VALUE;
}
/* printable, no quote or backslash: a player's name goes into the JSON as it is */
static void dc_text(char *d, size_t dn, const char *s) {
    size_t j = 0;
    for (; s && *s && j + 1 < dn; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c == '"' || c == '\\') c = '?';
        d[j++] = (char)c;
    }
    d[j] = 0;
}
void np_presence_tick(void) {
    uint32_t now = GetTickCount();
    if (now - s_dc_at < DC_TICK_MS) return;
    s_dc_at = now;
    const char *id = getenv("IW_DISCORD_ID");
    if (!id || !*id) id = NP_DISCORD_ID;
    if (!*id) return;
    if (!s_dc_launch) s_dc_launch = (int64_t)time(NULL);
    int mode = 0;
    char opp[NP_NAME] = "";
    LOCK;
    int replay = s_rp.on, fighting = s_fight_on == 1;
    int searching = s_job.kind == J_QUEUE || (s_quick && (s_state == NP_JOINING || s_state == NP_HOSTING));
    int ranked = s_job.kind == J_QUEUE && !strncmp(s_job.cmd, "QUEUE R", 7);
    if (!replay && fighting) {
        if (s_watch) mode = 4;
        else {
            const char *p = s_by_server ? s_names[s_hosting ? 1 : 0] : s_peer;
            mode = 3;
            if (p && *p) snprintf(opp, sizeof opp, "%s", p);
        }
    } else if (!replay && searching) mode = ranked ? 2 : 1;
    UNLOCK;
    char details[96] = "", state[48] = "";
    if (mode == 1 || mode == 2) snprintf(details, sizeof details, "%s", mode == 2 ? "Ranqueada" : "Partida r\303\241pida"), snprintf(state, sizeof state, "Puxando partida");
    else if (mode == 3) {
        if (opp[0]) snprintf(details, sizeof details, "vs %s", opp);
        else snprintf(details, sizeof details, "Duelo online");
        snprintf(state, sizeof state, "Em luta");
    } else if (mode == 4) snprintf(details, sizeof details, "Assistindo luta");
    char d[192], st[96], act[512];
    dc_text(d, sizeof d, details), dc_text(st, sizeof st, state);
    /* the clock always counts from when the game opened: changing what it is doing changes only the text */
    if (!mode)   /* in the menus: just "Playing ...", with how long the game has been open */
        snprintf(act, sizeof act, "{\"timestamps\":{\"start\":%lld}}", (long long)s_dc_launch);
    else {
        int p = snprintf(act, sizeof act, "{");
        if (d[0] && p > 0 && (size_t)p < sizeof act) p += snprintf(act + p, sizeof act - (size_t)p, "\"details\":\"%s\"", d);
        if (st[0] && p > 0 && (size_t)p < sizeof act) p += snprintf(act + p, sizeof act - (size_t)p, "%s\"state\":\"%s\"", d[0] ? "," : "", st);
        if (p > 0 && (size_t)p < sizeof act)
            snprintf(act + p, sizeof act - (size_t)p, "%s\"timestamps\":{\"start\":%lld}}", (d[0] || st[0]) ? "," : "", (long long)s_dc_launch);
    }
    if (s_dc_pipe != INVALID_HANDLE_VALUE && !dc_read(s_dc_pipe)) CloseHandle(s_dc_pipe), s_dc_pipe = INVALID_HANDLE_VALUE;
    if (s_dc_pipe == INVALID_HANDLE_VALUE) {
        if (now - s_dc_try < DC_RETRY_MS && s_dc_try) return;
        s_dc_try = now;
        s_dc_pipe = dc_dial(id);
        if (getenv("IW_DISCORD_LOG")) rt_log("discord: dial %s", s_dc_pipe == INVALID_HANDLE_VALUE ? "falhou" : "ok");
        if (s_dc_pipe == INVALID_HANDLE_VALUE) return;
        s_dc_sent[0] = 0, s_dc_rxn = 0, s_dc_ready = 0;
        return;   /* the activity goes out on a later turn, once READY has come back */
    }
    if (s_dc_ready && strcmp(s_dc_sent, act)) {
        char msg[768];
        int n = snprintf(msg, sizeof msg, "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%lu,\"activity\":%s},\"nonce\":\"%u\"}",
                         (unsigned long)GetCurrentProcessId(), act, ++s_dc_nonce);
        int w = dc_write(s_dc_pipe, 1, msg, (uint32_t)n);
        if (getenv("IW_DISCORD_LOG")) rt_log("discord: SET_ACTIVITY n=%d w=%d err=%lu %s", n, w, (unsigned long)GetLastError(), msg);
        if (!w) {
            CloseHandle(s_dc_pipe), s_dc_pipe = INVALID_HANDLE_VALUE, s_dc_sent[0] = 0;
            return;
        }
        snprintf(s_dc_sent, sizeof s_dc_sent, "%s", act);
    }
}
#else
void np_presence_tick(void) {}
#endif

/* (sfhud.h) the name over a player's bars: online or watched, the server's; else only the one this player gave */
const char *np_hud_name(int side) { return s_active || s_watch ? np_side_name(side) : side ? "" : s_name; }

/* o log da partida, guardado ate o servidor o receber */
static FILE *s_matchf;
static unsigned s_match_n;
enum { MATCH_LOG_MAX = 2u << 20 };
static void match_file(char *p, size_t n, const char *mid) { snprintf(p, n, "%s/partida-%s.log", plat_data_dir(), mid); }
static void match_list(char *p, size_t n) { snprintf(p, n, "%s/partidas.txt", plat_data_dir()); }
void match_log_write(const char *s, size_t n) {
    if (!s_matchf || s_match_n >= MATCH_LOG_MAX) return;
    if (s_match_n + n > MATCH_LOG_MAX) n = MATCH_LOG_MAX - s_match_n;
    fwrite(s, 1, n, s_matchf), s_match_n += (unsigned)n;
    if (s_match_n >= MATCH_LOG_MAX) fwrite("\n[log cortado]\n", 1, 15, s_matchf);
    fflush(s_matchf);
}
void match_log_begin(const char *mid) {
    char p[600], line[16];
    int seen = 0;
    match_log_end();
    if (!mid || strlen(mid) != 8) return;
    match_list(p, sizeof p);
    FILE *list = fopen(p, "r");
    if (list) {
        while (fgets(line, sizeof line, list)) if (!strncmp(line, mid, 8)) seen = 1;
        fclose(list);
    }
    if (!seen && (list = fopen(p, "a"))) fprintf(list, "%s\n", mid), fclose(list);
    match_file(p, sizeof p, mid);
    s_matchf = fopen(p, "w"), s_match_n = 0;
}
void match_log_end(void) {
    if (!s_matchf) return;
    fclose(s_matchf), s_matchf = NULL;
}
int match_log_take(char *mid, char **data, unsigned *n) {
    char p[600], id[16];
    if (s_matchf) return 0;
    match_list(p, sizeof p);
    FILE *list = fopen(p, "r");
    if (!list) return 0;
    id[0] = 0;
    while (fgets(id, sizeof id, list)) {
        id[strcspn(id, "\r\n")] = 0;
        if (strlen(id) == 8) break;
        id[0] = 0;
    }
    fclose(list);
    if (strlen(id) != 8) return 0;
    match_file(p, sizeof p, id);
    FILE *f = fopen(p, "rb");
    if (!f) { match_log_drop(id); return match_log_take(mid, data, n); }
    if (fseek(f, 0, SEEK_END)) { fclose(f); return 0; }
    long len = ftell(f);
    if (len <= 0 || len > (long)MATCH_LOG_MAX + 32) { fclose(f); match_log_drop(id); return 0; }
    rewind(f);
    char *b = malloc((size_t)len);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { free(b), fclose(f); return 0; }
    fclose(f);
    snprintf(mid, 12, "%s", id), *data = b, *n = (unsigned)len;
    return 1;
}
void match_log_drop(const char *mid) {
    char p[600], line[16], keep[512];
    size_t n = 0;
    if (!mid || strlen(mid) != 8) return;
    match_file(p, sizeof p, mid), remove(p);
    match_list(p, sizeof p);
    FILE *list = fopen(p, "r");
    if (!list) return;
    while (fgets(line, sizeof line, list) && n + 10 < sizeof keep) {
        line[strcspn(line, "\r\n")] = 0;
        if (strlen(line) == 8 && strcmp(line, mid)) n += (size_t)snprintf(keep + n, sizeof keep - n, "%s\n", line);
    }
    fclose(list);
    if (!n) remove(p);
    else if ((list = fopen(p, "w"))) fwrite(keep, 1, n, list), fclose(list);
}
