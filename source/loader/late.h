/* A load builds 28,600 shader sets (pipeline states), and a minute in San Van draws with 451 of them (Mac, 1 January 2027). So the game gets a stand-in
 * at once, and the real set is built: during the load if an earlier session drew with it (logs\sets.bin remembers them by a sum without addresses);
 * otherwise by RESKATE_LOADER_LATE_BACK quiet threads once the load's asking is over (2; 0 = none), or the moment it is first drawn with.
 * Only command lists take a set from the game: SetPipelineState, Reset, ClearState and CreateCommandList swap the stand-in for the real one. They are
 * changed in the driver's own table where that can be written (the PS5: vkd3d-proton knows its lists by the table's address), or else list by list.
 * A first-ever start has no sets.bin: latelist.h holds sums seen while testing (off: RESKATE_LOADER_LATE_LIST=0).
 * Off: RESKATE_LOADER_LATE_SETS=0. Included by keepsets.h. */
static HRESULT STDMETHODCALLTYPE ks_my(ID3D12Device *, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *, REFIID, void **);
#include "latelist.h"
#define LT_KNOWN 65536                  /* a power of two */
#define LT_KNOWN_MOST 30000
#define LT_CODE 65536
struct lt_set { const ID3D12PipelineStateVtbl *v; volatile LONG refs, used; ID3D12PipelineState *volatile real; SRWLOCK lock; ID3D12Device *d; void *desc; SIZE_T size; ULONG64 sum; int failed; };
static int lt_on, lt_ready, lt_back = 2; static struct lt_set **lt_all; static volatile LONG lt_n, lt_next, lt_load, lt_first, lt_quiet, lt_bad, lt_no, lt_compute; static volatile LONG64 lt_asked; static double lt_long;
static SRWLOCK lt_mem_lock = SRWLOCK_INIT, lt_known_lock = SRWLOCK_INIT; static BYTE *lt_at, *lt_end; static SIZE_T lt_bytes, lt_most = 500u << 20;
static struct { ULONG64 a, b; SIZE_T n; void *p; } *lt_code; static LONG lt_codes; static ULONG64 *lt_known; static LONG lt_known_n; static ULONG64 lt_new[1024]; static LONG lt_new_n; static wchar_t lt_file[4300];
static void *lt_take_(SIZE_T n) { n = (n + 15) & ~(SIZE_T)15; if ((SIZE_T)(lt_end - lt_at) < n) { SIZE_T c = n > 4u << 20 ? n : 4u << 20; BYTE *b = VirtualAlloc(NULL, c, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!b) return NULL; lt_at = b; lt_end = b + c; lt_bytes += c; } void *p = lt_at; lt_at += n; return p; }
static void *lt_keep(const void *from, SIZE_T n, int *ok) { if (!from || !n) return NULL; AcquireSRWLockExclusive(&lt_mem_lock); void *p = lt_take_(n); ReleaseSRWLockExclusive(&lt_mem_lock); if (!p) { *ok = 0; return NULL; } memcpy(p, from, n); return p; }
static void lt_keep_code(D3D12_SHADER_BYTECODE *c, int *ok) {                   /* the same shader is in many sets: stored once */
    if (!c->pShaderBytecode || !c->BytecodeLength) { c->pShaderBytecode = NULL; c->BytecodeLength = 0; return; }
    struct ks_key k = {0}; ks_sum(&k, c->pShaderBytecode, c->BytecodeLength); AcquireSRWLockExclusive(&lt_mem_lock); int i = (int)(k.a & (LT_CODE - 1)); void *p = NULL;
    for (; lt_code[i].p; i = (i + 1) & (LT_CODE - 1)) if (lt_code[i].a == k.a && lt_code[i].b == k.b && lt_code[i].n == c->BytecodeLength) { p = lt_code[i].p; break; }
    if (!p && lt_codes < LT_CODE * 3 / 4 && (p = lt_take_(c->BytecodeLength))) { memcpy(p, c->pShaderBytecode, c->BytecodeLength); lt_code[i].a = k.a; lt_code[i].b = k.b; lt_code[i].n = c->BytecodeLength; lt_code[i].p = p; lt_codes++; }
    ReleaseSRWLockExclusive(&lt_mem_lock); if (!p) *ok = 0; else c->pShaderBytecode = p;
}
static void lt_keep_so(D3D12_STREAM_OUTPUT_DESC *o, int *ok) { D3D12_SO_DECLARATION_ENTRY *e = lt_keep(o->pSODeclaration, o->NumEntries * sizeof *e, ok); if (e) for (UINT i = 0; i < o->NumEntries; i++) if (e[i].SemanticName) e[i].SemanticName = lt_keep(e[i].SemanticName, strlen(e[i].SemanticName) + 1, ok);
    o->pSODeclaration = e; o->pBufferStrides = lt_keep(o->pBufferStrides, o->NumStrides * sizeof(UINT), ok); }
