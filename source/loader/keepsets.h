/* Every map load builds the same 25,000 shader sets (pipeline states) of the game's root level again, and the map's end throws them away:
 * 25 s of every load on the PS5, in "Starting level load". Here each one is kept, and asked for again it is handed back. Two requests are the
 * same only if everything in them is: shader code, root signature, blending, formats and so on, compared by a 128-bit sum.
 * The game asks with CreatePipelineState (a list of parts) where the driver has it, as on the PS5, and with CreateGraphicsPipelineState on the Mac.
 * Off: RESKATE_LOADER_KEEP_SETS=0. Included after pace.h. */
#define KS_SLOTS 131072                 /* a power of two */
#define KS_MOST 90000
struct ks_key { ULONG64 a, b, same; int whole; };   /* same: the sum without addresses, good in the next session too; whole: a drawing set, which late.h may build later */
static struct { struct ks_key k; ID3D12PipelineState *p; } *ks_tab; static SRWLOCK ks_lock = SRWLOCK_INIT; static int ks_on; static LONG ks_n; static volatile LONG ks_full;
static volatile LONG ks_asked, ks_again, ks_us; static volatile LONG64 ks_last;
static HRESULT (STDMETHODCALLTYPE *ks_make)(ID3D12Device *, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *, REFIID, void **);
static ULONG64 ks_mul(ULONG64 a, ULONG64 b) { unsigned __int128 m = (unsigned __int128)a * b; return (ULONG64)m ^ (ULONG64)(m >> 64); }
static void ks_sum(struct ks_key *k, const void *data, size_t n) {
    const BYTE *p = data; ULONG64 a = k->a ^ (n * 0x9e3779b97f4a7c15ULL), b = k->b + n, x, y;
    for (; n >= 16; n -= 16, p += 16) { memcpy(&x, p, 8); memcpy(&y, p + 8, 8); a = ks_mul(a ^ x ^ 0xa0761d6478bd642fULL, y ^ 0xe7037ed1a0b428dbULL) + b; b = ks_mul(b ^ y ^ 0x8ebc6af09c88c6e3ULL, x ^ 0x589965cc75374cc3ULL) ^ (a << 1 | a >> 63); }
    x = y = 0; if (n > 8) { memcpy(&x, p, 8); memcpy(&y, p + 8, n - 8); } else memcpy(&x, p, n);
    k->a = ks_mul(a ^ x ^ 0xa0761d6478bd642fULL, y ^ b ^ 0xe7037ed1a0b428dbULL); k->b = ks_mul(b ^ y ^ 0x8ebc6af09c88c6e3ULL, x ^ k->a ^ 0x589965cc75374cc3ULL);
}
static void ks_num(struct ks_key *k, ULONG64 v) { ks_sum(k, &v, 8); }
static void ks_text(struct ks_key *k, const char *s) { if (s) ks_sum(k, s, strlen(s)); else ks_num(k, ~0ULL); }
static void ks_code(struct ks_key *k, const D3D12_SHADER_BYTECODE *c) { ks_num(k, c->pShaderBytecode ? c->BytecodeLength : 0); if (c->pShaderBytecode && c->BytecodeLength) ks_sum(k, c->pShaderBytecode, c->BytecodeLength); }
static void ks_so(struct ks_key *k, const D3D12_STREAM_OUTPUT_DESC *o) { ks_num(k, o->NumEntries); ks_num(k, o->NumStrides); ks_num(k, o->RasterizedStream);
    for (UINT i = 0; i < o->NumEntries; i++) { const D3D12_SO_DECLARATION_ENTRY *e = o->pSODeclaration + i; ks_text(k, e->SemanticName); UINT v[] = {e->Stream, e->SemanticIndex, e->StartComponent, e->ComponentCount, e->OutputSlot}; ks_sum(k, v, sizeof v); }
    if (o->NumStrides) ks_sum(k, o->pBufferStrides, o->NumStrides * sizeof(UINT)); }
static void ks_blend(struct ks_key *k, const D3D12_BLEND_DESC *b) { UINT w[2] = {b->AlphaToCoverageEnable, b->IndependentBlendEnable}; ks_sum(k, w, sizeof w);
    for (int i = 0; i < 8; i++) { const D3D12_RENDER_TARGET_BLEND_DESC *t = b->RenderTarget + i; UINT v[] = {t->BlendEnable, t->LogicOpEnable, t->SrcBlend, t->DestBlend, t->BlendOp, t->SrcBlendAlpha, t->DestBlendAlpha, t->BlendOpAlpha, t->LogicOp, t->RenderTargetWriteMask}; ks_sum(k, v, sizeof v); } }
