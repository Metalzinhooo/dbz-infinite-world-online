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
