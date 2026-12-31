/* Android app (thor/android/): the game's picture (EGL), sound (AAudio), and what goes between it and the app's Java
   (MainActivity, Net). Built by thor/android/android_kit.py. */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <aaudio/AAudio.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "rt.h"
#include "netplay.h"
#include "netses.h"
#include "android/android.h"
#include "thor.h"
#include "config.h"
#include "panel.h"
#include "ui_gl.h"

int iw_main(int argc, char **argv);
uint32_t pad_script_buttons(void);

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_cv = PTHREAD_COND_INITIALIZER;

/* ------------------------------------------------------------------ the picture
   Android takes the window away when the app is left and gives another one back: the game's GL thread lets go of the
   old one (s_drop) and waits. */
static ANativeWindow *s_win;
static int s_drop, s_gl;
static EGLDisplay s_dpy;
static EGLConfig s_cfg;
static EGLContext s_ctx;
static volatile int s_ui_ready;
static EGLSurface s_surf;
static int s_w = THOR_TOP_W, s_h = THOR_TOP_H;   /* the window's, asked for by MainActivity: at most the screen's own */
static int surface_open(void) {   /* (s_mx held) */
    while (!s_win) pthread_cond_wait(&s_cv, &s_mx);
    s_drop = 0;
    s_surf = eglCreateWindowSurface(s_dpy, s_cfg, s_win, NULL);
    if (s_surf == EGL_NO_SURFACE || !eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) { rt_log("GPU: EGL error %x", eglGetError()); return -1; }
    if (!s_gl) {                    /* (once: the targets are made for it) */
        eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &s_w);
        eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &s_h);
        rt_log("screen: %d x %d", s_w, s_h);
    }
    eglSwapInterval(s_dpy, 1);
    return 0;
}
static void surface_close(void) {
    eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (s_surf != EGL_NO_SURFACE) eglDestroySurface(s_dpy, s_surf);
    s_surf = EGL_NO_SURFACE;
    s_drop = 0;
    pthread_cond_broadcast(&s_cv);
}
int plat_gl_init(void) {
    s_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(s_dpy, NULL, NULL)) return -1;
    const EGLint ca[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8,
                         EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    const EGLint cta[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLint n = 0;
    if (!eglChooseConfig(s_dpy, ca, &s_cfg, 1, &n) || !n) return -1;
    s_ctx = eglCreateContext(s_dpy, s_cfg, EGL_NO_CONTEXT, cta);
    if (s_ctx == EGL_NO_CONTEXT) return -1;
    pthread_mutex_lock(&s_mx);
    int r = surface_open();
    s_gl = 1;
    pthread_mutex_unlock(&s_mx);
    if (!r) rt_log("GPU: %s, %s", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    return r;
}
void plat_gl_screen(int *w, int *h) { *w = s_w; *h = s_h; }
void *plat_gl_proc(const char *name) { return (void *)eglGetProcAddress(name); }
int plat_screen_hz(void) { return 60; }   /* (smooth motion: not on Android yet) */
void plat_gl_present(int w, int h) {
    (void)w; (void)h;
    pthread_mutex_lock(&s_mx);
    if (s_drop || s_surf == EGL_NO_SURFACE) {
        surface_close();
        surface_open();
    } else {
        pthread_mutex_unlock(&s_mx);
        if (ui_shown() && s_ui_ready) ui_gl_over(s_w, s_h);
        eglSwapBuffers(s_dpy, s_surf);
        return;
    }
    pthread_mutex_unlock(&s_mx);
}
#define JNI(name) JNIEXPORT void JNICALL Java_io_github_metalzinhooo_infiniteworld_MainActivity_##name
JNI(top)(JNIEnv *e, jclass k, jobject s) {
    (void)k;
    ANativeWindow *w = s ? ANativeWindow_fromSurface(e, s) : NULL;
    pthread_mutex_lock(&s_mx);
    ANativeWindow *old = s_win;
    if (w != old && old && s_gl) {
        s_drop = 1;
        s_win = w;
        pthread_cond_broadcast(&s_cv);
        struct timespec t;
        clock_gettime(CLOCK_REALTIME, &t);
        t.tv_sec += 1;
        while (!w && s_drop && !pthread_cond_timedwait(&s_cv, &s_mx, &t)) {}
    }
    s_win = w;
    pthread_cond_broadcast(&s_cv);
    pthread_mutex_unlock(&s_mx);
    if (old) ANativeWindow_release(old);
}

/* ------------------------------------------------------------------ Java's help (Net.java), from any of our threads */
static JavaVM *s_vm;
static jclass s_java;
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *r) { (void)r; s_vm = vm; return JNI_VERSION_1_6; }
static JNIEnv *java_in(int *mine) {
    JNIEnv *e = NULL;
    *mine = 0;
    if (!s_vm || !s_java || (*s_vm)->GetEnv(s_vm, (void **)&e, JNI_VERSION_1_6) == JNI_OK) return s_java ? e : NULL;
    *mine = (*s_vm)->AttachCurrentThread(s_vm, (void *)&e, NULL) == JNI_OK;
    return *mine ? e : NULL;
}
static void java_out(JNIEnv *e, int mine) {
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionDescribe(e); (*e)->ExceptionClear(e); }
    if (mine) (*s_vm)->DetachCurrentThread(s_vm);
}
int android_wss(const char *host) {
    int mine, fd = -1;
    JNIEnv *e = java_in(&mine);
    if (!e) return -1;
    jmethodID f = (*e)->GetStaticMethodID(e, s_java, "wss", "(Ljava/lang/String;)I");
    jstring h = f ? (*e)->NewStringUTF(e, host) : NULL;
    if (h) fd = (*e)->CallStaticIntMethod(e, s_java, f, h);
    if (h) (*e)->DeleteLocalRef(e, h);
    java_out(e, mine);
    return fd;
}
static int words(const char *name, const char *in, char *out, size_t max) {
    int mine, ok = 0;
    JNIEnv *e = java_in(&mine);
    if (!e) return 0;
    jmethodID f = (*e)->GetStaticMethodID(e, s_java, name, "(Ljava/lang/String;)Ljava/lang/String;");
    jstring a = f ? (*e)->NewStringUTF(e, in) : NULL, r = a ? (*e)->CallStaticObjectMethod(e, s_java, f, a) : NULL;
    if (r && !(*e)->ExceptionCheck(e)) {
        const char *t = (*e)->GetStringUTFChars(e, r, NULL);
        ok = t && strlen(t) < max;
        if (ok) strcpy(out, t);
        if (t) (*e)->ReleaseStringUTFChars(e, r, t);
    }
    if (r) (*e)->DeleteLocalRef(e, r);
    if (a) (*e)->DeleteLocalRef(e, a);
    java_out(e, mine);
    return ok;
}
int android_seal(const char *text, char *out, size_t max) { return words("seal", text, out, max); }
int android_unseal(const char *hex, char *out, size_t max) { return words("unseal", hex, out, max); }

