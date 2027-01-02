/* Test builds only (-DSHARE): who uses the processor, in logs\share.txt. RESKATE_LOADER_SHARE = looks per second at every thread (default 20, 0 = off).
 * A thread found asleep at one place five times running is looked at every tenth time only, and counted ten times.
 * Each look pauses ONE thread for an instant and notes the module it stands in; nothing is allocated or written while it is paused.
 * A thread inside RADV or the system shows the place in winevulkan or ntdll it called from, so for those two the exact place is kept, and for
 * ntdll also the nearest module that called it. tools/share.py names the places, takes waiting out and adds it up per layer. */
#include <tlhelp32.h>
#define SA_TH 512
#define SA_KEY 16384
static struct { DWORD tid; HANDLE h; int seen, still; ULONG64 pc, sp; } sa_t[SA_TH];   /* still: looks in a row that found it asleep at one place */ static int sa_n;
static struct { ULONG64 lo, hi; char name[48]; int exact; } sa_m[256]; static int sa_mods, sa_nt;
static struct { DWORD tid; short mod, from; DWORD off, n; } sa_k[SA_KEY]; static HANDLE sa_file; static int sa_lost;
static void sa_say(const char *f, ...) { char b[400]; va_list a; DWORD w; va_start(a, f); int k = vsnprintf(b, sizeof b, f, a); va_end(a); if (k > (int)sizeof b - 1) k = sizeof b - 1; if (k > 0) WriteFile(sa_file, b, k, &w, NULL); }
static int sa_mod(ULONG64 p) { for (int i = 0; i < sa_mods; i++) if (p >= sa_m[i].lo && p < sa_m[i].hi) return i; return -1; }
static void sa_modules(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0); MODULEENTRY32 e; e.dwSize = sizeof e; if (s == INVALID_HANDLE_VALUE) return; sa_mods = 0; sa_nt = -1;
    if (Module32First(s, &e)) do { if (sa_mods == 256) break; int i = sa_mods++; sa_m[i].lo = (ULONG64)e.modBaseAddr; sa_m[i].hi = sa_m[i].lo + e.modBaseSize; snprintf(sa_m[i].name, 48, "%s", e.szModule);
        sa_m[i].exact = !_stricmp(e.szModule, "ntdll.dll") || !_stricmp(e.szModule, "winevulkan.dll"); if (!_stricmp(e.szModule, "ntdll.dll")) sa_nt = i; } while (Module32Next(s, &e));
    CloseHandle(s);
}
static void sa_threads(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 e; e.dwSize = sizeof e; DWORD me = GetCurrentProcessId(), self = GetCurrentThreadId(); if (s == INVALID_HANDLE_VALUE) return;
    for (int i = 0; i < sa_n; i++) sa_t[i].seen = 0;
    if (Thread32First(s, &e)) do { if (e.th32OwnerProcessID != me || e.th32ThreadID == self) continue; int i = 0; while (i < sa_n && sa_t[i].tid != e.th32ThreadID) i++;
        if (i == sa_n) { if (sa_n == SA_TH) continue; HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID); if (!h) continue; memset(&sa_t[sa_n], 0, sizeof sa_t[0]); sa_t[sa_n].tid = e.th32ThreadID; sa_t[sa_n++].h = h; }
        sa_t[i].seen = 1; } while (Thread32Next(s, &e));
    CloseHandle(s); for (int i = 0; i < sa_n; i++) if (!sa_t[i].seen) { CloseHandle(sa_t[i].h); sa_t[i--] = sa_t[--sa_n]; }
}
static void sa_add(DWORD tid, int mod, int from, DWORD off, int w) {
    unsigned h = (tid * 2654435761u) ^ ((unsigned)(mod + 1) * 40503u) ^ ((unsigned)(from + 1) * 9973u) ^ (off * 2246822519u); h ^= h >> 15;
    for (int q = 0; q < 64; q++) { int i = (h + q) % SA_KEY; if (!sa_k[i].n) { sa_k[i].tid = tid; sa_k[i].mod = mod; sa_k[i].from = from; sa_k[i].off = off; sa_k[i].n = w; return; }
        if (sa_k[i].tid == tid && sa_k[i].mod == mod && sa_k[i].from == from && sa_k[i].off == off) { sa_k[i].n += w; return; } } sa_lost++;
}
static void sa_names(void) { for (int i = 0; i < sa_n; i++) { PWSTR w = NULL; static HRESULT (WINAPI *get)(HANDLE, PWSTR *); if (!get) get = (void *)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "GetThreadDescription");
    if (get && SUCCEEDED(get(sa_t[i].h, &w)) && w) { if (*w) sa_say("T %lu %ls\n", sa_t[i].tid, w); LocalFree(w); } } }
