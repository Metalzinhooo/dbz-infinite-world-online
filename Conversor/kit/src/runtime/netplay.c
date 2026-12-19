/*
 * Online play.
 *
 * Rooms. The host listens on a TCP port (7777) and answers, on UDP port 7776, the questions other players' games
 * broadcast on the local network. A room on another network is reached by its address (its port forwarded there).
 *
 * The server, if one is set (Servidor/salas.py): a list of rooms for players of any network. A room opened here is
 * told to it as well; who joins through it talks to the host by way of it, so nobody's router has to let anyone in.
 * Both connections go out to the server, which joins them: from then on it is the same conversation as a direct one.
 *
 * A server given as wss://name is reached through HTTPS (free tunnels carry nothing else): the same bytes inside a
 * WebSocket, which Windows itself speaks (WinHTTP). ws_dial gives a socket like any other, so nobody else notices.
 *
 * The match. Lockstep: the two games run the same steps from the same state and only the pads travel. What a player
 * presses at step n is sent at once and takes effect in both games at step n + delay; a game that has not got the
 * other's pad for a step waits for it. No position, hit or health is sent: both games work them out. A fight's state
 * is hashed every 60 steps and compared, so a difference is found and told (np_desync_step), not hidden.
 *
 * Threads: one of ours talks to the server until it hands a socket over (its waits hold nobody up); another owns the
 * sockets' reading, the rooms and the timeouts; the game's thread only queues its pad
 * and waits, at most LOST_MS, for the other's.
 */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#endif
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "netplay.h"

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
#define NP_VERSION 4u
#define MAGIC 0x4f4e4944u     /* "DINO" */
#define JOIN_MS 8000u         /* a room that does not answer */
#define LOST_MS 8000u         /* the other player says nothing */
#define RING 256u             /* steps of pads kept */

enum { M_HELLO = 1, M_PING, M_PONG, M_READY, M_REGION, M_GO, M_PAD, M_HASH, M_BYE };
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
static uint32_t s_via, s_tries;         /* the server's room being asked for; a number for each time one is asked */
static uint32_t s_my_delay = 3, s_delay, s_id;
static int s_by_server;                       /* the match goes by way of the server */
#define NET_DELAY 5u                    /* steps: two trips to it and back take more than the 3 of a home network */
static struct { NpRoom r; uint64_t seen; uint8_t quick; } s_room[NP_ROOMS];
/* the match */
static uint32_t s_step, s_desync;
static volatile int s_pause, s_left;
static Pad s_mine[RING], s_theirs[RING], s_now[2];
static uint32_t s_got;        /* the other's pads are here for the steps before this one */
static struct { uint32_t step, hash; } s_my_hash[16], s_their_hash[16];
static uint8_t *s_in;
static uint32_t s_in_n, s_in_cap;
static uint32_t s_regions_in;
static const NpRegion *s_want;
static int s_want_n;

static uint64_t now_ms(void) { return plat_time_us() / 1000u; }

