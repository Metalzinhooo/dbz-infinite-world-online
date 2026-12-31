/* macOS and Windows app: one window with the game (--thor: a second one, the AYN Thor's bottom screen, to test it), sound and controls (SDL3), the game drawn through ANGLE
   (OpenGL ES, as on Android). SDL's windows and events stay on the main thread; the game runs on its own threads. */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef R_OK
#define R_OK 4
#endif
#include "rt.h"
#include "target.h"
#include "game.h"
#include "netses.h"
#include "../runtime/online_text.h"
#include "panel.h"
#include "thor.h"
#ifdef _WIN32
#include <mmsystem.h>
#endif
#include "config.h"
#include "lang.h"
#include "trainhud.h"
#include "ui.h"
#include "ui_gl.h"
#include "cursor.h"


void thor_view_fit(void *view, void *layer, int w, int h);   /* macos.m, win/win.c */
#ifdef _WIN32
void *thor_view_make(void *window);
void thor_win_start(void);
int thor_win_chdir(const wchar_t *dir);
#define ANGLE_BACKEND EGL_PLATFORM_ANGLE_TYPE_D3D11_ANGLE
#define VIEW_FLAG 0
#else
#define ANGLE_BACKEND EGL_PLATFORM_ANGLE_TYPE_METAL_ANGLE
#define VIEW_FLAG SDL_WINDOW_METAL
#endif
int iw_main(int argc, char **argv);
int GsGpu_Init(void);

static SDL_Window *s_top, *s_bot;
static void *s_layer;
static int s_gui;

/* ------------------------------------------------------------------ the top screen */
static EGLDisplay s_dpy;
static EGLSurface s_surf;
static EGLContext s_ctx, s_menu_ctx;   /* the game's; the menu's, so that neither upsets the other */
int plat_gl_init(void) {
    const EGLint da[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE, ANGLE_BACKEND, EGL_NONE};
    PFNEGLGETPLATFORMDISPLAYEXTPROC gpd = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    s_dpy = gpd ? gpd(EGL_PLATFORM_ANGLE_ANGLE, (void *)EGL_DEFAULT_DISPLAY, da) : EGL_NO_DISPLAY;
    if (!eglInitialize(s_dpy, NULL, NULL)) return -1;
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint ca[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8,
                         EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(s_dpy, ca, &cfg, 1, &n) || !n) return -1;
    #ifdef _WIN32   /* drawn at 1920 x 1080, whatever the window's size (macOS: thor_view_fit) */
    const EGLint sa[] = {EGL_FIXED_SIZE_ANGLE, EGL_TRUE, EGL_WIDTH, THOR_TOP_W, EGL_HEIGHT, THOR_TOP_H, EGL_NONE};
#else
    const EGLint *sa = NULL;
#endif
    s_surf = eglCreateWindowSurface(s_dpy, cfg, (EGLNativeWindowType)s_layer, sa);
    const EGLint cta[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext ctx = s_ctx = eglCreateContext(s_dpy, cfg, EGL_NO_CONTEXT, cta);
    s_menu_ctx = eglCreateContext(s_dpy, cfg, EGL_NO_CONTEXT, cta);
    if (s_surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT || !eglMakeCurrent(s_dpy, s_surf, s_surf, ctx)) {
        rt_log("GPU: EGL error %x", eglGetError());
        return -1;
    }
    eglSwapInterval(s_dpy, 1);
    EGLint w = 0, h = 0;
    eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &w);
    eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &h);
    rt_log("top screen: %d x %d", w, h);
    return 0;
}
void plat_gl_screen(int *w, int *h) { *w = THOR_TOP_W; *h = THOR_TOP_H; }
void *plat_gl_proc(const char *name) { return (void *)eglGetProcAddress(name); }
static const char *s_shot;   /* --shots DIR: a picture of both screens every few seconds */
static volatile int s_shot_top, s_shot_n;
static volatile uint32_t s_presents;
static pthread_mutex_t s_menu_mx = PTHREAD_MUTEX_INITIALIZER;
static uint32_t s_menu_px[MENU_W * MENU_H];   /* drawn by the main thread */
static volatile int s_menu_ready;
static GLuint shader(GLuint p, GLenum kind, const char *src) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glAttachShader(p, s);
    return s;
}
static void menu_present(int w, int h) {   /* draws the panel on top of the game's frame */
    static GLuint prog, tex;
    if (!eglMakeCurrent(s_dpy, s_surf, s_surf, s_menu_ctx)) return;
    if (!prog) {
        prog = glCreateProgram();
        shader(prog, GL_VERTEX_SHADER, "attribute vec2 p; varying vec2 t; uniform vec2 k; void main() { t = vec2(p.x, 1.0 - p.y); gl_Position = vec4((p * 2.0 - 1.0) * k, 0.0, 1.0); }");
        shader(prog, GL_FRAGMENT_SHADER,   /* round corners */
               "precision highp float; varying vec2 t; uniform sampler2D s; uniform vec2 n; void main() { vec2 q = abs(t - 0.5) * n - n * 0.5 + 36.0;"
               " float d = length(max(q, 0.0)) - 36.0; gl_FragColor = vec4(texture2D(s, t).rgb, clamp(0.5 - d, 0.0, 1.0) * 0.96); }");
        glBindAttribLocation(prog, 0, "p");
        glLinkProgram(prog);
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    static const float quad[] = {0, 0, 1, 0, 0, 1, 1, 1};
    glUseProgram(prog);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUniform2f(glGetUniformLocation(prog, "k"), 1, 1);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);   /* dim the game behind it */
    pthread_mutex_lock(&s_menu_mx);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, MENU_W, MENU_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_menu_px);
    pthread_mutex_unlock(&s_menu_mx);
    glUniform2f(glGetUniformLocation(prog, "n"), MENU_W, MENU_H);
    glUniform2f(glGetUniformLocation(prog, "k"), (float)MENU_W * 1.3f / (float)w, (float)MENU_H * 1.3f / (float)h);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
