/* Nintendo Switch (libnx, homebrew/NRO) app: the game's picture (EGL/GLES2),
   sound (audout), and controls (HidNpad). Built for aarch64-none-elf + libnx. */
#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "rt.h"
#include "netplay.h"
#include "thor.h"
#include "config.h"
#include "ui.h"
#include "ui_gl.h"

int iw_main(int argc, char **argv);

/* Request heap for PS2 RAM (32 MB) + runtime/GL assets.
 * Keep it applet-mode friendly (hbmenu default). 128MB fits applet heap. */
size_t __nx_heap_size = 128 * 1024 * 1024;

/* the console's own keyboard; 1: confirmed, the text in out */
static volatile int s_keyboard;                           /* it is up: no picture is shown meanwhile */
int sw_keyboard(const char *initial, char *out, int max, int secret) {
    SwkbdConfig kb;
    if (R_FAILED(swkbdCreate(&kb, 0))) return 0;
    if (secret) swkbdConfigMakePresetPassword(&kb); else swkbdConfigMakePresetDefault(&kb);
    swkbdConfigSetStringLenMax(&kb, (u32)max);
    swkbdConfigSetInitialText(&kb, initial);
    s_keyboard = 1;
    const Result rc = swkbdShow(&kb, out, (size_t)max + 1);
    s_keyboard = 0;
    swkbdClose(&kb);
    if (R_FAILED(rc)) rt_log("swkbd: failed %x", (unsigned)rc);
    return R_SUCCEEDED(rc);
}

static EGLDisplay s_dpy;
static EGLSurface s_surf;
static EGLContext s_ctx;
static NWindow *s_win;
static PadState s_pad;
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static int s_w = 1280, s_h = 720;
static volatile int s_running = 1;

/* ------------------------------------------------------------------ video */
int plat_gl_init(void) {
    s_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s_dpy == EGL_NO_DISPLAY) return -1;
    eglInitialize(s_dpy, NULL, NULL);
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint ca[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                         EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(s_dpy, ca, &cfg, 1, &n) || !n) return -1;
    s_win = nwindowGetDefault();
    /* 1280x720: matches handheld/applet (LibraryApplet) and avoids a 1080p
     * surface being rendered into a 720p viewport (image smaller than screen). */
    nwindowSetDimensions(s_win, 1280, 720);
    s_surf = eglCreateWindowSurface(s_dpy, cfg, (EGLNativeWindowType)s_win, NULL);
    const EGLint cta[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    s_ctx = eglCreateContext(s_dpy, cfg, EGL_NO_CONTEXT, cta);
    if (s_surf == EGL_NO_SURFACE || s_ctx == EGL_NO_CONTEXT || !eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) {
        rt_log("GPU: EGL error %x", eglGetError());
        return -1;
    }
    eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &s_w);
    eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &s_h);
    if (s_w <= 0) s_w = 1280;
    if (s_h <= 0) s_h = 720;
    eglSwapInterval(s_dpy, 1);
    rt_log("screen: %d x %d", s_w, s_h);
    return 0;
}
void plat_gl_screen(int *w, int *h) { *w = s_w; *h = s_h; }
void *plat_gl_proc(const char *name) { return (void *)eglGetProcAddress(name); }
int plat_screen_hz(void) { return 60; }

/* the menus, the inventory button and the training's marks: made 30 times a second by a thread of their own (on the one
   that shows the game's picture, each held it up for as long as it took to draw) */
static volatile int s_ui_ready;
void plat_log_flush(void);
static uint64_t ms_now(void) { return armTicksToNs(armGetSystemTick()) / 1000000u; }
static void *ui_thread(void *arg) {
    (void)arg;
    plat_thread_pin("ui");
    for (uint64_t wet = 0;;) {
        const uint64_t t = ms_now();
        if (ui_tick()) s_ui_fresh = s_ui_ready = 1;
        else if (!ui_shown()) s_ui_ready = 0;
        if (t - wet >= 500) wet = t, plat_log_flush();
        const uint64_t took = ms_now() - t;
        plat_sleep_us(took < 29 ? (uint32_t)(33 - took) * 1000 : 4000);
    }
    return NULL;
}
void plat_gl_present(int w, int h) {
    while (s_keyboard) plat_sleep_us(10000);
    if (ui_shown() && s_ui_ready) ui_gl_over(w, h);
    eglSwapBuffers(s_dpy, s_surf);
    if (!appletMainLoop()) { s_running = 0; exit(0); }
}

/* ------------------------------------------------------------------ audio */
#define AUD_COUNT 4
static AudioOutBuffer s_aud[AUD_COUNT];
static int16_t *s_audpcm[AUD_COUNT];
static size_t s_audsz;
static int s_audok;

