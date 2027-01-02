/* Kept shader sets: the same request gives the same one back, a request different in any field does not. A stand-in device counts what is made. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static char said[2048]; static void say(const char *f, ...) { va_list a; va_start(a, f); size_t k = strlen(said); vsnprintf(said + k, sizeof said - k - 2, f, a); va_end(a); strcat(said, "\n"); }
#include "../../pace.h"
#include "../../cover.h"
#include "../../keepsets.h"
static int number_from(const wchar_t *n) { (void)n; return -1; }
static int replace_import(HMODULE m, const char *n, void *w) { (void)m; (void)n; (void)w; return 1; }
static int bad;
#define T(x) do { int k_ = !!(x); bad += !k_; if (!k_ || loud) printf("%s %s\n", k_ ? "ok  " : "FAIL", #x); } while (0)
static int loud = 1; static volatile LONG made; struct obj { void **v; volatile LONG refs; };
static HRESULT STDMETHODCALLTYPE o_qi(struct obj *o, REFIID i, void **out) { (void)i; InterlockedIncrement(&o->refs); *out = o; return S_OK; }
static ULONG STDMETHODCALLTYPE o_add(struct obj *o) { return InterlockedIncrement(&o->refs); }
static ULONG STDMETHODCALLTYPE o_rel(struct obj *o) { return InterlockedDecrement(&o->refs); }
static void *o_v[3] = {o_qi, o_add, o_rel};
static HRESULT STDMETHODCALLTYPE make(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *q, REFIID i, void **out) { (void)d; (void)q; (void)i; InterlockedIncrement(&made); struct obj *o = calloc(1, sizeof *o); o->v = o_v; o->refs = 1; *out = o; return S_OK; }
static HRESULT STDMETHODCALLTYPE make2(ID3D12Device2 *d, const D3D12_PIPELINE_STATE_STREAM_DESC *q, REFIID i, void **out) { (void)q; return make((ID3D12Device *)d, NULL, i, out); }
static struct obj root = {o_v, 1}, root2 = {o_v, 1}, dev = {o_v, 1}; static BYTE vs[30000], ps[20001];
static void *ask(D3D12_GRAPHICS_PIPELINE_STATE_DESC *q) { void *p = NULL; if (ks_my((ID3D12Device *)&dev, q, &IID_ID3D12PipelineState, &p) != S_OK) return NULL; return p; }
static void *askl(D3D12_PIPELINE_STATE_STREAM_DESC *q) { void *p = NULL; if (ks_my2((ID3D12Device2 *)&dev, q, &IID_ID3D12PipelineState, &p) != S_OK) return NULL; return p; }
static D3D12_INPUT_ELEMENT_DESC el[2]; static char n1[] = "POSITION", n2[] = "POSITION"; static D3D12_SO_DECLARATION_ENTRY so[1]; static UINT strides[1] = {16};
static D3D12_GRAPHICS_PIPELINE_STATE_DESC base(int junk) { D3D12_GRAPHICS_PIPELINE_STATE_DESC q; memset(&q, junk, sizeof q); q.pRootSignature = (void *)&root; q.VS = (D3D12_SHADER_BYTECODE){vs, sizeof vs}; q.PS = (D3D12_SHADER_BYTECODE){ps, sizeof ps}; q.DS = q.HS = q.GS = (D3D12_SHADER_BYTECODE){0, 0};
    q.StreamOutput = (D3D12_STREAM_OUTPUT_DESC){so, 1, strides, 1, 0}; q.BlendState.AlphaToCoverageEnable = 0; q.BlendState.IndependentBlendEnable = 1;
    for (int i = 0; i < 8; i++) { D3D12_RENDER_TARGET_BLEND_DESC *t = q.BlendState.RenderTarget + i; t->BlendEnable = 1; t->LogicOpEnable = 0; t->SrcBlend = 2; t->DestBlend = 3; t->BlendOp = 1; t->SrcBlendAlpha = 2; t->DestBlendAlpha = 1; t->BlendOpAlpha = 1; t->LogicOp = 0; t->RenderTargetWriteMask = 15; }
    q.SampleMask = ~0u; memset(&q.RasterizerState, 0, sizeof q.RasterizerState); q.RasterizerState.FillMode = 3; q.RasterizerState.CullMode = 1;
    D3D12_DEPTH_STENCIL_DESC *s = &q.DepthStencilState; s->DepthEnable = 1; s->DepthWriteMask = 1; s->DepthFunc = 4; s->StencilEnable = 0; s->StencilReadMask = 255; s->StencilWriteMask = 255; s->FrontFace = s->BackFace = (D3D12_DEPTH_STENCILOP_DESC){1, 1, 1, 8};
    q.InputLayout = (D3D12_INPUT_LAYOUT_DESC){el, 2}; q.IBStripCutValue = 0; q.PrimitiveTopologyType = 3; q.NumRenderTargets = 2; for (int i = 0; i < 8; i++) q.RTVFormats[i] = i < 2 ? 28 : 0; q.DSVFormat = 40; q.SampleDesc.Count = 1; q.SampleDesc.Quality = 0; q.NodeMask = 0; q.CachedPSO.pCachedBlob = NULL; q.CachedPSO.CachedBlobSizeInBytes = 0; q.Flags = 0; return q; }
static DWORD WINAPI many(void *x) { D3D12_GRAPHICS_PIPELINE_STATE_DESC q = base(0); for (int i = 0; i < 4000; i++) { q.SampleMask = 1000 + i; struct obj *o = ask(&q); if (!o) InterlockedIncrement((LONG *)x); else o_rel(o); } return 0; }
#include "late_part.c"
int main(void) {
    QueryPerformanceFrequency(&p_f); for (int i = 0; i < 30000; i++) vs[i] = (BYTE)(i * 7 + (i >> 8)); for (int i = 0; i < 20001; i++) ps[i] = (BYTE)(i * 13 + (i >> 7));
    el[0] = (D3D12_INPUT_ELEMENT_DESC){n1, 0, 2, 0, 0, 0, 0}; el[1] = (D3D12_INPUT_ELEMENT_DESC){"NORMAL", 0, 2, 0, 12, 0, 0}; so[0] = (D3D12_SO_DECLARATION_ENTRY){0, "SV_Position", 0, 0, 4, 0};
    ks_tab = VirtualAlloc(NULL, KS_SLOTS * sizeof *ks_tab, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); ks_make = make;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC q = base(0), r = base(0xcc); struct obj *a = ask(&q); T(made == 1 && a); T(a->refs == 2); T(root.refs == 2);
    T(ask(&r) == (void *)a); T(made == 1); T(a->refs == 3);                         /* rubbish between the fields makes no difference */
    el[0].SemanticName = n2; T(ask(&q) == (void *)a);                                /* the same name at another address */
    static BYTE vs2[30000]; memcpy(vs2, vs, 30000); q.VS.pShaderBytecode = vs2; T(ask(&q) == (void *)a); T(made == 1);
    o_rel(a); o_rel(a); o_rel(a); o_rel(a); T(a->refs == 1); q = base(0); T(ask(&q) == (void *)a && made == 1); puts("the game let go of it: still there");
    loud = 0; int was = made, tried = 0;
