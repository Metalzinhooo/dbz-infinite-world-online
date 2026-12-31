/* Platform layer shared by macOS and Android: threads, files, clock. From runtime/plat_host.c. */
#define _GNU_SOURCE
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#ifndef __SWITCH__
#include <sys/mman.h>
#endif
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
struct PlatThread { pthread_t t; void (*fn)(void *); void *arg; const char *name; };
#ifdef __SWITCH__
#include <switch.h>
#endif

static void *trampoline(void *p) {
    PlatThread *t = p;
    thor_thread_setup();
#ifdef __SWITCH__
    {   /* libnx starts every thread on the caller's core: the game, the GS and the renderer were sharing one.
           Any of the three a program gets, each with a home of its own (the game's thread stays on 0) */
        plat_thread_pin(t->name);
    }
#endif
    t->fn(t->arg);
    return NULL;
}

PlatThread *plat_thread_create(const char *name, void (*fn)(void *), void *arg, int stack_kb, int core) {
    (void)core;
    PlatThread *t = calloc(1, sizeof *t);
    t->fn = fn;
    t->arg = arg;
    t->name = name;   /* (all the names are literals) */
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, (size_t)(stack_kb < 1024 ? 1024 : stack_kb) * 1024);
    pthread_create(&t->t, &at, trampoline, t);
#if !defined __APPLE__ && !defined _WIN32 && !defined __SWITCH__
    pthread_setname_np(t->t, name);
#endif
    (void)name;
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
#ifdef __SWITCH__
/* where a thread lives (any of the three cores may take it when its own is busy), and who goes first: the sound and the
   net do little and wait for no one, the disc's watcher and the small pictures come after all */
void plat_thread_pin(const char *role) {
    static const struct { const char *who; int core, prio; } k[] = {
        {"game", 0, 0}, {"gs", 1, 0}, {"draw", 1, 0}, {"ui", 0, 0}, {"hand0", 1, 0}, {"hand1", 2, 0},
        {"audio", 2, 0x2b}, {"net", 0, 0x2c}, {"session", 2, 0}, {"preview", 2, 0},
    };
    int core = 2, prio = 0;
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(role, k[i].who)) core = k[i].core, prio = k[i].prio;
    const Result rc = svcSetThreadCoreMask(CUR_THREAD_HANDLE, core, 0x7);
    const Result rp = prio ? svcSetThreadPriority(CUR_THREAD_HANDLE, (u32)prio) : 0;
    rt_log("thread %s: core %d (%x, %x)", role, core, (unsigned)rc, (unsigned)rp);
}
#else
void plat_thread_pin(const char *role) { (void)role; }
#endif

static char s_data[512] = "data";
const char *plat_data_dir(void) { return s_data; }

static FILE *s_logf;
#ifdef __SWITCH__
static volatile int s_log_wet;
#endif
void plat_log_write(const char *s, size_t n) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "InfiniteWorld", "%.*s", (int)n, s);
#else
#ifndef __SWITCH__
    fwrite(s, 1, n, stdout);
    fflush(stdout);
#endif
#endif
    if (s_logf) {
        fwrite(s, 1, n, s_logf);
#ifdef __SWITCH__
        s_log_wet = 1;                                    /* (each writing to the card holds the game up: the menus' thread does it, plat_log_flush) */
#else
        fflush(s_logf);
#endif
    }
}
void plat_log_flush(void) {
#ifdef __SWITCH__
    if (s_logf && s_log_wet) s_log_wet = 0, fflush(s_logf);
#endif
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
#ifdef _WIN32
    thor_crash_note_install(s_data);
#endif
    rt_log("plat_init: data=%s", s_data);
}

void plat_present_text(void) { thor_fatal_text(); }
void plat_present_picture(const uint32_t *rgba, int w, int h) { (void)rgba; (void)w; (void)h; }
volatile uint8_t g_render_where;
volatile uint64_t g_gpu_lat_sum;   /* (plat_vita.c's: the GPU's latency, not measured here) */
volatile uint32_t g_gpu_lat_n, g_gpu_lat_max;

#ifdef __SWITCH__
#include <switch.h>
/* the PS2's 32 MB as part of the program itself: taken from the heap, a page of it turned up with no access in
   story mode (data abort at the same guest address every time). The watcher logs any page that stops being RW. */