int plat_audio_open(int rate, int grain) {
    (void)rate;
    s_audsz = (size_t)grain * 2 * sizeof(int16_t); /* stereo s16 */
    Result rc = audoutInitialize();
    if (R_FAILED(rc)) return -1;
    rc = audoutStartAudioOut();
    if (R_FAILED(rc)) { audoutExit(); return -1; }
    for (int i = 0; i < AUD_COUNT; i++) {
        s_audpcm[i] = (int16_t *)memalign(0x1000, (s_audsz + 0xfff) & ~0xffful);
        if (!s_audpcm[i]) { audoutExit(); return -1; }
        memset(s_audpcm[i], 0, s_audsz);
        s_aud[i].next = NULL;
        s_aud[i].buffer = s_audpcm[i];
        s_aud[i].buffer_size = (u64)((s_audsz + 0xfff) & ~0xffful);
        s_aud[i].data_size = (u64)s_audsz;
        s_aud[i].data_offset = 0;
        audoutAppendAudioOutBuffer(&s_aud[i]);
    }
    s_audok = 1;
    rt_log("audio: audout grain=%d", grain);
    return 0;
}
void plat_audio_output(const int16_t *f) {
    if (!s_audok) return;
    AudioOutBuffer *rel = NULL;
    u32 relcount = 0;
    for (;;) {
        Result rc = audoutWaitPlayFinish(&rel, &relcount, UINT64_MAX);
        if (R_SUCCEEDED(rc) && rel) break;
        svcSleepThread(1000000);
    }
    memcpy(rel->buffer, f, s_audsz);
    rel->data_size = (u64)s_audsz;
    audoutAppendAudioOutBuffer(rel);
    if (!appletMainLoop()) { s_running = 0; exit(0); }
}

/* ------------------------------------------------------------------ controls */
static uint32_t s_buttons;
static uint32_t s_sticks = 0x80808080u; /* rx,ry,lx,ly */

static uint8_t stick_axis(int v) {
    /* libnx stick is roughly -32768..32767 */
    int n = (v + 32768) * 255 / 65535;
    if (n < 0) n = 0;
    if (n > 255) n = 255;
    if (n > 112 && n < 144) n = 128;
    return (uint8_t)n;
}
static void read_pad(void) {
    if (!appletMainLoop()) { s_running = 0; exit(0); }
    padUpdate(&s_pad);
    u64 k = padGetButtons(&s_pad);
    uint32_t b = 0;
    if (k & HidNpadButton_Up) b |= 0x1000;
    if (k & HidNpadButton_Right) b |= 0x2000;
    if (k & HidNpadButton_Down) b |= 0x4000;
    if (k & HidNpadButton_Left) b |= 0x8000;
    if (k & HidNpadButton_X) b |= 0x0010;      /* triangle */
    if (k & HidNpadButton_A) b |= 0x0020;      /* circle */
    if (k & HidNpadButton_B) b |= 0x0040;      /* cross */
    if (k & HidNpadButton_Y) b |= 0x0080;      /* square */
    if (k & HidNpadButton_L) b |= 0x0004;
    if (k & HidNpadButton_R) b |= 0x0008;
    if (k & HidNpadButton_ZL) b |= 0x0001;
    if (k & HidNpadButton_ZR) b |= 0x0002;
    if (k & HidNpadButton_Plus) b |= 0x0800;
    if (k & HidNpadButton_Minus) b |= 0x0100;
    HidAnalogStickState ls = padGetStickPos(&s_pad, 0);
    HidAnalogStickState rs = padGetStickPos(&s_pad, 1);
    /* left stick also drives dpad (handy for menus/UI navigation) */
    if (ls.y > 16000) b |= 0x1000;
    if (ls.y < -16000) b |= 0x4000;
    if (ls.x < -16000) b |= 0x8000;
    if (ls.x > 16000) b |= 0x2000;
    uint8_t st[4];
    st[0] = stick_axis(rs.x); st[1] = (uint8_t)(255 - stick_axis(rs.y));
    st[2] = stick_axis(ls.x); st[3] = (uint8_t)(255 - stick_axis(ls.y));
    pthread_mutex_lock(&s_mx);
    s_buttons = b;
    memcpy(&s_sticks, st, 4);
    pthread_mutex_unlock(&s_mx);
}

