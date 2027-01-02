/* One picture from the home screen until the skater is in the city. ReSkate shows a 640x380 window while it starts, which on a TV is
 * a small blurry box, and the game then draws its own half-ready screens. Here ReSkate's window is not made, so the app's full-screen
 * picture stays up, and once the game draws, the same picture is put over its finished frames until ReSkate writes that the skater is
 * there. Any controller button, or two minutes, shows the game at once. Off: RESKATE_LOADER_COVER=0. Included after pace.h. */
#include <wincodec.h>
#include <math.h>
#define CV_W 2560
#define CV_H 1440
#define CV_SPIN 96                       /* the turning circle's square, its middle where the app draws its own */
#define CV_CX (CV_W - 112)
#define CV_CY (CV_H - 96)
#define CV_LONGEST 120000
static volatile LONG cv_on; static BYTE *cv_rgba; static wchar_t cv_log[4300]; static ID3D12CommandQueue *cv_q; static HMODULE cv_self;
static struct { ID3D12Device *d; ID3D12Resource *pic, *spin[3]; BYTE *spin_at[3]; ID3D12CommandAllocator *a[3]; ID3D12GraphicsCommandList *l; ID3D12Fence *f;
    UINT64 n, used[3]; DXGI_FORMAT fmt; double t0; int w, h, cx, cy; UINT pitch; BYTE *rgba; } cv;

static void cv_end(const char *why) { if (InterlockedExchange(&cv_on, 0)) say("start picture done: %s", why); }

static int cv_decode(const void *jpg, DWORD size) {                /* to RGBA, CV_W x CV_H */
    IWICImagingFactory *w = NULL; IWICStream *s = NULL; IWICBitmapDecoder *d = NULL; IWICBitmapFrameDecode *f = NULL; IWICFormatConverter *c = NULL; UINT x = 0, y = 0; int ok = 0;
    BYTE *p = VirtualAlloc(NULL, CV_W * CV_H * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); HRESULT co = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (p && SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&w)) && SUCCEEDED(IWICImagingFactory_CreateStream(w, &s))
        && SUCCEEDED(IWICStream_InitializeFromMemory(s, (BYTE *)jpg, size)) && SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(w, (IStream *)s, NULL, WICDecodeMetadataCacheOnDemand, &d))
        && SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &f)) && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(w, &c))
        && SUCCEEDED(IWICFormatConverter_Initialize(c, (IWICBitmapSource *)f, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))
        && SUCCEEDED(IWICFormatConverter_GetSize(c, &x, &y)) && x == CV_W && y == CV_H && SUCCEEDED(IWICFormatConverter_CopyPixels(c, NULL, CV_W * 4, CV_W * CV_H * 4, p))) ok = 1;
    if (c) IWICFormatConverter_Release(c);
    if (f) IWICBitmapFrameDecode_Release(f); if (d) IWICBitmapDecoder_Release(d); if (s) IWICStream_Release(s); if (w) IWICImagingFactory_Release(w);
    if (SUCCEEDED(co)) CoUninitialize();
    if (ok) cv_rgba = p; else if (p) VirtualFree(p, 0, MEM_RELEASE);
    return ok;
}
static DWORD cv_pixel(const BYTE *s, DXGI_FORMAT f) {
    if (f == DXGI_FORMAT_R10G10B10A2_UNORM) return (DWORD)(s[0] * 1023 / 255) | (DWORD)(s[1] * 1023 / 255) << 10 | (DWORD)(s[2] * 1023 / 255) << 20 | 3u << 30;
    if (f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) return s[2] | s[1] << 8 | s[0] << 16 | 0xff000000u;
    return s[0] | s[1] << 8 | s[2] << 16 | 0xff000000u;
}
static ID3D12Resource *cv_buffer(UINT64 size, BYTE **at) {
    D3D12_HEAP_PROPERTIES h = {.Type = D3D12_HEAP_TYPE_UPLOAD}; ID3D12Resource *r = NULL; D3D12_RANGE none = {0, 0};
    D3D12_RESOURCE_DESC d = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = size, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    if (FAILED(ID3D12Device_CreateCommittedResource(cv.d, &h, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, &IID_ID3D12Resource, (void **)&r))) return NULL;
    if (FAILED(ID3D12Resource_Map(r, 0, &none, (void **)at))) { ID3D12Resource_Release(r); return NULL; }
    return r;
}
static int cv_wait(UINT64 n) { ULONGLONG t = GetTickCount64(); while (ID3D12Fence_GetCompletedValue(cv.f) < n) { if (GetTickCount64() - t > 1000) return 0; Sleep(1); } return 1; }
/* The picture at the frame's size. The game starts in a 2560x1418 window and turns full screen seconds later: a size that close is cut
 * from the middle, so nothing moves on the TV; any other is scaled. */
