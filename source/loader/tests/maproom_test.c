/* maproom.h: the sums on the numbers of the owner's real map loads, put through ReSkate's own sum. */
#include <windows.h>
#include <stdio.h>
#include <stddef.h>
#include <initguid.h>
#include <dxgi1_6.h>
static void say(const char *f, ...) { (void)f; }
static void p_slot(void **v, int i, void *with, void **old) { (void)v; (void)i; (void)with; (void)old; }
static BOOL mem(MEMORYSTATUSEX *m) { m->ullAvailPhys = 6322ull << 20; return TRUE; }   /* the PS5's number, not this Mac's */
#define GlobalMemoryStatusEx mem
#include "../../maproom.h"
#define K(mb) ((UINT64)(mb) << 10)
static int bad;
/* ReSkate's sum (client_tick.cpp free_kb, custom_pool_kb), from the use told */
static UINT64 reskate(UINT64 budget, UINT64 usage, UINT64 wanted, UINT64 map) { UINT64 used = usage > wanted * 1024 ? usage - wanted * 1024 : 0, f = budget > used ? (budget - used) / 2 / 1024 : 0; if (f < MR_STOCK) f = MR_STOCK; if (f > MR_MOST) f = MR_MOST; return f < map ? f : map; }
static void one(const char *what, int light, int budget, int free2, int wanted, int models, int avail, int least, int most) {
    UINT64 map = MR_STOCK + (light ? K(models) / 2 : K(models) * 3 / 2), wish, his = reskate(K(budget) << 10, K(budget - free2) << 10, K(wanted), map), kb = mr_room(K(free2), K(wanted), K(wanted), map, K(avail), light, &wish);
    UINT64 got = kb > his ? reskate(K(budget) << 10, mr_usage(K(budget) << 10, kb, K(wanted)), K(wanted), wish) : his;
    int ok = got + 1 >= kb && got <= kb + 1 && got >= his && wish >= map && (int)(got >> 10) >= least && (int)(got >> 10) <= most;
    bad |= !ok; printf("%s %-34s models %4d: %4llu MB before, %4llu now\n", ok ? "ok  " : "FAIL", what, models, his >> 10, got >> 10); }
/* the real answer function, with a pretend ReSkate module: asked twice, then for another map */
static UINT64 b_, u_; static HRESULT STDMETHODCALLTYPE fake(IDXGIAdapter3 *a, UINT n, DXGI_MEMORY_SEGMENT_GROUP g, DXGI_QUERY_VIDEO_MEMORY_INFO *v) { (void)a; (void)n; (void)g; memset(v, 0, sizeof *v); v->Budget = b_; v->CurrentUsage = u_; return S_OK; }
static void hook(void) { static unsigned char *m; DXGI_QUERY_VIDEO_MEMORY_INFO v; m = VirtualAlloc(NULL, 0x1e32000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); mr_mod = m; mr_ask = fake; m[0x9ce7f0] = 0xeb;
    /* a small caller inside the module, so the return address is where ReSkate asks from: sub rsp,40; call rax... */
    unsigned char code[] = {0x48, 0x83, 0xec, 0x28, 0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xd0, 0x48, 0x83, 0xc4, 0x28, 0xc3}; void *f = (void *)mr_tell; memcpy(code + 6, &f, 8); memcpy(m + 0x9cabf0, code, sizeof code);
    HRESULT (STDMETHODCALLTYPE *ask)(IDXGIAdapter3 *, UINT, DXGI_MEMORY_SEGMENT_GROUP, DXGI_QUERY_VIDEO_MEMORY_INFO *) = (void *)(m + 0x9cabf0); DWORD *wish = (DWORD *)(m + 0x1e31130), *wanted = (DWORD *)(m + 0x1e31128);
    b_ = K(5120) << 10; u_ = K(3127) << 10; *wanted = 0; *wish = MR_STOCK + K(1428) / 2; ask(NULL, 0, 0, &v); DWORD first = *wish; UINT64 got = reskate(v.Budget, v.CurrentUsage, MR_STOCK, *wish);
    int ok = first > MR_STOCK + K(1428) / 2 && got >= K(1428) && got <= K(1680); printf("%s first question: %llu MB\n", ok ? "ok  " : "FAIL", got >> 10); bad |= !ok;
    *wanted = got; ask(NULL, 0, 0, &v); ok = *wish == first; printf("%s second question, same map: the wish stays\n", ok ? "ok  " : "FAIL"); bad |= !ok;
    *wish = MR_STOCK + K(7) / 2; DWORD small = *wish; ask(NULL, 0, 0, &v); ok = *wish == small; printf("%s a small map next: left alone\n", ok ? "ok  " : "FAIL"); bad |= !ok;
    *wish = 0; ask(NULL, 0, 0, &v); ok = *wish == 0; printf("%s no custom map: left alone\n", ok ? "ok  " : "FAIL"); bad |= !ok; }
int main(void) {
    puts("the owner's session of 13:18, lighter wish");
    one("Skate 1 from San Van", 1, 5120, 1993, 520, 1428, 6322, 1660, 1680);
    one("  ... asked again", 1, 5120, 2374, 1234, 1428, 6041, 1660, 1680);
    one("Skate 2 after Skate 1", 1, 5120, 1447, 1234, 1843, 4863, 1780, 1850);
    one("  ... asked again", 1, 4661, 1808, 1340, 1843, 4916, 1850, 1900);
    one("Skate 3 after Skate 2", 1, 5120, 20, 1442, 1316, 1569, 880, 920);
    one("  ... asked again", 1, 3698, 869, 731, 1316, 2884, 1070, 1100);
    one("Andy's Room, a small map", 1, 5120, 1993, 520, 7, 5000, 520, 540);
    one("nearly no memory left", 1, 5120, 100, 520, 1843, 300, 520, 521);
    puts("ReSkate's own larger wish"); one("Skate 1 from San Van", 0, 5120, 1993, 520, 1428, 6322, 1660, 1680); one("Andy's Room", 0, 5120, 1993, 520, 7, 5000, 520, 540);
    hook(); puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
