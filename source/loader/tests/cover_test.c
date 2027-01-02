/* The start picture drawn over a made-up frame by a real Direct3D 12 device, without a window: saved to cover_out.raw. And the log watcher. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static char said[4096]; static void say(const char *f, ...) { va_list a; va_start(a, f); size_t k = strlen(said); vsnprintf(said + k, sizeof said - k, f, a); va_end(a); strcat(said, "|"); }
#include "../../pace.h"
#include "../../cover.h"
#include "../../keepsets.h"
static int number_from(const wchar_t *n) { (void)n; return -1; }
static int replace_import(HMODULE m, const char *n, void *w) { (void)m; return !strcmp(n, "CreateWindowExW") && w ? 1 : 0; }
static int bad; 
#define T(x) do { int k = !!(x); bad += !k; printf("%s %s\n", k ? "ok  " : "FAIL", #x); } while (0)
int main(void) {
    QueryPerformanceFrequency(&p_f); cv_self = GetModuleHandleW(NULL);
    CreateDirectoryW(L"ct", NULL); HANDLE f = CreateFileW(L"ct\\ReSkate.log", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS, 0, NULL); DWORD n;
    const char *old = "last time: Local skater entity available at\r\n", *a = "xx Local skater ent", *b = "ity available at (1)\r\n"; WriteFile(f, old, strlen(old), &n, NULL); FlushFileBuffers(f);
    T(cv_start(cv_self, L"ct")); if (!cv_on) return 1;
    T(!cv_my_window(0, L"ReSkateStartupWindow", L"", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL) && GetLastError() == ERROR_CANCELLED);
    HRESULT (WINAPI *mk)(IUnknown *, D3D_FEATURE_LEVEL, REFIID, void **) = (void *)GetProcAddress(LoadLibraryW(L"d3d12.dll"), "D3D12CreateDevice"); ID3D12Device *d = NULL; HRESULT r = mk ? mk(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&d) : -1;
    printf("device %lx\n", r); if (FAILED(r)) return 2;
    D3D12_COMMAND_QUEUE_DESC qd = {.Type = D3D12_COMMAND_LIST_TYPE_DIRECT}; ID3D12CommandQueue *q = NULL; ID3D12Device_CreateCommandQueue(d, &qd, &IID_ID3D12CommandQueue, (void **)&q); cv_queue((IUnknown *)q); T(cv_q == q);
    static const int size[][2] = {{2560, 1418}, {2560, 1440}, {1920, 1080}, {3840, 2160}, {2560, 1440}}; double base = 0; (void)base;
    for (int k = 0; k < 5; k++) { int W = size[k][0], H = size[k][1]; UINT pitch = (W * 4 + 255) & ~255; printf("-- %d x %d\n", W, H);
    D3D12_HEAP_PROPERTIES h = {.Type = D3D12_HEAP_TYPE_DEFAULT}, rb = {.Type = D3D12_HEAP_TYPE_READBACK}; ID3D12Resource *t = NULL, *o = NULL;
    D3D12_RESOURCE_DESC td = {.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width = W, .Height = H, .DepthOrArraySize = 1, .MipLevels = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0}, .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    D3D12_RESOURCE_DESC bd = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = (UINT64)pitch * H, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    T(SUCCEEDED(ID3D12Device_CreateCommittedResource(d, &h, 0, &td, D3D12_RESOURCE_STATE_PRESENT, NULL, &IID_ID3D12Resource, (void **)&t))); T(SUCCEEDED(ID3D12Device_CreateCommittedResource(d, &rb, 0, &bd, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&o)));
    double t0 = p_now(); int ok = 1; for (int i = 0; i < 60; i++) ok &= cv_draw(q, t); T(ok); printf("60 pictures %.0f ms\n", p_now() - t0);
    ID3D12CommandAllocator *ca; ID3D12GraphicsCommandList *l; ID3D12Device_CreateCommandAllocator(d, 0, &IID_ID3D12CommandAllocator, (void **)&ca); ID3D12Device_CreateCommandList(d, 0, 0, ca, NULL, &IID_ID3D12GraphicsCommandList, (void **)&l);
    D3D12_RESOURCE_BARRIER br = {.Type = 0, .Transition = {t, 0, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE}}; ID3D12GraphicsCommandList_ResourceBarrier(l, 1, &br);
    D3D12_TEXTURE_COPY_LOCATION from = {.pResource = t, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, to = {.pResource = o, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = {0, {td.Format, W, H, 1, pitch}}};
    ID3D12GraphicsCommandList_CopyTextureRegion(l, &to, 0, 0, 0, &from, NULL); ID3D12GraphicsCommandList_Close(l); ID3D12CommandList *x = (ID3D12CommandList *)l; ID3D12CommandQueue_ExecuteCommandLists(q, 1, &x);
    ID3D12Fence *fe; ID3D12Device_CreateFence(d, 0, 0, &IID_ID3D12Fence, (void **)&fe); ID3D12CommandQueue_Signal(q, fe, 1); while (ID3D12Fence_GetCompletedValue(fe) < 1) Sleep(1);
    BYTE *at; ID3D12Resource_Map(o, 0, NULL, (void **)&at); HANDLE g = CreateFileW(L"ct\\cover_out.raw", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(g, at, pitch * H, &n, NULL); CloseHandle(g);
    { int off = 0, y, x; for (y = 0; y < H; y += 7) for (x = 0; x < W - 260; x += 7) { int c, sy = H == 1418 ? y + 11 : y * (CV_H - 1) / (H - 1), sx = W == CV_W ? x : x * (CV_W - 1) / (W - 1); const BYTE *p1 = at + (size_t)y * pitch + x * 4, *p2 = cv_rgba + ((size_t)sy * CV_W + sx) * 4;
        for (c = 0; c < 3; c++) if (abs(p1[c] - p2[c]) > (W == CV_W ? 0 : 60)) off++; } printf("off %d\n", off); T(off < (W == CV_W ? 1 : W * H / 49 * 3 / 500)); }
      ID3D12Resource_Release(t); ID3D12Resource_Release(o); }
    Sleep(500); T(cv_on); WriteFile(f, a, strlen(a), &n, NULL); FlushFileBuffers(f); Sleep(400); T(cv_on); WriteFile(f, b, strlen(b), &n, NULL); FlushFileBuffers(f); Sleep(2300); T(!cv_on); T(strstr(said, "the skater is there"));
    puts(said); puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
