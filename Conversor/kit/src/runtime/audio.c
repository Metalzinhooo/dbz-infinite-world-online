/* Sound output: one thread mixes every source (CRI's renderers, cri.c) into 48 kHz stereo grains and hands them
   to the platform, whose output call blocks until the grain is taken: that paces the mixer, and through the
   chunks the mixer gives back, the game's decoders. */
#include <string.h>
#include "rt.h"
#include "config.h"

#define RATE 48000
#define GRAIN 256

volatile int g_mute;                       /* (the app) not heard at all for now */
static void audio_thread(void *arg) {
    (void)arg;
    static int32_t acc[GRAIN * 2];
    static int16_t out[GRAIN * 2];
    float was[2] = {1, 1};
    if (plat_audio_open(RATE, GRAIN) != 0) {
        rt_log("audio: no sound output");
        return;
    }
    for (;;) {
        memset(acc, 0, sizeof acc);
        /* (the player's volumes, by their squares, as it is heard; a change is spread over the grain) */
        for (int k = 0; k < 2; k++) {
            float a = (float)g_cfg[CF_MASTER] / 20, b = (float)g_cfg[k ? CF_FX : CF_MUSIC] / 20, v = g_mute ? 0 : a * a * b * b;
            static int32_t part[GRAIN * 2];
            memset(part, 0, sizeof part);
            if (k) ams_mix(part, GRAIN);
            else cri_mix(part, GRAIN);
            for (int i = 0; i < GRAIN * 2; i++) acc[i] += v == 1 && was[k] == 1 ? part[i] : (int32_t)((float)part[i] * (was[k] + (v - was[k]) * (float)(i >> 1) / GRAIN));
            was[k] = v;
        }
        for (int i = 0; i < GRAIN * 2; i++) {
            int32_t v = acc[i];
            out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        plat_audio_output(out);
    }
}

void audio_init(void) {
    plat_thread_create("audio", audio_thread, NULL, 64, 0);
}
