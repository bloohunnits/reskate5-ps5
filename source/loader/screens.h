/* The game saves its screen size as a position in the display's list of modes, smallest first, and Wine makes that list from the desktop size:
 * position 14 is 1920x1080 on a 1080p desktop but 1920x800 on a 1440p one (a thin strip on the TV, seen 2026-12-31).
 * This leaves out the smallest modes so the desktop's own size is always at RESKATE_LOADER_SCREEN_SLOT (14 unless set, 0 = off).
 * The saved settings are never touched. Included after pace.h or qlog.h (both bring in DXGI). */
static UINT sc_same(const DXGI_MODE_DESC *a, const DXGI_MODE_DESC *b) {
    return a->Width == b->Width && a->Height == b->Height && a->RefreshRate.Numerator * (UINT64)b->RefreshRate.Denominator == b->RefreshRate.Numerator * (UINT64)a->RefreshRate.Denominator;
}
/* m: n modes sorted as DXVK gives them (width, height, rate), repeats allowed. Returns how many stay, moved to the front. */
static UINT sc_trim(DXGI_MODE_DESC *m, UINT n, UINT width, UINT height, UINT slot) {
    UINT at = 0, own = n, drop, k = 0;
    for (UINT i = 0; i < n; i++) {
        if (i && !sc_same(m + i, m + i - 1)) at++;
        if (m[i].Width == width && m[i].Height == height) { own = i; break; }
    }
    if (own == n || at <= slot) return n;
    drop = at - slot;
    for (UINT i = 0, seen = 0; i < n; i++) {
        if (i && !sc_same(m + i, m + i - 1)) seen++;
        if (seen >= drop) { k = i; break; }
    }
    memmove(m, m + k, (n - k) * sizeof *m);
    return n - k;
}
static UINT sc_slot; static HRESULT (STDMETHODCALLTYPE *sc_list)(IDXGIOutput *, DXGI_FORMAT, UINT, UINT *, DXGI_MODE_DESC *);
static HRESULT STDMETHODCALLTYPE sc_my_list(IDXGIOutput *o, DXGI_FORMAT f, UINT flags, UINT *count, DXGI_MODE_DESC *out) {
    UINT n = 0, room; HRESULT r; DEVMODEW now; DXGI_MODE_DESC *all;
    if (!count) return sc_list(o, f, flags, count, out);
    r = sc_list(o, f, flags, &n, NULL);
    memset(&now, 0, sizeof now); now.dmSize = sizeof now;
    if (FAILED(r) || !n || !EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &now) || !(all = malloc(n * sizeof *all))) return sc_list(o, f, flags, count, out);
    r = sc_list(o, f, flags, &n, all);
    if (FAILED(r)) { free(all); return sc_list(o, f, flags, count, out); }
    n = sc_trim(all, n, now.dmPelsWidth, now.dmPelsHeight, sc_slot);
    if (!out) { *count = n; free(all); return S_OK; }
    room = *count; memcpy(out, all, (room < n ? room : n) * sizeof *all);
    if (room >= n) *count = n;
    free(all);
    static LONG told; if (room >= n && !InterlockedExchange(&told, 1)) say("screen list: %ux%u kept at position %u, %u modes", (UINT)now.dmPelsWidth, (UINT)now.dmPelsHeight, sc_slot, n);
    return room < n ? DXGI_ERROR_MORE_DATA : S_OK;
}
static int sc_try(UINT slot) {
    HMODULE m = LoadLibraryW(L"dxgi.dll"); IDXGIFactory1 *f = NULL; IDXGIAdapter *a = NULL; IDXGIOutput *o = NULL;
    HRESULT (WINAPI *mk)(REFIID, void **) = m ? (void *)GetProcAddress(m, "CreateDXGIFactory1") : NULL;
    if (!mk || FAILED(mk(&IID_IDXGIFactory1, (void **)&f))) return 0;
    for (UINT i = 0; !o && SUCCEEDED(f->lpVtbl->EnumAdapters(f, i, &a)); i++) { if (FAILED(a->lpVtbl->EnumOutputs(a, 0, &o))) o = NULL; a->lpVtbl->Release(a); }
    if (o) { void **v = *(void ***)o; DWORD was;
        if (VirtualProtect(v + 8, 8, PAGE_READWRITE, &was)) { sc_slot = slot; sc_list = v[8]; v[8] = sc_my_list; VirtualProtect(v + 8, 8, was, &was); } o->lpVtbl->Release(o); }
    f->lpVtbl->Release(f); return sc_list != NULL;
}
/* No screen known to DXGI yet: keep looking for 20 s, off the game's own threads. */
static DWORD WINAPI sc_later(void *slot) {
    for (int i = 0; i < 400; i++) { Sleep(50); if (sc_try((UINT)(ULONG_PTR)slot)) { say("screen list fix: in place after %d ms", (i + 1) * 50); return 0; } }
    say("screen list fix: no screen found"); return 0;
}
static int sc_start(UINT slot) {
    HANDLE t; if (sc_try(slot)) return 1;
    t = CreateThread(NULL, 0, sc_later, (void *)(ULONG_PTR)slot, 0, NULL); if (t) CloseHandle(t);
    return 0;
}
