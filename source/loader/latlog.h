/* Test builds only (-DLATLOG): input delay inside the game. A thread pushes the right stick (through the test pad's
 * exported override) at odd moments; the picture handed to Present is read back in a small strip, and the first strongly
 * changed frame is timed. Output: logs\latlog.txt. Not included: the queue after Present, the TV, the wireless pad. */
#define COBJMACROS
#define CINTERFACE
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
static const char *mode_name[3] = {"normal", "tv60", "tv60wait"}; static volatile int mode;
static HANDLE lt_file = INVALID_HANDLE_VALUE; static LARGE_INTEGER lt_f;
static void lt_say(const char *fmt, ...) { char l[600]; va_list a; DWORD n; SYSTEMTIME w; GetLocalTime(&w); int k = snprintf(l, 40, "%02d:%02d:%02d.%03d ", w.wHour, w.wMinute, w.wSecond, w.wMilliseconds);
    va_start(a, fmt); k += vsnprintf(l + k, 540, fmt, a); va_end(a); l[k++] = '\n'; WriteFile(lt_file, l, k, &n, NULL); }
static double ms_now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * 1e3 / lt_f.QuadPart; }
#define SLOTS 6
#define SW 512
#define SH 64
static ID3D12CommandQueue *lt_q; static ID3D12Device *lt_d; static ID3D12Resource *lt_rb[SLOTS]; static ID3D12CommandAllocator *lt_al[SLOTS]; static ID3D12GraphicsCommandList *lt_cl[SLOTS];
static ID3D12Fence *lt_fe; static UINT64 lt_n; static double lt_at[SLOTS]; static int lt_fmt, lt_ready; static unsigned char lt_prev[SW * SH / 4]; static int lt_have;
static volatile double push_at, seen_at; static volatile LONG push_id; static HANDLE queue_handle; static volatile LONG waits; static volatile UINT64 push_frame; static LONG done_id; static double calm = 1; static double pres_ms[256]; static int pres_n;
static volatile double (*pad_first_read)(void); static double (*pad_last_read)(void); static volatile int force_seen;
static void lt_setup(IDXGISwapChain3 *s) {
    DXGI_SWAP_CHAIN_DESC1 d; IDXGISwapChain3_GetDesc1(s, &d); UINT lat = 0; HRESULT hr = IDXGISwapChain3_GetMaximumFrameLatency(s, &lat);
    lt_say("SWAPCHAIN %ux%u format %d buffers %u effect %d flags %x (0x40 = game waits for the queue itself) max latency %u (%lx)", d.Width, d.Height, d.Format, d.BufferCount, d.SwapEffect, d.Flags, lat, hr);
    lt_fmt = d.Format; if (lt_ready || !lt_q) return;
    if (FAILED(ID3D12CommandQueue_GetDevice(lt_q, &IID_ID3D12Device, (void **)&lt_d))) return;
    D3D12_HEAP_PROPERTIES h = {.Type = D3D12_HEAP_TYPE_READBACK}; D3D12_RESOURCE_DESC r = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = SW * 4 * SH, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    for (int i = 0; i < SLOTS; i++) { if (FAILED(ID3D12Device_CreateCommittedResource(lt_d, &h, 0, &r, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&lt_rb[i]))
        || FAILED(ID3D12Device_CreateCommandAllocator(lt_d, 0, &IID_ID3D12CommandAllocator, (void **)&lt_al[i])) || FAILED(ID3D12Device_CreateCommandList(lt_d, 0, 0, lt_al[i], NULL, &IID_ID3D12GraphicsCommandList, (void **)&lt_cl[i]))) return;
        ID3D12GraphicsCommandList_Close(lt_cl[i]); }
    if (SUCCEEDED(ID3D12Device_CreateFence(lt_d, 0, 0, &IID_ID3D12Fence, (void **)&lt_fe))) lt_ready = 1;
}
static void lt_look(UINT64 frame) {                                  /* a strip that has arrived */
    int i = frame % SLOTS; unsigned *p; D3D12_RANGE none = {0, 0}; if (FAILED(ID3D12Resource_Map(lt_rb[i], 0, NULL, (void **)&p))) return;
    static unsigned char now[SW * SH / 4]; double diff = 0; int k = 0;
    for (int y = 0; y < SH; y += 2) for (int x = 0; x < SW; x += 2, k++) { unsigned v = p[y * SW + x]; now[k] = lt_fmt == 24 ? (v >> 12) & 255 : (v >> 8) & 255; if (lt_have) diff += abs(now[k] - lt_prev[k]); }
    memcpy(lt_prev, now, sizeof now); lt_have = 1; ID3D12Resource_Unmap(lt_rb[i], 0, &none); diff /= k;
    { double pf = pad_first_read ? pad_first_read() : 0; if (pf >= push_at && lt_at[i] > pf && lt_at[i] - pf < 90 && push_id) lt_say("STEP-%s %ld +%.1f ms change %.2f calm %.2f", mode_name[mode], push_id, lt_at[i] - pf, diff, calm); }
    double first = pad_first_read ? pad_first_read() : 0;
    if (push_id != done_id && first >= push_at && lt_at[i] > first) { if (diff > calm * 2.5 + 1.5) { done_id = push_id;
        lt_say("DELAY-%s %ld stick read -> changed picture handed over %.1f ms, push -> read %.1f ms, frames %llu, change %.1f calm %.1f", mode_name[mode], push_id, lt_at[i] - first, first - push_at, frame - push_frame, diff, calm); } }
    else if (push_id == done_id && ms_now() - push_at > 750) calm = calm * .95 + diff * .05;
}
static HRESULT (STDMETHODCALLTYPE *real_present)(IDXGISwapChain3 *, UINT, UINT); static HRESULT (STDMETHODCALLTYPE *real_present1)(IDXGISwapChain3 *, UINT, UINT, const DXGI_PRESENT_PARAMETERS *);
static HRESULT (STDMETHODCALLTYPE *real_setlat)(IDXGISwapChain3 *, UINT);
static UINT lt_sync = 99, lt_flags = 99;
static void lt_before(IDXGISwapChain3 *s, UINT sync, UINT flags) {
    static UINT64 looked; if (sync != lt_sync || flags != lt_flags) { lt_sync = sync; lt_flags = flags; lt_say("PRESENT sync %u flags %x", sync, flags); lt_setup(s); }
    if (!lt_ready) return;
    UINT64 done = ID3D12Fence_GetCompletedValue(lt_fe); while (looked < lt_n && looked + 1 <= done) lt_look(++looked);
    if (lt_n - looked >= SLOTS - 1) return;                          /* never overwrite a strip not looked at yet */
    ID3D12Resource *b = NULL; if (FAILED(IDXGISwapChain3_GetBuffer(s, IDXGISwapChain3_GetCurrentBackBufferIndex(s), &IID_ID3D12Resource, (void **)&b))) return;
    DXGI_SWAP_CHAIN_DESC1 d; IDXGISwapChain3_GetDesc1(s, &d); int i = ++lt_n % SLOTS; lt_at[i] = ms_now();
    ID3D12CommandAllocator_Reset(lt_al[i]); ID3D12GraphicsCommandList_Reset(lt_cl[i], lt_al[i], NULL);
    D3D12_RESOURCE_BARRIER t = {.Type = 0, .Transition = {b, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE}}; ID3D12GraphicsCommandList_ResourceBarrier(lt_cl[i], 1, &t);
    D3D12_TEXTURE_COPY_LOCATION to = {.pResource = lt_rb[i], .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = {0, {d.Format, SW, SH, 1, SW * 4}}}, from = {.pResource = b, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    UINT x = (UINT)d.Width / 2 - SW / 2, y = d.Height / 3; D3D12_BOX box = {x, y, 0, x + SW, y + SH, 1}; ID3D12GraphicsCommandList_CopyTextureRegion(lt_cl[i], &to, 0, 0, 0, &from, &box);
    t.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE; t.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT; ID3D12GraphicsCommandList_ResourceBarrier(lt_cl[i], 1, &t); ID3D12GraphicsCommandList_Close(lt_cl[i]);
    ID3D12CommandList *l = (ID3D12CommandList *)lt_cl[i]; ID3D12CommandQueue_ExecuteCommandLists(lt_q, 1, &l); ID3D12CommandQueue_Signal(lt_q, lt_fe, lt_n); ID3D12Resource_Release(b);
}
 static double depth_sum, phase_sum; static int depth_n, phase_n; static LONG multi_waits;
static void lt_mode_frame(IDXGISwapChain3 *s) { static double since; double t = ms_now(); if (!since) since = t;
    UINT sent = 0; DXGI_FRAME_STATISTICS st = {0}; HRESULT hr = IDXGISwapChain3_GetFrameStatistics(s, &st); IDXGISwapChain3_GetLastPresentCount(s, &sent);
    if (SUCCEEDED(hr) && st.PresentCount) { depth_sum += (double)sent - st.PresentCount; depth_n++; }
    if (pad_last_read) { phase_sum += t - pad_last_read(); phase_n++; }
    if (mode == 2 && queue_handle) WaitForSingleObjectEx(queue_handle, 100, FALSE);
    if (t - since > 10000) { double a = 0; int n = pres_n < 256 ? pres_n : 256; for (int i = 0; i < n; i++) a += pres_ms[i];
        lt_say("MODE %s ended: queue depth %.2f (n %d, last %lx), Present %.2f ms, last stick read -> Present %.1f ms, single waits %ld, multi waits %ld", mode_name[mode], depth_n ? depth_sum / depth_n : -1., depth_n, hr, n ? a / n : 0., phase_n ? phase_sum / phase_n : 0., waits, multi_waits);
        depth_sum = phase_sum = 0; depth_n = phase_n = 0; pres_n = 0; since = t; if (force_seen) mode = 0; } }
typedef struct { double t; DWORD tid; void *from; } LREAD; static LONG (*pad_reads)(LREAD *); static double pres_t[512]; static DWORD pres_tid; static int pt_n; static double nap[512][3]; static double woke[512]; static DWORD nap_tid[512]; static volatile LONG nap_n;
static BOOL WINAPI my_timer(HANDLE h, const LARGE_INTEGER *due, LONG p, PTIMERAPCROUTINE r, LPVOID a, PREASON_CONTEXT w, ULONG tol) { LONG i = InterlockedIncrement(&nap_n) - 1; nap[i & 511][0] = ms_now(); nap[i & 511][1] = due->QuadPart / -1e4; nap_tid[i & 511] = GetCurrentThreadId(); return SetWaitableTimerEx(h, due, p, r, a, w, tol); }
static void lt_dump(void) { static LREAD r[512]; if (!pad_reads) return; LONG n = pad_reads(r); double now = ms_now(), from = now - 90; char nm[MAX_PATH]; HMODULE m;
    lt_say("TIMELINE present thread %lx, %ld reads so far", pres_tid, n);
    for (int i = 0; i < 512; i++) { if (r[i].t > from) { nm[0] = 0; m = NULL; if (RtlPcToFileHeader(r[i].from, (void **)&m) && m) GetModuleFileNameA(m, nm, sizeof nm); char *b = strrchr(nm, '\\'); lt_say("TL %8.2f read thread %lx %s+%llx", r[i].t - from, r[i].tid, b ? b + 1 : nm, (unsigned long long)((char *)r[i].from - (char *)m)); }
        if (pres_t[i] > from) lt_say("TL %8.2f present", pres_t[i] - from); if (nap[i][0] > from) lt_say("TL %8.2f sleep for %.2f thread %lx", nap[i][0] - from, nap[i][1], nap_tid[i]); } }
static void lt_after(double t) { pres_t[pt_n++ % 512] = t; pres_tid = GetCurrentThreadId(); static double d0; if (force_seen) { if (!d0) d0 = t; if (d0 > 0 && t - d0 > 24000) { d0 = -1; lt_dump(); } } pres_ms[pres_n++ % 256] = ms_now() - t; }
/*P*/static HRESULT STDMETHODCALLTYPE my_present(IDXGISwapChain3 *s, UINT a, UINT f) { if (!(f & DXGI_PRESENT_TEST)) lt_before(s, a, f); if (mode) { a = 2; f &= ~0x200u; } double t = ms_now(); HRESULT r = real_present(s, a, f); lt_after(t); if (!(f & DXGI_PRESENT_TEST)) lt_mode_frame(s); return r; }
static HRESULT STDMETHODCALLTYPE my_present1(IDXGISwapChain3 *s, UINT a, UINT f, const DXGI_PRESENT_PARAMETERS *p) { if (!(f & DXGI_PRESENT_TEST)) lt_before(s, a, f); if (mode) { a = 2; f &= ~0x200u; } double t = ms_now(); HRESULT r = real_present1(s, a, f, p); lt_after(t); if (!(f & DXGI_PRESENT_TEST)) lt_mode_frame(s); return r; }
static HRESULT STDMETHODCALLTYPE my_setlat(IDXGISwapChain3 *s, UINT n) { lt_say("GAME SETS MAX LATENCY %u", n); return real_setlat(s, n); }
static HANDLE STDMETHODCALLTYPE my_waitable(IDXGISwapChain3 *s); static HANDLE (STDMETHODCALLTYPE *real_waitable)(IDXGISwapChain3 *); static volatile double wait_ms;
static HANDLE STDMETHODCALLTYPE my_waitable(IDXGISwapChain3 *s) { queue_handle = real_waitable(s); lt_say("GAME TAKES the queue handle"); return queue_handle; }
static DWORD WINAPI my_wait(HANDLE h, DWORD ms) { if (h != queue_handle || !h) return WaitForSingleObject(h, ms); double t = ms_now(); DWORD r = WaitForSingleObject(h, ms); wait_ms += ms_now() - t; InterlockedIncrement(&waits); return r; }
static DWORD WINAPI my_waitex(HANDLE h, DWORD ms, BOOL a) { if (h != queue_handle || !h) return WaitForSingleObjectEx(h, ms, a); double t = ms_now(); DWORD r = WaitForSingleObjectEx(h, ms, a); wait_ms += ms_now() - t; InterlockedIncrement(&waits); return r; }
static LONG multi_waits;
static DWORD WINAPI my_waitm(DWORD n, const HANDLE *h, BOOL all, DWORD ms) { for (DWORD i = 0; i < n; i++) if (h[i] == queue_handle && queue_handle) InterlockedIncrement(&multi_waits); return WaitForMultipleObjects(n, h, all, ms); }
static DWORD WINAPI my_waitmx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL a) { for (DWORD i = 0; i < n; i++) if (h[i] == queue_handle && queue_handle) InterlockedIncrement(&multi_waits); return WaitForMultipleObjectsEx(n, h, all, ms, a); }
static HRESULT (STDMETHODCALLTYPE *real_cswh)(IDXGIFactory2 *, IUnknown *, HWND, const DXGI_SWAP_CHAIN_DESC1 *, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *, IDXGIOutput *, IDXGISwapChain1 **);
static void slot(void **v, int i, void *with, void **old) { DWORD o; if (v[i] == with) return; *old = v[i]; VirtualProtect(v + i, 8, PAGE_READWRITE, &o); v[i] = with; VirtualProtect(v + i, 8, o, &o); }
static HRESULT STDMETHODCALLTYPE my_cswh(IDXGIFactory2 *f, IUnknown *q, HWND w, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *fd, IDXGIOutput *o, IDXGISwapChain1 **out) {
    HRESULT r = real_cswh(f, q, w, d, fd, o, out); lt_say("CREATE SWAPCHAIN %ux%u buffers %u flags %x r %lx", d->Width, d->Height, d->BufferCount, d->Flags, r);
    if (SUCCEEDED(r)) { ID3D12CommandQueue *c = NULL; q->lpVtbl->QueryInterface(q, &IID_ID3D12CommandQueue, (void **)&c); lt_q = c; void **v = *(void ***)*out;
        slot(v, 8, my_present, (void **)&real_present); slot(v, 22, my_present1, (void **)&real_present1); slot(v, 31, my_setlat, (void **)&real_setlat); slot(v, 33, my_waitable, (void **)&real_waitable); }
    return r; }