/* a line of white text at the bottom of the picture: what an online match has to say (runtime/netses.c) */
enum { HUD_W = 640, HUD_H = 24 };
static uint32_t s_hud_px[HUD_W * HUD_H];
static volatile int s_hud_w, s_hud_new;
static void hud_draw(void) {                /* (the main thread) */
    static char was[96];
    char t[96] = "";
    int any = ses_hud(t, sizeof t);
    if (g_cfg[CF_FPS]) {
        static uint32_t at, shown, fps;
        uint32_t now = (uint32_t)SDL_GetTicks();
        if (now - at >= 1000) fps = (uint32_t)((uint64_t)(s_presents - shown) * 1000 / (now - at)), at = now, shown = s_presents;
        if (strlen(t) < 84) snprintf(t + strlen(t), sizeof t - strlen(t), "%s%u FPS", any ? "   " : "", fps);
        any = 1;
    }
    if (!any) { s_hud_w = 0; was[0] = 0; return; }
    if (!strcmp(t, was)) return;
    strcpy(was, t);
    static uint8_t px[HUD_W * HUD_H], pal[1024];
    online_text_palette(pal, OT_TINY);
    int w = online_text_draw(t, OT_TINY, px, HUD_W, HUD_H);
    pthread_mutex_lock(&s_menu_mx);
    for (int i = 0; i < HUD_W * HUD_H; i++) {
        uint8_t c[4];
        memcpy(c, pal + 4 * px[i], 4);
        c[3] = (uint8_t)(c[3] >= 128 ? 255 : c[3] * 2);
        memcpy(&s_hud_px[i], c, 4);
    }
    s_hud_w = w < HUD_W ? w : HUD_W, s_hud_new = 1;
    pthread_mutex_unlock(&s_menu_mx);
}
static void hud_present(int w, int h) {
    static GLuint prog, tex;
    if (!eglMakeCurrent(s_dpy, s_surf, s_surf, s_menu_ctx)) return;
    if (!prog) {
        prog = glCreateProgram();
        shader(prog, GL_VERTEX_SHADER, "attribute vec2 p; varying vec2 t; uniform vec4 k; uniform float u; void main() { t = vec2(p.x * u, 1.0 - p.y); gl_Position = vec4(k.xy + p * k.zw, 0.0, 1.0); }");
        shader(prog, GL_FRAGMENT_SHADER, "precision mediump float; varying vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }");
        glBindAttribLocation(prog, 0, "p");
        glLinkProgram(prog);
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    static const float quad[] = {0, 0, 1, 0, 0, 1, 1, 1};
    glUseProgram(prog);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, tex);
    pthread_mutex_lock(&s_menu_mx);
    if (s_hud_new) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, HUD_W, HUD_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_hud_px); s_hud_new = 0; }
    float px = (float)s_hud_w, kx = 2.0f * px * 2.2f / (float)THOR_TOP_W, ky = 2.0f * HUD_H * 2.2f / (float)THOR_TOP_H;
    pthread_mutex_unlock(&s_menu_mx);
    glUniform4f(glGetUniformLocation(prog, "k"), -kx / 2, -0.985f, kx, ky);
    glUniform1f(glGetUniformLocation(prog, "u"), px / HUD_W);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static volatile int s_ui_ready;
#ifdef IW_ONLINE_MENU
/* IW_MENU_PHOTO=file.bmp: the main menu once, after two seconds of it. The launcher asks for it, for its first page: the
   picture comes from the player's own disc and stays on the player's own computer. */
static void menu_photo(int w, int h) {
    extern volatile uint32_t g_menu_draws;
    static const char *to;
    static int asked;
    if (!asked) asked = 1, to = getenv("IW_MENU_PHOTO");
    if (!to || !*to || g_menu_draws < 120 || w < 640 || abs(w * 9 - h * 16) > 32) return;
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ABGR8888), *t = NULL;
    if (s) {
        char tmp[1024];
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
        SDL_FlipSurface(s, SDL_FLIP_VERTICAL);
        SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
        if ((t = SDL_CreateSurface(1280, 720, SDL_PIXELFORMAT_BGR24))) {
            SDL_BlitSurfaceScaled(s, NULL, t, NULL, SDL_SCALEMODE_LINEAR);
            snprintf(tmp, sizeof tmp, "%s.tmp", to);
            if (SDL_SaveBMP(t, tmp)) SDL_RenamePath(tmp, to);
            SDL_DestroySurface(t);
        }
        SDL_DestroySurface(s);
    }
    to = NULL;
}
#endif
int plat_screen_hz(void) {   /* (the render thread: kept, asked again now and then) */
    static int hz;
    static uint32_t at;
    if (!hz || (uint32_t)SDL_GetTicks() - at > 5000) {
        const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        hz = m && m->refresh_rate > 1 ? (int)(m->refresh_rate + 0.5f) : 60;
        at = (uint32_t)SDL_GetTicks();
    }
    return hz;
}
void plat_gl_present(int w, int h) {
    static int vsync = 1;
    /* (smooth motion times the pictures itself: a swap held for the screen's blank would hold the game too; the desktop's
       compositor shows them whole either way) */
    const int want = g_cfg[CF_SMOOTH] ? 0 : g_cfg[CF_VSYNC];
    if (vsync != want) vsync = want, eglSwapInterval(s_dpy, vsync);
    s_presents++;
#ifdef IW_ONLINE_MENU
    if (!s_menu_ready && !ui_up()) menu_photo(w, h);
#endif
    int menu = s_menu_ready, hud = s_hud_w > 0;
    if (hud) hud_present(w, h);
    if (menu) menu_present(w, h);
    menu |= hud;
    if (ui_shown() && s_ui_ready && eglMakeCurrent(s_dpy, s_surf, s_surf, s_menu_ctx)) ui_gl_draw(w, h), menu = 1;
    if (s_shot_top) {
        SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ABGR8888);
        if (s) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
            SDL_FlipSurface(s, SDL_FLIP_VERTICAL);
            char p[600];
            snprintf(p, sizeof p, "%s/top-%03d.bmp", s_shot, s_shot_n);
            SDL_SaveBMP(s, p);
            SDL_DestroySurface(s);
        }
        s_shot_top = 0;
    }
    eglSwapBuffers(s_dpy, s_surf);
    if (menu) eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx);
}

/* ------------------------------------------------------------------ sound */
static SDL_AudioStream *s_audio;
static int s_grain;
static volatile int s_peak, s_under, s_clip;   /* (--shots) the loudest sample; times the sound ran out */
int plat_audio_open(int rate, int grain) {
    SDL_AudioSpec sp = {SDL_AUDIO_S16LE, 2, rate};
    s_grain = grain;
    s_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sp, NULL, NULL);
    if (!s_audio) { rt_log("audio: %s", SDL_GetError()); return -1; }
    SDL_ResumeAudioStreamDevice(s_audio);
    return 0;
}
void plat_audio_output(const int16_t *f) {
    static int started;
    if (SDL_GetAudioStreamQueued(s_audio) == 0 && started) s_under++;
    started = 1;
    for (int i = 0; i < s_grain * 2; i++) {
        int a = abs(f[i]);
        if (a > s_peak) s_peak = a;
        if (a >= 32767) s_clip++;
    }
    /* the queue paces the game's mixer: about 40 ms ahead */
    for (int i = 0; i < 200 && SDL_GetAudioStreamQueued(s_audio) > 48 * 40 * 4; i++) plat_sleep_us(1000);
    SDL_PutAudioStreamData(s_audio, f, s_grain * 4);
}

/* ------------------------------------------------------------------ controls */
static SDL_Gamepad *s_pad;
static SDL_Joystick *s_joy;   /* a controller SDL has no gamepad mapping for: any pad still plays */
static SDL_JoystickID s_pad_id, s_joy_id;   /* the joystick instance behind each handle (one per device) */

/* Any pad Windows itself can see, through XInput: the 8BitDo receivers and other Xbox-mode pads that SDL's HIDAPI
   does not turn into a gamepad. Loaded at run time so the link line stays as it is. */
