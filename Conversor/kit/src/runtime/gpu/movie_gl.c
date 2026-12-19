/*
 * Movies, the player (see movie.h), on the render thread: it takes the game side's requests after drawing the
 * list of the frame they were made in, keeps the newest picture in a GL texture for the game's movie sprite, and
 * says where the playback is.
 *   Vita: sceAvPlayer (the hardware H.264 decoder) on the MP4 copy. Its pictures stay in the player's own
 *         buffers (YUV 4:2:0, sampled with the GPU's colour conversion, no copy); the sound goes out on its own
 *         port from a thread of its own. Physically contiguous memory for the pictures is left free for it by
 *         plat_gl_init.
 *   PC:   a stand-in that keeps time against the MP4's duration and shows a flat picture (host tests of the
 *         game side: start, end, subtitles, skipping).
 */
#include <stdlib.h>
#include <string.h>
#include "../rt.h"
#include "../movie.h"

#include <GLES2/gl2.h>

static unsigned s_taken;          /* the last request seq taken */
static uint64_t s_open_us;        /* when the current player was opened */

/* ------------------------------------------------------------------------------------------------ PC stand-in */
static int s_open, s_loop;
static uint32_t s_dur_ms;
static GLuint s_tex;

static uint32_t mp4_duration_ms(const char *path) {
    void *f = plat_file_open(path);
    if (!f)
        return 0;
    enum { N = 512 * 1024 };
    uint8_t *b = malloc(N);
    long n = b ? plat_file_pread(f, b, N, 0) : 0;
    plat_file_close(f);
    uint32_t ms = 0;
    for (long i = 4; i + 24 < n; i++)
        if (!memcmp(b + i, "mvhd", 4)) {
            const uint8_t *c = b + i + 4;
            uint32_t ts, du;
            if (c[0] == 1) {
                ts = (uint32_t)c[20] << 24 | c[21] << 16 | c[22] << 8 | c[23];
                du = (uint32_t)c[28] << 24 | c[29] << 16 | c[30] << 8 | c[31];
            } else {
                ts = (uint32_t)c[12] << 24 | c[13] << 16 | c[14] << 8 | c[15];
                du = (uint32_t)c[16] << 24 | c[17] << 16 | c[18] << 8 | c[19];
            }
            if (ts)
                ms = (uint32_t)((uint64_t)du * 1000 / ts);
            break;
        }
    free(b);
    return ms;
}

static void player_close(void) {
    s_open = 0;
    g_movie.have_frame = 0;
}

static int player_open(const char *path, int loop) {
    /* (IW_MOVIE_HD_FAIL=1, a test: a movies/hd copy cannot be played, as the Vita's r197e) */
    if (strstr(path, "/hd/") && getenv("IW_MOVIE_HD_FAIL") && atoi(getenv("IW_MOVIE_HD_FAIL"))) {
        rt_log("movie: %s: not played (IW_MOVIE_HD_FAIL)", path);
        return -1;
    }
    s_dur_ms = mp4_duration_ms(path);
    if (!s_dur_ms) {
        rt_log("movie: %s: no duration found", path);
        return -1;
    }
    if (!s_tex) {
        /* IW_MOVIE_STILL=file: a picture of the movie's size (RGBA, rows top first) shown for every movie */
        uint32_t px[4] = {0xFF603010u, 0xFF402008u, 0xFF402008u, 0xFF603010u};
        glGenTextures(1, &s_tex);
        glBindTexture(GL_TEXTURE_2D, s_tex);
        const char *still = getenv("IW_MOVIE_STILL");
        size_t n = (size_t)g_movie_w * (size_t)g_movie_h * 4;
        uint8_t *img = still ? malloc(n) : NULL;
        FILE *f = img ? fopen(still, "rb") : NULL;
        if (f && fread(img, 1, n, f) == n)
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_movie_w, g_movie_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img);
        else
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        if (f)
            fclose(f);
        free(img);
    }
    rt_log("movie: (PC stand-in: %u ms, no picture or sound)", s_dur_ms);
    s_open = 1;
    s_loop = loop;
    return 0;
}

void movie_render_begin(void) {
    if (!s_open)
        return;
    uint64_t t = (rt_now_us() - s_open_us) / 1000;
    if (t < 150)
        return;
    t -= 150;
    if (s_loop)
        t %= s_dur_ms;
    g_movie.have_frame = 1;
    g_movie.time_ms = (uint32_t)t;
    if (t >= s_dur_ms) {
        if (g_movie.state != MV_ENDED)
            rt_log("movie: the player finished");
        g_movie.state = MV_ENDED;
    } else
        g_movie.state = MV_PLAYING;
}

unsigned movie_gl_texture(void) { return s_open ? s_tex : 0; }

/* ------------------------------------------------------------------------------------------------ requests */
static int s_full;   /* the movie playing fills the screen (not one of the menus' previews, AFS0_*) */
int movie_gl_fullscreen(void) {
    int st = g_movie.state;
    return s_full && (st == MV_LOADING || st == MV_PLAYING);
}
void movie_render_end(unsigned list_frame) {
    if (g_movie.req_seq == s_taken)
        return;
    movie_lock();
    unsigned seq = g_movie.req_seq;
    if ((int)(list_frame - g_movie.req_frame) < 0) {
        movie_unlock();
        return;   /* made while a later frame was being recorded: after that frame's list */
    }
    int play = g_movie.req_play, loop = g_movie.req_loop;
    char path[256];
    memcpy(path, g_movie.req_path, sizeof path);
    path[sizeof path - 1] = 0;
    movie_unlock();
    s_taken = seq;
    player_close();
    g_movie.have_frame = 0;
    g_movie.time_ms = 0;
    {
        const char *base = path;
        for (const char *q = path; *q; q++)
            if (*q == '/' || *q == '\\' || *q == ':')
                base = q + 1;
        s_full = play && strncmp(base, "AFS0_", 5) != 0;
    }
    if (play) {
        s_open_us = rt_now_us();
        g_movie.state = MV_LOADING;
        if (player_open(path, loop) != 0)
            g_movie.state = MV_FAILED;
    } else
        g_movie.state = MV_IDLE;
    __sync_synchronize();
    g_movie.done_seq = seq;
}
