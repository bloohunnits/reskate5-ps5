/* Test builds only (-DLOADPROF): which code is busy, 2 s at a time, in logs\loadprof.txt. The three busiest threads are paused for an
 * instant about 60 times a second and where they are is counted: the module and place, and the nearest callers found on the stack. */
#include <tlhelp32.h>
#define LP_TH 256
#define LP_SAMP 24000
struct lp_s { DWORD tid; ULONG64 pc, call[5]; };
static HANDLE lp_file; static struct { DWORD tid; ULONG64 cpu, d; HANDLE h; int seen; } lp_t[LP_TH]; static int lp_n; static struct lp_s lp_s[LP_SAMP];
static ULONG64 lp_lo[2], lp_hi[2];
static void lp_say(const char *f, ...) { char b[1200]; va_list a; DWORD w; va_start(a, f); int k = vsnprintf(b, 1190, f, a); va_end(a); if (k > 1190) k = 1190; if (k > 0) WriteFile(lp_file, b, k, &w, NULL); }
static int lp_ours(ULONG64 p) { return (p >= lp_lo[0] && p < lp_hi[0]) || (p >= lp_lo[1] && p < lp_hi[1]); }
static void lp_threads(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 e; e.dwSize = sizeof e; DWORD me = GetCurrentProcessId(), self = GetCurrentThreadId();
    for (int i = 0; i < lp_n; i++) lp_t[i].seen = 0;
    if (s != INVALID_HANDLE_VALUE) { if (Thread32First(s, &e)) do { if (e.th32OwnerProcessID != me || e.th32ThreadID == self) continue; int i = 0; while (i < lp_n && lp_t[i].tid != e.th32ThreadID) i++;
        if (i == lp_n) { if (lp_n == LP_TH) continue; HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID); if (!h) continue; lp_t[i].tid = e.th32ThreadID; lp_t[i].h = h; lp_t[i].cpu = 0; lp_n++; }
        lp_t[i].seen = 1; } while (Thread32Next(s, &e)); CloseHandle(s); }
    for (int i = 0; i < lp_n; i++) if (!lp_t[i].seen) { CloseHandle(lp_t[i].h); lp_t[i--] = lp_t[--lp_n]; }
    for (int i = 0; i < lp_n; i++) { FILETIME c, x, k, u; ULONG64 v = 0; if (GetThreadTimes(lp_t[i].h, &c, &x, &k, &u)) v = (((ULONG64)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONG64)u.dwHighDateTime << 32) | u.dwLowDateTime); lp_t[i].d = lp_t[i].cpu ? v - lp_t[i].cpu : 0; lp_t[i].cpu = v; }
}
static void lp_name(ULONG64 p, char *o, int n) { HMODULE m = NULL; wchar_t w[300], *b = w; if (p && GetModuleHandleExW(6, (LPCWSTR)p, &m) && GetModuleFileNameW(m, w, 300)) { for (wchar_t *q = w; *q; q++) if (*q == '\\') b = q + 1; snprintf(o, n, "%.14ls+%llx", b, p - (ULONG64)m); } else snprintf(o, n, "?%llx", p); }
static int lp_cmp(const void *a, const void *b) { const struct lp_s *x = a, *y = b; if (x->tid != y->tid) return x->tid < y->tid ? -1 : 1; for (int q = -1; q < 3; q++) { ULONG64 m = q < 0 ? x->pc : x->call[q], n = q < 0 ? y->pc : y->call[q]; if (m != n) return m < n ? -1 : 1; } return 0; }
/* Every thread, about 50 times a second. Busy = not standing in ntdll or the system. One line for each busy place, and for each thread's commonest waiting place. */
static DWORD WINAPI lp_run(void *arg) { (void)arg; HMODULE g = GetModuleHandleW(NULL), nt = GetModuleHandleW(L"ntdll.dll"); CONTEXT *c = _aligned_malloc(sizeof *c, 16); int mine = 0;
    ULONG64 n0 = (ULONG64)nt, n1 = n0 + ((IMAGE_NT_HEADERS64 *)((char *)nt + ((IMAGE_DOS_HEADER *)nt)->e_lfanew))->OptionalHeader.SizeOfImage; Sleep(8000);
    for (;;) { HMODULE r = GetModuleHandleW(L"ReSkate.dll"); if (r && !mine) { HMODULE m[2] = {g, r}; for (int i = 0; i < 2; i++) { lp_lo[i] = (ULONG64)m[i] + 0x1000; lp_hi[i] = (ULONG64)m[i] + ((IMAGE_NT_HEADERS64 *)((char *)m[i] + ((IMAGE_DOS_HEADER *)m[i])->e_lfanew))->OptionalHeader.SizeOfImage; } mine = 1; }
        lp_threads(); SYSTEMTIME w; GetLocalTime(&w); int n = 0, rounds = 0; ULONG64 t0 = GetTickCount64();
        while (GetTickCount64() - t0 < 2000) { rounds++; for (int k = 0; k < lp_n && n < LP_SAMP; k++) { HANDLE h = lp_t[k].h; struct lp_s *s = lp_s + n; memset(s, 0, sizeof *s); ULONG64 st[200]; SIZE_T got = 0;
                if (SuspendThread(h) == (DWORD)-1) continue; c->ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; int ok = GetThreadContext(h, c); if (ok) ReadProcessMemory(GetCurrentProcess(), (void *)c->Rsp, st, sizeof st, &got); ResumeThread(h);
                if (!ok) continue; s->tid = lp_t[k].tid; s->pc = c->Rip; if (!(s->pc >= n0 && s->pc < n1)) s->pc &= ~0xffULL; int q = 0; for (unsigned i = 0; i < got / 8 && q < 5; i++) if (lp_ours(st[i])) s->call[q++] = st[i]; n++; } Sleep(18); }
        qsort(lp_s, n, sizeof *lp_s, lp_cmp); lp_say("\n%02d:%02d:%02d threads %d, %d looks\n", w.wHour, w.wMinute, w.wSecond, lp_n, rounds);
        for (int i = 0, j; i < n; i = j) { for (j = i + 1; j < n && !lp_cmp(lp_s + i, lp_s + j); j++) { } int pc = (j - i) * 100 / (rounds ? rounds : 1), wait = (lp_s[i].pc >= n0 && lp_s[i].pc < n1) || lp_s[i].pc >> 40; if (pc < (wait ? 30 : 4)) continue;
            char a[80]; lp_name(lp_s[i].pc, a, 80); lp_say(" %s %4lu %3d%% %s", wait ? "wait" : "BUSY", lp_s[i].tid, pc, a); for (int q = 0; q < 4; q++) if (lp_s[i].call[q]) { lp_name(lp_s[i].call[q], a, 80); lp_say(" < %s", a); } lp_say("\n"); }
    } return 0; }