#ifdef _WIN32
static void padlog(const char *fmt, ...) {   /* (its own file: log.txt is cut at every boot) */
    const char *d = getenv("IW_DATA");
    char p[600];
    snprintf(p, sizeof p, "%s/pad.log", d && *d ? d : ".");
    FILE *f = fopen(p, "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(f, "[%llu] ", (unsigned long long)GetTickCount64());
    vfprintf(f, fmt, ap);
    fputc('\n', f);
    va_end(ap);
    fclose(f);
}
typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT LX, LY, RX, RY; } XiPad;
typedef struct { DWORD packet; XiPad pad; } XiState;
typedef DWORD (WINAPI *XiGet)(DWORD, XiState *);
static XiGet s_xi_get;
static DWORD s_xi_pad = 0xFFFFFFFFu;
static void xi_open(void) {
    if (s_xi_get) return;
    HMODULE h = LoadLibraryA("xinput1_4.dll");
    if (!h) h = LoadLibraryA("xinput1_3.dll");
    if (!h) h = LoadLibraryA("xinput9_1_0.dll");
    if (h) s_xi_get = (XiGet)(void *)GetProcAddress(h, "XInputGetState");
    padlog("pad: xinput %s", s_xi_get ? "ready" : "not available");
}
#endif
static volatile uint32_t s_buttons, s_script, s_mouse_b, s_mouse_until;   /* s_mouse_b: what a click or the wheel stands for in the game's menus */
static volatile uint32_t s_sticks = 0x80808080u;   /* right x, right y, left x, left y */
uint32_t pad_script_buttons(void);
uint32_t plat_pad_buttons(void) {
    s_script = pad_script_buttons();
    uint32_t b = s_buttons | s_script;
    if ((int32_t)(s_mouse_until - (uint32_t)SDL_GetTicks()) > 0) b |= s_mouse_b;
    b |= pointer_pad();
    b = panel_menu_pad(ui_pad(b));
    return b | panel_buttons();
}
void plat_pad_sticks(uint8_t out[4]) { uint32_t v = panel_menu() || ui_up() ? 0x80808080u : s_sticks; memcpy(out, &v, 4); }

/* what the controller in use has pressed, as PB_*; st: its sticks */
static int s_kind = -1;                            /* PK_*, -1 none */
static int s_switch;                               /* a Nintendo one, whatever its kind */
static volatile int s_used = -1;                   /* what was touched last: IK_*, -1 nothing yet */
int plat_pad_kind(void) { return s_kind; }
static int pad_look(void) { return s_switch ? IK_SWITCH : s_kind == PK_SONY ? IK_SONY : IK_XBOX; }
int plat_input_kind(void) {
    static int test = -2;
    if (test == -2) { const char *e = getenv("IW_INPUT_KIND"); test = e && *e ? atoi(e) : -1; }
    return test >= 0 && test < IK_N ? test : s_used >= 0 ? s_used : s_kind >= 0 ? pad_look() : IK_KEYS;
}
static uint8_t stick(int v, int up) {              /* -32768 to 32767 */
    int dead = g_cfg[CF_DEAD] * 1638;
    if (v > -dead && v < dead) return 0x80;
    v = (up ? -v : v) / 256 + 128;
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static uint32_t hat(int up, int right, int down, int left) { return (up ? 1u << PB_UP : 0) | (right ? 1u << PB_RIGHT : 0) | (down ? 1u << PB_DOWN : 0) | (left ? 1u << PB_LEFT : 0); }
#ifdef _WIN32
/* PlayStation and other controllers, by the joysticks Windows itself reads (nothing of ours opens the device): asked for
   only while no XInput one was ever there, the ids one after the other */
static uint32_t read_joy(uint8_t st[4]) {
    static int id = -1, next;
    static Uint64 at;
    static JOYCAPSA cap;
    JOYINFOEX j = {.dwSize = sizeof j, .dwFlags = JOY_RETURNALL};
    if (!g_cfg[CF_OTHERPADS]) { id = -1; return 0; }
    if (id < 0) {
        if (SDL_GetTicks() - at < 400) return 0;
        at = SDL_GetTicks();
        next = (next + 1) & 3;
        if (joyGetPosEx((UINT)next, &j) || joyGetDevCapsA((UINT)next, &cap, sizeof cap) || cap.wNumButtons > 32 || cap.wNumButtons < 6) return 0;
        id = next;
        padlog("pad: joystick %d: vendor %04x product %04x, %u buttons, %u axes", id, cap.wMid, cap.wPid, cap.wNumButtons, cap.wNumAxes);
    } else if (joyGetPosEx((UINT)id, &j)) { padlog("pad: joystick %d lost", id); id = -1; return 0; }
    uint32_t b = 0;
    static const uint8_t sony[14] = {PB_X, PB_A, PB_B, PB_Y, PB_LB, PB_RB, PB_LT, PB_RT, PB_BACK, PB_START, PB_LS, PB_RS, PB_START, PB_BACK};
    s_kind = cap.wMid == 0x054c ? PK_SONY : PK_OTHER;
    s_switch = cap.wMid == 0x057e;
    for (int i = 0; i < (s_kind == PK_SONY ? 12 : 16); i++) if (j.dwButtons >> i & 1) b |= 1u << (s_kind == PK_SONY ? sony[i] : PB_RAW + i);
    if (cap.wCaps & JOYCAPS_HASPOV && j.dwPOV <= 35999) {
        int a = (int)(j.dwPOV + 2250) / 4500 % 8;                /* eighths, clockwise from up */
        b |= hat(a == 7 || a <= 1, a >= 1 && a <= 3, a >= 3 && a <= 5, a >= 5 && a <= 7);
    }
    st[2] = stick((int)j.dwXpos - 32768, 0), st[3] = stick((int)j.dwYpos - 32768, 0);
    if (cap.wNumAxes >= 4) st[0] = stick((int)j.dwZpos - 32768, 0), st[1] = stick((int)j.dwRpos - 32768, 0);
    return b;
}
static uint32_t read_xinput(uint8_t st[4], int *seen) {
    static const uint8_t to[16] = {PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_START, PB_BACK, PB_LS, PB_RS, PB_LB, PB_RB, 255, 255, PB_A, PB_B, PB_X, PB_Y};
    uint32_t b = 0;
    for (DWORD i = 0; i < 4 && s_xi_get; i++) {   /* (the pads SDL's gamepad layer does not offer, the 8BitDo receivers included) */
        XiState xs;
        if (s_xi_get(i, &xs) != 0) continue;
        *seen = 1;
        if (s_xi_pad != i) s_xi_pad = i, padlog("pad: xinput pad %u connected", (unsigned)i);
        for (int k = 0; k < 16; k++) if (xs.pad.wButtons >> k & 1 && to[k] != 255) b |= 1u << to[k];
        if (xs.pad.bLeftTrigger > 30) b |= 1u << PB_LT;
        if (xs.pad.bRightTrigger > 30) b |= 1u << PB_RT;
        st[0] = stick(xs.pad.RX, 0), st[1] = stick(xs.pad.RY, 1), st[2] = stick(xs.pad.LX, 0), st[3] = stick(xs.pad.LY, 1);
        s_kind = PK_XBOX;
        s_switch = 0;
        return b;
    }
    if (s_xi_pad != 0xFFFFFFFFu) padlog("pad: xinput pad %u lost", (unsigned)s_xi_pad), s_xi_pad = 0xFFFFFFFFu;
    return 0;
}
#endif
static uint32_t read_pad(uint8_t st[4]) {
    uint32_t b = 0;
    if (s_pad) {
        static const uint8_t g[][2] = {{SDL_GAMEPAD_BUTTON_DPAD_UP, PB_UP}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, PB_RIGHT}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, PB_DOWN}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, PB_LEFT},
            {SDL_GAMEPAD_BUTTON_NORTH, PB_Y}, {SDL_GAMEPAD_BUTTON_EAST, PB_B}, {SDL_GAMEPAD_BUTTON_SOUTH, PB_A}, {SDL_GAMEPAD_BUTTON_WEST, PB_X}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, PB_LB},
            {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, PB_RB}, {SDL_GAMEPAD_BUTTON_START, PB_START}, {SDL_GAMEPAD_BUTTON_BACK, PB_BACK}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, PB_LS}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, PB_RS}};
        static const uint8_t ax[4] = {SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY};
        SDL_GamepadType t = SDL_GetGamepadType(s_pad);
        s_kind = t == SDL_GAMEPAD_TYPE_PS3 || t == SDL_GAMEPAD_TYPE_PS4 || t == SDL_GAMEPAD_TYPE_PS5 ? PK_SONY : PK_XBOX;
        s_switch = t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT || t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT || t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
        for (size_t i = 0; i < SDL_arraysize(g); i++) if (SDL_GetGamepadButton(s_pad, g[i][0])) b |= 1u << g[i][1];
        if (SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000) b |= 1u << PB_LT;
        if (SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000) b |= 1u << PB_RT;
        for (int i = 0; i < 4; i++) st[i] = stick(SDL_GetGamepadAxis(s_pad, ax[i]), 0);
        return b;
    }
    if (s_joy) {                                   /* (raw: hats as the D-pad, the first two axes as the stick) */
        s_kind = PK_OTHER;
        s_switch = SDL_GetJoystickVendor(s_joy) == 0x057e;
        for (int i = 0; i < 16 && i < SDL_GetNumJoystickButtons(s_joy); i++) if (SDL_GetJoystickButton(s_joy, i)) b |= 1u << (PB_RAW + i);
        Uint8 h = SDL_GetNumJoystickHats(s_joy) > 0 ? SDL_GetJoystickHat(s_joy, 0) : 0;
        b |= hat(h & SDL_HAT_UP, h & SDL_HAT_RIGHT, h & SDL_HAT_DOWN, h & SDL_HAT_LEFT);
        if (SDL_GetNumJoystickAxes(s_joy) > 1) st[2] = stick(SDL_GetJoystickAxis(s_joy, 0), 0), st[3] = stick(SDL_GetJoystickAxis(s_joy, 1), 0);
        return b;
    }
    s_kind = -1;
