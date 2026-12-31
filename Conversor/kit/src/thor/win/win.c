/* Windows: the POSIX functions of compat.h, and the game's picture in its window. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include "rt.h"

int thor_rename(const char *from, const char *to) { return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING) ? 0 : -1; }
int setenv(const char *name, const char *value, int over) { return !over && getenv(name) ? 0 : _putenv_s(name, value); }
long thor_pread(int fd, void *buf, size_t n, uint64_t off) {
    OVERLAPPED o = {.Offset = (DWORD)off, .OffsetHigh = (DWORD)(off >> 32)};
    DWORD got = 0;
    if (!ReadFile((HANDLE)_get_osfhandle(fd), buf, (DWORD)n, &got, &o) && GetLastError() != ERROR_HANDLE_EOF) return -1;
    return (long)got;
}
void plat_sleep_us(uint32_t us) {   /* (Sleep alone waits up to 15 ms more) */
    static __thread HANDLE t;
    if (!t) {
        t = CreateWaitableTimerExW(NULL, NULL, 2 /* high resolution */, TIMER_ALL_ACCESS);
        if (!t) t = CreateWaitableTimerW(NULL, TRUE, NULL);
        if (!t) t = INVALID_HANDLE_VALUE;
    }
    LARGE_INTEGER d = {.QuadPart = -10ll * us};
    if (t != INVALID_HANDLE_VALUE && SetWaitableTimer(t, &d, 0, NULL, NULL, FALSE)) WaitForSingleObject(t, INFINITE);
    else Sleep((us + 999) / 1000);
}

/* the picture's own window, inside the game's: as big as fits at 16:9, black around it */
void *thor_view_make(void *window) {
    return CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_DISABLED, 0, 0, 16, 9, (HWND)window, NULL, GetModuleHandleA(NULL), NULL);
}
void thor_view_fit(void *view, void *layer, int w, int h) {
    (void)layer;
    RECT r;
    HWND v = (HWND)view, p = GetParent(v);
    if (!GetClientRect(p, &r) || r.right < 16 || r.bottom < 9) return;
    int fw = r.right, fh = r.right * h / w;
    if (fh > r.bottom) { fh = r.bottom; fw = r.bottom * w / h; }
    RECT c;
    GetWindowRect(v, &c);
    MapWindowPoints(NULL, p, (POINT *)&c, 2);
    int x = (r.right - fw) / 2, y = (r.bottom - fh) / 2;
    if (c.left != x || c.top != y || c.right != x + fw || c.bottom != y + fh) SetWindowPos(v, NULL, x, y, fw, fh, SWP_NOZORDER | SWP_NOACTIVATE);
}
void thor_win_start(void) { timeBeginPeriod(1); }
int thor_win_chdir(const wchar_t *dir) { return SetCurrentDirectoryW(dir); }

/* A crash (the game closing by itself): where, noted in crash.txt beside log.txt, which the next start writes over.
   Added to, never written over; kernel32 only, the log's lock and the C library maybe the ones broken. */
static char s_crash_path[600];
static LONG WINAPI crash_note(EXCEPTION_POINTERS *x) {
    const EXCEPTION_RECORD *e = x->ExceptionRecord;
    const uintptr_t at = (uintptr_t)e->ExceptionAddress, base = (uintptr_t)GetModuleHandleA(NULL);
    HMODULE mod = NULL;
    char name[MAX_PATH] = "?", b[700];
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &mod))
        GetModuleFileNameA(mod, name, sizeof name);
    const char *tail = strrchr(name, '\\');
    int n = wsprintfA(b, "%04d-%02d-%02d %02d:%02d:%02d crash %08lx in %s+%08lx, thread %lu", t.wYear, t.wMonth, t.wDay,
                      t.wHour, t.wMinute, t.wSecond, e->ExceptionCode, tail ? tail + 1 : name,
                      (unsigned long)(at - (mod ? (uintptr_t)mod : base)), GetCurrentThreadId());
    if (e->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->NumberParameters >= 2) {
        const uintptr_t a = (uintptr_t)e->ExceptionInformation[1], ram = (uintptr_t)g_ram;
        n += wsprintfA(b + n, ", %s address %08lx%08lx", e->ExceptionInformation[0] ? "writing" : "reading",
                       (unsigned long)((uint64_t)a >> 32), (unsigned long)a);
        if (ram && a >= ram && a - ram < IW_RAM_SIZE)
            n += wsprintfA(b + n, " (game memory %08lx)", (unsigned long)(a - ram));
    }
    b[n++] = '\r', b[n++] = '\n';
    HANDLE f = CreateFileA(s_crash_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD done;
        WriteFile(f, b, (DWORD)n, &done, NULL);
        CloseHandle(f);
    }
    return EXCEPTION_CONTINUE_SEARCH;   /* (Windows' own report as before) */
}
void thor_crash_note_install(const char *dir) {
    snprintf(s_crash_path, sizeof s_crash_path, "%s/crash.txt", dir);
    SetUnhandledExceptionFilter(crash_note);
}