static void cv_fit(void) {
    int near_ = cv.w <= CV_W && cv.h <= CV_H && cv.w * 20 >= CV_W * 19 && cv.h * 20 >= CV_H * 19, x0 = (CV_W - cv.w) / 2, y0 = (CV_H - cv.h) / 2;
    for (int y = 0; y < cv.h; y++) for (int x = 0; x < cv.w; x++) {
        BYTE *to = cv.rgba + ((size_t)y * cv.w + x) * 4;
        if (near_) { memcpy(to, cv_rgba + ((size_t)(y + y0) * CV_W + x + x0) * 4, 4); continue; }
        unsigned fx = (unsigned)((UINT64)x * (CV_W - 1) * 256 / (cv.w > 1 ? cv.w - 1 : 1)), fy = (unsigned)((UINT64)y * (CV_H - 1) * 256 / (cv.h > 1 ? cv.h - 1 : 1)), ax = fx & 255, ay = fy & 255;
        const BYTE *a = cv_rgba + ((size_t)(fy >> 8) * CV_W + (fx >> 8)) * 4; int right = (fx >> 8) < CV_W - 1 ? 4 : 0, down = (fy >> 8) < CV_H - 1 ? CV_W * 4 : 0;
        for (int c = 0; c < 4; c++) to[c] = (BYTE)(((a[c] * (256 - ax) + a[right + c] * ax) * (256 - ay) + (a[down + c] * (256 - ax) + a[down + right + c] * ax) * ay) >> 16);
    }
    cv.cx = near_ ? CV_CX - x0 : CV_CX * cv.w / CV_W; cv.cy = near_ ? CV_CY - y0 : CV_CY * cv.h / CV_H;
    if (cv.cx > cv.w - CV_SPIN / 2) cv.cx = cv.w - CV_SPIN / 2;
    if (cv.cy > cv.h - CV_SPIN / 2) cv.cy = cv.h - CV_SPIN / 2;
}
static int cv_size(ID3D12Resource *back, const D3D12_RESOURCE_DESC *d) {      /* first frame, or the game changed its size */
    BYTE *at; DXGI_FORMAT fmt = d->Format; int i;
    if (fmt != DXGI_FORMAT_R10G10B10A2_UNORM && fmt != DXGI_FORMAT_B8G8R8A8_UNORM && fmt != DXGI_FORMAT_R8G8B8A8_UNORM && fmt != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB && fmt != DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) { say("start picture: frame format %d", fmt); return 0; }
    if (d->SampleDesc.Count != 1 || d->Width < 320 || d->Width > 7680 || d->Height < 200 || d->Height > 4320) { say("start picture: frame %u x %u", (unsigned)d->Width, d->Height); return 0; }
    if (!cv.f) {
        if (FAILED(ID3D12Resource_GetDevice(back, &IID_ID3D12Device, (void **)&cv.d))) return 0;
        for (i = 0; i < 3; i++) if (!(cv.spin[i] = cv_buffer(512 * CV_SPIN, &cv.spin_at[i])) || FAILED(ID3D12Device_CreateCommandAllocator(cv.d, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, (void **)&cv.a[i]))) return 0;
        if (FAILED(ID3D12Device_CreateCommandList(cv.d, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, cv.a[0], NULL, &IID_ID3D12GraphicsCommandList, (void **)&cv.l))) return 0;
        ID3D12GraphicsCommandList_Close(cv.l); cv.t0 = p_now();
        if (FAILED(ID3D12Device_CreateFence(cv.d, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&cv.f))) { cv.f = NULL; return 0; }
    } else if (!cv_wait(cv.n)) return 0;
    if (cv.pic) { ID3D12Resource_Release(cv.pic); cv.pic = NULL; }
    if (cv.rgba) VirtualFree(cv.rgba, 0, MEM_RELEASE);
    cv.w = (int)d->Width; cv.h = (int)d->Height; cv.fmt = fmt; cv.pitch = ((UINT)cv.w * 4 + 255) & ~255u;
    if (!(cv.rgba = VirtualAlloc(NULL, (size_t)cv.w * cv.h * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) || !(cv.pic = cv_buffer((UINT64)cv.pitch * cv.h, &at))) return 0;
    cv_fit(); for (int y = 0; y < cv.h; y++) { DWORD *o = (DWORD *)(at + (size_t)y * cv.pitch); for (int x = 0; x < cv.w; x++) o[x] = cv_pixel(cv.rgba + ((size_t)y * cv.w + x) * 4, fmt); }
    say("start picture at %d x %d", cv.w, cv.h); return 1;
}
/* A faint ring with a quarter of it going round once a second, as the app draws it, over the picture. */
static void cv_circle(BYTE *to, double turn) {
    for (int y = 0; y < CV_SPIN; y++) for (int x = 0; x < CV_SPIN; x++) {
        const BYTE *s = cv.rgba + ((size_t)(cv.cy - CV_SPIN / 2 + y) * cv.w + cv.cx - CV_SPIN / 2 + x) * 4; BYTE p[4] = {s[0], s[1], s[2], 255};
        double dx = x - CV_SPIN / 2 + .5, dy = y - CV_SPIN / 2 + .5, in = 3.5 - fabs(sqrt(dx * dx + dy * dy) - 22.7); in = in < 0 ? 0 : in > 1 ? 1 : in;
        if (in > 0) { double a = (atan2(dy, dx) / 6.283185307 - turn); a -= floor(a); int lit = a < .25; static const BYTE c[2][3] = {{90, 100, 116}, {38, 150, 255}}; double k = in * (lit ? 1 : .6);
            for (int i = 0; i < 3; i++) p[i] = (BYTE)(p[i] + (c[lit][i] - p[i]) * k); }
        ((DWORD *)(to + y * 512))[x] = cv_pixel(p, cv.fmt);
    }
}
/* Puts the picture over a finished frame (in the PRESENT state). 0: not possible, and the cover ends. */
static int cv_draw(ID3D12CommandQueue *q, ID3D12Resource *back) {
    D3D12_RESOURCE_DESC d; int i; back->lpVtbl->GetDesc(back, &d);
    if ((!cv.pic || (int)d.Width != cv.w || (int)d.Height != cv.h || d.Format != cv.fmt) && !cv_size(back, &d)) return 0;
    i = (int)(cv.n % 3); if (!cv_wait(cv.used[i])) return 0;
    cv_circle(cv.spin_at[i], (p_now() - cv.t0) / 1000);
    if (FAILED(ID3D12CommandAllocator_Reset(cv.a[i])) || FAILED(ID3D12GraphicsCommandList_Reset(cv.l, cv.a[i], NULL))) return 0;
    D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, .Transition = {back, 0, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST}};
    ID3D12GraphicsCommandList_ResourceBarrier(cv.l, 1, &b);
    D3D12_TEXTURE_COPY_LOCATION to = {.pResource = back, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, from = {.pResource = cv.pic, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
        .PlacedFootprint = {0, {d.Format, (UINT)cv.w, (UINT)cv.h, 1, cv.pitch}}};
    ID3D12GraphicsCommandList_CopyTextureRegion(cv.l, &to, 0, 0, 0, &from, NULL);
    from.pResource = cv.spin[i]; from.PlacedFootprint.Footprint = (D3D12_SUBRESOURCE_FOOTPRINT){d.Format, CV_SPIN, CV_SPIN, 1, 512};
    ID3D12GraphicsCommandList_CopyTextureRegion(cv.l, &to, (UINT)(cv.cx - CV_SPIN / 2), (UINT)(cv.cy - CV_SPIN / 2), 0, &from, NULL);
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST; b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT; ID3D12GraphicsCommandList_ResourceBarrier(cv.l, 1, &b);
    if (FAILED(ID3D12GraphicsCommandList_Close(cv.l))) return 0;
    ID3D12CommandList *l = (ID3D12CommandList *)cv.l; ID3D12CommandQueue_ExecuteCommandLists(q, 1, &l);
    cv.used[i] = ++cv.n; return SUCCEEDED(ID3D12CommandQueue_Signal(q, cv.f, cv.n));
}
static int cv_ready(void) { return cv_on && cv_q; }
static void cv_present(IDXGISwapChain3 *s) {                       /* before each Present, on the game's drawing thread */
    ID3D12Resource *back = NULL; int ok = 0;
    if (!cv_on || !cv_q) return;
    if (SUCCEEDED(IDXGISwapChain3_GetBuffer(s, IDXGISwapChain3_GetCurrentBackBufferIndex(s), &IID_ID3D12Resource, (void **)&back))) { ok = cv_draw(cv_q, back); ID3D12Resource_Release(back); }
    if (!ok) cv_end("it can't be drawn here"); else if (cv.n == 1) say("start picture over the game");
}
static void cv_queue(IUnknown *q) { ID3D12CommandQueue *c = NULL; if (cv_on && q && SUCCEEDED(q->lpVtbl->QueryInterface(q, &IID_ID3D12CommandQueue, (void **)&c))) { ID3D12CommandQueue *o = cv_q; cv_q = c; if (o) ID3D12CommandQueue_Release(o); } }

/* ReSkate's log, read as it grows, from where this start began. */
static int number_from(const wchar_t *name);
static int cv_found(const char *text, DWORD n, const char *what) { DWORD k = (DWORD)strlen(what); for (DWORD i = 0; i + k <= n; i++) if (!memcmp(text + i, what, k)) return 1; return 0; }
static DWORD WINAPI cv_watch(void *from) {
    LARGE_INTEGER at; at.QuadPart = (LONGLONG)(ULONG_PTR)from; static char b[65536 + 64]; DWORD keep = 0; ULONGLONG t0 = 0;
    DWORD (WINAPI *pad)(DWORD, void *) = NULL; HMODULE x = LoadLibraryW(L"xinput1_4.dll"); if (x) pad = (void *)GetProcAddress(x, "XInputGetState");
    while (cv_on) {
        Sleep(100); if (cv.n && !t0) t0 = GetTickCount64();
        struct { DWORD packet; WORD buttons; BYTE rest[10]; } s = {0};
        if (t0 && pad && !pad(0, &s) && s.buttons) { cv_end("a button"); break; }
        if (t0 && GetTickCount64() - t0 > CV_LONGEST) { cv_end("two minutes"); break; }
        HANDLE f = CreateFileW(cv_log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) continue;
        LARGE_INTEGER z; DWORD n = 0;
        if (GetFileSizeEx(f, &z) && z.QuadPart < at.QuadPart) { at.QuadPart = 0; keep = 0; }
        if (SetFilePointerEx(f, at, NULL, FILE_BEGIN) && ReadFile(f, b + keep, 65536, &n, NULL) && n) {
            at.QuadPart += n; n += keep;
            if (cv_found(b, n, "Local skater entity available")) { CloseHandle(f); int tail = number_from(L"RESKATE_LOADER_COVER_TAIL_MS"); Sleep(tail >= 0 && tail <= 10000 ? (DWORD)tail : 500); cv_end("the skater is there"); break; }
            keep = n < 63 ? n : 63; memmove(b, b + n - keep, keep);
        }
        CloseHandle(f);
    }
    return 0;
}
static HWND WINAPI cv_my_window(DWORD ex, LPCWSTR c, LPCWSTR t, DWORD st, int x, int y, int w, int h, HWND p, HMENU m, HINSTANCE i, LPVOID v) {
    if (cv_on && c && !IS_INTRESOURCE(c) && !wcscmp(c, L"ReSkateStartupWindow")) { SetLastError(ERROR_CANCELLED); return NULL; }   /* ReSkate goes on without it */
    return CreateWindowExW(ex, c, t, st, x, y, w, h, p, m, i, v);
}
static int replace_import(HMODULE mod, const char *name, void *with);
static int cv_start(HMODULE mod, const wchar_t *logs) {
    HRSRC r = FindResourceW(cv_self, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(10)); HGLOBAL g = r ? LoadResource(cv_self, r) : NULL; WIN32_FILE_ATTRIBUTE_DATA a; ULONGLONG from = 0;
    if (!g || !cv_decode(LockResource(g), SizeofResource(cv_self, r))) return 0;
    _snwprintf(cv_log, 4300, L"%ls\\ReSkate.log", logs);
    if (GetFileAttributesExW(cv_log, GetFileExInfoStandard, &a)) from = (ULONGLONG)a.nFileSizeHigh << 32 | a.nFileSizeLow;
    cv_on = 1;
    if (!replace_import(mod, "CreateWindowExW", cv_my_window)) { cv_on = 0; return 0; }
    HANDLE t = CreateThread(NULL, 0, cv_watch, (void *)(ULONG_PTR)from, 0, NULL); if (!t) { cv_on = 0; return 0; } CloseHandle(t); return 1;
}