#ifdef _WIN32
    static int ever;
    b = read_xinput(st, &ever);
    if (s_kind < 0 && !ever) b = read_joy(st);
#endif
    return b;
}
void plat_rumble(int small, int large) {           /* (the game's thread) */
    static int was = -1;
    int k = g_cfg[CF_RUMBLE], now = large * 257 * k / 10 << 1 | (small && k);
    if (now == was) return;
    was = now;
#ifdef _WIN32
    static DWORD (WINAPI *set)(DWORD, WORD *);
    static int asked;
    if (!asked++) {
        HMODULE h = GetModuleHandleA("xinput1_4.dll");
        if (!h) h = GetModuleHandleA("xinput1_3.dll");
        if (!h) h = GetModuleHandleA("xinput9_1_0.dll");
        if (h) set = (DWORD (WINAPI *)(DWORD, WORD *))(void *)GetProcAddress(h, "XInputSetState");
    }
    WORD v[2] = {(WORD)(large * 257 * k / 10), (WORD)(small ? 6553 * k : 0)};
    if (set && s_xi_pad < 4) set(s_xi_pad, v);
#else
    if (s_pad) SDL_RumbleGamepad(s_pad, (Uint16)(large * 257 * k / 10), (Uint16)(small ? 6553 * k : 0), 3000);
#endif
}
static void give(int in, uint32_t *b, uint8_t st[4]) {        /* in: an input of the game's, plus 1 */
    if (in < 1 || in > IN_N) return;
    *b |= k_in_bit[--in];
    if (in >= IN_SUP) st[in == IN_SUP || in == IN_SDOWN ? 3 : 2] = in == IN_SUP || in == IN_SLEFT ? 0 : 255;
}
static void read_controls(void) {
    static uint32_t was;
    const bool *k = SDL_GetKeyboardState(NULL);
    uint32_t b = 0, kb = 0;
    uint8_t st[4] = {0x80, 0x80, 0x80, 0x80}, kst[4] = {0x80, 0x80, 0x80, 0x80};
    const int typing = g_ses_typing, up = ui_up(), fight = panel_fight();
    uint32_t pb = read_pad(st);
    static int script = -1;                   /* (a test's pads: not whoever is playing another game here) */
    if (script < 0) script = getenv("IW_PAD_SEQ") != NULL;
    if (script) pb = 0, memset(st, 0x80, 4);
    if (ui_wants_key() == 2 && pb & ~was) for (int i = 0; i < PB_N; i++) if ((pb & ~was) >> i & 1) { ui_got_key(-1, i); pb = 0; break; }
    if (pb || st[0] != 0x80 || st[1] != 0x80 || st[2] != 0x80 || st[3] != 0x80) s_used = pad_look();
    was = pb;
    {   /* a friend's invitation: the sticks pressed, F2 and F3 */
        const uint32_t l3 = 1u << PB_LS | 1u << (PB_RAW + 10), r3 = 1u << PB_RS | 1u << (PB_RAW + 11), ps = s_script;
        const int mine = !ui_wants_key();
        if (om_invite_pad((pb & (s_kind == PK_OTHER ? l3 : 1u << PB_LS) || ps & 0x200u || (mine && !script && k[SDL_SCANCODE_F2])) | (pb & (s_kind == PK_OTHER ? r3 : 1u << PB_RS) || ps & 0x400u || (mine && !script && k[SDL_SCANCODE_F3])) << 1))
            pb &= ~(s_kind == PK_OTHER ? l3 | r3 : 1u << PB_LS | 1u << PB_RS);
    }
    if (s_kind >= 0) for (int i = 0; i < PB_N; i++) if (pb >> i & 1) give(g_pad_map[s_kind][i], &b, st);
    if (up) {                                 /* (the screen's own: the left stick is its arrows too; the keys come as events) */
        ui_feed(b | s_script, st);
    } else ui_feed(b | s_script, NULL);
    for (int i = 0; i < 512 && !script; i++) {
        if (!k[i]) continue;
        if (!pb) s_used = IK_KEYS;
        if (typing && (i < SDL_SCANCODE_RIGHT || i > SDL_SCANCODE_UP)) continue;      /* (the letters are a text's: only the arrows still play) */
        if (i == SDL_SCANCODE_RETURN && (k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_RALT])) continue;
        if (g_key_map[i]) give(g_key_map[i], &kb, kst);
        else if (i == SDL_SCANCODE_ESCAPE) kb |= fight ? 0x800u : 0x10u;
        else if (i == SDL_SCANCODE_SPACE && fight != 1) kb |= 0x40u;
    }
    for (int i = 0; i < 4; i++) if (kst[i] != 0x80) st[i] = kst[i];
    uint32_t v;
    memcpy(&v, st, 4);
    s_sticks = v;
    s_buttons = b | kb;
}
const char *plat_key_name(int sc) {
    static char t[4][24];
    static int n;
    char *o = t[n = (n + 1) & 3], *p = o;
    for (const uint8_t *q = (const uint8_t *)SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)sc, 0, false)); *q && p < o + 23; q++) {
        if (*q < 128) *p++ = (char)*q;
        else if ((*q == 0xc2 || *q == 0xc3) && q[1]) { *p++ = (char)((*q & 3) << 6 | (q[1] & 63)); q++; }
    }
    *p = 0;
    return tr(o);
}
int plat_can(int what) {
#ifdef _WIN32
    return what >= 1 && what <= 4;
#else
    return what == 1 || what == 2 || what == 4;
#endif
}
/* the notice of a new version (ui.c): the launcher is the one that downloads and installs it. It opens its own window when it
   finds atualizar.txt in the game's folder: the one that began this game (IW_LAUNCHER) is still there, or it is opened,
   from the folder above */
