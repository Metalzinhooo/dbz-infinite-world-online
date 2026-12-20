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
    if (!ses_hud(t, sizeof t)) { s_hud_w = 0; was[0] = 0; return; }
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
void plat_gl_present(int w, int h) {
    s_presents++;
    int menu = s_menu_ready, hud = s_hud_w > 0;
    if (hud) hud_present(w, h);
    if (menu) menu_present(w, h);
    menu |= hud;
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
static volatile uint32_t s_buttons;
static volatile uint32_t s_sticks = 0x80808080u;   /* right x, right y, left x, left y */
uint32_t pad_script_buttons(void);
uint32_t plat_pad_buttons(void) {
    uint32_t b = s_buttons | pad_script_buttons();
    b = panel_menu_pad(b);
    return b | panel_buttons();
}
void plat_pad_sticks(uint8_t out[4]) { uint32_t v = panel_menu() ? 0x80808080u : s_sticks; memcpy(out, &v, 4); }

static uint8_t axis(SDL_GamepadAxis a) {
    int v = SDL_GetGamepadAxis(s_pad, a) / 256 + 128;
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static void read_controls(void) {
    static const struct { SDL_Scancode k; SDL_GamepadButton g; uint32_t b; } map[] = {
        {SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP, 0x1000}, {SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x2000},
        {SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x4000}, {SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x8000},
        {SDL_SCANCODE_I, SDL_GAMEPAD_BUTTON_NORTH, 0x0010}, {SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST, 0x0020},
        {SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH, 0x0040}, {SDL_SCANCODE_J, SDL_GAMEPAD_BUTTON_WEST, 0x0080},
        {SDL_SCANCODE_Q, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x0004}, {SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x0008},
        {SDL_SCANCODE_U, SDL_GAMEPAD_BUTTON_INVALID, 0x0001}, {SDL_SCANCODE_O, SDL_GAMEPAD_BUTTON_INVALID, 0x0002},
        {SDL_SCANCODE_RETURN, SDL_GAMEPAD_BUTTON_START, 0x0800}, {SDL_SCANCODE_BACKSPACE, SDL_GAMEPAD_BUTTON_BACK, 0x0100}};
    const bool *k = SDL_GetKeyboardState(NULL);
    uint32_t b = 0;
    uint8_t st[4] = {0x80, 0x80, 0x80, 0x80};
    int typing = g_ses_typing;                /* (the letters are a text's: only the arrows still play) */
    for (size_t i = 0; i < SDL_arraysize(map); i++)
        if ((k[map[i].k] && (!typing || map[i].b & 0xf000u)) || (s_pad && map[i].g != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(s_pad, map[i].g))) b |= map[i].b;
    if (s_pad) {
        if (SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000) b |= 0x0001;
        if (SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000) b |= 0x0002;
        st[0] = axis(SDL_GAMEPAD_AXIS_RIGHTX); st[1] = axis(SDL_GAMEPAD_AXIS_RIGHTY);
        st[2] = axis(SDL_GAMEPAD_AXIS_LEFTX);  st[3] = axis(SDL_GAMEPAD_AXIS_LEFTY);
    } else if (s_joy) {
        /* raw joystick: the usual Xbox/PS/generic button order, hats as the D-pad, the first two axes as the stick */
        static const struct { int i; uint32_t b; } jb[] = {
            {0, 0x0040}, {1, 0x0020}, {2, 0x0080}, {3, 0x0010}, {4, 0x0004}, {5, 0x0008},
            {6, 0x0001}, {7, 0x0002}, {8, 0x0100}, {9, 0x0800}, {10, 0x0002}, {11, 0x0001}};
        int nb = SDL_GetNumJoystickButtons(s_joy);
        for (size_t i = 0; i < SDL_arraysize(jb); i++)
            if (jb[i].i < nb && SDL_GetJoystickButton(s_joy, jb[i].i)) b |= jb[i].b;
        if (SDL_GetNumJoystickHats(s_joy) > 0) {
            Uint8 h = SDL_GetJoystickHat(s_joy, 0);
            if (h & SDL_HAT_UP) b |= 0x1000;
            if (h & SDL_HAT_RIGHT) b |= 0x2000;
            if (h & SDL_HAT_DOWN) b |= 0x4000;
            if (h & SDL_HAT_LEFT) b |= 0x8000;
        }
        if (SDL_GetNumJoystickAxes(s_joy) > 1) {
            int lx = SDL_GetJoystickAxis(s_joy, 0), ly = SDL_GetJoystickAxis(s_joy, 1);
            st[2] = (uint8_t)((lx / 256 + 128) < 0 ? 0 : (lx / 256 + 128) > 255 ? 255 : (lx / 256 + 128));
            st[3] = (uint8_t)((ly / 256 + 128) < 0 ? 0 : (ly / 256 + 128) > 255 ? 255 : (ly / 256 + 128));
            if (lx > 16000) b |= 0x2000; else if (lx < -16000) b |= 0x8000;
            if (ly > 16000) b |= 0x4000; else if (ly < -16000) b |= 0x1000;
        }
    }
#ifdef _WIN32
    if (!s_pad && s_xi_get) {   /* (XInput: the pads SDL's gamepad layer does not offer, the 8BitDo receivers included) */
        int seen = 0;
        for (DWORD i = 0; i < 4; i++) {
            XiState xs;
            if (s_xi_get(i, &xs) != 0) continue;
            seen = 1;
            if (s_xi_pad != i) {
                s_xi_pad = i;
                padlog("pad: xinput pad %u connected", (unsigned)i);
            }
            WORD w = xs.pad.wButtons;
            if (w & 0x0001) b |= 0x1000;   /* up */
            if (w & 0x0002) b |= 0x4000;   /* down */
            if (w & 0x0004) b |= 0x8000;   /* left */
            if (w & 0x0008) b |= 0x2000;   /* right */
            if (w & 0x0010) b |= 0x0800;   /* start */
            if (w & 0x0020) b |= 0x0100;   /* back */
            if (w & 0x0040) b |= 0x0002;   /* L3 */
            if (w & 0x0080) b |= 0x0001;   /* R3 */
            if (w & 0x0100) b |= 0x0004;   /* L1 */
            if (w & 0x0200) b |= 0x0008;   /* R1 */
            if (w & 0x1000) b |= 0x0040;   /* A: cross */
            if (w & 0x2000) b |= 0x0020;   /* B: circle */
            if (w & 0x4000) b |= 0x0080;   /* X: square */
            if (w & 0x8000) b |= 0x0010;   /* Y: triangle */
            if (xs.pad.bLeftTrigger > 30) b |= 0x0001;
            if (xs.pad.bRightTrigger > 30) b |= 0x0002;
            int lx = xs.pad.LX, ly = xs.pad.LY, rx = xs.pad.RX, ry = xs.pad.RY;
            if (lx > 8000 || lx < -8000) st[2] = (uint8_t)(128 + (lx >> 8));
            if (ly > 8000 || ly < -8000) st[3] = (uint8_t)(128 - (ly >> 8));
            if (rx > 8000 || rx < -8000 || ry > 8000 || ry < -8000) {
                st[0] = (uint8_t)(128 + (rx >> 8));
                st[1] = (uint8_t)(128 - (ry >> 8));
            }
            break;
        }
        if (!seen && s_xi_pad != 0xFFFFFFFFu) {
            padlog("pad: xinput pad %u lost", (unsigned)s_xi_pad);
            s_xi_pad = 0xFFFFFFFFu;
        }
    }
#endif
    if (k[SDL_SCANCODE_A]) st[2] = 0;
    if (k[SDL_SCANCODE_D]) st[2] = 255;
    if (k[SDL_SCANCODE_W]) st[3] = 0;
    if (k[SDL_SCANCODE_S]) st[3] = 255;
    static int script = -1;                   /* (a test's pads: not whoever is playing another game here) */
    if (script < 0) script = getenv("IW_PAD_SEQ") != NULL;
    if (script) b = 0, memset(st, 0x80, 4);
    uint32_t v;
    memcpy(&v, st, 4);
    s_sticks = v;
    s_buttons = b;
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
            else if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F && !e.key.repeat && !thor && !g_ses_typing)
                SDL_SetWindowFullscreen(s_top, !(SDL_GetWindowFlags(s_top) & SDL_WINDOW_FULLSCREEN));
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
        static int typing;
        if (typing != g_ses_typing) { typing = g_ses_typing; if (typing) SDL_StartTextInput(s_top); else SDL_StopTextInput(s_top); }
        static Uint64 last_hud;
        if (SDL_GetTicks() - last_hud > 100) { last_hud = SDL_GetTicks(); hud_draw(); }
        static const char *taps;   /* (tests) IW_TAPS="90:620:1000,...": seconds, x, y */
        if (!taps) taps = getenv("IW_TAPS") ? getenv("IW_TAPS") : "";
        double at;
        int tx, ty;
        if (sscanf(taps, "%lf:%d:%d", &at, &tx, &ty) == 3 && (double)(SDL_GetTicks() - t0) / 1000.0 >= at) {
            panel_touch(tx, ty);
            taps = strchr(taps, ',') ? strchr(taps, ',') + 1 : "";
        }
        thor_view_fit(mv, s_layer, THOR_TOP_W, THOR_TOP_H);
        Uint64 now = SDL_GetTicks();
        if (preview) demo((double)(now - t0) / 1000.0);
        if (quit_after > 0 && (double)(now - t0) / 1000.0 > quit_after) run = 0;
        if (s_shot && now - last_shot >= (Uint64)(shot_every * 1000.0)) {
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
    fflush(NULL);
    _exit(0);   /* (the game's threads never end) */
}