static void ks_depth(struct ks_key *k, const D3D12_DEPTH_STENCIL_DESC *s) { UINT v[] = {s->DepthEnable, s->DepthWriteMask, s->DepthFunc, s->StencilEnable, s->StencilReadMask, s->StencilWriteMask,
    s->FrontFace.StencilFailOp, s->FrontFace.StencilDepthFailOp, s->FrontFace.StencilPassOp, s->FrontFace.StencilFunc, s->BackFace.StencilFailOp, s->BackFace.StencilDepthFailOp, s->BackFace.StencilPassOp, s->BackFace.StencilFunc}; ks_sum(k, v, sizeof v); }
static void ks_input(struct ks_key *k, const D3D12_INPUT_LAYOUT_DESC *l) { ks_num(k, l->NumElements);
    for (UINT i = 0; i < l->NumElements; i++) { const D3D12_INPUT_ELEMENT_DESC *e = l->pInputElementDescs + i; ks_text(k, e->SemanticName); UINT v[] = {e->SemanticIndex, e->Format, e->InputSlot, e->AlignedByteOffset, e->InputSlotClass, e->InstanceDataStepRate}; ks_sum(k, v, sizeof v); } }
static struct ks_key ks_of(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q) {     /* field by field: the gaps between fields hold rubbish */
    struct ks_key k = {.a = 0x1234567, .b = 0x89abcdef};
    ks_code(&k, &q->VS); ks_code(&k, &q->PS); ks_code(&k, &q->DS); ks_code(&k, &q->HS); ks_code(&k, &q->GS);
    ks_so(&k, &q->StreamOutput); ks_blend(&k, &q->BlendState);
    ks_num(&k, q->SampleMask); ks_sum(&k, &q->RasterizerState, sizeof q->RasterizerState);      /* eleven 4-byte fields, no gaps */
    ks_depth(&k, &q->DepthStencilState); ks_input(&k, &q->InputLayout);
    { UINT v[] = {q->IBStripCutValue, q->PrimitiveTopologyType, q->NumRenderTargets, q->DSVFormat, q->SampleDesc.Count, q->SampleDesc.Quality, q->NodeMask, q->Flags}; ks_sum(&k, v, sizeof v); }
    ks_sum(&k, q->RTVFormats, sizeof q->RTVFormats);
    k.same = k.a; k.whole = 1; ks_num(&k, (ULONG_PTR)d); ks_num(&k, (ULONG_PTR)q->pRootSignature); return k;
}
/* A list of parts: each a 4-byte kind, then its data at the data's own alignment, the whole rounded up to 8. 0 when a part is unknown, or there is
 * no root signature: then the request is left alone. Part kinds are d3d12.h's numbers. */