static void lt_keep_input(D3D12_INPUT_LAYOUT_DESC *l, int *ok) { D3D12_INPUT_ELEMENT_DESC *e = lt_keep(l->pInputElementDescs, l->NumElements * sizeof *e, ok); if (e) for (UINT i = 0; i < l->NumElements; i++) if (e[i].SemanticName) e[i].SemanticName = lt_keep(e[i].SemanticName, strlen(e[i].SemanticName) + 1, ok); l->pInputElementDescs = e; }
static int lt_keep_list(BYTE *p, SIZE_T n) {                                     /* ks_list has walked it already: every part is known and whole */
    int ok = 1; SIZE_T at = 0;
#define LT_PART(T) T *x = (T *)(p + at + (_Alignof(T) > 4 ? 8 : 4)); at += ((_Alignof(T) > 4 ? 8 : 4) + sizeof(T) + 7) & ~(SIZE_T)7
#define LT_SKIP(T) { LT_PART(T); (void)x; break; }
    while (at + 8 <= n) switch (*(UINT *)(p + at)) {
        case 0: LT_SKIP(void *)
        case 1: case 2: case 3: case 4: case 5: case 6: case 24: case 25: { LT_PART(D3D12_SHADER_BYTECODE); lt_keep_code(x, &ok); break; }
        case 7: { LT_PART(D3D12_STREAM_OUTPUT_DESC); lt_keep_so(x, &ok); break; }
        case 8: LT_SKIP(D3D12_BLEND_DESC)
        case 9: case 13: case 14: case 16: case 18: case 20: LT_SKIP(UINT)
        case 10: LT_SKIP(D3D12_RASTERIZER_DESC)
        case 11: LT_SKIP(D3D12_DEPTH_STENCIL_DESC)
        case 12: { LT_PART(D3D12_INPUT_LAYOUT_DESC); lt_keep_input(x, &ok); break; }
        case 15: LT_SKIP(struct D3D12_RT_FORMAT_ARRAY)
        case 17: LT_SKIP(DXGI_SAMPLE_DESC)
        case 19: { LT_PART(D3D12_CACHED_PIPELINE_STATE); x->pCachedBlob = NULL; x->CachedBlobSizeInBytes = 0; break; }
        case 21: { typedef struct { D3D12_DEPTH_STENCIL_DESC s; BOOL bounds; } D1; LT_SKIP(D1) }
        case 22: { LT_PART(D3D12_VIEW_INSTANCING_DESC); x->pViewInstanceLocations = lt_keep(x->pViewInstanceLocations, x->ViewInstanceCount * sizeof *x->pViewInstanceLocations, &ok); break; }
        default: return 0; }
    return ok;
}
static ID3D12PipelineState *lt_real(struct lt_set *s) {
    if (s->real) return s->real;
    AcquireSRWLockExclusive(&s->lock);
    if (!s->real && !s->failed) { void *p = NULL; HRESULT r; if (s->size) { D3D12_PIPELINE_STATE_STREAM_DESC l = {s->size, s->desc}; r = ks_make2((ID3D12Device2 *)s->d, &l, &IID_ID3D12PipelineState, &p); } else r = ks_make(s->d, s->desc, &IID_ID3D12PipelineState, &p);
        if (r == S_OK && p) s->real = p; else { s->failed = 1; if (InterlockedIncrement(&lt_bad) <= 5) say("late sets: one could not be built, %08lx", (unsigned long)r); } }
    ReleaseSRWLockExclusive(&s->lock); return s->real;
}
static int lt_is_known(ULONG64 v, int add) { int i = (int)(v >> 20 & (LT_KNOWN - 1)), is = 0; if (!v) return 1; for (; lt_known[i]; i = (i + 1) & (LT_KNOWN - 1)) if (lt_known[i] == v) { is = 1; break; } if (!is && add && lt_known_n < LT_KNOWN_MOST) { lt_known[i] = v; lt_known_n++; } return is; }
static ID3D12PipelineState *lt_draw(struct lt_set *s) {                          /* the game draws with it */
    if (!s->used && !InterlockedExchange(&s->used, 1)) { AcquireSRWLockExclusive(&lt_known_lock); if (lt_new_n < 1024 && lt_known_n < LT_KNOWN_MOST && !lt_is_known(s->sum, 1)) lt_new[lt_new_n++] = s->sum; ReleaseSRWLockExclusive(&lt_known_lock); }
    if (s->real) return s->real;
    double t = p_now(); ID3D12PipelineState *p = lt_real(s); t = p_now() - t; InterlockedIncrement(&lt_first); if (t > lt_long) lt_long = t; return p;
}
/* the stand-in itself: never let go, as the kept sets are */
static HRESULT STDMETHODCALLTYPE lt_qi(ID3D12PipelineState *p, REFIID i, void **out) { struct lt_set *s = (void *)p; if (!out) return E_POINTER;
    if (IsEqualGUID(i, &IID_ID3D12PipelineState) || IsEqualGUID(i, &IID_IUnknown) || IsEqualGUID(i, &IID_ID3D12Object) || IsEqualGUID(i, &IID_ID3D12DeviceChild) || IsEqualGUID(i, &IID_ID3D12Pageable)) { InterlockedIncrement(&s->refs); *out = p; return S_OK; }
    *out = NULL; p = lt_real(s); return p ? ID3D12PipelineState_QueryInterface(p, i, out) : E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE lt_add(ID3D12PipelineState *p) { return InterlockedIncrement(&((struct lt_set *)p)->refs); }
static ULONG STDMETHODCALLTYPE lt_rel(ID3D12PipelineState *p) { return InterlockedDecrement(&((struct lt_set *)p)->refs); }
static HRESULT STDMETHODCALLTYPE lt_getpd(ID3D12PipelineState *p, REFGUID g, UINT *n, void *d) { p = lt_real((void *)p); return p ? ID3D12PipelineState_GetPrivateData(p, g, n, d) : E_FAIL; }
static HRESULT STDMETHODCALLTYPE lt_setpd(ID3D12PipelineState *p, REFGUID g, UINT n, const void *d) { p = lt_real((void *)p); return p ? ID3D12PipelineState_SetPrivateData(p, g, n, d) : E_FAIL; }
static HRESULT STDMETHODCALLTYPE lt_setpi(ID3D12PipelineState *p, REFGUID g, const IUnknown *d) { p = lt_real((void *)p); return p ? ID3D12PipelineState_SetPrivateDataInterface(p, g, d) : E_FAIL; }
static HRESULT STDMETHODCALLTYPE lt_name(ID3D12PipelineState *p, const WCHAR *n) { (void)p; (void)n; return S_OK; }
static HRESULT STDMETHODCALLTYPE lt_dev(ID3D12PipelineState *p, REFIID i, void **out) { return ID3D12Device_QueryInterface(((struct lt_set *)p)->d, i, out); }
static HRESULT STDMETHODCALLTYPE lt_blob(ID3D12PipelineState *p, ID3DBlob **b) { p = lt_real((void *)p); return p ? ID3D12PipelineState_GetCachedBlob(p, b) : E_FAIL; }
static const ID3D12PipelineStateVtbl lt_v = {lt_qi, lt_add, lt_rel, lt_getpd, lt_setpd, lt_setpi, lt_name, lt_dev, lt_blob};
static ID3D12PipelineState *lt_un(ID3D12PipelineState *p) { return p && p->lpVtbl == &lt_v ? lt_draw((struct lt_set *)p) : p; }
/* NULL: this one is built the usual way */
static ID3D12PipelineState *lt_make(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, const D3D12_PIPELINE_STATE_STREAM_DESC *l, ULONG64 sum, ID3D12RootSignature *root) {
    if (lt_bytes > lt_most || lt_n >= KS_MOST) return NULL;
    int ok = 1; struct lt_set z = {.v = &lt_v, .refs = 1, .d = d, .sum = sum}, *s;
    if (q) { D3D12_GRAPHICS_PIPELINE_STATE_DESC c = *q; lt_keep_code(&c.VS, &ok); lt_keep_code(&c.PS, &ok); lt_keep_code(&c.DS, &ok); lt_keep_code(&c.HS, &ok); lt_keep_code(&c.GS, &ok); lt_keep_so(&c.StreamOutput, &ok); lt_keep_input(&c.InputLayout, &ok);
        c.CachedPSO.pCachedBlob = NULL; c.CachedPSO.CachedBlobSizeInBytes = 0; z.desc = lt_keep(&c, sizeof c, &ok); }
    else { z.desc = lt_keep(l->pPipelineStateSubobjectStream, l->SizeInBytes, &ok); z.size = l->SizeInBytes; if (!ok || !lt_keep_list(z.desc, z.size)) return NULL; }
    if (!ok || !(s = lt_keep(&z, sizeof z, &ok))) return NULL;
    ID3D12RootSignature_AddRef(root); AcquireSRWLockShared(&lt_known_lock); int known = lt_is_known(sum, 0); ReleaseSRWLockShared(&lt_known_lock);
    if (known) { InterlockedIncrement(&lt_load); if (!lt_real(s)) return NULL; }
    LONG at = InterlockedIncrement(&lt_n) - 1; if (at < KS_MOST) lt_all[at] = s; lt_asked = (LONG64)GetTickCount64(); return (ID3D12PipelineState *)s;
}
/* command lists */
static struct { void **was, **own; } lt_lv[16]; static volatile LONG lt_ln; static SRWLOCK lt_ll = SRWLOCK_INIT; static int lt_place;
static void (STDMETHODCALLTYPE *lt_setp[16])(ID3D12GraphicsCommandList *, ID3D12PipelineState *); static HRESULT (STDMETHODCALLTYPE *lt_res[16])(ID3D12GraphicsCommandList *, ID3D12CommandAllocator *, ID3D12PipelineState *); static void (STDMETHODCALLTYPE *lt_clr[16])(ID3D12GraphicsCommandList *, ID3D12PipelineState *);
static int lt_which(void *l) { void **v = *(void ***)l; LONG n = lt_ln; for (int i = 0; i < n; i++) if (lt_lv[i].own == v) return i; return 0; }
static void STDMETHODCALLTYPE lt_mysetp(ID3D12GraphicsCommandList *l, ID3D12PipelineState *p) { ID3D12PipelineState *r = lt_un(p); if (r || !p) lt_setp[lt_which(l)](l, r); }
static HRESULT STDMETHODCALLTYPE lt_myres(ID3D12GraphicsCommandList *l, ID3D12CommandAllocator *a, ID3D12PipelineState *p) { return lt_res[lt_which(l)](l, a, lt_un(p)); }
static void STDMETHODCALLTYPE lt_myclr(ID3D12GraphicsCommandList *l, ID3D12PipelineState *p) { lt_clr[lt_which(l)](l, lt_un(p)); }
static int lt_list(void *l) { enum { A = offsetof(ID3D12GraphicsCommandListVtbl, SetPipelineState) / 8, B = offsetof(ID3D12GraphicsCommandListVtbl, Reset) / 8, C = offsetof(ID3D12GraphicsCommandListVtbl, ClearState) / 8 };
    if (!l) return 0;
    void **v = *(void ***)l; int ok = 0, i; SIZE_T g; AcquireSRWLockExclusive(&lt_ll);
    for (i = 0; i < lt_ln && lt_lv[i].was != v && lt_lv[i].own != v; i++) { }
    if (i < lt_ln) ok = 1;
    else if (i < 16) { void **o = v; DWORD was; lt_setp[i] = (void *)v[A]; lt_res[i] = (void *)v[B]; lt_clr[i] = (void *)v[C];
        int w = VirtualProtect(v + C, (A - C + 1) * 8, PAGE_READWRITE, &was); _Static_assert(C > B && A > C, "order"); DWORD was2; w = w && VirtualProtect(v + B, 8, PAGE_READWRITE, &was2);
        if (!w) { o = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (o && !ReadProcessMemory(GetCurrentProcess(), v, o, 110 * 8, &g)) o = NULL; }
        if (o) { lt_lv[i].was = v; lt_lv[i].own = o; MemoryBarrier(); lt_ln = i + 1; o[A] = (void *)lt_mysetp; o[B] = (void *)lt_myres; o[C] = (void *)lt_myclr; ok = 1; }
        if (w) { VirtualProtect(v + B, 8, was2, &was2); VirtualProtect(v + C, (A - C + 1) * 8, was, &was); lt_place = 1; } }
    if (ok && *(void ***)l != lt_lv[i].own) *(void ***)l = lt_lv[i].own;
    ReleaseSRWLockExclusive(&lt_ll); return ok; }
static HRESULT (STDMETHODCALLTYPE *lt_mk)(ID3D12Device *, UINT, D3D12_COMMAND_LIST_TYPE, ID3D12CommandAllocator *, ID3D12PipelineState *, REFIID, void **); static HRESULT (STDMETHODCALLTYPE *lt_mk1)(ID3D12Device4 *, UINT, D3D12_COMMAND_LIST_TYPE, D3D12_COMMAND_LIST_FLAGS, REFIID, void **);
static HRESULT STDMETHODCALLTYPE lt_mymk(ID3D12Device *d, UINT n, D3D12_COMMAND_LIST_TYPE t, ID3D12CommandAllocator *a, ID3D12PipelineState *p, REFIID iid, void **o) { HRESULT r = lt_mk(d, n, t, a, lt_un(p), iid, o); if (r == S_OK && o) lt_list(*o); return r; }
static HRESULT STDMETHODCALLTYPE lt_mymk1(ID3D12Device4 *d, UINT n, D3D12_COMMAND_LIST_TYPE t, D3D12_COMMAND_LIST_FLAGS f, REFIID iid, void **o) { HRESULT r = lt_mk1(d, n, t, f, iid, o); if (r == S_OK && o) lt_list(*o); return r; }
/* Where the table can't be written (the Mac), lists the game made before this are still the driver's own: each is changed when it is first sent off. */
static void (STDMETHODCALLTYPE *lt_ex)(ID3D12CommandQueue *, UINT, ID3D12CommandList *const *); static volatile LONG lt_old;
static void STDMETHODCALLTYPE lt_myex(ID3D12CommandQueue *q, UINT n, ID3D12CommandList *const *l) { lt_ex(q, n, l); for (UINT i = 0; i < n; i++) { void **v = *(void ***)l[i]; int own = 0; for (int k = 0; k < lt_ln; k++) own |= lt_lv[k].own == v; if (!own && lt_list(l[i])) InterlockedIncrement(&lt_old); } }
static int lt_queue(ID3D12CommandQueue *q) { void **v = *(void ***)q, **o = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); SIZE_T g; int a = offsetof(ID3D12CommandQueueVtbl, ExecuteCommandLists) / 8; if (!o || !ReadProcessMemory(GetCurrentProcess(), v, o, 40 * 8, &g)) return 0; lt_ex = (void *)o[a]; o[a] = (void *)lt_myex; *(void ***)q = o; return 1; }
/* How long after the last request the quiet building starts. 3 s put it on top of the city streaming in: 7 to 8 cores busy and 55 FPS for the first 15 s (PS5, 2027-01-01). */
static ULONG64 lt_hold = 20000;
static DWORD WINAPI lt_builder(void *x) { (void)x; SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); for (;;) { LONG i = lt_next; if (i >= lt_n || i >= KS_MOST || GetTickCount64() - (ULONG64)lt_asked < lt_hold) { Sleep(200); continue; }
        if (InterlockedCompareExchange(&lt_next, i + 1, i) != i) continue; 
        struct lt_set *s = lt_all[i]; if (!s) { Sleep(1); s = lt_all[i]; } if (s && !s->real && !s->failed) { lt_real(s); InterlockedIncrement(&lt_quiet); } } return 0; }
