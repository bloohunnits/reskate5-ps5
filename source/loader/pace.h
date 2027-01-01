/* Less input delay without repeated pictures on the PS5 (RESKATE_LOADER_PACE: 2 = this, 1 = the first version, 0 = off).
 * The game makes 60.00 frames a second, the TV shows 59.94, so finished frames pile up (about 75 ms from Present to the TV, worked out).
 * Right after each Present this waits so that RESKATE_LOADER_SPARE_MS (27) of finished picture stays in line: enough to hide a late frame. See line.h.
 * RESKATE_LOADER_STATS=1: one line a minute in logs\pace.txt, written away from the drawing thread. */
#define COBJMACROS
#define CINTERFACE
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "line.h"
static LINE p_line = {.gap = 16.7}; static int p_mode = 2; static HANDLE p_file = INVALID_HANDLE_VALUE; static volatile LONG p_late; static volatile double p_longest;
#ifndef P_EVERY
#define P_EVERY 60000
#endif
static double p_every = P_EVERY; static volatile LONG p_slow; static IDXGIAdapter3 *p_card;   /* RESKATE_LOADER_STATS=N (N over 1): a line every N seconds */
static double p_cpu(void) { FILETIME c, e, k, u; if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return 0;
    return (((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime)) / 1e4; }
static LARGE_INTEGER p_f; static HANDLE p_handle, p_timer; static double p_sent[256]; static volatile LONG p_sent_n, p_done_n; static volatile double p_lag = 10;
static double p_now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * 1e3 / p_f.QuadPart; }
static HRESULT (STDMETHODCALLTYPE *p_present)(IDXGISwapChain3 *, UINT, UINT);
static HRESULT (STDMETHODCALLTYPE *p_present1)(IDXGISwapChain3 *, UINT, UINT, const DXGI_PRESENT_PARAMETERS *);
static HANDLE (STDMETHODCALLTYPE *p_waitable)(IDXGISwapChain3 *);
static HRESULT (STDMETHODCALLTYPE *p_create)(IDXGIFactory2 *, IUnknown *, HWND, const DXGI_SWAP_CHAIN_DESC1 *, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *, IDXGIOutput *, IDXGISwapChain1 **);
static void p_slot(void **v, int i, void *with, void **old) {
    DWORD o; if (v[i] == with || !VirtualProtect(v + i, 8, PAGE_READWRITE, &o)) return;
    *old = v[i]; v[i] = with; VirtualProtect(v + i, 8, o, &o);
}
/* The queue handle is signalled as each frame is done; the game takes it but never waits on it. This keeps a running average of the wait. */
static void p_stats(double t) {
    static double since, cpu0; static LONG n0, late0, slow0; static long rep0; if (!since) { since = t; cpu0 = p_cpu(); } if (p_file == INVALID_HANDLE_VALUE || t - since < p_every) return;
    LONG n = p_sent_n, late = p_late, slow = p_slow; long rep = p_line.repeats; char l[400]; SYSTEMTIME w; GetLocalTime(&w); DWORD k; double cpu = p_cpu();
    DXGI_QUERY_VIDEO_MEMORY_INFO v = {0}; if (p_card) IDXGIAdapter3_QueryVideoMemoryInfo(p_card, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v);
    int c = snprintf(l, sizeof l, "%02d:%02d:%02d frames %.2f/s | repeated pictures %ld | late frames (over 40 ms) %ld, longest %.0f ms | spare %.0f ms | Present to finished %.1f ms, lowest %.1f"
        " | slow frames (17.7 to 40 ms) %ld | processors busy %.1f | video memory %u of %u MB\r\n", w.wHour, w.wMinute, w.wSecond,
        (n - n0) * 1e3 / (t - since), rep - rep0, (long)(late - late0), p_longest, p_line.wait, p_line.lag, p_line.low < p_line.low2 ? p_line.low : p_line.low2,
        (long)(slow - slow0), (cpu - cpu0) / (t - since), (unsigned)(v.CurrentUsage >> 20), (unsigned)(v.Budget >> 20));
    if (c > 0 && c < (int)sizeof l) WriteFile(p_file, l, c, &k, NULL);
    since = t; n0 = n; late0 = late; slow0 = slow; rep0 = rep; cpu0 = cpu; p_longest = 0;
}
static DWORD WINAPI p_drain(void *h) {
    while (WaitForSingleObject(h, 0) == WAIT_OBJECT_0) { }
    p_done_n = p_sent_n;
    for (;;) {
        if (WaitForSingleObject(h, 2000) != WAIT_OBJECT_0) { p_done_n = p_sent_n; continue; }   /* nothing for 2 s: count afresh */
        LONG i = p_done_n; if (i >= p_sent_n) continue;
        double t = p_now(), sent = p_sent[i & 255]; p_done_n = i + 1; p_lag += (t - sent - p_lag) * .1; ln_done(&p_line, sent, t); p_stats(t);
    }
    return 0;
}
static HANDLE STDMETHODCALLTYPE p_my_waitable(IDXGISwapChain3 *s) {
    HANDLE h = p_waitable(s), d = NULL, t;
    if (!p_handle && DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        p_handle = d; t = CreateThread(NULL, 0, p_drain, d, 0, NULL); if (t) CloseHandle(t);
    }
    return h;
}
static void p_sleep(double t, double left) {
    if (left > 25) left = 25;
    if (!p_timer) p_timer = CreateWaitableTimerExW(NULL, NULL, 2 /* high resolution */, TIMER_ALL_ACCESS);
    if (left > .5 && p_timer) {
        LARGE_INTEGER d; d.QuadPart = -(LONGLONG)((left - .4) * 1e4);
        if (SetWaitableTimer(p_timer, &d, 0, NULL, NULL, FALSE)) WaitForSingleObject(p_timer, 30);
    }
    while (p_now() < t + left) YieldProcessor();
}
static void p_wait(void) {
    static double next, last, gap = 16.7, seen; static int piled; double t = p_now();
    if (seen && t - seen > 40 && t - seen < 2000) { p_late++; if (t - seen > p_longest) p_longest = t - seen; }
    else if (seen && t - seen > 17.7) InterlockedIncrement(&p_slow);
    seen = t; if (!p_mode) return;
    if (p_mode != 1 && p_handle) { double left = ln_next(&p_line, t); if (left > 0) p_sleep(t, left); return; }
    if (last && t - last < 100) gap += (t - last - gap) * .05;
    last = t; if (gap < 15.5) { next = 0; return; }
    if (p_lag > 15) piled = 1; else if (p_lag < 12) piled = 0;
    double step = piled ? 16.85 : 16.697;
    if (!next || t > next + step) { next = t + step; return; }
    double left = next - t; next += step; if (left <= 0) return;
    p_sleep(t, left);
}
static void p_mark(void) { p_sent[p_sent_n & 255] = p_now(); InterlockedIncrement(&p_sent_n); }
static void cv_present(IDXGISwapChain3 *s); static int cv_ready(void); static void cv_queue(IUnknown *q);   /* cover.h */
static void ks_hook(IUnknown *q);   /* keepsets.h */
static HRESULT STDMETHODCALLTYPE p_my_present(IDXGISwapChain3 *s, UINT a, UINT f) {
    if (f & DXGI_PRESENT_TEST) return p_present(s, a, f);
    cv_present(s); p_mark(); HRESULT r = p_present(s, a, f); p_wait(); return r;
}
static HRESULT STDMETHODCALLTYPE p_my_present1(IDXGISwapChain3 *s, UINT a, UINT f, const DXGI_PRESENT_PARAMETERS *p) {
    if (f & DXGI_PRESENT_TEST) return p_present1(s, a, f, p);
    cv_present(s); p_mark(); HRESULT r = p_present1(s, a, f, p); p_wait(); return r;
}
/* The TV has nothing to show from here until the game's first frame, 0.6 s on the PS5: the start picture goes up at once. Off: RESKATE_LOADER_COVER_FIRST=0. */
static int p_first = 1;
static void cv_first(IDXGISwapChain1 *c) {
    /* As many frames as it has buffers, each after the chain's own wait: the game then finds its first buffer and frame count as new. */
    IDXGISwapChain3 *s = NULL; DXGI_SWAP_CHAIN_DESC1 d; HRESULT r = S_OK; double t = p_now(); UINT i = 0;
    if (!p_first || !p_present || !cv_ready() || FAILED(IDXGISwapChain1_GetDesc1(c, &d)) || FAILED(IDXGISwapChain1_QueryInterface(c, &IID_IDXGISwapChain3, (void **)&s))) return;
    HANDLE w = (d.Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) && p_waitable ? p_waitable(s) : NULL;
    for (; i < d.BufferCount; i++) { if (w) WaitForSingleObject(w, 200); cv_present(s); if (FAILED(r = p_present(s, 0, 0))) break; }
    say("start picture up before the game's first frame: %u of %u, %lx, next buffer %u, %.0f ms", i, d.BufferCount, r, IDXGISwapChain3_GetCurrentBackBufferIndex(s), p_now() - t);
    IDXGISwapChain3_Release(s);
}
static HRESULT STDMETHODCALLTYPE p_my_create(IDXGIFactory2 *f, IUnknown *q, HWND w, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *fd, IDXGIOutput *o, IDXGISwapChain1 **out) {
    HRESULT r = p_create(f, q, w, d, fd, o, out);
    if (SUCCEEDED(r)) { cv_queue(q); ks_hook(q); void **v = *(void ***)*out;
        p_slot(v, 8, p_my_present, (void **)&p_present); p_slot(v, 22, p_my_present1, (void **)&p_present1); p_slot(v, 33, p_my_waitable, (void **)&p_waitable);
        cv_first(*out); }
    return r;
}
static int pace_start(int mode, int spare, const wchar_t *stats, int every_s) {
    if (every_s > 1) p_every = every_s * 1000.0;
    p_mode = mode; p_line.spare = spare < 9 ? 9 : spare > 60 ? 60 : spare;
    if (stats) { p_file = CreateFileW(stats, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); }
    QueryPerformanceFrequency(&p_f); HMODULE m = LoadLibraryW(L"dxgi.dll"); IDXGIFactory2 *f = NULL;
    HRESULT (WINAPI *mk)(REFIID, void **) = m ? (void *)GetProcAddress(m, "CreateDXGIFactory1") : NULL;
    if (!mk || FAILED(mk(&IID_IDXGIFactory2, (void **)&f))) return 0;
    { IDXGIAdapter1 *a = NULL; if (stats && SUCCEEDED(IDXGIFactory2_EnumAdapters1(f, 0, &a)) && a) { IDXGIAdapter1_QueryInterface(a, &IID_IDXGIAdapter3, (void **)&p_card); IDXGIAdapter1_Release(a); } }
    p_slot(*(void ***)f, 15, p_my_create, (void **)&p_create); return p_create != NULL;
}