int plat_update(int go) {
    char mark[600], exe[600];
    SDL_PathInfo what;
    const int waits = getenv("IW_LAUNCHER") != NULL;
    snprintf(mark, sizeof mark, "%s/atualizar.txt", plat_data_dir()), snprintf(exe, sizeof exe, "%s/../Iniciar.exe", plat_data_dir());
    if (!waits && (!SDL_GetPathInfo(exe, &what) || what.type != SDL_PATHTYPE_FILE)) return 0;
    if (!go) return 1;
    FILE *f = fopen(mark, "wb");
    if (!f) { rt_log("update: %s could not be written", mark); return 0; }
    fclose(f);
    if (!waits && !SDL_OpenURL(exe)) { rt_log("update: the launcher did not open: %s", SDL_GetError()); remove(mark); return 0; }
    rt_log("update: left to the launcher (%s)", waits ? "the one that is open" : exe);
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
    return 1;
}
void plat_open_url(const char *url) { if (!SDL_OpenURL(url)) rt_log("browser: %s", SDL_GetError()); }
void plat_restart(void) {
#ifdef _WIN32
    wchar_t exe[1024], cmd[4096];
    STARTUPINFOW si = {.cb = sizeof si};
    PROCESS_INFORMATION pi;
    GetModuleFileNameW(NULL, exe, 1024);
    lstrcpynW(cmd, GetCommandLineW(), 4096);
    if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { fflush(NULL); _exit(0); }
#endif
}