static uint8_t s_guest[0x02000000] __attribute__((aligned(4096)));
static void *ram_watch(void *u) {
    (void)u;
    uintptr_t last = 0;
    for (;;) {
        const uintptr_t lo = (uintptr_t)s_guest, hi = lo + sizeof s_guest;
        for (uintptr_t at = lo; at < hi;) {
            MemoryInfo mi; u32 pi;
            if (R_FAILED(svcQueryMemory(&mi, &pi, at))) break;
            if (mi.perm != Perm_Rw && at != last) {
                last = at;
                rt_log("mem: guest %08x +%x perm=%x attr=%x type=%x", (unsigned)(at - lo), (unsigned)mi.size, (unsigned)mi.perm, (unsigned)mi.attr, (unsigned)mi.type);
            }
            at = mi.addr + mi.size;
        }
        usleep(200000);
    }
    return NULL;
}
#endif
void *plat_alloc_ram(size_t size) {
#ifdef __SWITCH__
    static int taken;
    if (size == sizeof s_guest && !taken) { pthread_t w; taken = 1; if (!pthread_create(&w, NULL, ram_watch, NULL)) pthread_detach(w); return s_guest; }
    size_t n = (size + 63) & ~(size_t)63;
    void *raw = malloc(n + 64 + sizeof(void *));
    if (!raw) return NULL;
    uintptr_t aligned = ((uintptr_t)raw + sizeof(void *) + 63) & ~(uintptr_t)63;
    ((void **)aligned)[-1] = raw;
    memset((void *)aligned, 0, n);
    return (void *)aligned;
#else
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
#endif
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
#ifdef __SWITCH__
/* art.c uses POSIX fd APIs for the disc image; route them to stdio on Switch
   because newlib pread/lseek/read are unreliable for large files on libnx. */
static FILE *s_disc_fp;
static int s_disc_fd = -1;
static FILE *disc_fp_for_fd(int fd) { return (fd == s_disc_fd && s_disc_fp) ? s_disc_fp : NULL; }
#endif
void *plat_file_open(const char *path) {
#ifdef __SWITCH__
    return fopen(path, "rb");
#else
    int fd = thor_open(path);
    if (fd < 0)
        return NULL;
    int *p = malloc(sizeof *p);
    *p = fd;
    return p;
#endif
}
long plat_file_pread(void *f, void *buf, size_t n, uint64_t off) {
#ifdef __SWITCH__
    FILE *fp = (FILE *)f;
    /* never read straight into the game's memory: while the file service holds the buffer its pages have no
       access, and the game thread touching one of them is a data abort (story mode) */
    static uint8_t bounce[0x40000] __attribute__((aligned(4096)));
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
    /* a film or a stage comes a few sectors at a time, one read after another: once they follow each other, a quarter
       of a megabyte is read at once and the next ones are served from it (each trip to the card costs more than its bytes) */
    static FILE *of; static uint64_t at, next; static size_t have;
    size_t got = 0;
    pthread_mutex_lock(&mx);
    if (of == fp && have && off >= at && off + n <= at + have) { memcpy(buf, bounce + (off - at), n), next = off + n; pthread_mutex_unlock(&mx); return (long)n; }
    if (of == fp && off == next && n <= sizeof bounce / 2 && fseeko(fp, (off_t)off, SEEK_SET) == 0) {
        at = off, have = 0;
        while (have < sizeof bounce) { const size_t r = fread(bounce + have, 1, sizeof bounce - have, fp); if (!r) break; have += r; }
        clearerr(fp);
        if (have >= n) { memcpy(buf, bounce, n), next = off + n; pthread_mutex_unlock(&mx); return (long)n; }
    }
    have = 0, of = fp, next = off + n;
    if (fseeko(fp, (off_t)off, SEEK_SET) != 0) { pthread_mutex_unlock(&mx); return -1; }
    while (got < n) {
        const size_t want = n - got < sizeof bounce ? n - got : sizeof bounce;
        size_t r = fread(bounce, 1, want, fp);
        if (r == 0) break;
        memcpy((uint8_t *)buf + got, bounce, r);
        got += r;
    }
    pthread_mutex_unlock(&mx);
    return (long)got;
#else
    return (long)pread(*(int *)f, buf, n, off);
#endif
}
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
#ifdef __SWITCH__
    fclose((FILE *)f);
#else
    close(*(int *)f);
    free(f);
#endif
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