/* (s_mx held) */
static void close_all(void) {
    if (s_sock != INVALID_SOCKET) closesocket(s_sock);
    if (s_listen != INVALID_SOCKET) closesocket(s_listen);
    s_sock = s_listen = INVALID_SOCKET;
    s_connecting = s_peer_ready = s_go = s_hello_in = s_active = 0;
    s_in_n = s_regions_in = s_got = 0;
    s_via = s_by_server = 0;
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

/* a whole message to the other player; 0: the connection is gone */
static int send_msg(uint8_t type, const void *p, uint32_t n) {
    uint8_t head[4] = {type, (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16)};
    SOCKET s = s_sock;
    if (s == INVALID_SOCKET) return 0;
    int ok = 1;
    uint64_t t0 = now_ms();
    pthread_mutex_lock(&s_tx);
    for (int part = 0; part < 2 && ok; part++) {
        const char *b = part ? (const char *)p : (const char *)head;
        uint32_t left = part ? n : 4u;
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

static uint32_t my_delay(void) { return s_by_server && s_my_delay < NET_DELAY ? NET_DELAY : s_my_delay; }
static void say_hello(void) {
    Hello h = {MAGIC, NP_VERSION, my_delay(), ""};
    memcpy(h.name, s_name, NP_NAME);
    send_msg(M_HELLO, &h, sizeof h);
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
        s_delay = s_hosting ? my_delay() : h.delay;
        if (s_delay < 1 || s_delay > 8) s_delay = 3;
        s_hello_in = 1;
        s_state = NP_CONNECTED;
        s_quick = 0;
        rt_log("online: connected with %s (%s), delay %u", s_peer, s_hosting ? "host here" : "host there", s_delay);
        break;
    }
    case M_PING: send_msg(M_PONG, p, n); break;
    case M_PONG: {
        uint64_t t;
        if (n == 8) { memcpy(&t, p, 8); s_ping = (int)(now_ms() - t); }
        break;
    }
    case M_READY: s_peer_ready = 1; break;
    case M_REGION: {                     /* (only while our game's thread waits in np_begin: nothing else runs the game) */
        uint32_t at;
        if (n < 4) break;
        memcpy(&at, p, 4);
        n -= 4;
        if (s_hosting || s_go) break;
        for (int i = 0; i < s_want_n; i++)          /* (only what this game asked for: the other may be anybody) */
            if (s_want[i].addr == at && s_want[i].len == n) { memcpy(g_ram + at, p + 4, n); s_regions_in++; break; }
        break;
    }
    case M_GO: s_go = 1; break;
    case M_PAD: {
        PadMsg q;
        if (n != sizeof q) break;
        memcpy(&q, p, sizeof q);
        if (q.step != s_got) { fail(NP_LOST, "The connection lost a step."); return; }
        s_theirs[q.step % RING] = q.pad;
        s_got++;
        break;
    }
    case M_HASH: {
        HashMsg q;
        if (n != sizeof q) break;
        memcpy(&q, p, sizeof q);
        s_their_hash[(q.step / 60u) & 15].step = q.step;
        s_their_hash[(q.step / 60u) & 15].hash = q.hash;
        compare_hashes();
        break;
    }
    case M_BYE: fail(NP_LOST, "%s left.", s_peer[0] ? s_peer : "The other player"); return;
    }
    pthread_cond_broadcast(&s_cv);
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
            fail(s_state == NP_JOINING ? NP_FAILED : NP_LOST, "The connection was lost.");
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

static void open_via(uint32_t id) {
    close_all();
    s_hosting = 0;
    s_state = NP_JOINING;
    s_since = now_ms();
    s_via = id, s_tries++;
    rt_log("online: asking the server for the room %08X", id);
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
            s_room[at].r.net = 0;                /* (also on the server: the straight way is taken) */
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
    int lan = !getenv("IW_NET_NO_LAN");      /* (tests: the server's rooms only) */
    for (;;) {
        pthread_mutex_lock(&s_mx);
        int want_find = s_state == NP_HOSTING && s_visible, want_ask = s_browse || s_quick;
        if (want_find && s_find == INVALID_SOCKET) open_find();
        if (!want_find && s_find != INVALID_SOCKET) { closesocket(s_find); s_find = INVALID_SOCKET; }
        if (!want_ask) close_asks();
        fd_set rd, wr, ex;
        FD_ZERO(&rd); FD_ZERO(&wr); FD_ZERO(&ex);
        SOCKET top = 0, ls = s_listen, sk = s_sock, fd = s_find;
        int conn = s_connecting;
        if (ls != INVALID_SOCKET) { FD_SET(ls, &rd); if (ls > top) top = ls; }
        if (fd != INVALID_SOCKET) { FD_SET(fd, &rd); if (fd > top) top = fd; }
        if (sk != INVALID_SOCKET) { if (conn) { FD_SET(sk, &wr); FD_SET(sk, &ex); } else FD_SET(sk, &rd); if (sk > top) top = sk; }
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
        t = now_ms();                     /* (after the reads above: they note when they heard the other) */
        if (s_state == NP_JOINING && t - s_since > JOIN_MS) fail(NP_FAILED, "The room does not answer.");
        if (s_sock != INVALID_SOCKET && !s_connecting) {
            if (t - s_heard > LOST_MS) fail(NP_LOST, "The connection was lost.");
            else if (t - s_pinged > 1000) { s_pinged = t; send_msg(M_PING, &t, sizeof t); }
        }
        if (lan && (s_browse || s_quick) && t - s_asked > 700) { s_asked = t; ask_rooms(); }
        for (int i = 0; i < NP_ROOMS; i++) if (s_room[i].seen && t - s_room[i].seen > (s_room[i].r.net ? 9000u : 3000u)) s_room[i].seen = 0;
        if (s_quick && (s_state == NP_HOSTING || s_state == NP_JOINING) && s_sock == INVALID_SOCKET && !s_via)
            for (int i = 0; i < NP_ROOMS; i++) {
                /* (two quick matches waiting for each other: the one with the lower number goes to the other's) */
                if (!s_room[i].seen || (s_listen != INVALID_SOCKET && s_room[i].quick && s_room[i].r.id < s_id)) continue;
                NpRoom r = s_room[i].r;
                s_room[i].seen = 0;
                if (r.net) open_via(r.id);
                else open_join(r.addr, r.port);
                break;
            }
        if (s_quick && s_state == NP_JOINING && s_sock == INVALID_SOCKET && !s_via && t - s_since > 2500) open_room(s_quick_port, 1);
        pthread_mutex_unlock(&s_mx);
    }
    return NULL;
}

#define LOCK pthread_mutex_lock(&s_mx)
#define UNLOCK pthread_mutex_unlock(&s_mx)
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
    struct sockaddr_in a = {.sin_family = AF_INET}, me, peer;
    int n = sizeof a, m = sizeof me, q = sizeof peer;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0);
    out[0] = socket(AF_INET, SOCK_STREAM, 0), out[1] = INVALID_SOCKET;
    if (l != INVALID_SOCKET && out[0] != INVALID_SOCKET && !bind(l, (void *)&a, sizeof a) && !getsockname(l, (void *)&a, &n) && !listen(l, 1) &&
        !connect(out[0], (void *)&a, sizeof a)) out[1] = accept(l, (void *)&peer, &q);
    if (l != INVALID_SOCKET) closesocket(l);
    BOOL on = 1;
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
static SOCKET server_dial(void) {
    char host[64], *port;
    LOCK;
    snprintf(host, sizeof host, "%s", s_server);
    UNLOCK;
#ifdef _WIN32
    if (!strncmp(host, "wss://", 6)) return ws_dial(host + 6);
#endif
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

static void server_rooms(void) {
    char l[80];
    int ok = 0;
    SOCKET s = server_dial();
    snprintf(l, sizeof l, "LIST %u\n", NP_VERSION);
    if (s != INVALID_SOCKET && server_say(s, l))
        while (server_line(s, l, sizeof l, SERVER_MS) > 0) {
            NpRoom r = {.net = 1};
            int quick, name = 0;
            if (!strcmp(l, "END")) { ok = 1; break; }
            if (sscanf(l, "R %8x %d %n", &r.id, &quick, &name) < 2 || !name || !r.id) continue;
            snprintf(r.name, sizeof r.name, "%.11s", l + name);
            for (char *c = r.name; *c; c++) if ((uint8_t)*c < 32 || (uint8_t)*c > 126) *c = '?';
            LOCK;
            int at = -1, old = 0;
            for (int i = 0; i < NP_ROOMS; i++) if (s_room[i].seen && s_room[i].r.id == r.id) { at = i; old = 1; }
            for (int i = 0; i < NP_ROOMS && at < 0; i++) if (!s_room[i].seen) at = i;
            if (r.id != s_id && at >= 0 && (!old || s_room[at].r.net)) {
                s_room[at].r = r;
                s_room[at].seen = now_ms();
                s_room[at].quick = (uint8_t)(quick != 0);
            }
            UNLOCK;
        }
    if (s != INVALID_SOCKET) closesocket(s);
    LOCK;
    if ((s_server_ok == 2) != ok) rt_log("online: the rooms' server %s", ok ? "answers" : "does not answer");
    s_server_ok = ok ? 2 : -1;
    UNLOCK;
}

/* asks for the room s_via */
static void server_join(uint32_t id, uint32_t try) {
    char l[80];
    SOCKET s = server_dial();
    snprintf(l, sizeof l, "JOIN %u %08X\n", NP_VERSION, id);
    int there = s != INVALID_SOCKET && server_say(s, l), ok = there && server_line(s, l, sizeof l, 10000) > 0 && !strcmp(l, "GO");
    LOCK;
    if (s_via == id && s_tries == try && s_state == NP_JOINING) {
        s_via = 0;
        if (ok) { s_sock = s; s = INVALID_SOCKET; s_by_server = 1; use_sock(); say_hello(); }
        else if (s_quick) s_since = now_ms();                /* (another room, or one of ours) */
        else fail(NP_FAILED, there ? "The room is not there\nanymore." : "The server could not\nbe reached.");
    }
    UNLOCK;
    if (s != INVALID_SOCKET) closesocket(s);
}

static void *server_thread(void *arg) {
    (void)arg;
    SOCKET reg = INVALID_SOCKET;             /* the connection our own room waits on */
    uint32_t reg_id = 0;
    uint64_t listed = 0, said = 0, dialed = 0;
    char l[80];
    for (;;) {
        LOCK;
        int on = s_server[0] != 0, list = on && (s_browse || (s_quick && s_sock == INVALID_SOCKET && !s_via));
        int host = on && s_state == NP_HOSTING && s_visible && s_listen != INVALID_SOCKET, quick = s_quick;
        uint32_t id = s_id, via = on ? s_via : 0, try = s_tries;
        char name[NP_NAME];
        memcpy(name, s_name, NP_NAME);
        UNLOCK;
        uint64_t t = now_ms();
        if (reg != INVALID_SOCKET && (!host || id != reg_id)) { closesocket(reg); reg = INVALID_SOCKET; dialed = 0; }
        if (via) { server_join(via, try); continue; }
        if (host && reg == INVALID_SOCKET && (!dialed || t - dialed > 5000)) {
            dialed = t;
            reg = server_dial();
            snprintf(l, sizeof l, "HOST %u %08X %d %s\n", NP_VERSION, id, quick != 0, name);
            int ok = reg != INVALID_SOCKET && server_say(reg, l) && server_line(reg, l, sizeof l, SERVER_MS) > 0 && !strcmp(l, "OK");
            if (!ok && reg != INVALID_SOCKET) { closesocket(reg); reg = INVALID_SOCKET; }
            LOCK;
            s_server_ok = ok ? 2 : -1;
            UNLOCK;
            rt_log("online: the rooms' server %s", ok ? "shows this room" : "does not take this room");
            reg_id = id, said = now_ms();
        }
        if (reg != INVALID_SOCKET) {
            int k = server_line(reg, l, sizeof l, 50);
            if (k > 0 && !strcmp(l, "GO")) {
                LOCK;                        /* (nobody came the straight way meanwhile) */
                if (s_state == NP_HOSTING && s_id == reg_id && s_listen != INVALID_SOCKET && s_sock == INVALID_SOCKET && server_say(reg, "READY\n")) {
                    s_sock = reg;
                    reg = INVALID_SOCKET;
                    closesocket(s_listen);
                    s_listen = INVALID_SOCKET;
                    s_by_server = 1;
                    use_sock();
                    say_hello();
                }
                UNLOCK;
            }
            if (k && reg != INVALID_SOCKET) { closesocket(reg); reg = INVALID_SOCKET; }
            else if (reg != INVALID_SOCKET && now_ms() - said > 10000) { said = now_ms(); server_say(reg, "P\n"); }
        } else plat_sleep_us(50000);
        if (list && (!listed || now_ms() - listed > 10000)) { server_rooms(); listed = now_ms(); }
        else if (!list) listed = 0;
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
}

void np_name(const char *name) {
    LOCK;
    memset(s_name, 0, sizeof s_name);
    snprintf(s_name, sizeof s_name, "%s", name && *name ? name : "PLAYER");
    UNLOCK;
}
void np_delay(int steps) { LOCK; s_my_delay = steps < 1 ? 1u : steps > 8 ? 8u : (uint32_t)steps; UNLOCK; }
void np_host(int port, int visible) { LOCK; start(); s_quick = 0; open_room(port, visible); UNLOCK; }
void np_join(const char *addr, int port) { LOCK; start(); s_quick = 0; open_join(addr, port); UNLOCK; }
void np_join_net(uint32_t id) { LOCK; start(); s_quick = 0; open_via(id); UNLOCK; }
void np_server(const char *host_port) {
    LOCK;
    if (strcmp(s_server, host_port)) { snprintf(s_server, sizeof s_server, "%s", host_port); s_server_ok = 0; }
    UNLOCK;
}
int np_server_state(void) { return !s_server[0] ? 0 : s_server_ok ? s_server_ok : 1; }
void np_quick(int port) {
    LOCK;
    start();
    close_all();
    s_quick = 1, s_quick_port = port, s_hosting = 0, s_visible = 1;
    s_state = NP_JOINING;
    s_since = now_ms();
    s_id = 0;
    memset(s_room, 0, sizeof s_room);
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
const char *np_error(void) { return s_error; }
const char *np_peer(void) { return s_peer; }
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

int np_begin(const NpRegion *r, int n) {
    LOCK;
    uint64_t t0 = now_ms();
    s_want = r, s_want_n = n;
    if (s_state == NP_CONNECTED) send_msg(M_READY, NULL, 0);
    while (s_state == NP_CONNECTED && !s_peer_ready && now_ms() - t0 < 2 * LOST_MS) wait_some();
    if (s_state == NP_CONNECTED && !s_peer_ready) fail(NP_LOST, "The other player's game\ndoes not answer.");
    if (s_state == NP_CONNECTED && s_hosting) {
        uint32_t most = 0;
        for (int i = 0; i < n; i++) if (r[i].len > most) most = r[i].len;
        uint8_t *b = malloc(most + 4u);
        for (int i = 0; b && i < n; i++) {
            memcpy(b, &r[i].addr, 4);
            memcpy(b + 4, g_ram + r[i].addr, r[i].len);
            if (!send_msg(M_REGION, b, r[i].len + 4u)) break;
        }
        if (!b || !send_msg(M_GO, NULL, 0)) fail(NP_LOST, "The connection was lost.");
        else s_go = 1;
        free(b);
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
        s_pause = s_left = 0;
        s_state = NP_PLAYING;
        s_active = 1;
        rt_log("online: the match begins (%d regions %s)", s_hosting ? n : (int)s_regions_in, s_hosting ? "sent" : "received");
    }
    UNLOCK;
    return ok;
}

int netplay_active(void) { return s_active; }

/* Steps 0 to delay - 1 have nobody's pads. After that each step takes what was pressed delay steps before it. */
void netplay_step(void) {
    if (!s_active) return;
    PadMsg q = {s_step, {plat_pad_buttons(), {0}}};
    plat_pad_sticks(q.pad.sticks);
    LOCK;
    if (s_active) {
        uint32_t n = s_step++;
        s_mine[n % RING] = q.pad;
        if (!send_msg(M_PAD, &q, sizeof q)) fail(NP_LOST, "The connection was lost.");
        static const Pad none = {0, {0x80, 0x80, 0x80, 0x80}};
        Pad me = none, them = none;
        if (n >= s_delay) {
            uint32_t from = n - s_delay;
            while (s_active && s_got <= from) wait_some();
            if (s_active) me = s_mine[from % RING], them = s_theirs[from % RING];
        }
        s_now[0] = s_hosting ? me : them;
        s_now[1] = s_hosting ? them : me;
    }
    UNLOCK;
}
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
    LOCK;
    HashMsg q = {s_step, hash};
    s_my_hash[(q.step / 60u) & 15].step = q.step;
    s_my_hash[(q.step / 60u) & 15].hash = hash;
    if (s_active) send_msg(M_HASH, &q, sizeof q);
    compare_hashes();
    UNLOCK;
}