/* ---- the keyboard and the mouse: the port's screen when it is up, else the game's menus */
extern volatile int g_mute, g_ux_menu43;          /* runtime/audio.c, ux.c */
static void mouse_means(uint32_t b) { s_mouse_b = b, s_mouse_until = (uint32_t)SDL_GetTicks() + 70; }
static Uint64 s_mouse_at;
static int where(float px, float py, float *x, float *y) {            /* a window's point, 0 to 1 over the picture */
    int w = 1, h = 1;
    SDL_GetWindowSize(s_top, &w, &h);
    float fw = (float)w, fh = fw * 9 / 16;
    if (fh > (float)h) fh = (float)h, fw = fh * 16 / 9;
    *x = (px - ((float)w - fw) / 2) / fw, *y = (py - ((float)h - fh) / 2) / fh;
    return *x >= 0 && *x < 1 && *y >= 0 && *y < 1;
}
static int s_mouse_down;
static void cursor_step(void) {                          /* its picture, made again for a window of another size */
    static SDL_Cursor *cur[CUR_N];
    static int made, shown = -1;
    static Uint64 pressed;
    int w = 0, h = 0;
    SDL_GetWindowSize(s_top, &w, &h);
    const int n = h < 560 ? 40 : h > 1700 ? 128 : h / 14 & ~3;
    if (n != made) {
        uint8_t *px = malloc((size_t)(n * n * 4));
        SDL_Cursor *old[CUR_N];
        memcpy(old, cur, sizeof old);
        for (int i = 0; px && i < CUR_N; i++) {
            cursor_draw(px, n, i);
            SDL_Surface *s = SDL_CreateSurfaceFrom(n, n, SDL_PIXELFORMAT_RGBA32, px, n * 4);
            cur[i] = s ? SDL_CreateColorCursor(s, (int)((float)n * CURSOR_HOT), (int)((float)n * CURSOR_HOT)) : NULL;
            SDL_DestroySurface(s);
        }
        free(px);
        made = n, shown = -1;
        if (cur[CUR_PLAIN]) SDL_SetCursor(cur[CUR_PLAIN]);
        for (int i = 0; i < CUR_N; i++) if (old[i]) SDL_DestroyCursor(old[i]);
    }
    if (s_mouse_down) pressed = SDL_GetTicks();
    const int k = pressed && SDL_GetTicks() - pressed < 130 ? CUR_PRESS : (ui_up() ? ui_over() : pointer_over() > 0 || ui_game_exact()) ? CUR_OVER : CUR_PLAIN;
    if (k != shown && cur[k]) SDL_SetCursor(cur[k]), shown = k;
}
static int fighting(void) { return panel_fight() == 1 && !pointer_window(); }
static void mouse_to(float x, float y, int down, int hit) {
    s_mouse_at = SDL_GetTicks();
    if (om_invite_point(x, y, hit)) return;
    if (ui_up()) { ui_mouse(x * UI_W, y * UI_H, down); return; }
    if (!g_cfg[CF_MOUSE] || fighting()) return;
    if (ui_corner_mouse(x, y, hit)) return;
    if (g_ux_menu43 || !iw_wide()) x = (x - .5f) * 4 / 3 + .5f;      /* (the menus in 4:3) */
    const int own = ui_game_exact();                     /* (a menu of the port's asks for it itself) */
    ui_game_point(x, y, hit && own);
    if (!own) pointer_at(x, y, down, hit);
}
static int window_event(const SDL_Event *e) {                         /* 1: it was for here */
    float x, y;
    const int sc = e->type == SDL_EVENT_KEY_DOWN ? (int)e->key.scancode : 0;
    static int down;
    if (e->type >= SDL_EVENT_MOUSE_MOTION && e->type <= SDL_EVENT_MOUSE_WHEEL && getenv("IW_MOUSE_SEQ")) return 1;      /* (a test: only its own) */
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (ui_wants_key()) { if (!e->key.repeat) ui_got_key(sc, -1); return 1; }
        if (!e->key.repeat && (sc == SDL_SCANCODE_F11 || (sc == SDL_SCANCODE_RETURN && e->key.mod & SDL_KMOD_ALT) || (sc == SDL_SCANCODE_F && !g_key_map[sc] && !ui_typing() && !g_ses_typing))) {
            config_set(CF_FULL, !g_cfg[CF_FULL]), config_flush();
            return 1;
        }
        if (!ui_up()) return 0;
        {
            static const uint16_t key[][2] = {{SDL_SCANCODE_RETURN, UK_OK}, {SDL_SCANCODE_KP_ENTER, UK_OK}, {SDL_SCANCODE_ESCAPE, UK_BACK}, {SDL_SCANCODE_UP, UK_UP}, {SDL_SCANCODE_DOWN, UK_DOWN},
                {SDL_SCANCODE_LEFT, UK_LEFT}, {SDL_SCANCODE_RIGHT, UK_RIGHT}, {SDL_SCANCODE_PAGEUP, UK_PREV}, {SDL_SCANCODE_PAGEDOWN, UK_NEXT}, {SDL_SCANCODE_BACKSPACE, UK_ERASE}};
            static const uint8_t in[IN_N] = {[IN_UP] = UK_UP, [IN_RIGHT] = UK_RIGHT, [IN_DOWN] = UK_DOWN, [IN_LEFT] = UK_LEFT, [IN_CROSS] = UK_OK, [IN_TRIANGLE] = UK_BACK, [IN_CIRCLE] = UK_BACK,
                [IN_L1] = UK_PREV, [IN_R1] = UK_NEXT, [IN_SUP] = UK_UP, [IN_SRIGHT] = UK_RIGHT, [IN_SDOWN] = UK_DOWN, [IN_SLEFT] = UK_LEFT};
            for (size_t i = 0; i < SDL_arraysize(key); i++) if (key[i][0] == sc) { ui_key(key[i][1]); return 1; }
            if (ui_typing()) return 1;
            if (sc == SDL_SCANCODE_T && !g_key_map[sc]) { ui_chat_key(); return 1; }
            if (sc == SDL_SCANCODE_TAB) ui_key(e->key.mod & SDL_KMOD_SHIFT ? UK_PREV : UK_NEXT);
            else if (sc == SDL_SCANCODE_SPACE) ui_key(UK_OK);
            else if (sc < 512 && g_key_map[sc] && in[g_key_map[sc] - 1]) ui_key(in[g_key_map[sc] - 1]);
        }
        return 1;
    case SDL_EVENT_TEXT_INPUT:
        if (!ui_typing()) return 0;
        ui_text(e->text.text);
        return 1;
    case SDL_EVENT_MOUSE_MOTION:
        if (s_bot && e->motion.windowID == SDL_GetWindowID(s_bot)) return 0;
        if (where(e->motion.x, e->motion.y, &x, &y) || down) mouse_to(x, y, down, 0);
        return 1;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (s_bot && e->button.windowID == SDL_GetWindowID(s_bot)) return 0;
        int on = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN, in = where(e->button.x, e->button.y, &x, &y);
        if (e->button.button == SDL_BUTTON_LEFT) s_mouse_down = on;
        if (e->button.button == SDL_BUTTON_LEFT) { if (in || !on) down = on, mouse_to(x, y, on, on); }
        else if (e->button.button == SDL_BUTTON_RIGHT && on) {
            if (ui_up()) ui_key(UK_BACK);
            else if (g_cfg[CF_MOUSE] && !fighting()) mouse_means(0x10u);
        } else if (e->button.button == SDL_BUTTON_MIDDLE && on && !ui_up() && g_cfg[CF_MOUSE] && !fighting()) mouse_means(0x2000u);   /* (the next outfit) */
        return 1;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        int by = e->wheel.y > 0 ? 1 : e->wheel.y < 0 ? -1 : 0;
        if (!by) return 1;
        if (ui_up()) ui_wheel(by);
        else if (g_cfg[CF_MOUSE] && !fighting()) mouse_means(by > 0 ? 0x1000u : 0x4000u);
        return 1;
    }
    }
    return 0;
}
/* what was set, done: the window, the cursor, the silence */
static void window_step(void) {
    static uint32_t seen;
    static int full = -1, size = -1, hidden, typing;
    if (seen != g_cfg_serial) {
        seen = g_cfg_serial;
        if (size != g_cfg[CF_SIZE]) {
            if (g_cfg[CF_SIZE]) SDL_SetWindowSize(s_top, k_sizes[g_cfg[CF_SIZE]][0], k_sizes[g_cfg[CF_SIZE]][1]), SDL_SetWindowPosition(s_top, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            size = g_cfg[CF_SIZE];
        }
        if (full != g_cfg[CF_FULL]) {
            if (full >= 0 || g_cfg[CF_FULL]) SDL_SetWindowFullscreen(s_top, g_cfg[CF_FULL]);
            full = g_cfg[CF_FULL];
        }
    }
    g_mute = g_cfg[CF_BACKMUTE] && !(SDL_GetWindowFlags(s_top) & SDL_WINDOW_INPUT_FOCUS);
    {   /* (tests) IW_MOUSE_SEQ="ms:x:y:hit ...": the pointer there, so long after a screen or a corner's button is first up */
        static const char *seq;
        static Uint64 from;
        int at_[2];
        static int asked;
        if (!asked) asked = 1, seq = getenv("IW_MOUSE_SEQ");
        if (seq && !from && (ui_shown() || trainhud_menu(&at_[0], &at_[1]))) from = SDL_GetTicks();
        int at, hit, n = 0;
        float x, y;
        if (seq && from && sscanf(seq, "%d:%f:%f:%d%n", &at, &x, &y, &hit, &n) == 4 && SDL_GetTicks() - from >= (Uint64)at) seq += n, mouse_to(x, y, hit, hit);
    }
    int hide = SDL_GetTicks() - s_mouse_at > 3000 || (fighting() && !ui_up());
    if (hide != hidden) { hidden = hide; if (hide) SDL_HideCursor(); else SDL_ShowCursor(); }
    if (!hide) cursor_step();
    int type = g_ses_typing || ui_typing();
    if (type != typing) { typing = type; if (type) SDL_StartTextInput(s_top); else SDL_StopTextInput(s_top); }
    if (ui_tick()) s_ui_fresh = s_ui_ready = 1;
    else if (!ui_shown()) s_ui_ready = 0;
}

/* ------------------------------------------------------------------ the game's thread */
void thor_fatal_text(void) {
    if (!s_gui) return;
    panel_message("GAME STOPPED", "See data/log.txt");
    for (;;) plat_sleep_us(1000000);   /* (rt_fatal would close the app: keep the message up) */
}
static int s_gltest;
static void *game_thread(void *arg) {
    (void)arg;
    thor_thread_setup();
    if (s_gltest) {
        plat_init();
        g_ram = plat_alloc_ram(IW_RAM_SIZE);
        GsGpu_Init();
        rt_log("gltest: renderer ready");
        return NULL;
    }
    iw_main(0, NULL);
    thor_fatal_text();
    return NULL;
}

static void demo(double t) {
    static PanelState s;
    s = (PanelState){.running = 1, .fight = !getenv("IW_PANEL_MENU"), .timed = !getenv("IW_PANEL_MENU")};
    for (int i = 0; i < 2; i++) {   /* (every fighter in turn) */
        s.p[i] = (PanelFighter){(int)(t / 3 + (i ? 7 : 0)) % 42, {{381, 3, 1, {19, 20}}, {756, 2, 1, {21}}, {1069, 0, 2, {22}}, {1146, 1, 1, {0}}}, i ? 4 : 3, 34, {{0}}};
        for (int k = 0; k < 34; k++) for (int j = 0; j < 2 + k % 4; j++) s.p[i].combo[k][j] = (uint8_t)(1 + (k * 5 + j * 3) % 22);
    }
    panel_set(&s);
}

static void save_panel(SDL_Surface *s, const char *dir, const char *name) {
    char p[600];
    if (getenv("IW_PANEL_TAB")) panel_select_tab(atoi(getenv("IW_PANEL_TAB")));
    Uint64 t = SDL_GetTicksNS();
    panel_draw(s->pixels);
    fprintf(stderr, "bottom screen drawn in %.1f ms\n", (double)(SDL_GetTicksNS() - t) / 1e6);
    snprintf(p, sizeof p, "%s/%s.bmp", dir, name);
    SDL_SaveBMP(s, p);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    thor_win_start();
#endif
    int preview = 0, thor = 0;
    double quit_after = 0, shot_every = 5;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--preview")) preview = thor = 1;
        else if (!strcmp(argv[i], "--thor")) thor = 1;
        else if (!strcmp(argv[i], "--gltest")) s_gltest = 1;
        else if (!strcmp(argv[i], "--quit-after") && i + 1 < argc) quit_after = atof(argv[++i]);
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) s_shot = argv[++i];
        else if (!strcmp(argv[i], "--shot-every") && i + 1 < argc) shot_every = atof(argv[++i]);
    }