/* Every file read of the game: when, how long the call took, size, place in the file, file. Written by its own thread to logs\loadreads.txt. */
struct lr_s { double t; float ms; DWORD tid, size, st; HANDLE f, ev; LONGLONG at; }; static struct lr_s *lr; static volatile LONG lr_n; static LONG lr_done; static LARGE_INTEGER lr_f;
typedef LONG (WINAPI *LRF)(HANDLE, HANDLE, void *, void *, ULONG_PTR *, void *, ULONG, LARGE_INTEGER *, ULONG *); static LRF lr_real;
static double lr_now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * 1e3 / lr_f.QuadPart; }
static LONG WINAPI lr_my(HANDLE f, HANDLE e, void *a, void *c, ULONG_PTR *io, void *b, ULONG n, LARGE_INTEGER *at, ULONG *k) {
    double t = lr_now(); LONG r = lr_real(f, e, a, c, io, b, n, at, k); LONG i = InterlockedIncrement(&lr_n) - 1;
    if (i < 400000) { struct lr_s *s = lr + i; s->ms = (float)(lr_now() - t); s->tid = GetCurrentThreadId(); s->size = n; s->st = r; s->f = f; s->ev = e; s->at = at ? at->QuadPart : -1; s->t = t; } return r; }
static DWORD WINAPI lr_run(void *dir) { wchar_t p[4300]; _snwprintf(p, 4300, L"%ls\\loadreads.txt", (wchar_t *)dir); HANDLE o = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); SYSTEMTIME w; GetLocalTime(&w); char b[1400]; DWORD k; int z = snprintf(b, 200, "start %02d:%02d:%02d.%03d = %.1f\n", w.wHour, w.wMinute, w.wSecond, w.wMilliseconds, lr_now()); WriteFile(o, b, z, &k, NULL);
    for (;;) { Sleep(500); LONG n = lr_n; if (n > 400000) n = 400000; for (; lr_done < n; lr_done++) { struct lr_s *s = lr + lr_done; if (!s->t) break; wchar_t nm[600] = L"?"; GetFinalPathNameByHandleW(s->f, nm, 599, 0); nm[599] = 0; int l = lstrlenW(nm); z = snprintf(b, 1300, "%.2f %.2f %lu %lu %lx %lld %d %ls\n", s->t, s->ms, s->tid, s->size, s->st, s->at, s->ev != NULL, nm + (l > 70 ? l - 70 : 0)); if (z > 0) WriteFile(o, b, z, &k, NULL); } } return 0; }