static int ks_list(ID3D12Device *d, const D3D12_PIPELINE_STATE_STREAM_DESC *q, struct ks_key *out, ID3D12RootSignature **root) {
    struct ks_key k = {.a = 0x7654321, .b = 0xfedcba98}; const BYTE *p = q->pPipelineStateSubobjectStream; SIZE_T at = 0, n = q->SizeInBytes; *root = NULL; if (!p) return 0; int whole = 1;
#define KS_PART(T) const T *x = (const T *)(p + at + (_Alignof(T) > 4 ? 8 : 4)); SIZE_T size = ((_Alignof(T) > 4 ? 8 : 4) + sizeof(T) + 7) & ~(SIZE_T)7; if (at + size > n) return 0; at += size
#define KS_PLAIN(T) { KS_PART(T); ks_sum(&k, x, sizeof *x); break; }
    while (at + 8 <= n) { UINT kind = *(const UINT *)(p + at); ks_num(&k, 0x5000 + kind);
        switch (kind) {
        case 0: { typedef ID3D12RootSignature *R; KS_PART(R); *root = *x; break; }
        case 1: case 2: case 3: case 4: case 5: case 6: case 24: case 25: { KS_PART(D3D12_SHADER_BYTECODE); ks_code(&k, x); if (kind == 6 && x->pShaderBytecode && x->BytecodeLength) whole = 0; break; }   /* the PS5 is asked with every kind of shader in the list, most of them empty */
        case 7: { KS_PART(D3D12_STREAM_OUTPUT_DESC); ks_so(&k, x); break; }
        case 8: { KS_PART(D3D12_BLEND_DESC); ks_blend(&k, x); break; }
        case 9: case 13: case 14: case 16: case 18: case 20: KS_PLAIN(UINT)
        case 10: KS_PLAIN(D3D12_RASTERIZER_DESC)
        case 11: { KS_PART(D3D12_DEPTH_STENCIL_DESC); ks_depth(&k, x); break; }
        case 12: { KS_PART(D3D12_INPUT_LAYOUT_DESC); ks_input(&k, x); break; }
        case 15: KS_PLAIN(struct D3D12_RT_FORMAT_ARRAY)
        case 17: KS_PLAIN(DXGI_SAMPLE_DESC)
        case 19: { KS_PART(D3D12_CACHED_PIPELINE_STATE); (void)x; break; }      /* only a hint for the driver */
        case 21: { typedef struct { D3D12_DEPTH_STENCIL_DESC s; BOOL bounds; } D1; KS_PART(D1); ks_depth(&k, &x->s); ks_num(&k, x->bounds); break; }   /* the same fields, then one more */
        case 22: { KS_PART(D3D12_VIEW_INSTANCING_DESC); ks_num(&k, x->ViewInstanceCount); ks_num(&k, x->Flags); if (x->ViewInstanceCount) ks_sum(&k, x->pViewInstanceLocations, x->ViewInstanceCount * sizeof *x->pViewInstanceLocations); break; }
        default: return 0;                                                      /* newer kinds */
        } }
    k.same = k.a; k.whole = whole; ks_num(&k, (ULONG_PTR)d); ks_num(&k, (ULONG_PTR)*root); *out = k; return at == n && *root != NULL;
}
static ID3D12PipelineState *ks_find(struct ks_key k, int *slot) { int i = (int)(k.a & (KS_SLOTS - 1)); for (; ks_tab[i].p; i = (i + 1) & (KS_SLOTS - 1)) if (ks_tab[i].k.a == k.a && ks_tab[i].k.b == k.b) return ks_tab[i].p; *slot = i; return NULL; }
static HRESULT (STDMETHODCALLTYPE *ks_make2)(ID3D12Device2 *, const D3D12_PIPELINE_STATE_STREAM_DESC *, REFIID, void **); static volatile LONG ks_odd;
#include "late.h"
#ifdef SHARE
#include "setgate.h"
#endif
static HRESULT ks_give(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, const D3D12_PIPELINE_STATE_STREAM_DESC *l, struct ks_key k, ID3D12RootSignature *root, double t, REFIID iid, void **out) {
    int slot = 0; ID3D12PipelineState *p; HRESULT r; InterlockedIncrement(&ks_asked);
    AcquireSRWLockShared(&ks_lock); p = ks_find(k, &slot); ReleaseSRWLockShared(&ks_lock);      /* never let go once kept, so p stays good */
    if (p) { InterlockedIncrement(&ks_again); r = ID3D12PipelineState_QueryInterface(p, iid, out); }
    else {
#ifdef SHARE
        int gate = lt_ready ? -1 : sg_enter();
#endif
        ID3D12PipelineState *late = lt_ready && k.whole && !ks_full ? lt_make(d, q, l, k.same, root) : NULL;
        if (!late && lt_ready) InterlockedIncrement(k.whole ? &lt_no : &lt_compute);
        if (late) { r = ID3D12PipelineState_QueryInterface(late, iid, out); ID3D12PipelineState_Release(late); }
        else r = q ? ks_make(d, q, iid, out) : ks_make2((ID3D12Device2 *)d, l, iid, out);
#ifdef SHARE
        sg_leave(gate);
#endif
        if (r == S_OK && *out && !ks_full && SUCCEEDED(((IUnknown *)*out)->lpVtbl->QueryInterface((IUnknown *)*out, &IID_ID3D12PipelineState, (void **)&p))) {
            AcquireSRWLockExclusive(&ks_lock);
            if (!ks_find(k, &slot) && ks_n < KS_MOST) { ID3D12RootSignature_AddRef(root); ks_tab[slot].k = k; ks_tab[slot].p = p; p = NULL; ks_n++; }   /* the root signature stays too: its address is part of the sum */
            if (ks_n >= KS_MOST) ks_full = 1; else if (!(ks_n & 511)) { MEMORYSTATUSEX m = {.dwLength = sizeof m}; if (GlobalMemoryStatusEx(&m) && m.ullAvailPhys < 900ULL << 20) ks_full = 1; }
            ReleaseSRWLockExclusive(&ks_lock); if (p) ID3D12PipelineState_Release(p);
        }
    }
    InterlockedExchangeAdd(&ks_us, (LONG)((p_now() - t) * 1000)); ks_last = (LONG64)GetTickCount64(); return r;
}
static HRESULT STDMETHODCALLTYPE ks_my(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, REFIID iid, void **out) {
    if (!q || !out || !q->pRootSignature) return ks_make(d, q, iid, out);      /* without one it is taken from the shader: left alone */
    double t = p_now(); return ks_give(d, q, NULL, ks_of(d, q), q->pRootSignature, t, iid, out);
}
static HRESULT STDMETHODCALLTYPE ks_my2(ID3D12Device2 *d, const D3D12_PIPELINE_STATE_STREAM_DESC *l, REFIID iid, void **out) {
    struct ks_key k; ID3D12RootSignature *root; double t = p_now(); if (!l || !out || !ks_list((ID3D12Device *)d, l, &k, &root)) { InterlockedIncrement(&ks_odd); return ks_make2(d, l, iid, out); }
    return ks_give((ID3D12Device *)d, NULL, l, k, root, t, iid, out);
}
/* Only watched: the one big heap a map's models live in, to see when it is made and whether it was given. */
static HRESULT (STDMETHODCALLTYPE *ks_heap)(ID3D12Device *, const D3D12_HEAP_DESC *, REFIID, void **);
static HRESULT STDMETHODCALLTYPE ks_my_heap(ID3D12Device *d, const D3D12_HEAP_DESC *q, REFIID iid, void **out) {
    double t = p_now(); HRESULT r = ks_heap(d, q, iid, out); if (q && q->SizeInBytes >= 400ull << 20) say("big heap: %llu MB, answer %08lx, %.1f ms", (unsigned long long)(q->SizeInBytes >> 20), (unsigned long)r, p_now() - t); return r; }
