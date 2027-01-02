/* Stand-ins: nothing is built when asked for; what is built later is exactly what was asked for, though the game's own copy is long gone. */
static ULONG64 seen; static ID3D12PipelineState *last_set; static int sets; static volatile LONG slow;
static HRESULT STDMETHODCALLTYPE mk_g(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, REFIID i, void **out) { seen = ks_of(d, q).same; if (slow) Sleep(1); return make(d, q, i, out); }
static HRESULT STDMETHODCALLTYPE mk_l(ID3D12Device2 *d, const D3D12_PIPELINE_STATE_STREAM_DESC *q, REFIID i, void **out) { struct ks_key k; ID3D12RootSignature *r; seen = ks_list((ID3D12Device *)d, q, &k, &r) ? k.same : 0; return make((ID3D12Device *)d, NULL, i, out); }
static HRESULT STDMETHODCALLTYPE mk_no(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, REFIID i, void **out) { (void)d; (void)q; (void)i; (void)out; return E_FAIL; }
static void STDMETHODCALLTYPE l_setp(ID3D12GraphicsCommandList *l, ID3D12PipelineState *p) { (void)l; last_set = p; sets++; }
static void STDMETHODCALLTYPE l_clr(ID3D12GraphicsCommandList *l, ID3D12PipelineState *p) { (void)l; last_set = p; }
static HRESULT STDMETHODCALLTYPE l_res(ID3D12GraphicsCommandList *l, ID3D12CommandAllocator *a, ID3D12PipelineState *p) { (void)l; (void)a; last_set = p; return S_OK; }
static HRESULT STDMETHODCALLTYPE l_close(ID3D12GraphicsCommandList *l) { (void)l; return S_OK; }
static void *list_v[110], *dev_v[110]; static struct obj *early;
static HRESULT STDMETHODCALLTYPE d_al(ID3D12Device *d, D3D12_COMMAND_LIST_TYPE t, REFIID i, void **o) { (void)t; (void)i; return o_qi((struct obj *)calloc(1, sizeof(struct obj)), i, o), ((struct obj *)*o)->v = o_v, (void)d, S_OK; }
static HRESULT STDMETHODCALLTYPE d_li(ID3D12Device *d, UINT n, D3D12_COMMAND_LIST_TYPE t, ID3D12CommandAllocator *a, ID3D12PipelineState *p, REFIID i, void **o) { (void)d; (void)n; (void)t; (void)a; (void)i; last_set = p; struct obj *l = calloc(1, sizeof *l); l->v = list_v; l->refs = 1; *o = l; return S_OK; }
static HRESULT STDMETHODCALLTYPE d_qi(struct obj *o, REFIID i, void **out) { if (IsEqualGUID(i, &IID_ID3D12Device4)) { *out = NULL; return E_NOINTERFACE; } return o_qi(o, i, out); }
static struct obj dv = {dev_v, 1};
static void *askd(D3D12_GRAPHICS_PIPELINE_STATE_DESC *q) { void *p = NULL; return ks_my((ID3D12Device *)&dv, q, &IID_ID3D12PipelineState, &p) == S_OK ? p : NULL; }
static DWORD WINAPI draw_all(void *x) { struct lt_set **s = x; for (int i = 0; i < 300; i++) ID3D12GraphicsCommandList_SetPipelineState((ID3D12GraphicsCommandList *)early, (ID3D12PipelineState *)s[i]); return 0; }
static void late_part(void) {
    puts("-- stand-ins"); loud = 1; ks_make = mk_g; ks_make2 = mk_l; said[0] = 0;
    for (int i = 0; i < 110; i++) list_v[i] = dev_v[i] = (void *)o_add; 
    list_v[0] = o_qi; list_v[1] = o_add; list_v[2] = o_rel; ((ID3D12GraphicsCommandListVtbl *)list_v)->SetPipelineState = l_setp; ((ID3D12GraphicsCommandListVtbl *)list_v)->ClearState = l_clr; ((ID3D12GraphicsCommandListVtbl *)list_v)->Reset = l_res; ((ID3D12GraphicsCommandListVtbl *)list_v)->Close = l_close;
    dev_v[0] = d_qi; dev_v[2] = o_rel; ((ID3D12DeviceVtbl *)dev_v)->CreateCommandAllocator = d_al; ((ID3D12DeviceVtbl *)dev_v)->CreateCommandList = d_li; ((ID3D12DeviceVtbl *)dev_v)->CreateGraphicsPipelineState = ks_my;
    early = calloc(1, sizeof *early); early->v = list_v;                       /* a list from before */
    GetTempPathW(4200, lt_file); wcscat(lt_file, L"sets_test.bin"); DeleteFileW(lt_file); lt_on = 1; lt_back = 0; lt_hook((ID3D12Device *)&dv, NULL); T(lt_ready); T(lt_place); T(lt_ln == 1);
    ID3D12GraphicsCommandList *el_ = (ID3D12GraphicsCommandList *)early;
    /* asked for, then everything the game handed over is wiped */
    static BYTE v3[30000], p3[20001]; memcpy(v3, vs, 30000); memcpy(p3, ps, 20001); char *nm = malloc(16); strcpy(nm, "TEXCOORD"); D3D12_INPUT_ELEMENT_DESC *e = malloc(2 * sizeof *e); e[0] = el[0]; e[0].SemanticName = nm; e[1] = el[1];
    D3D12_SO_DECLARATION_ENTRY *se = malloc(sizeof *se); *se = so[0]; se->SemanticName = nm; UINT *st = malloc(4); *st = 16; BYTE junk[8] = {1};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC q = base(0xcc); q.VS.pShaderBytecode = v3; q.PS.pShaderBytecode = p3; q.InputLayout.pInputElementDescs = e; q.StreamOutput.pSODeclaration = se; q.StreamOutput.pBufferStrides = st; q.CachedPSO.pCachedBlob = junk; q.CachedPSO.CachedBlobSizeInBytes = 8;
    ULONG64 want = ks_of((ID3D12Device *)&dv, &q).same; int was = made; struct lt_set *s = askd(&q); T(s && s->v == &lt_v); T(made == was); T(askd(&q) == (void *)s && made == was);
    memset(v3, 0xee, 30000); memset(p3, 0xee, 20001); memset(nm, 'x', 8); memset(e, 0xee, 2 * sizeof *e); memset(se, 0xee, sizeof *se); *st = 99; memset(&q, 0xee, sizeof q); free(e); free(se); free(st);
    seen = 0; sets = 0; ID3D12GraphicsCommandList_SetPipelineState(el_, (ID3D12PipelineState *)s); T(made == was + 1); T(seen == want); T(last_set == s->real && s->real && last_set != (void *)s); T(sets == 1);
    ID3D12GraphicsCommandList_SetPipelineState(el_, (ID3D12PipelineState *)s); T(made == was + 1 && sets == 2); ID3D12GraphicsCommandList_SetPipelineState(el_, (ID3D12PipelineState *)early); T(last_set == (void *)early);
    last_set = NULL; ID3D12GraphicsCommandList_Reset(el_, NULL, (ID3D12PipelineState *)s); T(last_set == s->real); ID3D12GraphicsCommandList_Reset(el_, NULL, NULL); T(!last_set); ID3D12GraphicsCommandList_ClearState(el_, (ID3D12PipelineState *)s); T(last_set == s->real);
    last_set = NULL; void *nl; ID3D12Device_CreateCommandList((ID3D12Device *)&dv, 0, 0, NULL, (ID3D12PipelineState *)s, &IID_ID3D12GraphicsCommandList, &nl); T(last_set == s->real);
    { IUnknown *u = NULL; T(ID3D12PipelineState_QueryInterface((ID3D12PipelineState *)s, &IID_IUnknown, (void **)&u) == S_OK && u == (void *)s); ID3D12PipelineState_Release((ID3D12PipelineState *)u); for (int i = 0; i < 20; i++) ID3D12PipelineState_Release((ID3D12PipelineState *)s); T(s->real && s->v == &lt_v); q = base(0); }
    /* as a list of parts */
    { static struct { UINT k0; void *root; UINT k1; D3D12_SHADER_BYTECODE vs; UINT k2; D3D12_SHADER_BYTECODE ps; UINT k3; D3D12_BLEND_DESC bl; __attribute__((aligned(8))) UINT k7; D3D12_INPUT_LAYOUT_DESC in; UINT k8; UINT topo; UINT kb; DXGI_SAMPLE_DESC sd; __attribute__((aligned(8))) UINT kc; D3D12_VIEW_INSTANCING_DESC vi; } L; D3D12_VIEW_INSTANCE_LOCATION lo[2] = {{1, 2}, {3, 4}};
      L.root = &root; L.k1 = 1; L.vs = q.VS; L.k2 = 2; L.ps = q.PS; L.k3 = 8; L.bl = q.BlendState; L.k7 = 12; D3D12_INPUT_ELEMENT_DESC e2[2]; memcpy(e2, el, sizeof e2); L.in.NumElements = 2; L.in.pInputElementDescs = e2; L.k8 = 14; L.topo = 3; L.kb = 17; L.sd.Count = 1; L.kc = 22; L.vi.ViewInstanceCount = 2; L.vi.pViewInstanceLocations = lo;
      D3D12_PIPELINE_STATE_STREAM_DESC ld = {sizeof L, &L}; struct ks_key k; ID3D12RootSignature *rr; T(ks_list((ID3D12Device *)&dv, &ld, &k, &rr)); was = made; LONG codes = lt_codes; void *o = NULL; T(ks_my2((ID3D12Device2 *)&dv, &ld, &IID_ID3D12PipelineState, &o) == S_OK && ((struct lt_set *)o)->v == &lt_v && made == was); T(lt_codes == codes);   /* shaders stored already */
      memset(&L, 0xee, sizeof L); memset(e2, 0xee, sizeof e2); memset(lo, 0xee, sizeof lo); ID3D12GraphicsCommandList_SetPipelineState(el_, o); T(made == was + 1 && seen == k.same);
      static struct { UINT k0; void *root; UINT k6; D3D12_SHADER_BYTECODE cs; } C; C.root = &root; C.k6 = 6; C.cs = q.VS; ld = (D3D12_PIPELINE_STATE_STREAM_DESC){sizeof C, &C}; was = made; T(ks_my2((ID3D12Device2 *)&dv, &ld, &IID_ID3D12PipelineState, &o) == S_OK && made == was + 1 && ((struct obj *)o)->v == o_v); puts("a compute set: built at once"); }
    /* the PS5's way: every kind of shader in the list, the unused ones empty; then a real mesh shader */
    { static struct { UINT k0; void *root; struct { UINT k; D3D12_SHADER_BYTECODE c; } sh[8]; __attribute__((aligned(8))) UINT k8; UINT topo; } P; static const UINT kind[8] = {1, 2, 3, 4, 5, 6, 24, 25}; void *o = NULL; struct ks_key k; ID3D12RootSignature *rr; D3D12_PIPELINE_STATE_STREAM_DESC ld = {sizeof P, &P};
      for (int mesh = 0; mesh < 2; mesh++) { BYTE *m = malloc(5000); memset(m, 7, 5000); memset(&P, 0, sizeof P); P.root = &root; for (int i = 0; i < 8; i++) P.sh[i].k = kind[i]; P.sh[1].c = q.PS; if (mesh) P.sh[7].c = (D3D12_SHADER_BYTECODE){m, 5000}; else P.sh[0].c = q.VS; P.k8 = 14; P.topo = 3;
        T(ks_list((ID3D12Device *)&dv, &ld, &k, &rr) && k.whole); was = made; T(ks_my2((ID3D12Device2 *)&dv, &ld, &IID_ID3D12PipelineState, &o) == S_OK && ((struct lt_set *)o)->v == &lt_v && made == was);
        memset(&P, 0xee, sizeof P); memset(m, 0xee, 5000); free(m); ID3D12GraphicsCommandList_SetPipelineState(el_, o); T(made == was + 1 && seen == k.same); }
      T(lt_no == 0 && lt_compute == 1); }
    /* eight threads draw with the same 300 at once: each built once */
    static struct lt_set *all[300]; was = made; for (int i = 0; i < 300; i++) { q = base(0); q.SampleMask = 500000 + i; all[i] = askd(&q); } T(made == was); slow = 1; HANDLE t[8]; for (int i = 0; i < 8; i++) t[i] = CreateThread(NULL, 0, draw_all, all, 0, NULL); WaitForMultipleObjects(8, t, TRUE, 30000); slow = 0; T(made == was + 300);
    /* remembered: known in the next session, whatever the addresses */
    lt_save(); memset(lt_known, 0, LT_KNOWN * 8); lt_known_n = 0; lt_read(); T(lt_known_n == 304 + (LONG)(sizeof lt_start / sizeof *lt_start)); q = base(0); q.SampleMask = 500007; q.pRootSignature = (void *)&root2; was = made; s = askd(&q); T(s && s->real && made == was + 1); q.SampleMask = 600000; s = askd(&q); T(s && !s->real);
    { HANDLE f = CreateFileW(lt_file, FILE_APPEND_DATA, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD k; WriteFile(f, "abc", 3, &k, NULL); CloseHandle(f); lt_draw(s); lt_save(); memset(lt_known, 0, LT_KNOWN * 8); lt_known_n = 0; lt_read(); T(lt_known_n == 305 + (LONG)(sizeof lt_start / sizeof *lt_start)); T(lt_is_known(lt_start[0], 0) && lt_is_known(lt_start[sizeof lt_start / sizeof *lt_start - 1], 0)); DeleteFileW(lt_file); puts("a torn file is mended"); }
    /* the quiet builders do the rest, once the hold is over */ lt_hold = 3000;
    was = made; for (int i = 0; i < 200; i++) { q = base(0); q.SampleMask = 700000 + i; askd(&q); } T(made == was); CloseHandle(CreateThread(NULL, 0, lt_builder, NULL, 0, NULL)); CloseHandle(CreateThread(NULL, 0, lt_builder, NULL, 0, NULL)); Sleep(1000); T(made == was); Sleep(3500); T(made == was + 200); T(lt_next == lt_n);
    /* one that can't be built: nothing is set, no crash */
    ks_make = mk_no; q = base(0); q.SampleMask = 800000; s = askd(&q); T(s != NULL); sets = 0; ID3D12GraphicsCommandList_SetPipelineState(el_, (ID3D12PipelineState *)s); ID3D12GraphicsCommandList_SetPipelineState(el_, (ID3D12PipelineState *)s); T(sets == 0 && lt_bad == 1); ks_make = mk_g;
    lt_most = 0; was = made; q.SampleMask = 800001; struct obj *o = askd(&q); T(o && o->v == o_v && made == was + 1); puts("no room left: built at once"); printf("%s", said);
}