static void lr_start(const wchar_t *dir) { static wchar_t d[4300]; lstrcpynW(d, dir, 4300); QueryPerformanceFrequency(&lr_f); BYTE *f = (BYTE *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtReadFile"); DWORD old; if (!f || f[0] != 0x4c || f[1] != 0x8b || f[2] != 0xd1) { say("read hook: other bytes"); return; }
    BYTE *t = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); memcpy(t, f, 32); lr_real = (LRF)t; lr = VirtualAlloc(NULL, 400000 * sizeof *lr, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    BYTE j[12] = {0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0}; void *m = lr_my; memcpy(j + 2, &m, 8); VirtualProtect(f, 12, PAGE_EXECUTE_READWRITE, &old); memcpy(f, j, 12); VirtualProtect(f, 12, old, &old); CloseHandle(CreateThread(NULL, 0, lr_run, d, 0, NULL)); say("read hook on"); }
/* Every pipeline (shader set) the game makes: when, how long, which thread, which call. logs\loadpipes.txt. */
struct lg_s { double t; float ms; DWORD tid; int kind; HRESULT r; }; static struct lg_s lg[60000]; static volatile LONG lg_n; static const char *lg_kind[] = {"graphics", "compute", "stream", "lib-graphics", "lib-compute", "lib-stream", "library", "root"};
static void lg_add(double t, int kind, HRESULT r) { LONG i = InterlockedIncrement(&lg_n) - 1; if (i < 60000) { lg[i].ms = (float)(lr_now() - t); lg[i].tid = GetCurrentThreadId(); lg[i].kind = kind; lg[i].r = r; lg[i].t = t; } }
static HRESULT (STDMETHODCALLTYPE *lg_g)(void *, const void *, REFIID, void **), (STDMETHODCALLTYPE *lg_c)(void *, const void *, REFIID, void **), (STDMETHODCALLTYPE *lg_s2)(void *, const void *, REFIID, void **),
    (STDMETHODCALLTYPE *lg_lib)(void *, const void *, SIZE_T, REFIID, void **), (STDMETHODCALLTYPE *lg_lg)(void *, LPCWSTR, const void *, REFIID, void **), (STDMETHODCALLTYPE *lg_lc)(void *, LPCWSTR, const void *, REFIID, void **), (STDMETHODCALLTYPE *lg_ls)(void *, LPCWSTR, const void *, REFIID, void **), (STDMETHODCALLTYPE *lg_root)(void *, UINT, const void *, SIZE_T, REFIID, void **);
#define LG(name, real, k) static HRESULT STDMETHODCALLTYPE name(void *o, const void *d, REFIID i, void **out) { double t = lr_now(); HRESULT r = real(o, d, i, out); lg_add(t, k, r); return r; }
LG(lg_mg, lg_g, 0) LG(lg_mc, lg_c, 1) LG(lg_ms, lg_s2, 2)
#define LL(name, real, k) static HRESULT STDMETHODCALLTYPE name(void *o, LPCWSTR n, const void *d, REFIID i, void **out) { double t = lr_now(); HRESULT r = real(o, n, d, i, out); lg_add(t, k, r); return r; }
LL(lg_mlg, lg_lg, 3) LL(lg_mlc, lg_lc, 4) LL(lg_mls, lg_ls, 5)
static HRESULT STDMETHODCALLTYPE lg_mroot(void *o, UINT n, const void *b, SIZE_T z, REFIID i, void **out) { double t = lr_now(); HRESULT r = lg_root(o, n, b, z, i, out); lg_add(t, 7, r); return r; }
static void **lg_own(void *o) { void **v = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); SIZE_T g; if (!v || !ReadProcessMemory(GetCurrentProcess(), *(void ***)o, v, 110 * 8, &g)) return *(void ***)o; *(void ***)o = v; return v; }   /* this object's own copy of its table */
static HRESULT STDMETHODCALLTYPE lg_mlib(void *o, const void *b, SIZE_T z, REFIID i, void **out) { double t = lr_now(); HRESULT r = lg_lib(o, b, z, i, out); lg_add(t, 6, r); if (SUCCEEDED(r) && out && *out) { void **v = lg_own(*out); ID3D12PipelineLibrary1 *l1 = NULL;
    p_slot(v, offsetof(ID3D12PipelineLibraryVtbl, LoadGraphicsPipeline) / 8, lg_mlg, (void **)&lg_lg); p_slot(v, offsetof(ID3D12PipelineLibraryVtbl, LoadComputePipeline) / 8, lg_mlc, (void **)&lg_lc);
    if (SUCCEEDED(((IUnknown *)*out)->lpVtbl->QueryInterface((IUnknown *)*out, &IID_ID3D12PipelineLibrary1, (void **)&l1)) && l1) p_slot(*(void ***)l1, offsetof(ID3D12PipelineLibrary1Vtbl, LoadPipeline) / 8, lg_mls, (void **)&lg_ls); } return r; }
