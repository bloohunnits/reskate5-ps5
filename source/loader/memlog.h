/* Test builds only (-DMEMLOG): notes every large allocation, ordinary and graphics, with who asked. Output: logs\memlog.txt */
#define COBJMACROS
#define CINTERFACE
#include <initguid.h>
#include <d3d12.h>
static HANDLE mem_file = INVALID_HANDLE_VALUE; static CRITICAL_SECTION mem_lock; static HMODULE mem_mods[3];
static void mem_say(const char *fmt, ...) {
    char l[1500]; va_list a; DWORD n; int k = snprintf(l, 40, "%lu ", GetTickCount());
    va_start(a, fmt); k += vsnprintf(l + k, 900, fmt, a); va_end(a);
    void *f[14]; int c = RtlCaptureStackBackTrace(2, 14, f, NULL);
    for (int i = 0; i < c; i++) { HMODULE m = NULL; char nm[MAX_PATH] = "?"; 
        if (RtlPcToFileHeader(f[i], (void **)&m) && m) { GetModuleFileNameA(m, nm, sizeof nm); char *s = strrchr(nm, '\\'); if (s) memmove(nm, s + 1, strlen(s)); nm[10] = 0; }
        k += snprintf(l + k, sizeof l - k - 3, " %s+%llx", nm, (unsigned long long)((char *)f[i] - (char *)m)); if (k > 1400) break; }
    l[k++] = '\n'; EnterCriticalSection(&mem_lock); WriteFile(mem_file, l, k, &n, NULL); LeaveCriticalSection(&mem_lock);
}
typedef LONG (WINAPI *NtAlloc)(HANDLE, void **, ULONG_PTR, SIZE_T *, ULONG, ULONG); static NtAlloc nt_alloc;
static LPVOID WINAPI my_valloc(LPVOID at, SIZE_T size, DWORD type, DWORD prot) {
    SIZE_T s = size; void *p = at; LONG r = nt_alloc(GetCurrentProcess(), &p, 0, &s, type, prot);
    if (r < 0) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); p = NULL; }
    if (size >= 4u << 20) mem_say("VA %p %llu type %lx", p, (unsigned long long)size, type);
    return p;
}
static void jump_to(void *at, void *to) { DWORD o; unsigned char j[14] = {0xff, 0x25}; memcpy(j + 6, &to, 8);
    VirtualProtect(at, 14, PAGE_EXECUTE_READWRITE, &o); memcpy(at, j, 14); VirtualProtect(at, 14, o, &o); FlushInstructionCache(GetCurrentProcess(), at, 14); }
#define NB 65536
static void *volatile big_ptr[NB];
static void keep(void *p) { if (p) for (unsigned i = ((ULONG_PTR)p >> 4) % NB, n = 0; n < NB; n++, i = (i + 1) % NB) if (!InterlockedCompareExchangePointer(&big_ptr[i], p, NULL)) return; }
static BOOL drop(void *p) { for (unsigned i = ((ULONG_PTR)p >> 4) % NB, n = 0; n < 4096 && big_ptr[i]; n++, i = (i + 1) % NB) if (big_ptr[i] == p) { big_ptr[i] = (void *)1; return TRUE; } return FALSE; }
static ULONG (STDMETHODCALLTYPE *rel[2])(void *); static LONG rel_on[2];
static ULONG STDMETHODCALLTYPE rel0(void *p) { ULONG r = rel[0](p); if (!r && drop(p)) mem_say("FREE %p", p); return r; }
static ULONG STDMETHODCALLTYPE rel1(void *p) { ULONG r = rel[1](p); if (!r && drop(p)) mem_say("FREE %p", p); return r; }
static void watch(void *obj, int k) { if (!obj) return; keep(obj); if (InterlockedExchange(&rel_on[k], 1)) return;
    void **v = *(void ***)obj; DWORD o; VirtualProtect(v + 2, 8, PAGE_READWRITE, &o); rel[k] = v[2]; v[2] = k ? (void *)rel1 : (void *)rel0; }
typedef LONG (WINAPI *NtFree)(HANDLE, void **, SIZE_T *, ULONG); static NtFree nt_free;
static BOOL WINAPI my_vfree(LPVOID at, SIZE_T size, DWORD type) { void *p = at; SIZE_T s = size; LONG r = nt_free(GetCurrentProcess(), &p, &s, type);
    if (r >= 0 && s >= 4u << 20) mem_say("VF %p %llu type %lx", p, (unsigned long long)s, type); if (r < 0) SetLastError(ERROR_INVALID_PARAMETER); return r >= 0; }
static ID3D12DeviceVtbl orig;
static void res(const char *k, const D3D12_RESOURCE_DESC *d, int heap, unsigned long long extra) {
    mem_say("%s dim %d %llux%ux%u mips %u fmt %d ms %u flags %x heap %d x %llu", k, d->Dimension, (unsigned long long)d->Width, d->Height, d->DepthOrArraySize, d->MipLevels, d->Format, d->SampleDesc.Count, d->Flags, heap, extra); }
static BOOL big(const D3D12_RESOURCE_DESC *d) { return d->Dimension == 1 ? d->Width >= 1u << 20 : (unsigned long long)d->Width * d->Height * d->DepthOrArraySize >= 1u << 18; }
static HRESULT STDMETHODCALLTYPE my_comm(ID3D12Device *t, const D3D12_HEAP_PROPERTIES *h, D3D12_HEAP_FLAGS f, const D3D12_RESOURCE_DESC *d, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE *c, REFIID i, void **o) {
    HRESULT r = orig.CreateCommittedResource(t, h, f, d, s, c, i, o); if (big(d) && o && *o) { char k[60]; snprintf(k, 60, "COMMITTED %p", *o); watch(*o, 1); res(k, d, h->Type, 0); } return r; }
