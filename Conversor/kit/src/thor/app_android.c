/* Android app (android/): the game on the top screen (EGL), the touch panel on the bottom one, sound (AAudio). */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <aaudio/AAudio.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "rt.h"
#include "panel.h"
#include "thor.h"

int iw_main(int argc, char **argv);
uint32_t pad_script_buttons(void);

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_cv = PTHREAD_COND_INITIALIZER;

/* ------------------------------------------------------------------ the top screen
   Android takes the window away when the app is left and gives another one back: the game's GL thread lets go of the
   old one (s_drop) and waits. */
static ANativeWindow *s_win;
static int s_drop, s_gl;
static EGLDisplay s_dpy;
static EGLConfig s_cfg;
static EGLContext s_ctx;
static EGLSurface s_surf;
static int surface_open(void) {   /* (s_mx held) */
    while (!s_win) pthread_cond_wait(&s_cv, &s_mx);
    s_drop = 0;
    s_surf = eglCreateWindowSurface(s_dpy, s_cfg, s_win, NULL);
    if (s_surf == EGL_NO_SURFACE || !eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) { rt_log("GPU: EGL error %x", eglGetError()); return -1; }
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
void plat_gl_screen(int *w, int *h) { *w = THOR_TOP_W; *h = THOR_TOP_H; }
void *plat_gl_proc(const char *name) { return (void *)eglGetProcAddress(name); }
void plat_gl_present(int w, int h) {
    (void)w; (void)h;
    pthread_mutex_lock(&s_mx);
    if (s_drop || s_surf == EGL_NO_SURFACE) {
        surface_close();
        surface_open();
    } else {
        pthread_mutex_unlock(&s_mx);
        eglSwapBuffers(s_dpy, s_surf);
        return;
    }
    pthread_mutex_unlock(&s_mx);
}
#define JNI(name) JNIEXPORT void JNICALL Java_io_github_aynthor_1recomps_infiniteworld_MainActivity_##name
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

/* ------------------------------------------------------------------ the bottom screen */
static pthread_mutex_t s_bmx = PTHREAD_MUTEX_INITIALIZER;
static ANativeWindow *s_bwin;
static void *panel_thread(void *arg) {
    static uint32_t px[PANEL_W * PANEL_H];
    char iso[600];
    (void)arg;
    snprintf(iso, sizeof iso, "%s/disc.iso", getenv("IW_DATA"));
    panel_open_disc(iso);
    for (;;) {
        uint64_t t0 = plat_time_us();
        pthread_mutex_lock(&s_bmx);
        if (s_bwin) {
            panel_draw(px);
            ANativeWindow_Buffer b;
            if (!ANativeWindow_lock(s_bwin, &b, NULL)) {
                for (int y = 0; y < PANEL_H && y < b.height; y++)
                    memcpy((uint32_t *)b.bits + y * b.stride, px + y * PANEL_W, 4u * (size_t)(b.width < PANEL_W ? b.width : PANEL_W));
                ANativeWindow_unlockAndPost(s_bwin);
            }
        }
        pthread_mutex_unlock(&s_bmx);
        uint64_t dt = plat_time_us() - t0;
        usleep(dt < 30000 ? (useconds_t)(33000 - dt) : 3000);   /* 30 a second */
    }
    return NULL;
}
JNI(bottom)(JNIEnv *e, jclass k, jobject s) {
    (void)k;
    pthread_mutex_lock(&s_bmx);
    if (s_bwin) ANativeWindow_release(s_bwin);
    s_bwin = s ? ANativeWindow_fromSurface(e, s) : NULL;
    if (s_bwin) ANativeWindow_setBuffersGeometry(s_bwin, PANEL_W, PANEL_H, WINDOW_FORMAT_RGBA_8888);
    pthread_mutex_unlock(&s_bmx);
}
JNI(touch)(JNIEnv *e, jclass k, jfloat x, jfloat y) {
    (void)e; (void)k;
    panel_touch((int)(x * PANEL_W), (int)(y * PANEL_H));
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

/* ------------------------------------------------------------------ controls */
static volatile uint32_t s_buttons, s_sticks = 0x80808080u;   /* right x, right y, left x, left y */
static volatile uint32_t s_tap, s_tap_until;   /* a press shorter than a picture still counts */
uint32_t plat_pad_buttons(void) {
    uint32_t t = (int32_t)(s_tap_until - (uint32_t)(plat_time_us() / 1000)) > 0 ? s_tap : 0;
    return s_buttons | t | panel_buttons() | pad_script_buttons();
}
void plat_pad_sticks(uint8_t out[4]) { uint32_t v = s_sticks; memcpy(out, &v, 4); }
JNI(pad)(JNIEnv *e, jclass k, jint b, jint st) {
    (void)e; (void)k;
    uint32_t fresh = (uint32_t)b & ~s_buttons;
    if (fresh) { s_tap = fresh; s_tap_until = (uint32_t)(plat_time_us() / 1000) + 50; }
    s_buttons = (uint32_t)b; s_sticks = (uint32_t)st;
}

/* ------------------------------------------------------------------ the game's thread */
void thor_fatal_text(void) {
    panel_message("GAME STOPPED", "See log.txt");
    for (;;) pause();
}
static void *game_thread(void *arg) {
    (void)arg;
    thor_thread_setup();
    iw_main(0, NULL);
    thor_fatal_text();
    return NULL;
}
JNI(start)(JNIEnv *e, jclass k, jstring data, jint disc, jstring script) {
    (void)k;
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
    if (script) {   /* (tests) */
        const char *p = (*e)->GetStringUTFChars(e, script, NULL);
        setenv("IW_PAD_SEQ", p, 1);
        (*e)->ReleaseStringUTFChars(e, script, p);
    }
    g_thor_disc = disc;
    panel_message("DRAGON BALL Z", "Starting");
    pthread_attr_t at;
    pthread_t t;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 16u << 20);
    pthread_create(&t, &at, game_thread, NULL);
    pthread_create(&t, NULL, panel_thread, NULL);
}