static void lg_hook(void *dev) { void **v = lg_own(dev); p_slot(v, offsetof(ID3D12DeviceVtbl, CreateGraphicsPipelineState) / 8, lg_mg, (void **)&lg_g); p_slot(v, offsetof(ID3D12DeviceVtbl, CreateComputePipelineState) / 8, lg_mc, (void **)&lg_c); p_slot(v, offsetof(ID3D12DeviceVtbl, CreateRootSignature) / 8, lg_mroot, (void **)&lg_root);
    ID3D12Device2 *d2 = NULL; if (SUCCEEDED(((IUnknown *)dev)->lpVtbl->QueryInterface((IUnknown *)dev, &IID_ID3D12Device2, (void **)&d2)) && d2) { v = (void *)d2 == dev ? *(void ***)d2 : lg_own(d2); p_slot(v, offsetof(ID3D12Device2Vtbl, CreatePipelineState) / 8, lg_ms, (void **)&lg_s2); p_slot(v, offsetof(ID3D12Device2Vtbl, CreatePipelineLibrary) / 8, lg_mlib, (void **)&lg_lib); } say("pipeline hook on: %p %p", lg_g, lg_s2); }
static DWORD WINAPI lg_run(void *dir) { wchar_t p[4300]; _snwprintf(p, 4300, L"%ls\\loadpipes.txt", (wchar_t *)dir); HANDLE o = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); SYSTEMTIME w; GetLocalTime(&w); char b[300]; DWORD k; int z = snprintf(b, 200, "start %02d:%02d:%02d.%03d = %.1f\n", w.wHour, w.wMinute, w.wSecond, w.wMilliseconds, lr_now()); WriteFile(o, b, z, &k, NULL); LONG done = 0; int on = 0;
    for (;;) { if (!on && cv_q) { ID3D12Device *d = NULL; if (SUCCEEDED(ID3D12CommandQueue_GetDevice(cv_q, &IID_ID3D12Device, (void **)&d)) && d) { lg_hook(d); on = 1; } }
        Sleep(on ? 200 : 5); LONG n = lg_n; if (n > 60000) n = 60000; for (; done < n && lg[done].t; done++) { z = snprintf(b, 300, "%.2f %.2f %lu %s %lx\n", lg[done].t, lg[done].ms, lg[done].tid, lg_kind[lg[done].kind], lg[done].r); WriteFile(o, b, z, &k, NULL); } } return 0; }
static void lp_start(const wchar_t *dir) { lr_start(dir); { static wchar_t d[4300]; lstrcpynW(d, dir, 4300); CloseHandle(CreateThread(NULL, 0, lg_run, d, 0, NULL)); } wchar_t p[4300]; _snwprintf(p, 4300, L"%ls\\loadprof.txt", dir); lp_file = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(CreateThread(NULL, 0, lp_run, NULL, 0, NULL)); }