#ifdef _WIN32
    /* No joystick/gamepad subsystem at all on Windows: SDL's HID enumeration resets 2.4G receivers (the pad chimes
       twice and drops). XInput reaches the same pads through the driver Windows already has. */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    xi_open();
#else
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
#endif
    s_gui = 1;
    if (!getenv("IW_DATA")) {   /* an installed game: its disc, saves and settings are in the player's own folder */
        char *base = SDL_GetBasePath();   /* (next to the exe, when the whole game was copied there) */
        char probe[1100];
        snprintf(probe, sizeof probe, "%sdisc.iso", base ? base : "");
        if (base && !access(probe, R_OK)) {
#ifdef _WIN32
            wchar_t *bw = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", base, SDL_strlen(base) + 1);
            if (bw && thor_win_chdir(bw)) { static char iwdata[]="IW_DATA=."; _putenv(iwdata); }
            SDL_free(bw);
#else
            if (chdir(base) == 0) setenv("IW_DATA", ".", 1);
#endif
            SDL_free(base);
        } else {
            SDL_free(base);
            char *d = SDL_GetPrefPath("aynthor-recomps", GAME_ID);
#ifdef _WIN32
            wchar_t *w = d ? (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", d, SDL_strlen(d) + 1) : NULL;
            if (w && thor_win_chdir(w)) { static char iwdata2[]="IW_DATA=."; _putenv(iwdata2); }
            SDL_free(w);
#else
            if (d) setenv("IW_DATA", d, 1);
#endif
            SDL_free(d);
        }
    }
    if (!getenv("IW_LANG")) {                       /* (until one is chosen: the computer's) */
        int n = 0;
        SDL_Locale **l = SDL_GetPreferredLocales(&n);
        if (l && n && l[0]->language) setenv("IW_LANG", l[0]->language, 1);
        SDL_free(l);
    }
    config_load();
#ifndef IW_STUB_GAME
    char disc[1100];
    snprintf(disc, sizeof disc, "%s/disc.iso", getenv("IW_DATA") ? getenv("IW_DATA") : "data");
    if (!preview && access(disc, R_OK)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, GAME_NAME, "The game's disc image is not there anymore.\nConvert the game again.", NULL);
        return 1;
    }
