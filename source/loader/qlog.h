/* Test builds only (-DQLOG), made for the PS5: how full the queue of finished frames is. Reads no input, copies no picture.
 * Every 10 s, logs\qlog.txt gets: frames, time inside Present (long = the queue is full), and Present -> "done" (from the queue handle, which the game never waits on). */
#define COBJMACROS
#define CINTERFACE
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
static HANDLE q_file = INVALID_HANDLE_VALUE, q_handle; static LARGE_INTEGER q_f;
static void q_say(const char *fmt, ...) { char l[900]; va_list a; DWORD n; SYSTEMTIME w; GetLocalTime(&w); int k = snprintf(l, 40, "%02d:%02d:%02d.%03d ", w.wHour, w.wMinute, w.wSecond, w.wMilliseconds);
    va_start(a, fmt); k += vsnprintf(l + k, 840, fmt, a); va_end(a); if (k > 890) k = 890; l[k++] = '\n'; WriteFile(q_file, l, k, &n, NULL); }
static double q_now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * 1e3 / q_f.QuadPart; }
static HRESULT (STDMETHODCALLTYPE *q_present)(IDXGISwapChain3 *, UINT, UINT); static HRESULT (STDMETHODCALLTYPE *q_present1)(IDXGISwapChain3 *, UINT, UINT, const DXGI_PRESENT_PARAMETERS *);
static HANDLE (STDMETHODCALLTYPE *q_waitable)(IDXGISwapChain3 *); static HRESULT (STDMETHODCALLTYPE *q_cswh)(IDXGIFactory2 *, IUnknown *, HWND, const DXGI_SWAP_CHAIN_DESC1 *, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *, IDXGIOutput *, IDXGISwapChain1 **);
static void q_slot(void **v, int i, void *with, void **old) { DWORD o; if (v[i] == with) return; *old = v[i]; VirtualProtect(v + i, 8, PAGE_READWRITE, &o); v[i] = with; VirtualProtect(v + i, 8, o, &o); }
static void q_extra(void); static double q_sent[256]; static volatile LONG q_sent_n, q_done_n; static double q_done_sum; static volatile LONG q_done_c; static double q_lag_min = 1e9, q_lag_max; static volatile double *q_lag_p;
static DWORD WINAPI q_drain(void *h) { LONG spare = 0; while (WaitForSingleObject(h, 0) == WAIT_OBJECT_0) spare++; q_done_n = q_sent_n; q_say("queue handle: %ld spare at start", spare);
    for (;;) { if (WaitForSingleObject(h, 2000) != WAIT_OBJECT_0) continue; double t = q_now(); LONG i = q_done_n; if (i >= q_sent_n) continue; q_done_n = i + 1; double g = t - q_sent[i & 255]; q_done_sum += g; if (g < q_lag_min) q_lag_min = g; if (g > q_lag_max) q_lag_max = g; if (q_lag_p) *q_lag_p += (g - *q_lag_p) * .1; InterlockedIncrement(&q_done_c); } return 0; }
static HANDLE STDMETHODCALLTYPE q_my_waitable(IDXGISwapChain3 *s) { HANDLE h = q_waitable(s), d = NULL; if (!q_handle && DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) { q_handle = d; CloseHandle(CreateThread(NULL, 0, q_drain, d, 0, NULL)); } return h; }
static void q_frame(double before, double after, UINT sync, UINT flags) { static double since, last, in, in_max, gap_max, gap2; static int n, blocked, slow, sk; static char when[300]; if (!since) { since = last = before; return; }
    double g = before - last, p = after - before; last = before; n++; in += p; if (p > in_max) in_max = p; if (p > 1) blocked++; if (g > gap_max) gap_max = g; if (g > 25) { if (slow < 12) sk += snprintf(when + sk, sizeof when - sk, " %.0f(%.0f)", before - since, g); slow++; } gap2 += (g - 16.683) * (g - 16.683);
    if (before - since >= 10000) { LONG c = q_done_c; q_say("frames %.2f/s | Present %.2f ms avg, %.1f max, over 1 ms in %d of %d | Present to done %.2f ms, behind %ld | longest gap %.1f, gaps over 25 ms %d | lag %.0f to %.0f | hitches at ms (length):%s", n * 1e3 / (before - since), in / n, in_max, blocked, n, c ? q_done_sum / c : -1., q_sent_n - q_done_n, gap_max, slow, q_lag_min, q_lag_max, when);
        since = before; n = blocked = slow = 0; in = in_max = gap_max = gap2 = 0; q_done_sum = 0; q_done_c = 0; q_lag_min = 1e9; q_lag_max = 0; sk = 0; when[0] = 0; q_extra(); (void)sync; (void)flags; } }
