/* The start picture goes up as soon as the screen exists, and leaves the game's buffer order and wait count as new. Hidden window. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static char said[4096]; static void say(const char *f, ...) { va_list a; va_start(a, f); size_t k = strlen(said); vsnprintf(said + k, sizeof said - k - 2, f, a); va_end(a); strcat(said, "\n"); }
#include "../../pace.h"
#include "../../cover.h"
#include "../../keepsets.h"
static int number_from(const wchar_t *n) { (void)n; return -1; }
static int replace_import(HMODULE m, const char *n, void *w) { (void)m; (void)n; return w != NULL; }
static int bad;
#define T(x) do { int k = !!(x); bad += !k; printf("%s %s\n", k ? "ok  " : "FAIL", #x); } while (0)
static int count(HANDLE w) { int n = 0; while (n < 9 && WaitForSingleObject(w, 100) == WAIT_OBJECT_0) n++; return n; }
int main(void) {
    cv_self = GetModuleHandleW(NULL); CreateDirectoryW(L"ct", NULL); T(pace_start(0, 9, NULL, 0)); T(cv_start(cv_self, L"ct"));
    HRESULT (WINAPI *mk)(IUnknown *, D3D_FEATURE_LEVEL, REFIID, void **) = (void *)GetProcAddress(LoadLibraryW(L"d3d12.dll"), "D3D12CreateDevice"); ID3D12Device *d = NULL; T(mk && SUCCEEDED(mk(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&d))); if (!d) return 2;
    D3D12_COMMAND_QUEUE_DESC qd = {.Type = D3D12_COMMAND_LIST_TYPE_DIRECT}; ID3D12CommandQueue *q = NULL; ID3D12Device_CreateCommandQueue(d, &qd, &IID_ID3D12CommandQueue, (void **)&q);
    HRESULT (WINAPI *mf)(REFIID, void **) = (void *)GetProcAddress(LoadLibraryW(L"dxgi.dll"), "CreateDXGIFactory1"); IDXGIFactory2 *f = NULL; mf(&IID_IDXGIFactory2, (void **)&f);
    int free_[2], next[2];
    for (int k = 0; k < 2; k++) { p_first = k; HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 640, 360, NULL, NULL, NULL, NULL);
        DXGI_SWAP_CHAIN_DESC1 sd = {.Width = 640, .Height = 360, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0}, .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, .BufferCount = 3, .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD, .Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT};
        IDXGISwapChain1 *c = NULL; IDXGISwapChain3 *s = NULL; HRESULT r = IDXGIFactory2_CreateSwapChainForHwnd(f, (IUnknown *)q, w, &sd, NULL, NULL, &c); T(SUCCEEDED(r)); if (FAILED(r)) return 3;
        IDXGISwapChain1_QueryInterface(c, &IID_IDXGISwapChain3, (void **)&s); next[k] = IDXGISwapChain3_GetCurrentBackBufferIndex(s); Sleep(300);
        HANDLE h = p_waitable ? p_waitable(s) : IDXGISwapChain3_GetFrameLatencyWaitableObject(s); free_[k] = h ? count(h) : -1; printf("first=%d next buffer %d, waits free %d, pictures %llu\n", k, next[k], free_[k], (unsigned long long)cv.n); }
    T(next[0] == next[1]); T(free_[0] == free_[1]); T(cv.n == 3); T(cv_on); puts(said); puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
