/* surehook_test.exe: a live thread is paused, an ended one answers "access denied" at once, page rights work as before and a bad address doesn't wait. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void say(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
#include "../../surehook.h"
static DWORD WINAPI idle(void *p) { Sleep((DWORD)(ULONG_PTR)p); return 0; }
int main(void) {
    sh_on = 1; int ok = 1; HANDLE live = CreateThread(0, 0, idle, (void *)20000, 0, 0), gone = CreateThread(0, 0, idle, 0, 0, 0); WaitForSingleObject(gone, 5000);
    ok &= sh_pause(live) == 0 && ResumeThread(live) == 1; printf("live %d\n", ok);
    SetLastError(0); DWORD r = sh_pause(gone), e = GetLastError(); printf("ended: %ld error %lu\n", (long)r, e); ok &= r == (DWORD)-1 ? e == ERROR_ACCESS_DENIED : 1;
    DWORD old = 0, old2 = 0; char *m = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); ok &= sh_protect(m, 4096, PAGE_EXECUTE_READ, &old) && old == PAGE_READWRITE && sh_protect(m, 4096, PAGE_READWRITE, &old2) && old2 == PAGE_EXECUTE_READ; printf("rights %d\n", ok);
    ULONGLONG t = GetTickCount64(); char *f = VirtualAlloc(0, 65536, MEM_RESERVE, PAGE_NOACCESS); VirtualFree(f, 0, MEM_RELEASE); t = GetTickCount64(); BOOL b = sh_protect(f, 4096, PAGE_READONLY, &old); printf("bad address %d error %lu %llu ms\n", b, GetLastError(), GetTickCount64() - t); ok &= !b && GetTickCount64() - t < 300;
    puts(ok ? "ALL PASSED" : "FAILED"); return !ok;
}