/* The pace: right after Present, wait so the game stays just under the TV's 59.94 Hz: 16.697 ms a frame, 16.85 while finished frames are piled up.
 * One late frame is caught up. Nothing happens when the game runs slower, or aims above 60. Test build: 30 s off, 60 s on. */
static int pace_us, pace_mode; static HANDLE pace_timer; static volatile LONG main_naps; static volatile double q_lag = 10; static DWORD render_tid, main_tid, update_tid;
static double q_step(void) { static int piled; if (q_lag > 15) piled = 1; else if (q_lag < 12) piled = 0; return piled ? 16.85 : 16.697; }
static BOOL WINAPI q_main_timer(HANDLE h, const LARGE_INTEGER *due, LONG period, PTIMERAPCROUTINE r, LPVOID a, BOOL resume) {
    if (!period && due && due->QuadPart < 0 && due->QuadPart > -170000 && due->QuadPart != -40000) { InterlockedIncrement(&main_naps); main_tid = GetCurrentThreadId(); }
    return SetWaitableTimer(h, due, period, r, a, resume); }
static void q_pace(void) { static double next, flip, last, gap = 16.7; double t = q_now(); render_tid = GetCurrentThreadId(); if (pace_us <= 0) return;
    if (!flip) flip = t; if (t - flip >= (pace_mode ? 60000 : 30000)) { flip = t; pace_mode = !pace_mode; next = 0; q_say("PACE %s", pace_mode ? "ON" : "OFF"); }
    if (last && t - last < 100) gap += (t - last - gap) * .05; last = t; if (!pace_mode || gap < 15.5) { next = 0; return; }
    double step = q_step(); if (!next || t > next + step) { next = t + step; return; } double left = next - t; next += step; if (left <= 0) return;
    if (!pace_timer) pace_timer = CreateWaitableTimerExW(NULL, NULL, 2 /* high resolution */, TIMER_ALL_ACCESS);
    if (left > .5 && pace_timer) { LARGE_INTEGER d; d.QuadPart = -(LONGLONG)((left - .4) * 1e4); if (SetWaitableTimer(pace_timer, &d, 0, NULL, NULL, FALSE)) WaitForSingleObject(pace_timer, 30); }
    while (q_now() < t + left) YieldProcessor(); }