static HRESULT STDMETHODCALLTYPE my_heap(ID3D12Device *t, const D3D12_HEAP_DESC *d, REFIID i, void **o) {
    HRESULT r = orig.CreateHeap(t, d, i, o); mem_say("HEAP %p %llu type %d flags %x r %lx", o ? *o : 0, (unsigned long long)d->SizeInBytes, d->Properties.Type, d->Flags, r); if (o) watch(*o, 0); return r; }
static HRESULT STDMETHODCALLTYPE my_placed(ID3D12Device *t, ID3D12Heap *h, UINT64 off, const D3D12_RESOURCE_DESC *d, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE *c, REFIID i, void **o) {
    HRESULT r = orig.CreatePlacedResource(t, h, off, d, s, c, i, o); if (big(d)) { char k[60]; snprintf(k, 60, "PLACED %p", (void *)h); res(k, d, 0, off); } return r; }
static HRESULT STDMETHODCALLTYPE my_desc(ID3D12Device *t, const D3D12_DESCRIPTOR_HEAP_DESC *d, REFIID i, void **o) {
    HRESULT r = orig.CreateDescriptorHeap(t, d, i, o); mem_say("DESCHEAP type %d n %u flags %x", d->Type, d->NumDescriptors, d->Flags); return r; }
static HRESULT (STDMETHODCALLTYPE *orig_comm1)(void *, const D3D12_HEAP_PROPERTIES *, D3D12_HEAP_FLAGS, const D3D12_RESOURCE_DESC *, D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE *, void *, REFIID, void **);
static HRESULT STDMETHODCALLTYPE my_comm1(void *t, const D3D12_HEAP_PROPERTIES *h, D3D12_HEAP_FLAGS f, const D3D12_RESOURCE_DESC *d, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE *c, void *p, REFIID i, void **o) {
    HRESULT r = orig_comm1(t, h, f, d, s, c, p, i, o); if (big(d) && o && *o) { char k[60]; snprintf(k, 60, "COMMITTED %p", *o); watch(*o, 1); res(k, d, h->Type, 0); } return r; }
static HRESULT (STDMETHODCALLTYPE *orig_heap1)(void *, const D3D12_HEAP_DESC *, void *, REFIID, void **);
static HRESULT STDMETHODCALLTYPE my_heap1(void *t, const D3D12_HEAP_DESC *d, void *p, REFIID i, void **o) {
    HRESULT r = orig_heap1(t, d, p, i, o); mem_say("HEAP %p %llu type %d flags %x r %lx", o ? *o : 0, (unsigned long long)d->SizeInBytes, d->Properties.Type, d->Flags, r); if (o) watch(*o, 0); return r; }
static void *cd_at; static unsigned char cd_bytes[14]; static LONG patched;
typedef HRESULT (WINAPI *CreateDev)(IUnknown *, D3D_FEATURE_LEVEL, REFIID, void **);
static HRESULT WINAPI my_create(IUnknown *a, D3D_FEATURE_LEVEL l, REFIID i, void **o) {
    DWORD old; EnterCriticalSection(&mem_lock);
    VirtualProtect(cd_at, 14, PAGE_EXECUTE_READWRITE, &old); memcpy(cd_at, cd_bytes, 14);
    HRESULT r = ((CreateDev)cd_at)(a, l, i, o);
    if (SUCCEEDED(r) && o && *o && !patched) { ID3D12Device *d = NULL; ((IUnknown *)*o)->lpVtbl->QueryInterface((IUnknown *)*o, &IID_ID3D12Device, (void **)&d);
        if (d) { ID3D12DeviceVtbl *v = d->lpVtbl; void **w = (void **)v; memcpy(&orig, v, sizeof orig); orig_comm1 = w[53]; orig_heap1 = w[54]; void *d4 = NULL;
            BOOL four = SUCCEEDED(((IUnknown *)*o)->lpVtbl->QueryInterface((IUnknown *)*o, &IID_ID3D12Device4, &d4)) && *(void ***)d4 == w;
            VirtualProtect(v, 56 * 8, PAGE_READWRITE, &old);
            v->CreateCommittedResource = my_comm; v->CreateHeap = my_heap; v->CreatePlacedResource = my_placed; v->CreateDescriptorHeap = my_desc;
            if (four) { w[53] = my_comm1; w[54] = my_heap1; }
            patched = 1; mem_say("device hooked, version 4 table %d", four); } }
    if (!patched) jump_to(cd_at, my_create);
    LeaveCriticalSection(&mem_lock); return r;
}
static void mem_start(const wchar_t *dir) {
    wchar_t p[4200]; _snwprintf(p, 4200, L"%ls\\logs\\memlog.txt", dir); InitializeCriticalSection(&mem_lock);
    mem_file = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    nt_alloc = (NtAlloc)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtAllocateVirtualMemory");
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll"); jump_to(GetProcAddress(kb, "VirtualAlloc"), my_valloc);
    nt_free = (NtFree)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtFreeVirtualMemory"); jump_to(GetProcAddress(kb, "VirtualFree"), my_vfree);
    cd_at = GetProcAddress(LoadLibraryW(L"d3d12.dll"), "D3D12CreateDevice");
    if (cd_at) { memcpy(cd_bytes, cd_at, 14); jump_to(cd_at, my_create); }
    (void)mem_mods; mem_say("started");
}