static BOOL WINAPI my_timer0(HANDLE h, const LARGE_INTEGER *due, LONG p, PTIMERAPCROUTINE r, LPVOID a, BOOL w) { (void)w; return my_timer(h, due, p, r, a, NULL, 0); }
static DWORD WINAPI lt_push(void *x) { (void)x; void (*force)(int) = NULL; int n = 0; char on[8];
    for (;;) { if (!force) Sleep(500); HMODULE m = GetModuleHandleA("xinput1_4"); if (!m) m = GetModuleHandleA("xinput1_3"); if (!m) m = GetModuleHandleA("xinput9_1_0");
        if (m && !force) { force = (void *)GetProcAddress(m, "PadForceLook"); pad_first_read = (void *)GetProcAddress(m, "PadFirstRead"); pad_last_read = (void *)GetProcAddress(m, "PadLastRead"); pad_reads = (void *)GetProcAddress(m, "PadReads"); lt_say("sleep hook %d %d", replace_import(GetModuleHandleA("ReSkate.dll"), "SetWaitableTimerEx", my_timer), replace_import(GetModuleHandleA("ReSkate.dll"), "SetWaitableTimer", my_timer0)); if (force) lt_say("test pad found"); }
        HANDLE f = CreateFileA("latency.on", GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); (void)on; if (f == INVALID_HANDLE_VALUE || !force) { Sleep(300); continue; } CloseHandle(f); force_seen = 1;
        Sleep(850 + (n * 7919) % 97); push_frame = lt_n; push_at = ms_now(); push_id = ++n; force(n & 1 ? 32000 : -32000); Sleep(250); force(0);
        if (!(n % 8)) { double a = 0; for (int i = 0; i < 256; i++) a += pres_ms[i]; lt_say("PRESENT CALL takes %.2f ms on average; queue waits so far %ld, %.2f ms each", a / 256, waits, waits ? wait_ms / waits : 0.); } } return 0; }