/* Suspects for the hitch, timed: calls over 2 ms are noted. */
typedef struct { const char *name; volatile LONG n, slow; double sum, max; DWORD tid; } SUSPECT; static SUSPECT su[4] = {{"QueryVideoMemoryInfo"}, {"GetClockCalibration"}, {"ExecuteCommandLists"}, {"Signal"}};
static void q_took(int k, double t) { double d = q_now() - t; SUSPECT *u = su + k; InterlockedIncrement(&u->n); u->sum += d; if (d > u->max) u->max = d; if (d > 2) { InterlockedIncrement(&u->slow); u->tid = GetCurrentThreadId(); } }
static HRESULT (STDMETHODCALLTYPE *q_qvm)(void *, UINT, int, void *); static HRESULT STDMETHODCALLTYPE q_my_qvm(void *a, UINT n, int g, void *o) { double t = q_now(); HRESULT r = q_qvm(a, n, g, o); q_took(0, t); return r; }
static HRESULT (STDMETHODCALLTYPE *q_gcc)(void *, UINT64 *, UINT64 *); static HRESULT STDMETHODCALLTYPE q_my_gcc(void *q, UINT64 *a, UINT64 *b) { double t = q_now(); HRESULT r = q_gcc(q, a, b); q_took(1, t); return r; }
static void (STDMETHODCALLTYPE *q_ecl)(void *, UINT, void *const *); static void STDMETHODCALLTYPE q_my_ecl(void *q, UINT n, void *const *l) { double t = q_now(); q_ecl(q, n, l); q_took(2, t); }
static HRESULT (STDMETHODCALLTYPE *q_sig)(void *, void *, UINT64); static HRESULT STDMETHODCALLTYPE q_my_sig(void *q, void *f, UINT64 v) { double t = q_now(); HRESULT r = q_sig(q, f, v); q_took(3, t); return r; }
/* When the game's update last read the pad (through ReSkate, once an update): update -> Present shows delay inside the game. */
typedef DWORD (WINAPI *XGET)(DWORD, void *); static XGET x_get; static volatile double up_t; static volatile LONG up_n; static double up_sum; static int up_c;
static DWORD WINAPI q_xget(DWORD i, void *s) { DWORD id = GetCurrentThreadId(); if (!i) { static double last; double t = q_now(); if (t - last > 2) { last = t; up_t = t; update_tid = id; InterlockedIncrement(&up_n); } } return x_get(i, s); }
static FARPROC WINAPI q_gpa(HMODULE m, LPCSTR n) { FARPROC f = GetProcAddress(m, n); if (f && (ULONG_PTR)n > 65535 && !strcmp(n, "XInputGetState")) { x_get = (XGET)(void *)f; return (FARPROC)(void *)q_xget; } return f; }
/* During a late frame: where the drawing, main and update threads are. At most 10 times, after the first minute. */
static void q_where(const char *who, DWORD tid) { if (!tid) return; HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid); if (!h) return;
    static CONTEXT c; static ULONG_PTR st[700]; SIZE_T got = 0; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; if (SuspendThread(h) == (DWORD)-1) { CloseHandle(h); return; }
    BOOL ok = GetThreadContext(h, &c); if (ok) ReadProcessMemory(GetCurrentProcess(), (void *)c.Rsp, st, sizeof st, &got); ResumeThread(h); CloseHandle(h); if (!ok) { q_say("  %s: no context", who); return; }
    char l[760]; int k = 0, n = 0; for (int i = -1; i < (int)(got / 8) && n < 14; i++) { ULONG_PTR a = i < 0 ? c.Rip : st[i]; HMODULE m = NULL; if (a < 65536 || !RtlPcToFileHeader((void *)a, (void **)&m) || !m) continue;
        MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery((void *)a, &mi, sizeof mi) || !(mi.Protect & 0xf0)) continue; char nm[MAX_PATH] = "?"; GetModuleFileNameA(m, nm, sizeof nm); char *b = strrchr(nm, '\\'); b = b ? b + 1 : nm; b[strlen(b) > 12 ? 12 : strlen(b)] = 0;
        k += snprintf(l + k, sizeof l - k, " %s+%llx", b, (unsigned long long)(a - (ULONG_PTR)m)); n++; if (k > 700) break; }
    l[k] = 0; q_say("  %s:%s", who, l); }
static volatile double q_last_present; static DWORD WINAPI q_watch(void *x) { (void)x; int n = 0; double seen = 0, t0 = q_now(); while (n < 10) { Sleep(1); double p = q_last_present, t = q_now(); if (!p || t - t0 < 60000 || p == seen || t - p < 21 || t - p > 45) continue; seen = p; n++;
        q_say("LATE FRAME %.1f ms so far", t - p); q_where("draw", render_tid); q_where("main", main_tid); q_where("update", update_tid); } return 0; }