#define D(change) do { q = base(0); change; tried++; void *x = ask(&q); T(x && x != (void *)a); void *y = ask(&q); T(x == y); } while (0)
    D(q.pRootSignature = (void *)&root2); D(q.VS.BytecodeLength--); D(q.PS.BytecodeLength--); D(q.DS = q.VS); D(q.HS = q.VS); D(q.GS = q.VS); D((q.DS = q.VS, q.VS.BytecodeLength = 0));
    for (int i = 0; i < 30000; i += 997) { vs2[i] ^= 1; D(q.VS.pShaderBytecode = vs2); vs2[i] ^= 1; } vs2[29999] ^= 128; D(q.VS.pShaderBytecode = vs2); vs2[29999] ^= 128;
    D(q.StreamOutput.NumEntries = 0); D(q.StreamOutput.NumStrides = 0); D(q.StreamOutput.RasterizedStream = 1); { static UINT s2[1] = {32}; D(q.StreamOutput.pBufferStrides = s2); } { static D3D12_SO_DECLARATION_ENTRY e[1]; e[0] = so[0]; e[0].ComponentCount = 3; D(q.StreamOutput.pSODeclaration = e); }
    D(q.BlendState.AlphaToCoverageEnable = 1); D(q.BlendState.IndependentBlendEnable = 0);
    for (int i = 0; i < 8; i++) { D3D12_RENDER_TARGET_BLEND_DESC *t = q.BlendState.RenderTarget + i; D(t->BlendEnable = 0); D(t->LogicOpEnable = 1); D(t->SrcBlend = 5); D(t->DestBlend = 5); D(t->BlendOp = 2); D(t->SrcBlendAlpha = 5); D(t->DestBlendAlpha = 5); D(t->BlendOpAlpha = 2); D(t->LogicOp = 3); D(t->RenderTargetWriteMask = 7); D(q.RTVFormats[i] = 87); }
    D(q.SampleMask = 1); for (int i = 0; i < 11; i++) D(((UINT *)&q.RasterizerState)[i] = 77);
    { D3D12_DEPTH_STENCIL_DESC *s = &q.DepthStencilState; D(s->DepthEnable = 0); D(s->DepthWriteMask = 0); D(s->DepthFunc = 5); D(s->StencilEnable = 1); D(s->StencilReadMask = 1); D(s->StencilWriteMask = 1); for (int i = 0; i < 4; i++) { D(((UINT *)&s->FrontFace)[i] = 6); D(((UINT *)&s->BackFace)[i] = 6); } }
    { static D3D12_INPUT_ELEMENT_DESC e[2]; D(q.InputLayout.NumElements = 1); for (int f = 0; f < 7; f++) { memcpy(e, el, sizeof e); if (!f) e[1].SemanticName = "TANGENT"; else ((UINT *)&e[1].SemanticIndex)[f - 1] = 9; D(q.InputLayout.pInputElementDescs = e); } }
    D(q.IBStripCutValue = 1); D(q.PrimitiveTopologyType = 2); D(q.NumRenderTargets = 1); D(q.DSVFormat = 20); D(q.SampleDesc.Count = 4); D(q.SampleDesc.Quality = 1); D(q.NodeMask = 1); D(q.Flags = 1);
    printf("%d single changes, %ld new sets made\n", tried, (long)(made - was)); loud = 1; T(made - was == tried);
    q = base(0); q.pRootSignature = NULL; was = made; ask(&q); ask(&q); T(made == was + 2);      /* left alone */
    { ks_make2 = make2; static struct { UINT k0; void *root; UINT k1; D3D12_SHADER_BYTECODE vs; UINT k2; D3D12_SHADER_BYTECODE ps; UINT k3; D3D12_BLEND_DESC bl; __attribute__((aligned(8))) UINT k4; UINT mask; UINT k5; D3D12_RASTERIZER_DESC ra; __attribute__((aligned(8))) UINT k6; D3D12_DEPTH_STENCIL_DESC ds; BOOL bounds;
          __attribute__((aligned(8))) UINT k7; D3D12_INPUT_LAYOUT_DESC in; UINT k8; UINT topo; UINT k9; struct D3D12_RT_FORMAT_ARRAY rt; __attribute__((aligned(8))) UINT ka; UINT dsv; UINT kb; DXGI_SAMPLE_DESC sd; __attribute__((aligned(8))) UINT kc; D3D12_VIEW_INSTANCING_DESC vi; } L, M;
      T(offsetof(typeof(L), ds) == offsetof(typeof(L), k6) + 4); D3D12_PIPELINE_STATE_STREAM_DESC ld = {sizeof L, &L};
#define FILL(X, junk) do { memset(&X, junk, sizeof X); D3D12_GRAPHICS_PIPELINE_STATE_DESC g = base(junk); X.k0 = 0; X.root = &root; X.k1 = 1; X.vs = g.VS; X.k2 = 2; X.ps = g.PS; X.k3 = 8; X.bl = g.BlendState; X.k4 = 9; X.mask = ~0u; X.k5 = 10; X.ra = g.RasterizerState; X.k6 = 21; X.ds = g.DepthStencilState; X.bounds = 0; \
      X.k7 = 12; X.in = g.InputLayout; X.k8 = 14; X.topo = 3; X.k9 = 15; memcpy(X.rt.RTFormats, g.RTVFormats, sizeof g.RTVFormats); X.rt.NumRenderTargets = 2; X.ka = 16; X.dsv = 40; X.kb = 17; X.sd = (DXGI_SAMPLE_DESC){1, 0}; X.kc = 22; X.vi.ViewInstanceCount = 0; X.vi.pViewInstanceLocations = NULL; X.vi.Flags = 0; } while (0)
      FILL(L, 0); was = made; LONG odd = ks_odd; void *one = askl(&ld); T(one && made == was + 1 && ks_odd == odd); T(askl(&ld) == one && made == was + 1);
      FILL(M, 0xcc); ld.pPipelineStateSubobjectStream = &M; T(askl(&ld) == one && made == was + 1); loud = 0; was = made; tried = 0; ld.pPipelineStateSubobjectStream = &L;