uint32_t plat_pad_buttons(void) {
    read_pad();
    uint8_t st[4];
    pthread_mutex_lock(&s_mx);
    uint32_t b = s_buttons;
    memcpy(st, &s_sticks, 4);
    pthread_mutex_unlock(&s_mx);
    static int r3;   /* right stick pressed: the settings */
    static uint64_t r3_at;
    const int down = (padGetButtons(&s_pad) & HidNpadButton_StickR) != 0;
    const uint64_t now = armTicksToNs(armGetSystemTick()) / 1000000u;
    if (om_invite_pad((padGetButtons(&s_pad) & HidNpadButton_StickL ? 1u : 0) | (down ? 2u : 0))) r3 = down;      /* (a friend's invitation has them) */
    if (down && !r3 && now - r3_at > 500) {   /* (a stick click bounces: it opened and shut at once) */
        r3_at = now;
        if (ui_up()) ui_close(); else ui_open(UI_SETTINGS, UT_VIDEO, 0);
    }
    r3 = down;
    /* Nintendo layout in the menus: A confirms, B goes back. The same mapping is fed with a menu open or shut:
       changing it at the moment one opens made a held button look like a new press (the other one) */
    uint32_t ui = b & ~(0x20u | 0x40u);
    if (b & 0x20) ui |= 0x40;
    if (b & 0x40) ui |= 0x20;
    ui_feed(ui, st);
    if (ui_up()) { ui_pad(b); return 0; }
    return ui_pad(b);
}
void plat_pad_sticks(uint8_t out[4]) {
    if (ui_up()) { memset(out, 0x80, 4); return; }
    pthread_mutex_lock(&s_mx);
    memcpy(out, &s_sticks, 4);
    pthread_mutex_unlock(&s_mx);
}
int plat_pad_kind(void) { return 0; } /* generic/Xbox-style mapping */
int plat_input_kind(void) { return IK_SWITCH; }
const char *plat_key_name(int sc) { (void)sc; return ""; }
int plat_can(int what) { (void)what; return 0; }
int plat_update(int go) { (void)go; return 0; }
void plat_restart(void) {}
void plat_open_url(const char *url) { (void)url; }
void plat_rumble(int small, int large) { (void)small; (void)large; }

void thor_fatal_text(void) {
    rt_log("FATAL: game stopped (see log.txt)");
    plat_log_flush();
    /* Show a visible error instead of black screen. */
    consoleInit(NULL);
    printf("\n\n  DBZ Infinite World Online\n");
    printf("  -------------------------\n\n");
    printf("  O jogo parou (erro fatal).\n\n");
    printf("  Veja o arquivo de log em:\n");
    printf("  sdmc:/switch/dbz-iw-online/log.txt\n\n");
    printf("  Pressione + para sair.\n");
    consoleUpdate(NULL);
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 k = padGetButtonsDown(&pad);
        if (k & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
        svcSleepThread(16000000);
    }
    consoleExit(NULL);
    exit(0);
}

/* ------------------------------------------------------------------ entry */
static void *game_thread(void *arg) {
    (void)arg;
    thor_thread_setup();
    plat_thread_pin("game");
    iw_main(0, NULL);
    thor_fatal_text();
    return NULL;
}

static void diag_write(const char *msg) {
    FILE *f = fopen("sdmc:/switch/dbz-iw-online/boot_diag.txt", "a");
    if (!f) f = fopen("sdmc:/switch/boot_diag.txt", "a");
    if (f) { fputs(msg, f); fputc('\n', f); fclose(f); }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    /* early diag before anything else */
    mkdir("sdmc:/switch", 0755);
    mkdir("sdmc:/switch/dbz-iw-online", 0755);
    diag_write("main: start");

    nifmInitialize(NifmServiceType_User);
    {   /* one call to the net holds one of these for as long as it waits: the room, the account, the friends and a fight
           against someone else are more than the usual three, and the fourth stood still until another came back */
        SocketInitConfig sc = *socketGetDefaultInitConfig();
        sc.num_bsd_sessions = 8, sc.udp_rx_buf_size = 0x10000, sc.udp_tx_buf_size = 0x4800;
        if (R_FAILED(socketInitialize(&sc))) socketInitializeDefault();
    }
    nxlinkStdio();
    diag_write("main: socket+nxlink ok");
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&s_pad);

    /* data dir: sdmc:/switch/dbz-iw-online */
    chdir("sdmc:/switch/dbz-iw-online");
    setenv("IW_DATA", "sdmc:/switch/dbz-iw-online", 0);
    /* Performance defaults for Switch (Tegra X1). Do not override user/env choices. */
    setenv("IW_PICSKIP_MAX", "4", 0);
    /* Load player settings (colour grade, volume, etc.) so defaults apply on Switch. */
    config_load();
    diag_write("main: env set, creating game thread");

    pthread_t t;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 8u << 20);
    int rc = pthread_create(&t, &at, game_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc == 0) {
        pthread_detach(t);
        diag_write("main: game thread created");
        pthread_attr_init(&at), pthread_attr_setstacksize(&at, 2u << 20);
        if (!pthread_create(&t, &at, ui_thread, NULL)) pthread_detach(t);
        pthread_attr_destroy(&at);
    } else {
        char buf[64]; snprintf(buf, sizeof buf, "main: pthread_create failed rc=%d", rc);
        diag_write(buf);
    }

    /* main thread keeps applet alive */
    while (appletMainLoop() && s_running) {
        svcSleepThread(16000000);
    }

    if (s_audok) { audoutStopAudioOut(); audoutExit(); }
    socketExit();
    return 0;
}