static DWORD WINAPI ks_tell(void *x) { (void)x; LONG a = 0, g = 0, u = 0; for (;;) { Sleep(1000); if (ks_asked - a < 200 || GetTickCount64() - (ULONG64)ks_last < 1500) continue;
    say("shader sets: %ld asked for, %ld of them kept from before, %.1f s of work; %ld kept, %ld left alone%s", (long)(ks_asked - a), (long)(ks_again - g), (ks_us - u) / 1e6, (long)ks_n, (long)ks_odd, ks_full ? ", no more room" : ""); a = ks_asked; g = ks_again; u = ks_us; } return 0; }
#ifdef SHARE
#include "setused.h"
#endif
static void ks_hook(IUnknown *q) {                                  /* the game's own device, from the queue it draws with */
    ID3D12CommandQueue *c = NULL; ID3D12Device *d = NULL; if (!ks_on || ks_make || !q || FAILED(q->lpVtbl->QueryInterface(q, &IID_ID3D12CommandQueue, (void **)&c))) return;
    if (SUCCEEDED(ID3D12CommandQueue_GetDevice(c, &IID_ID3D12Device, (void **)&d)) && d && (ks_tab = VirtualAlloc(NULL, KS_SLOTS * sizeof *ks_tab, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))) {
        int at = offsetof(ID3D12DeviceVtbl, CreateGraphicsPipelineState) / sizeof(void *); void **v = *(void ***)d, **own = NULL; SIZE_T g;
        p_slot(v, at, ks_my, (void **)&ks_make);
        if (!ks_make && (own = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) && ReadProcessMemory(GetCurrentProcess(), v, own, 110 * sizeof(void *), &g)) { ks_make = (void *)own[at]; own[at] = (void *)ks_my; *(void ***)d = own; }   /* the Mac: its table can't be written, so this device gets its own */
        ID3D12Device2 *d2 = NULL; int at2 = offsetof(ID3D12Device2Vtbl, CreatePipelineState) / sizeof(void *);
        if (ks_make && SUCCEEDED(ID3D12Device_QueryInterface(d, &IID_ID3D12Device2, (void **)&d2)) && d2) {
            v = *(void ***)d2; if (own && v == own) { ks_make2 = (void *)own[at2]; own[at2] = (void *)ks_my2; } else if (!own) p_slot(v, at2, ks_my2, (void **)&ks_make2);
            ID3D12Device2_Release(d2); }
        v = *(void ***)d; at = offsetof(ID3D12DeviceVtbl, CreateHeap) / sizeof(void *); if (own) { ks_heap = (void *)own[at]; own[at] = (void *)ks_my_heap; } else p_slot(v, at, ks_my_heap, (void **)&ks_heap);
#ifdef SHARE
        if (ks_make && !lt_on) su_hook(d);
#endif
        if (ks_make) lt_hook(d, c);
        say("shader sets kept between maps: %d, as lists too: %d", ks_make != NULL, ks_make2 != NULL); if (ks_make) { HANDLE t = CreateThread(NULL, 0, ks_tell, NULL, 0, NULL); if (t) CloseHandle(t); }
    }
    if (d) ID3D12Device_Release(d);
    ID3D12CommandQueue_Release(c);
}