static DWORD WINAPI sa_run(void *arg) {
    int rate = (int)(INT_PTR)arg; CONTEXT *c = _aligned_malloc(sizeof *c, 16); static ULONG64 st[256]; LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    for (;;) { sa_modules(); sa_threads(); memset(sa_k, 0, sizeof sa_k); sa_lost = 0; int rounds = 0, looks = 0, failed = 0; LONGLONG held = 0, work = 0; ULONG64 t0 = GetTickCount64(), now;
        while ((now = GetTickCount64()) - t0 < 10000) { LARGE_INTEGER r0, r1; QueryPerformanceCounter(&r0); if (rounds && rounds % (rate * 2) == 0) sa_threads();
            for (int k = 0; k < sa_n; k++) { HANDLE h = sa_t[k].h; SIZE_T got = 0; int w8 = sa_t[k].still >= 5 ? 10 : 1; if (w8 > 1 && (rounds + k) % 10) continue; QueryPerformanceCounter(&a); if (SuspendThread(h) == (DWORD)-1) { failed++; continue; }
                c->ContextFlags = CONTEXT_CONTROL; int ok = GetThreadContext(h, c), m = ok ? sa_mod(c->Rip) : -1;
                if (ok && m == sa_nt) ReadProcessMemory(GetCurrentProcess(), (void *)c->Rsp, st, sizeof st, &got);
                ResumeThread(h); QueryPerformanceCounter(&b); held += b.QuadPart - a.QuadPart; if (!ok) { failed++; continue; } looks++;
                if (m == sa_nt && c->Rip == sa_t[k].pc && c->Rsp == sa_t[k].sp) sa_t[k].still++; else sa_t[k].still = 0; sa_t[k].pc = c->Rip; sa_t[k].sp = c->Rsp;
                int from = -1; for (unsigned i = 0; i < got / 8 && from < 0; i++) { int q = sa_mod(st[i]); if (q >= 0 && q != sa_nt && _strnicmp(sa_m[q].name, "kernel", 6)) from = q; }
                sa_add(sa_t[k].tid, m, from, m >= 0 && sa_m[m].exact ? (DWORD)(c->Rip - sa_m[m].lo) : 0, w8); }
            rounds++; QueryPerformanceCounter(&r1); work += r1.QuadPart - r0.QuadPart; int rest = 1000 / rate - (int)((r1.QuadPart - r0.QuadPart) * 1000 / f.QuadPart); Sleep(rest > 1 ? rest : 1); }
        SYSTEMTIME w; GetLocalTime(&w); sa_say("\nW %02d:%02d:%02d ms %llu rounds %d threads %d looks %d failed %d lost %d held_us %.1f own_ms %.0f\n", w.wHour, w.wMinute, w.wSecond, now - t0, rounds, sa_n, looks, failed, sa_lost,
            looks ? held * 1e6 / f.QuadPart / looks : 0, work * 1e3 / f.QuadPart); sa_names();
        for (int i = 0; i < SA_KEY; i++) if (sa_k[i].n) sa_say("S %lu %s %lx %s %lu\n", sa_k[i].tid, sa_k[i].mod < 0 ? "?" : sa_m[sa_k[i].mod].name, sa_k[i].off, sa_k[i].from < 0 ? "-" : sa_m[sa_k[i].from].name, sa_k[i].n);
    } return 0;
}
static void sa_start(const wchar_t *file, int rate) { if (rate < 0) rate = 20; if (!rate) return; if (rate > 100) rate = 100;
    sa_file = CreateFileW(file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); if (sa_file != INVALID_HANDLE_VALUE) CloseHandle(CreateThread(NULL, 0, sa_run, (void *)(INT_PTR)rate, 0, NULL)); }
