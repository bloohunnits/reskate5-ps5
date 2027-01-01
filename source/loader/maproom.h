/* A custom map's models get half the video memory ReSkate sees free, and never more than its own wish for the map. On the PS5 that left
 * Skate 1 with 834 to 1234 MB for 1428 MB of models (2027-01-01): the driver counts as free only two thirds of the largest free BLOCK, and the
 * lighter wish (lightpool.h) is 520 MB + half the models. Here, for that one question alone, both are worked out again:
 *   room = the larger of 9/10 of the largest free block and the pool in use now (freed first, and one block),
 *   at most 3/10 of all memory free by then (Skate 2 itself used 3.2 GB besides its pool), at most the map's models and a little over,
 *   never less than ReSkate would have given. ReSkate.dll 20261215 only; any other is left alone. Off: RESKATE_LOADER_MAP_ROOM=0. */
typedef HRESULT (STDMETHODCALLTYPE *mr_ask_t)(IDXGIAdapter3 *, UINT, DXGI_MEMORY_SEGMENT_GROUP, DXGI_QUERY_VIDEO_MEMORY_INFO *);
static mr_ask_t mr_ask; static unsigned char *mr_mod;
#define MR_STOCK 532960ull
#define MR_MOST (3584ull << 10)
/* KB everywhere. free2: budget - usage as told. wanted: ReSkate's idea of the pool in use. old: the one really there. map: ReSkate's wish for
 * this map, 520 MB + half its models when light, + 1.5 times them when not. *wish: what that wish should be, so it does not hold the answer down. */
static UINT64 mr_room(UINT64 free2, UINT64 wanted, UINT64 old, UINT64 map, UINT64 avail, int light, UINT64 *wish) {
    UINT64 his = (free2 + wanted) / 2; if (his < MR_STOCK) his = MR_STOCK; if (his > MR_MOST) his = MR_MOST; if (map && his > map) his = map;
    *wish = map; if (!map) return his;
    UINT64 block = free2 * 3 / 2 * 9 / 10, room = block > old ? block : old, total = (avail + old) * 3 / 10;
    UINT64 models = map > MR_STOCK ? (light ? (map - MR_STOCK) * 2 : (map - MR_STOCK) * 2 / 3) : 0, need = models + models / 8 + (64 << 10);
    if (room > total) room = total;
    if (room > need) room = need;
    if (room > MR_MOST) room = MR_MOST;
    if (room <= his) return his;
    if (room > map) *wish = room;
    return room;
}
/* The use to tell, so ReSkate's own sum, (budget - (usage - wanted)) / 2, comes out at kb. Bytes, bytes, KB, KB. */
static UINT64 mr_usage(UINT64 budget, UINT64 kb, UINT64 wanted) { UINT64 tell = (kb * 2 > wanted ? kb * 2 - wanted : 0) << 10; return tell > budget ? 0 : budget - tell; }
static HRESULT STDMETHODCALLTYPE mr_tell(IDXGIAdapter3 *a, UINT node, DXGI_MEMORY_SEGMENT_GROUP g, DXGI_QUERY_VIDEO_MEMORY_INFO *v) {
    unsigned char *who = __builtin_return_address(0); HRESULT r = mr_ask(a, node, g, v);
    if (FAILED(r) || !v || g != DXGI_MEMORY_SEGMENT_GROUP_LOCAL || who < mr_mod + 0x9cabf0 || who >= mr_mod + 0x9cabf0 + 0x600) return r;
    static DWORD wrote, was; volatile DWORD *wish = (volatile DWORD *)(mr_mod + 0x1e31130);      /* ReSkate reads it again after this answer, both times */
    UINT64 wanted = *(volatile DWORD *)(mr_mod + 0x1e31128), map = *wish, next, free2 = v->Budget > v->CurrentUsage ? (v->Budget - v->CurrentUsage) >> 10 : 0;
    if (wrote && map == wrote) map = was;                                                        /* the second question about the same map */
    if (!wanted) wanted = MR_STOCK;
    MEMORYSTATUSEX m; m.dwLength = sizeof m; if (!GlobalMemoryStatusEx(&m)) return r;
    UINT64 his = (free2 + wanted) / 2; if (his < MR_STOCK) his = MR_STOCK; if (his > MR_MOST) his = MR_MOST; if (map && his > map) his = map;
    UINT64 kb = mr_room(free2, wanted, wanted, map, m.ullAvailPhys >> 10, mr_mod[0x9ce7f0] == 0xeb, &next);
    say("map memory: %llu MB for its models (was %llu), told free %llu, old map's %llu, really free %llu", kb >> 10, his >> 10, free2 >> 10, wanted >> 10, (UINT64)m.ullAvailPhys >> 20);
    if (kb > his) v->CurrentUsage = mr_usage(v->Budget, kb, wanted);
    if (next > map) { was = map; wrote = next; *wish = next; } else if (map && *wish != map) { *wish = map; wrote = 0; }
    return r;
}
static int mr_start(HMODULE mod) {
    static const unsigned char here[] = {0x83, 0x3d, 0xeb, 0x77, 0x46, 0x01, 0x00}; mr_mod = (unsigned char *)mod;
    if (((IMAGE_NT_HEADERS64 *)(mr_mod + ((IMAGE_DOS_HEADER *)mod)->e_lfanew))->OptionalHeader.SizeOfImage < 0x1e31140 || memcmp(mr_mod + 0x9c9936, here, sizeof here)) return 0;
    HMODULE m = LoadLibraryW(L"dxgi.dll"); IDXGIFactory1 *f = NULL; IDXGIAdapter1 *a = NULL; IDXGIAdapter3 *t = NULL;
    HRESULT (WINAPI *mk)(REFIID, void **) = m ? (void *)GetProcAddress(m, "CreateDXGIFactory1") : NULL;
    if (!mk || FAILED(mk(&IID_IDXGIFactory1, (void **)&f))) return 0;
    if (SUCCEEDED(f->lpVtbl->EnumAdapters1(f, 0, &a)) && a) { a->lpVtbl->QueryInterface(a, &IID_IDXGIAdapter3, (void **)&t); a->lpVtbl->Release(a); }
    if (t) { p_slot(*(void ***)t, offsetof(IDXGIAdapter3Vtbl, QueryVideoMemoryInfo) / sizeof(void *), mr_tell, (void **)&mr_ask); t->lpVtbl->Release(t); }
    f->lpVtbl->Release(f); return mr_ask != NULL;
}