#define Q_AROUND(CALL) if (f & DXGI_PRESENT_TEST) return CALL; q_sent[q_sent_n & 255] = q_now(); InterlockedIncrement(&q_sent_n); double b = q_now(); HRESULT r = CALL; if (up_t) { up_sum += b - up_t; up_c++; } q_frame(b, q_now(), a, f); q_pace(); q_last_present = q_now(); return r;
static HRESULT STDMETHODCALLTYPE q_my_present(IDXGISwapChain3 *s, UINT a, UINT f) { Q_AROUND(q_present(s, a, f)) }
static HRESULT STDMETHODCALLTYPE q_my_present1(IDXGISwapChain3 *s, UINT a, UINT f, const DXGI_PRESENT_PARAMETERS *p) { Q_AROUND(q_present1(s, a, f, p)) }
static HRESULT STDMETHODCALLTYPE q_my_cswh(IDXGIFactory2 *f, IUnknown *q, HWND w, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *fd, IDXGIOutput *o, IDXGISwapChain1 **out) {
    HRESULT r = q_cswh(f, q, w, d, fd, o, out); char e[16] = "not set"; GetEnvironmentVariableA("VKD3D_SWAPCHAIN_LATENCY_FRAMES", e, 16); q_say("swapchain %ux%u buffers %u flags %x r %lx, waiting frames setting %s", d->Width, d->Height, d->BufferCount, d->Flags, r, e);
    if (SUCCEEDED(r)) { void **v = *(void ***)*out; ID3D12CommandQueue *cq = NULL; q->lpVtbl->QueryInterface(q, &IID_ID3D12CommandQueue, (void **)&cq); if (cq) { void **c = *(void ***)cq; q_slot(c, 17, q_my_gcc, (void **)&q_gcc); q_slot(c, 10, q_my_ecl, (void **)&q_ecl); q_slot(c, 14, q_my_sig, (void **)&q_sig); }
        IDXGIAdapter *a0 = NULL; void *a3 = NULL; if (SUCCEEDED(f->lpVtbl->EnumAdapters(f, 0, &a0)) && SUCCEEDED(a0->lpVtbl->QueryInterface(a0, &IID_IDXGIAdapter3, &a3))) q_slot(*(void ***)a3, 14, q_my_qvm, (void **)&q_qvm); CloseHandle(CreateThread(NULL, 0, q_watch, NULL, 0, NULL)); q_slot(v, 8, q_my_present, (void **)&q_present); q_slot(v, 22, q_my_present1, (void **)&q_present1); q_slot(v, 33, q_my_waitable, (void **)&q_waitable); } return r; }
static void q_start(const wchar_t *dir) { wchar_t p[4200]; _snwprintf(p, 4200, L"%ls\\logs\\qlog.txt", dir); q_file = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); QueryPerformanceFrequency(&q_f); q_lag_p = &q_lag; pace_us = number_from(L"RESKATE_LOADER_PACE_US"); q_say("pace %d us", pace_us);
    HRESULT (WINAPI *mk)(REFIID, void **) = (void *)GetProcAddress(LoadLibraryW(L"dxgi.dll"), "CreateDXGIFactory1"); IDXGIFactory2 *f = NULL;
    if (mk && SUCCEEDED(mk(&IID_IDXGIFactory2, (void **)&f))) { q_slot(*(void ***)f, 15, q_my_cswh, (void **)&q_cswh); q_say("started"); } else q_say("no DXGI factory"); }
static void q_extra(void) { char l[500]; int k = 0; for (int i = 0; i < 4; i++) { SUSPECT *u = su + i; k += snprintf(l + k, sizeof l - k, " | %s n %ld avg %.2f max %.1f over 2 ms %ld", u->name, u->n, u->n ? u->sum / u->n : 0., u->max, u->slow); u->n = u->slow = 0; u->sum = u->max = 0; }
    static LONG was; q_say("  pace %s, game update to Present %.1f ms, updates %ld%s", pace_mode ? "ON" : "OFF", up_c ? up_sum / up_c : -1., up_n - was, l); was = up_n; up_sum = 0; up_c = 0; }
