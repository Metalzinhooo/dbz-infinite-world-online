/* Platform layer shared by macOS and Android: threads, files, clock. From runtime/plat_host.c. */
#define _GNU_SOURCE
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "rt.h"
#include "thor.h"
#ifdef __x86_64__
#include <xmmintrin.h>
#endif
#ifdef __ANDROID__
#include <android/log.h>
#endif

struct PlatMutex { pthread_mutex_t m; };
struct PlatCond { pthread_cond_t c; };
struct PlatThread { pthread_t t; void (*fn)(void *); void *arg; };

static void *trampoline(void *p) {
    PlatThread *t = p;
    thor_thread_setup();
    t->fn(t->arg);
    return NULL;
}

PlatThread *plat_thread_create(const char *name, void (*fn)(void *), void *arg, int stack_kb, int core) {
    (void)core;
    PlatThread *t = calloc(1, sizeof *t);
    t->fn = fn;
    t->arg = arg;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, (size_t)(stack_kb < 1024 ? 1024 : stack_kb) * 1024);
    pthread_create(&t->t, &at, trampoline, t);
#if !defined __APPLE__ && !defined _WIN32
    pthread_setname_np(t->t, name);
#endif
    return t;
}

PlatMutex *plat_mutex_create(void) {
    PlatMutex *m = calloc(1, sizeof *m);
    pthread_mutex_init(&m->m, NULL);
    return m;
}
void plat_mutex_lock(PlatMutex *m) { pthread_mutex_lock(&m->m); }
void plat_mutex_unlock(PlatMutex *m) { pthread_mutex_unlock(&m->m); }
PlatCond *plat_cond_create(void) {
    PlatCond *c = calloc(1, sizeof *c);
    pthread_cond_init(&c->c, NULL);
    return c;
}
void plat_cond_wait(PlatCond *c, PlatMutex *m) { pthread_cond_wait(&c->c, &m->m); }
int plat_cond_timedwait_us(PlatCond *c, PlatMutex *m, uint32_t us) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)(us % 1000000) * 1000;
    ts.tv_sec += us / 1000000 + ts.tv_nsec / 1000000000;
    ts.tv_nsec %= 1000000000;
    return pthread_cond_timedwait(&c->c, &m->m, &ts) == ETIMEDOUT;
}
void plat_cond_signal(PlatCond *c) { pthread_cond_signal(&c->c); }
void plat_cond_broadcast(PlatCond *c) { pthread_cond_broadcast(&c->c); }

volatile uint64_t g_plat_vblank_us;   /* (no display to follow on the PC: 0) */
uint64_t plat_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint32_t)ts.tv_nsec / 1000u;   /* (32-bit: the ARM model's threads called the C
                                                                               library's 64-bit division here; the Vita's clock is in us) */
}
#ifndef _WIN32   /* (win/win.c) */
void plat_sleep_us(uint32_t us) { usleep(us); }
#endif
void plat_copy(void *dst, const void *src, size_t n) { memcpy(dst, src, n); }
void plat_thread_pin(const char *role) { (void)role; }

static char s_data[512] = "data";
const char *plat_data_dir(void) { return s_data; }

static FILE *s_logf;
void plat_log_flush(void) {}
void plat_log_write(const char *s, size_t n) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "InfiniteWorld", "%.*s", (int)n, s);
#else
    fwrite(s, 1, n, stdout);
    fflush(stdout);
#endif
    if (s_logf) {
        fwrite(s, 1, n, s_logf);
        fflush(s_logf);
    }
}

int plat_vsync_report(char *buf, int n, uint64_t wall_us) { (void)buf; (void)n; (void)wall_us; return 0; }
void plat_startup_report(void) {}
void plat_init(void) {
    setenv("BT3_GS", "gpu", 0);   /* the GPU draws (runtime/gpu/gs_gles.c), as on the Vita */
    const char *d = getenv("IW_DATA");
    if (d)
        snprintf(s_data, sizeof s_data, "%s", d);
    mkdir(s_data, 0755);
    char p[600];
    snprintf(p, sizeof p, "%s/log.txt", s_data);
    s_logf = fopen(p, "w");
}

void plat_present_text(void) { thor_fatal_text(); }
void plat_present_picture(const uint32_t *rgba, int w, int h) { (void)rgba; (void)w; (void)h; }
volatile uint8_t g_render_where;
volatile uint64_t g_gpu_lat_sum;   /* (plat_vita.c's: the GPU's latency, not measured here) */
volatile uint32_t g_gpu_lat_n, g_gpu_lat_max;

void *plat_alloc_ram(size_t size) {
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}

int g_thor_disc = -1;
int thor_open(const char *path) {
    size_t n = strlen(path);
    if (g_thor_disc >= 0 && n > 9 && !strcmp(path + n - 9, "/disc.iso")) return dup(g_thor_disc);
    #ifdef _WIN32
    return open(path, O_RDONLY | O_BINARY);
#else
    return open(path, O_RDONLY);
#endif
}
void *plat_file_open(const char *path) {
    int fd = thor_open(path);
    if (fd < 0)
        return NULL;
    int *p = malloc(sizeof *p);
    *p = fd;
    return p;
}
long plat_file_pread(void *f, void *buf, size_t n, uint64_t off) { return (long)pread(*(int *)f, buf, n, off); }
int plat_list_dir(const char *dir, int (*cb)(const char *name, uint64_t size, int is_dir, void *u), void *u) {
    DIR *d = opendir(dir);
    if (!d)
        return -1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        char p[1024];
        struct stat st;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &st) != 0)
            continue;
        if (cb(e->d_name, (uint64_t)st.st_size, S_ISDIR(st.st_mode), u))
            break;
    }
    closedir(d);
    return 0;
}
void plat_file_close(void *f) {
    close(*(int *)f);
    free(f);
}


/* flush denormals to zero, as the PS2 and the Vita's NEON do */
void thor_thread_setup(void) {
#ifdef __aarch64__
    uint64_t v;
    __asm__ volatile("mrs %0, fpcr" : "=r"(v));
    __asm__ volatile("msr fpcr, %0" : : "r"(v | (1ull << 24)));
#elif defined __x86_64__
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
}
/* measurements the Vita makes and we do not */
int plat_cpu_report(char *b, int n, uint64_t w) { (void)b; (void)n; (void)w; return 0; }
void plat_ab_apply(uint32_t m) { (void)m; }
void plat_pmon_thread(int w) { (void)w; }
void plat_pmon_tick(int w) { (void)w; }
void plat_pmon_report(double s) { (void)s; }
void plat_pgo_tick(void) {}
void plat_memstats_report(void) {}