/* ------------------------------------------------------------------ writing, and the line of an online match */
JNIEXPORT jboolean JNICALL Java_io_github_metalzinhooo_infiniteworld_MainActivity_typing(JNIEnv *e, jclass k) { (void)e; (void)k; return g_ses_typing || ui_typing(); }
JNIEXPORT jstring JNICALL Java_io_github_metalzinhooo_infiniteworld_MainActivity_about(JNIEnv *e, jclass k) {
    char t[160];
    (void)k;
    snprintf(t, sizeof t, "%u %s", np_version(), NP_SERVER);
    return (*e)->NewStringUTF(e, t);
}
JNIEXPORT jstring JNICALL Java_io_github_metalzinhooo_infiniteworld_MainActivity_hud(JNIEnv *e, jclass k) {
    char t[160];
    (void)k;
    return (*e)->NewStringUTF(e, ses_hud(t, sizeof t) ? t : "");
}
JNI(type)(JNIEnv *e, jclass k, jstring s) {
    (void)k;
    const char *t = g_ses_typing || ui_up() ? (*e)->GetStringUTFChars(e, s, NULL) : NULL;
    if (!t) return;
    if (!ui_up()) ses_type(t);
    else if (*t == '\b') ui_key(UK_ERASE);
    else if (*t == '\n') ui_key(UK_OK);
    else if (*t == 27) ui_key(UK_BACK);
    else if (ui_typing()) ui_text(t);
    (*e)->ReleaseStringUTFChars(e, s, t);
}