static void lat_start(const wchar_t *dir) {
    int w1 = replace_import(GetModuleHandleW(NULL), "WaitForSingleObject", my_wait), w2 = replace_import(GetModuleHandleW(NULL), "WaitForSingleObjectEx", my_waitex);
    w1 += 10 * replace_import(GetModuleHandleW(NULL), "WaitForMultipleObjects", my_waitm); w2 += 10 * replace_import(GetModuleHandleW(NULL), "WaitForMultipleObjectsEx", my_waitmx);
    wchar_t p[4200]; _snwprintf(p, 4200, L"%ls\\logs\\latlog.txt", dir); lt_file = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); QueryPerformanceFrequency(&lt_f);
    HRESULT (WINAPI *mk)(REFIID, void **) = (void *)GetProcAddress(LoadLibraryW(L"dxgi.dll"), "CreateDXGIFactory1"); IDXGIFactory2 *f = NULL;
    if (mk && SUCCEEDED(mk(&IID_IDXGIFactory2, (void **)&f))) { slot(*(void ***)f, 15, my_cswh, (void **)&real_cswh); lt_say("started, wait hooks %d %d", w1, w2); } else lt_say("no DXGI factory");
    CloseHandle(CreateThread(NULL, 0, lt_push, NULL, 0, NULL)); }