static void lt_save(void) { ULONG64 v[1024]; AcquireSRWLockExclusive(&lt_known_lock); LONG n = lt_new_n; memcpy(v, lt_new, n * 8); lt_new_n = 0; ReleaseSRWLockExclusive(&lt_known_lock); if (!n || !lt_file[0]) return;
    HANDLE f = CreateFileW(lt_file, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL); if (f == INVALID_HANDLE_VALUE) return; LARGE_INTEGER z; DWORD k; if (GetFileSizeEx(f, &z)) { z.QuadPart &= ~7LL; if (SetFilePointerEx(f, z, NULL, FILE_BEGIN)) WriteFile(f, v, n * 8, &k, NULL); } CloseHandle(f); }
static int lt_listed = 1;
static void lt_read(void) { if (lt_listed) for (size_t i = 0; i < sizeof lt_start / sizeof *lt_start; i++) lt_is_known(lt_start[i], 1); HANDLE f = CreateFileW(lt_file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return; ULONG64 v[512]; DWORD k; while (ReadFile(f, v, sizeof v, &k, NULL) && k >= 8) for (DWORD i = 0; i < k / 8; i++) lt_is_known(v[i], 1); CloseHandle(f); }
static DWORD WINAPI lt_tell(void *x) { (void)x; LONG a = -1, b = -1, c = 0, done = 0; for (;;) { Sleep(5000); lt_save(); LONG n = lt_n, f = lt_first, no = lt_no; int end = lt_next >= n && n != done; if ((n == a && f == b && no == c && !end)) continue; a = n; b = f; c = no; if (end) done = n;
        say("late sets: %ld stand-ins; built in the load %ld, when first drawn with %ld (longest %.1f ms), quietly %ld%s; %ld known from use; %ld shaders, %ld MB stored; %ld early lists; built at once: %ld drawing, %ld compute", n, (long)lt_load, f, lt_long, (long)lt_quiet, end ? ", all done" : "", (long)lt_known_n, (long)lt_codes, (long)(lt_bytes >> 20), (long)lt_old, (long)lt_no, (long)lt_compute); lt_long = 0; } return 0; }
static void lt_room(void) { lt_code = VirtualAlloc(NULL, LT_CODE * sizeof *lt_code, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); lt_known = VirtualAlloc(NULL, LT_KNOWN * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); lt_all = VirtualAlloc(NULL, KS_MOST * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); lt_ready = lt_code && lt_known && lt_all; }
/* d's table already has ks_my in it. Every kind of list is made once, so their tables are changed before any stand-in is given out. */
static void lt_hook(ID3D12Device *d, ID3D12CommandQueue *q) { int kinds = 0, a = offsetof(ID3D12DeviceVtbl, CreateCommandList) / 8, b = offsetof(ID3D12Device4Vtbl, CreateCommandList1) / 8; ID3D12Device4 *d4 = NULL; void **v = *(void ***)d; if (!lt_on || v[offsetof(ID3D12DeviceVtbl, CreateGraphicsPipelineState) / 8] != (void *)ks_my) return; lt_room(); if (!lt_ready) return; lt_ready = 0;
    static const D3D12_COMMAND_LIST_TYPE ty[4] = {D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_TYPE_BUNDLE, D3D12_COMMAND_LIST_TYPE_COMPUTE, D3D12_COMMAND_LIST_TYPE_COPY};
    for (int i = 0; i < 4; i++) { ID3D12CommandAllocator *al = NULL; ID3D12GraphicsCommandList *l = NULL; if (SUCCEEDED(ID3D12Device_CreateCommandAllocator(d, ty[i], &IID_ID3D12CommandAllocator, (void **)&al)) && al && SUCCEEDED(ID3D12Device_CreateCommandList(d, 0, ty[i], al, NULL, &IID_ID3D12GraphicsCommandList, (void **)&l)) && l && lt_list(l)) kinds |= 1 << i;
        if (l) { ID3D12GraphicsCommandList_Close(l); ID3D12GraphicsCommandList_Release(l); } if (al) ID3D12CommandAllocator_Release(al); }
    DWORD o; if (!(kinds & 1) || !VirtualProtect(v + a, 8, PAGE_READWRITE, &o)) { say("late sets: off, lists could not be changed (%d)", kinds); return; }
    lt_mk = (void *)v[a]; v[a] = (void *)lt_mymk; VirtualProtect(v + a, 8, o, &o);
    if (SUCCEEDED(ID3D12Device_QueryInterface(d, &IID_ID3D12Device4, (void **)&d4)) && d4) { void **v4 = *(void ***)d4; if (VirtualProtect(v4 + b, 8, PAGE_READWRITE, &o)) { lt_mk1 = (void *)v4[b]; v4[b] = (void *)lt_mymk1; VirtualProtect(v4 + b, 8, o, &o); } ID3D12Device4_Release(d4); }
    if (!lt_place && q) say("late sets: early lists are changed when sent off: %d", lt_queue(q));
    lt_read(); lt_asked = (LONG64)GetTickCount64(); lt_ready = 1; say("late sets: on, kinds of lists %d, %ld tables, changed in place: %d; %ld sets known from use", kinds, (long)lt_ln, lt_place, (long)lt_known_n);
    HANDLE t = CreateThread(NULL, 0, lt_tell, NULL, 0, NULL); if (t) CloseHandle(t); for (int i = 0; i < lt_back && i < 8; i++) if ((t = CreateThread(NULL, 0, lt_builder, NULL, 0, NULL))) CloseHandle(t); }