/* ------------------------------------------------------------------ sound */
static AAudioStream *s_audio;
static int s_grain, s_rate;
static volatile int s_quiet;
static int audio_start(void) {
    AAudioStreamBuilder *b;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return -1;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, s_rate);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setBufferCapacityInFrames(b, s_rate / 10);
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s_audio);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) { s_audio = NULL; rt_log("audio: %s", AAudio_convertResultToText(r)); return -1; }
    AAudioStream_setBufferSizeInFrames(s_audio, s_rate / 20);
    AAudioStream_requestStart(s_audio);
    return 0;
}
int plat_audio_open(int rate, int grain) {
    s_rate = rate;
    s_grain = grain;
    return audio_start();
}
void plat_audio_output(const int16_t *f) {
    static int16_t zero[2 * 8192];
    if (s_quiet && s_grain <= 8192) f = zero;
    aaudio_result_t r = s_audio ? AAudioStream_write(s_audio, f, s_grain, 200000000) : AAUDIO_ERROR_DISCONNECTED;
    if (r >= 0) return;
    if (s_audio) AAudioStream_close(s_audio);   /* (headphones in or out) */
    s_audio = NULL;
    plat_sleep_us((uint32_t)(1000000ll * s_grain / s_rate));
    audio_start();
}
JNI(pause)(JNIEnv *e, jclass k, jboolean on) { (void)e; (void)k; s_quiet = on; }

/* ------------------------------------------------------------------ controls: the buttons on the glass, a controller's
   (by the player's own map of it, config.h), and the finger where a menu or a screen of the port takes it */
static volatile uint32_t s_glass, s_keys, s_sticks = 0x80808080u;   /* right x, right y, left x, left y */
static volatile uint32_t s_tap, s_tap_until;   /* a press shorter than a picture still counts */
static volatile int s_had;                     /* there is a controller */
static volatile int s_pad_used;                /* the controller, not the glass, was touched last */
static uint32_t mapped(uint32_t k, uint8_t st[4]) {   /* a controller's buttons, as k_in_bit has them, to the game's */
    static const uint8_t pb[IN_SELECT + 1] = {PB_UP, PB_RIGHT, PB_DOWN, PB_LEFT, PB_Y, PB_B, PB_A, PB_X, PB_LB, PB_RB, PB_LT, PB_RT, PB_START, PB_BACK};
    uint32_t b = 0;
    for (int i = 0; i <= IN_SELECT; i++) {
        int in = k & k_in_bit[i] ? g_pad_map[PK_XBOX][pb[i]] - 1 : -1;
        if (in < 0) continue;
        b |= k_in_bit[in];
        if (in >= IN_SUP) st[in == IN_SUP || in == IN_SDOWN ? 3 : 2] = in == IN_SUP || in == IN_SLEFT ? 0 : 255;
    }
    return b;
}
static uint32_t pad_now(uint8_t st[4]) {
    uint32_t v = s_sticks, t = (int32_t)(s_tap_until - (uint32_t)(plat_time_us() / 1000)) > 0 ? s_tap : 0;
    const int dead = g_cfg[CF_DEAD] * 128 / 20;
    memcpy(st, &v, 4);
    for (int i = 0; i < 4; i += 2) {
        int x = st[i] - 128, y = st[i + 1] - 128;
        if (x * x + y * y < dead * dead) st[i] = st[i + 1] = 0x80;
    }
    return s_glass | t | mapped(s_keys, st) | pad_script_buttons();
}
uint32_t plat_pad_buttons(void) { uint8_t st[4]; om_invite_pad(s_keys >> 9 & 3u); return ui_pad(pad_now(st) | pointer_pad()); }
void plat_pad_sticks(uint8_t out[4]) { if (ui_up()) memset(out, 0x80, 4); else pad_now(out); }
JNI(pad)(JNIEnv *e, jclass k, jint glass, jint keys, jint st) {
    (void)e; (void)k;
    uint32_t fresh = (uint32_t)glass & ~s_glass;
    if (fresh) { s_tap = fresh; s_tap_until = (uint32_t)(plat_time_us() / 1000) + 50; }
    if (ui_wants_key() == 2 && keys & ~(jint)s_keys) {
        static const uint8_t pb[IN_SELECT + 1] = {PB_UP, PB_RIGHT, PB_DOWN, PB_LEFT, PB_Y, PB_B, PB_A, PB_X, PB_LB, PB_RB, PB_LT, PB_RT, PB_START, PB_BACK};
        for (int i = 0; i <= IN_SELECT; i++) if ((uint32_t)keys & ~s_keys & k_in_bit[i]) { ui_got_key(-1, pb[i]); break; }
    }
    if (keys) s_pad_used = 1;
    else if (glass) s_pad_used = 0;
    if (keys || st != (jint)0x80808080) s_had = 1;
    s_glass = (uint32_t)glass, s_keys = (uint32_t)keys, s_sticks = (uint32_t)st;
}
/* the finger over the picture, 0 to 1 */
JNI(touch)(JNIEnv *e, jclass k, jfloat x, jfloat y, jint how) {   /* how: 1 down or moved, 0 up */
    (void)e; (void)k;
    static int was, card;
    if (card || om_invite_point(x, y, 0)) { om_invite_point(x, y, card && !how); card = how; return; }      /* (a friend's invitation) */
    if (ui_up()) { ui_mouse(x * UI_W, y * UI_H, how); was = 0; return; }
    if (ui_corner_mouse(x, y, was && !how)) { was = how; return; }
    extern volatile int g_ux_menu43;          /* runtime/ux.c */
    if (g_ux_menu43 || !iw_wide()) x = (x - .5f) * 4 / 3 + .5f;
    const int own = ui_game_exact(), hit = was && !how;
    ui_game_point(x, y, hit && own);
    if (!own && (panel_fight() != 1 || pointer_window())) pointer_at(x, y, how, hit);
    was = how;
}
/* what the app is to show: 1 a screen of the port's is up, 2 a fight is being fought */
JNIEXPORT jint JNICALL Java_io_github_metalzinhooo_infiniteworld_MainActivity_screen(JNIEnv *e, jclass k) {
    (void)e; (void)k;
    return (ui_up() ? 1 : 0) | (panel_fight() == 1 ? 2 : 0);
}
static void *ui_thread(void *arg) {           /* (as the PC's window does, 30 times a second) */
    (void)arg;
    for (;;) {
        uint8_t st[4];
        uint32_t b = pad_now(st);
        ui_feed(b, st);
        if (ui_tick()) s_ui_fresh = s_ui_ready = 1;
        else if (!ui_shown()) s_ui_ready = 0;
        plat_sleep_us(33000);
    }
    return NULL;
}
int plat_pad_kind(void) { return s_had ? PK_XBOX : -1; }
int plat_input_kind(void) { return s_pad_used ? IK_XBOX : IK_SONY; }   /* (the glass has the PS2's signs) */
const char *plat_key_name(int sc) { (void)sc; return ""; }
int plat_can(int what) { return what == 4; }
void plat_restart(void) {}
void plat_open_url(const char *url) {
    int mine;
    JNIEnv *e = java_in(&mine);
    if (!e) return;
    jmethodID f = (*e)->GetStaticMethodID(e, s_java, "open", "(Ljava/lang/String;)V");
    jstring u = f ? (*e)->NewStringUTF(e, url) : NULL;
    if (u) (*e)->CallStaticVoidMethod(e, s_java, f, u), (*e)->DeleteLocalRef(e, u);
    java_out(e, mine);
}
void plat_rumble(int small, int large) { (void)small; (void)large; }