#endif
    /* the game as big as fits on the Mac, up to 1600 wide; with --thor, both screens at the Thor's proportions
       (132.8 mm and 75.1 mm wide) */
    SDL_Rect u = {0, 0, 1440, 860};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &u);
    float mm = ((float)u.h - (thor ? 64 : 40)) / (thor ? 74.7f + 65.4f : 74.7f);
    if (mm * 132.8f > (float)u.w) mm = (float)u.w / 132.8f;
    if (mm > (thor ? 960.0f : 1600.0f) / 132.8f) mm = (thor ? 960.0f : 1600.0f) / 132.8f;
    int tw = (int)(mm * 132.8f), th = tw * 9 / 16, bw = (int)(mm * 75.1f), bh = bw * PANEL_H / PANEL_W;
    s_top = SDL_CreateWindow(GAME_NAME, tw, th, VIEW_FLAG | SDL_WINDOW_HIGH_PIXEL_DENSITY | (thor ? 0 : SDL_WINDOW_RESIZABLE));
    if (thor) s_bot = SDL_CreateWindow("Bottom screen (test)", bw, bh, SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *r = s_bot ? SDL_CreateRenderer(s_bot, NULL) : NULL;
#ifdef _WIN32
    void *mv = s_top ? thor_view_make(SDL_GetPointerProperty(SDL_GetWindowProperties(s_top), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL)) : NULL;
#else
    SDL_MetalView mv = s_top ? SDL_Metal_CreateView(s_top) : NULL;
#endif
    if (!s_top || !mv || (thor && !r)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (thor) {
        SDL_SetWindowPosition(s_top, u.x + (u.w - tw) / 2, u.y + 30);
        SDL_SetWindowPosition(s_bot, u.x + (u.w - bw) / 2, u.y + 60 + th);
        char iso[600];
        snprintf(iso, sizeof iso, "%s/disc.iso", getenv("IW_DATA") ? getenv("IW_DATA") : "data");
        panel_open_disc(iso);
    }
#ifdef _WIN32
    s_layer = mv;
#else
    s_layer = SDL_Metal_GetLayer(mv);
#endif
    thor_view_fit(mv, s_layer, THOR_TOP_W, THOR_TOP_H);
    SDL_Texture *tex = !thor ? NULL : SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, PANEL_W, PANEL_H);
    SDL_Surface *sf = SDL_CreateSurface(PANEL_W, PANEL_H, SDL_PIXELFORMAT_ABGR8888);
    if ((thor && !tex) || !sf) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (sf->pitch != PANEL_W * 4) { fprintf(stderr, "unexpected picture layout\n"); return 1; }
    if (thor) SDL_SetRenderVSync(r, 1);
#ifdef IW_STUB_GAME
    panel_message("DISC NEEDED", "Run ./build-mac.sh with your ISO");
#else
    panel_message("DRAGON BALL Z", "Starting");
#endif
    int start = s_gltest;
#ifndef IW_STUB_GAME
    start |= !preview;
#endif
    if (start) {
        pthread_attr_t at;
        pthread_t t;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, 16u << 20);
        pthread_create(&t, &at, game_thread, NULL);
    }
    Uint64 t0 = SDL_GetTicks(), last = 0, last_shot = t0;
    for (int run = 1; run;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) run = 0;
            else if (!s_gltest && window_event(&e)) {}
            else if (e.type == SDL_EVENT_TEXT_INPUT && g_ses_typing) ses_type(e.text.text);
            else if (e.type == SDL_EVENT_KEY_DOWN && g_ses_typing &&
                     (e.key.scancode == SDL_SCANCODE_BACKSPACE || e.key.scancode == SDL_SCANCODE_ESCAPE || (e.key.scancode == SDL_SCANCODE_RETURN && !e.key.repeat)))
                ses_type(e.key.scancode == SDL_SCANCODE_BACKSPACE ? "\b" : e.key.scancode == SDL_SCANCODE_ESCAPE ? "\x1b" : "\n");
            else if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                if (!s_pad) {
                    s_pad = SDL_OpenGamepad(e.gdevice.which);
                    if (s_pad) {
                        SDL_Joystick *j = SDL_GetGamepadJoystick(s_pad);
                        s_pad_id = j ? SDL_GetJoystickID(j) : 0;
                        if (s_joy && s_joy_id == s_pad_id) {   /* the same pad, opened twice: Windows drops it */
                            SDL_CloseJoystick(s_joy);
                            s_joy = NULL;
                            s_joy_id = 0;
                        }
                        padlog("pad: gamepad %s, instance %u", SDL_GetGamepadName(s_pad), (unsigned)s_pad_id);
                    } else padlog("pad: gamepad open failed: %s", SDL_GetError());
                }
            }
            else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && s_pad && e.gdevice.which == s_pad_id) {
                padlog("pad: gamepad removed, instance %u", (unsigned)s_pad_id);
                SDL_CloseGamepad(s_pad);
                s_pad = NULL;
                s_pad_id = 0;
            }
            else if (e.type == SDL_EVENT_JOYSTICK_ADDED) {
                /* only pads SDL has no gamepad mapping for, and never one the gamepad handle already owns */
                if (!s_pad && !s_joy && !SDL_IsGamepad(e.jdevice.which)) {
                    s_joy = SDL_OpenJoystick(e.jdevice.which);
                    int nb = s_joy ? SDL_GetNumJoystickButtons(s_joy) : 0;
                    int na = s_joy ? SDL_GetNumJoystickAxes(s_joy) : 0;
                    if (s_joy && (nb > 32 || nb == 0 || na < 2)) {
                        /* a phantom node (a receiver's config interface reports 256 buttons): opening it resets the
                           pad, which is what made the controller drop and come back */
                        padlog("pad: skipped %s (instance %u, %d buttons, %d axes)", SDL_GetJoystickName(s_joy),
                               (unsigned)e.jdevice.which, nb, na);
                        SDL_CloseJoystick(s_joy);
                        s_joy = NULL;
                    } else if (s_joy) {
                        s_joy_id = SDL_GetJoystickID(s_joy);
                        padlog("pad: joystick %s, instance %u, %d buttons, %d axes, %d hats", SDL_GetJoystickName(s_joy),
                               (unsigned)s_joy_id, SDL_GetNumJoystickButtons(s_joy), SDL_GetNumJoystickAxes(s_joy),
                               SDL_GetNumJoystickHats(s_joy));
                    } else padlog("pad: joystick open failed: %s", SDL_GetError());
                }
            }
            else if (e.type == SDL_EVENT_JOYSTICK_REMOVED && s_joy && e.jdevice.which == s_joy_id) {
                padlog("pad: joystick removed, instance %u", (unsigned)s_joy_id);
                SDL_CloseJoystick(s_joy);
                s_joy = NULL;
                s_joy_id = 0;
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s_bot && e.button.windowID == SDL_GetWindowID(s_bot))
                panel_touch((int)(e.button.x * PANEL_W / (float)bw), (int)(e.button.y * PANEL_H / (float)bh));
        }
        read_controls();
        window_step();
        static Uint64 last_hud;
        if (SDL_GetTicks() - last_hud > 100) { last_hud = SDL_GetTicks(); hud_draw(); }
        static const char *taps;   /* (tests) IW_TAPS="90:620:1000,...": seconds, x, y */
        if (!taps) taps = getenv("IW_TAPS") ? getenv("IW_TAPS") : "";
        double at;
        int tx, ty;
        if (sscanf(taps, "%lf:%d:%d", &at, &tx, &ty) == 3 && (double)(SDL_GetTicks() - t0) / 1000.0 >= at) {
            if (thor) panel_touch(tx, ty);
            else {                                  /* (a click, over 1280 x 720) */
                mouse_to((float)tx / UI_W, (float)ty / UI_H, 0, 0);
                ui_tick();
                mouse_to((float)tx / UI_W, (float)ty / UI_H, 1, 1);
                ui_tick();
                mouse_to((float)tx / UI_W, (float)ty / UI_H, 0, 0);
            }
            taps = strchr(taps, ',') ? strchr(taps, ',') + 1 : "";
        }
        thor_view_fit(mv, s_layer, THOR_TOP_W, THOR_TOP_H);
        Uint64 now = SDL_GetTicks();
        if (preview) demo((double)(now - t0) / 1000.0);
        if (quit_after > 0 && (double)(now - t0) / 1000.0 > quit_after) run = 0;
        if (s_shot && now - last_shot >= (Uint64)(shot_every * 1000.0) && (!getenv("IW_SHOT_FROM") || (double)(now - t0) / 1000.0 >= atof(getenv("IW_SHOT_FROM")))) {
            extern volatile uint32_t g_task_steps;
            static uint32_t fp, fs;
            char name[32];
            fprintf(stderr, "shot %d at %.1f s: %.1f pictures/s, %.1f steps/s; sound peak %d, %d samples cut, ran out %d times\n", s_shot_n + 1, (double)(now - t0) / 1000.0,
                    (double)(s_presents - fp) * 1000.0 / (double)(now - last_shot), (double)(g_task_steps - fs) * 1000.0 / (double)(now - last_shot), s_peak, s_clip, s_under);
            s_peak = s_clip = 0;
            fp = s_presents;
            fs = g_task_steps;
            last_shot = now;
            s_shot_n++;
            s_shot_top = 1;
            snprintf(name, sizeof name, "bottom-%03d", s_shot_n);
            if (thor) save_panel(sf, s_shot, name);
        }
        static Uint64 last_menu;
        if (!panel_menu()) s_menu_ready = 0;
        else if (now - last_menu >= 33 || !s_menu_ready) {
            static uint32_t px[PANEL_W * PANEL_H];
            last_menu = now;
            memset(px, 0, sizeof px);
            panel_menu_draw(px);
            pthread_mutex_lock(&s_menu_mx);
            for (int y = 0; y < MENU_H; y++) memcpy(s_menu_px + y * MENU_W, px + y * PANEL_W, MENU_W * 4);
            pthread_mutex_unlock(&s_menu_mx);
            s_menu_ready = 1;
        }
        if (thor && now - last >= 15) {   /* the bottom screen at 60 fps */
            last = now;
            panel_draw(sf->pixels);
            SDL_UpdateTexture(tex, NULL, sf->pixels, sf->pitch);
            SDL_RenderTexture(r, tex, NULL, NULL);
            SDL_RenderPresent(r);
        }
        SDL_Delay(2);
    }
    config_flush();
    plat_rumble(0, 0);
    fflush(NULL);
    _exit(0);   /* (the game's threads never end) */
}

