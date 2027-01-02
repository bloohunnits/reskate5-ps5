#include <windows.h>
#include <stdio.h>
static void say(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
#define COBJMACROS
#define CINTERFACE
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
static BOOL WINAPI fake_now(LPCWSTR a, DWORD b, DEVMODEW *d) { (void)a; if (b != ENUM_CURRENT_SETTINGS) return FALSE; d->dmPelsWidth = 2560; d->dmPelsHeight = 1440; return TRUE; }
#define EnumDisplaySettingsW fake_now
#include "../../screens.h"
static int cmp(const void *x, const void *y) { const DXGI_MODE_DESC *a = x, *b = y; if (a->Width != b->Width) return a->Width < b->Width ? -1 : 1; if (a->Height != b->Height) return a->Height < b->Height ? -1 : 1; return (int)a->RefreshRate.Numerator - (int)b->RefreshRate.Numerator; }
static UINT dw, dh;
static HRESULT STDMETHODCALLTYPE fake(IDXGIOutput *o, DXGI_FORMAT f, UINT fl, UINT *n, DXGI_MODE_DESC *m) { (void)o; (void)f; (void)fl; if (m) { for (UINT i = 0; i < 9 && i < *n; i++) { memset(m + i, 0, sizeof *m); m[i].Width = i == 8 ? dw : 100 + i; m[i].Height = i == 8 ? dh : 100; m[i].RefreshRate.Numerator = 60; m[i].RefreshRate.Denominator = 1; } if (*n < 9) return DXGI_ERROR_MORE_DATA; } *n = 9; return S_OK; }
int main(void) {
    static const int W[][2] = {{640,480},{800,600},{1024,768},{1152,864},{1280,960},{1600,1200},{960,540},{1280,720},{1600,900},{1920,1080},{2560,1440},{2880,1620},{3200,1800},{1440,900},{1680,1050},{1920,1200},{2560,1600},{1440,960},{1920,1280},{2560,1080},{1920,800},{3840,1600},{1280,1024},{1280,768}};
    static const int D[][2] = {{1920,1080},{2560,1440},{3840,2160},{1280,720}}; int bad = 0;
    for (int rates = 1; rates <= 2; rates++) for (int rep = 1; rep <= 2; rep++) for (int d = 0; d < 4; d++) {
        DXGI_MODE_DESC m[200]; UINT n = 0; memset(m, 0, sizeof m);
        for (int i = 0; i <= 24; i++) { int w = i < 24 ? W[i][0] : D[d][0], h = i < 24 ? W[i][1] : D[d][1]; if (w > D[d][0] || h > D[d][1] || (i < 24 && w == D[d][0] && h == D[d][1])) continue;
            for (int r = 0; r < rates; r++) for (int k = 0; k < rep; k++) { m[n].Width = w; m[n].Height = h; m[n].RefreshRate.Numerator = r ? 120 : 60; m[n++].RefreshRate.Denominator = 1; } }
        qsort(m, n, sizeof *m, cmp); UINT a = sc_trim(m, n, D[d][0], D[d][1], 14), b = sc_trim(m, a, D[d][0], D[d][1], 14), pos = 0, at14w = 0, at14h = 0;
        for (UINT i = 0; i < b; i++) { if (i && !sc_same(m + i, m + i - 1)) pos++; if (pos == 14 && !at14w) { at14w = m[i].Width; at14h = m[i].Height; } }
        int ok = a == b && (D[d][0] == 1280 ? !at14w || rates == 2 : (int)at14w == D[d][0] && (int)at14h == D[d][1]); bad += !ok;
        printf("%s desktop %dx%d rates %d repeats %d: %u -> %u modes, position 14 = %ux%u\n", ok ? "ok " : "BAD", D[d][0], D[d][1], rates, rep, n, a, at14w, at14h); }
    printf("problems %d\n", bad);
    { DEVMODEW now; memset(&now, 0, sizeof now); now.dmSize = sizeof now; int cur = EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &now); dw = now.dmPelsWidth; dh = now.dmPelsHeight;
        static struct IDXGIOutputVtbl v; IDXGIOutput o = {&v}; v.GetDisplayModeList = fake; void **s = (void **)&v; int slot8 = s[8] == (void *)fake; sc_slot = 4; sc_list = s[8]; s[8] = sc_my_list;
        UINT n = 0, small, big; HRESULT r = o.lpVtbl->GetDisplayModeList(&o, 28, 1, &n, NULL); DXGI_MODE_DESC m[40]; memset(m, 0xcc, sizeof m); UINT asked = n; HRESULT r2 = o.lpVtbl->GetDisplayModeList(&o, 28, 1, &n, m);
        int own = m[4].Width == dw && m[4].Height == dh, clean = m[n].Width == 0xcccccccc; small = n - 1; HRESULT r3 = o.lpVtbl->GetDisplayModeList(&o, 28, 1, &small, m); big = 40; HRESULT r4 = o.lpVtbl->GetDisplayModeList(&o, 28, 1, &big, m);
        int ok = cur && slot8 && !r && !r2 && asked == n && n == 5 && own && clean && r3 == DXGI_ERROR_MORE_DATA && !r4 && big == 5; bad += !ok;
        printf("%s live hook: desktop %ux%u, %u modes left, own size at 4: %d, no overrun: %d, small buffer %lx, big buffer %u\n", ok ? "ok " : "BAD", dw, dh, n, own, clean, r3, big); }
    printf("problems %d\n", bad);
    return bad; }