/* ------------------------------------------------------------------ the game's thread */
void thor_fatal_text(void) {
    int mine;
    JNIEnv *e = java_in(&mine);
    jmethodID f = e ? (*e)->GetStaticMethodID(e, s_java, "trouble", "(Ljava/lang/String;)V") : NULL;
    if (f) (*e)->CallStaticVoidMethod(e, s_java, f, (*e)->NewStringUTF(e, "Os detalhes est\xc3\xa3o em log.txt."));
    if (e) java_out(e, mine);
    for (;;) pause();
}
static void *game_thread(void *arg) {
    (void)arg;
    thor_thread_setup();
    iw_main(0, NULL);
    thor_fatal_text();
    return NULL;
}
JNI(start)(JNIEnv *e, jclass k, jstring data, jint disc) {
    s_java = (*e)->NewGlobalRef(e, k);
    signal(SIGPIPE, SIG_IGN);           /* (a connection the other end closed is told by send) */
    const char *d = (*e)->GetStringUTFChars(e, data, NULL);
    setenv("IW_DATA", d, 1);
    {   /* <data>/env.txt: KEY=VALUE lines, as the PC's environment (tests, logs) */
        char p[600], line[256];
        snprintf(p, sizeof p, "%s/env.txt", d);
        FILE *f = fopen(p, "r");
        while (f && fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *eq = strchr(line, '=');
            if (eq && line[0] != '#') { *eq = 0; setenv(line, eq + 1, 1); }
        }
        if (f) fclose(f);
    }
    (*e)->ReleaseStringUTFChars(e, data, d);
    config_load();
    g_thor_disc = disc;
    pthread_attr_t at;
    pthread_t t;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 16u << 20);
    pthread_create(&t, &at, game_thread, NULL);
    pthread_create(&t, NULL, ui_thread, NULL);
}