#define E(change) do { FILL(L, 0); change; tried++; void *x = askl(&ld); T(x && x != one); T(askl(&ld) == x); } while (0)
      E(L.root = &root2); E(L.vs.BytecodeLength--); E(L.ps.pShaderBytecode = vs2); E(L.bl.IndependentBlendEnable = 0); E(L.bl.RenderTarget[7].RenderTargetWriteMask = 1); E(L.bl.RenderTarget[0].SrcBlend = 9); E(L.mask = 1); for (int i = 0; i < 11; i++) E(((UINT *)&L.ra)[i] = 77);
      E(L.ds.DepthFunc = 2); E(L.ds.StencilReadMask = 3); E(L.ds.BackFace.StencilFunc = 2); E(L.bounds = 1); E(L.in.NumElements = 1); E(L.topo = 1); for (int i = 0; i < 8; i++) E(L.rt.RTFormats[i] = 99); E(L.rt.NumRenderTargets = 1); E(L.dsv = 20); E(L.sd.Count = 4); E(L.vi.Flags = 1); E(L.k1 = 5); E(L.k4 = 20);
      { static D3D12_VIEW_INSTANCE_LOCATION lo[2] = {{1, 2}, {3, 4}}, lo2[2] = {{1, 2}, {3, 5}}; E((L.vi.ViewInstanceCount = 2, L.vi.pViewInstanceLocations = lo)); E((L.vi.ViewInstanceCount = 2, L.vi.pViewInstanceLocations = lo2)); }
      printf("lists: %d single changes, %ld new sets made\n", tried, (long)(made - was)); loud = 1; T(made - was == tried); T(ks_odd == odd);
      FILL(L, 0); L.kc = 26; was = made; askl(&ld); askl(&ld); T(made == was + 2 && ks_odd == odd + 2); FILL(L, 0); L.root = NULL; askl(&ld); T(ks_odd == odd + 3); FILL(L, 0); ld.SizeInBytes -= 8; askl(&ld); T(ks_odd == odd + 4); puts("unknown part, no root, cut short: left alone"); }
    LONG none = 0; HANDLE t[8]; was = made; LONG n0 = ks_n; double t0 = p_now(); for (int i = 0; i < 8; i++) t[i] = CreateThread(NULL, 0, many, &none, 0, NULL); WaitForMultipleObjects(8, t, TRUE, 60000); printf("8 threads, 32000 requests: %.0f ms, %ld made, %ld kept\n", p_now() - t0, (long)(made - was), (long)(ks_n - n0));
    T(!none); T(ks_n - n0 == 4000); was = made; many(&none); T(made == was && !none); late_part(); puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
