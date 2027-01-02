/* The real read_memory_now: system addresses are refused without being touched, everything else as before. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
static int real; static void say(const char *f, ...) { (void)f; }
static BOOL WINAPI real_read(HANDLE p, LPCVOID f, LPVOID t, SIZE_T n, SIZE_T *g) { (void)p; (void)f; (void)t; (void)n; if (g) *g = 0; real++; SetLastError(5); return FALSE; }
#define ReadProcessMemory real_read
#include "read_part.h"
#undef ReadProcessMemory
static int bad;
#define T(x) do { int k_ = !!(x); bad += !k_; if (!k_) printf("FAIL %s\n", #x); } while (0)
static void no(ULONG64 a, SIZE_T n) { char b[64]; SIZE_T g = 7; int w = real; SetLastError(0); T(!read_memory_now(GetCurrentProcess(), (void *)a, b, n, &g)); T(g == 0 && GetLastError() == ERROR_PARTIAL_COPY && real == w); }
static void other(ULONG64 a, SIZE_T n) { char b[64]; SIZE_T g = 7; int w = real; read_memory_now(GetCurrentProcess(), (void *)a, b, n, &g); T(real == w + 1); }
int main(void) {
    for (fast_reads = 0; fast_reads < 2; fast_reads++) {
        no(0x800020411, 8); no(0x800004000, 1); no(0x8001cffff, 1); no(0x7fffffffcULL, 8); no(0x80000010, 8); no(0x100400010, 8); no(0xffffffffffffffffULL, 8);
        other(0x10407F0000, 8); other(0x3F4CCCCD, 8); other(0x900000000, 8); other(0x7fffffff8ULL, 8); other(0x27, 8);
        SIZE_T g; char b[64]; int w = real; T(!read_memory_now((HANDLE)0x1234, (void *)0x800020411, b, 8, &g) && real == w + 1);
    }
    /* the game's own memory in the same places is still read */
    int placed = 0; fast_reads = 1;
    for (ULONG64 a = 0x90000000; a < 0x140000000 && placed < 4; a += 0x10000000) { char *m = VirtualAlloc((void *)a, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!m) continue; placed++; strcpy(m + 5, "skate"); char b[8]; SIZE_T g = 0; int w = real; T(read_memory_now(GetCurrentProcess(), m + 5, b, 6, &g) && g == 6 && !strcmp(b, "skate") && real == w); }
    T(placed); printf("%d own places read, %s\n", placed, bad ? "FAILED" : "ALL PASSED"); return bad;
}
