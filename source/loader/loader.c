/* Loads ReSkate.dll from inside Skate.exe, for systems that can run only one program (PS5 through PC5).
 * Built as api-ms-win-core-debug-minidump-l1-1-0.dll, which Skate.exe imports and Wine lacks.
 * Same order as ReSkate's launcher: Windows loader done -> held at the entry point -> LoadLibrary ->
 * DingoSDKDebugInitialize -> original entry bytes back -> game starts. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static HANDLE log_file = INVALID_HANDLE_VALUE;
static unsigned char saved[14];
void *game_entry;               /* used by the assembly below */

static void say(const char *fmt, ...) {
    char line[1200]; va_list a; DWORD n;
    int len = snprintf(line, sizeof line, "[%lu] ", GetTickCount());
    va_start(a, fmt); int more = vsnprintf(line + len, sizeof line - len - 2, fmt, a); va_end(a);
    if (more < 0) return;
    len += more; if (len > (int)sizeof line - 3) len = sizeof line - 3;
    line[len++] = '\r'; line[len++] = '\n';
    if (log_file != INVALID_HANDLE_VALUE) { WriteFile(log_file, line, len, &n, NULL); FlushFileBuffers(log_file); }
}

/* A value given from outside (PC5's env.txt) wins. */
static void set_default(const wchar_t *name, const wchar_t *value) {
    SetLastError(0);
    if (!GetEnvironmentVariableW(name, NULL, 0) && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
        SetEnvironmentVariableW(name, value);
}

static BOOL write_entry(const void *bytes) {
    DWORD old, ignored;
    if (!VirtualProtect(game_entry, sizeof saved, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    memcpy(game_entry, bytes, sizeof saved);
    VirtualProtect(game_entry, sizeof saved, old, &ignored);
    return FlushInstructionCache(GetCurrentProcess(), game_entry, sizeof saved);
}

/* ReSkate pauses every thread for each patch it makes. Under Wine a thread can be paused inside the
 * system's own memory allocator, holding its lock; the next allocation anywhere then waits forever.
 * The patcher needs a thread held only while it is running the game's code, so any other thread is let
 * go again at once. Turn off with RESKATE_LOADER_PAUSE_ALL=1. */
#define MAX_HELD 1024
static HANDLE volatile let_go[MAX_HELD];
static volatile LONG n_paused, n_let_go;
static unsigned char *game_low, *game_high;

static int let_go_slot(HANDLE t) { for (int i = 0; i < MAX_HELD; i++) if (let_go[i] == t) return i; return -1; }

#include "surehook.h"
static DWORD WINAPI pause_thread(HANDLE t) {
    DWORD r = sh_pause(t);
    if (r == (DWORD)-1) return r;
    CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(t, &c) && (unsigned char *)c.Rip >= game_low && (unsigned char *)c.Rip < game_high) {
        InterlockedIncrement(&n_paused); return r;
    }
    for (int i = 0; i < MAX_HELD; i++)
        if (!InterlockedCompareExchangePointer((void *volatile *)&let_go[i], t, NULL)) {
            ResumeThread(t); InterlockedIncrement(&n_let_go); return r;
        }
    return r;                                                       /* no room: stays paused, as before */
}
static DWORD WINAPI resume_thread(HANDLE t) {
    int i = let_go_slot(t);
    if (i < 0) return ResumeThread(t);
    InterlockedExchangePointer((void *volatile *)&let_go[i], NULL); return 1;
}
static BOOL WINAPI thread_context(HANDLE t, CONTEXT *c) {
    if (let_go_slot(t) >= 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }   /* the patcher skips it */
    return GetThreadContext(t, c);
}

static int replace_import(HMODULE mod, const char *name, void *with) {
    unsigned char *b = (unsigned char *)mod; int done = 0;
    IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY *d = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!d->VirtualAddress) return 0;
    for (IMAGE_IMPORT_DESCRIPTOR *m = (void *)(b + d->VirtualAddress); m->Name; m++) {
        if (!m->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA64 *n = (void *)(b + m->OriginalFirstThunk), *f = (void *)(b + m->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) {
            if (IMAGE_SNAP_BY_ORDINAL64(n->u1.Ordinal)) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, name)) continue;
            DWORD old, ignored;
            if (!VirtualProtect(&f->u1.Function, 8, PAGE_READWRITE, &old)) continue;
            f->u1.Function = (ULONGLONG)(ULONG_PTR)with; done++;
            VirtualProtect(&f->u1.Function, 8, old, &ignored);
        }
    }
    return done;
}
#include "sha.h"


/* ReSkate checks the game's memory with ReadProcessMemory on its own process, many times a frame. Under Wine each call
 * is a round trip to another process. Here the page rights are checked and the bytes copied directly; a page that goes
 * away in between is caught by the handler below and reported as unreadable, as the real call would. Anything else goes
 * to the real call. Idea: AUstnnnnnn's write-up for ReSkate on Apple Silicon (public gist). Off: RESKATE_LOADER_FAST_READ=0. */
extern int guarded_copy(void *to, const void *from, SIZE_T n);
extern char guarded_copy_failed[];
__attribute__((used)) EXCEPTION_DISPOSITION guarded_copy_fault(EXCEPTION_RECORD *r, void *frame, CONTEXT *c, void *d) {
    (void)frame; (void)d;
    if (r->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    c->Rip = (DWORD64)(ULONG_PTR)guarded_copy_failed; return ExceptionContinueExecution;
}
__asm__(
    ".text\n.globl guarded_copy\n.def guarded_copy; .scl 2; .type 32; .endef\n.seh_proc guarded_copy\nguarded_copy:\n"
    "  pushq %rdi\n  .seh_pushreg %rdi\n  pushq %rsi\n  .seh_pushreg %rsi\n  .seh_handler guarded_copy_fault, @except\n  .seh_endprologue\n"
    "  movq %rcx, %rdi\n  movq %rdx, %rsi\n  movq %r8, %rcx\n  rep movsb\n  movl $1, %eax\n  jmp 1f\n"
    ".globl guarded_copy_failed\nguarded_copy_failed:\n  xorl %eax, %eax\n1:\n  popq %rsi\n  popq %rdi\n  ret\n.seh_endproc\n");
static BOOL readable(const unsigned char *p, SIZE_T n) {
    const unsigned char *end = p + n; MEMORY_BASIC_INFORMATION m;
    if (end < p) return FALSE;
    while (p < end) {
        if (!VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(m.Protect & 0xee)) return FALSE;
        p = (const unsigned char *)m.BaseAddress + m.RegionSize;
    }
    return TRUE;
}
static int number_from(const wchar_t *name);
#ifdef READSTATS
static volatile LONG64 rs_calls, rs_ticks, rs_bytes, rs_slow;
#endif
#include "sysmem.h"
static volatile LONG sys_refused;
static int fast_reads;
static BOOL WINAPI read_memory_now(HANDLE p, LPCVOID from, LPVOID to, SIZE_T n, SIZE_T *got) {
    if (fast_reads && p == GetCurrentProcess() && n && to && readable(from, n) && guarded_copy(to, from, n)) { if (got) *got = n; return TRUE; }
    if (p == GetCurrentProcess() && n && system_memory(from, n) && !readable(from, n)) {
        if (InterlockedIncrement(&sys_refused) <= 8) say("kept away from the console's own memory: %p, %u bytes", from, (unsigned)n);
        if (got) *got = 0;
        SetLastError(ERROR_PARTIAL_COPY); return FALSE; }
#ifdef READSTATS
    InterlockedIncrement64(&rs_slow);
#endif
    return ReadProcessMemory(p, from, to, n, got);
}
#ifdef READSTATS
static BOOL WINAPI read_memory(HANDLE p, LPCVOID from, LPVOID to, SIZE_T n, SIZE_T *got) {
    LARGE_INTEGER a, b; QueryPerformanceCounter(&a); BOOL r = read_memory_now(p, from, to, n, got); DWORD e = GetLastError(); QueryPerformanceCounter(&b);
    InterlockedIncrement64(&rs_calls); InterlockedAdd64(&rs_ticks, b.QuadPart - a.QuadPart); InterlockedAdd64(&rs_bytes, n); SetLastError(e); return r;
}
static DWORD WINAPI read_stats(void *x) { (void)x; LARGE_INTEGER f; QueryPerformanceFrequency(&f); LONG64 c = 0, t = 0, b = 0, s = 0;
    if (number_from(L"RESKATE_LOADER_READ_FLIP") > 0) for (;;) { SYSTEMTIME w; GetLocalTime(&w); say("FLIP %d %02d:%02d:%02d.%03d", fast_reads, w.wHour, w.wMinute, w.wSecond, w.wMilliseconds); Sleep(10000); fast_reads = !fast_reads; }
    for (;;) { Sleep(5000); LONG64 c2 = rs_calls, t2 = rs_ticks, b2 = rs_bytes, s2 = rs_slow;
        say("READS %lld/s, %.2f us each, %.2f ms per second, %lld bytes each, %lld real calls", (c2 - c) / 5, c2 > c ? (t2 - t) * 1e6 / f.QuadPart / (c2 - c) : 0., (t2 - t) * 1e3 / f.QuadPart / 5, c2 > c ? (b2 - b) / (c2 - c) : 0, s2 - s);
        c = c2; t = t2; b = b2; s = s2; } }
#else
#define read_memory read_memory_now
#endif

#ifdef MEMLOG
#include "memlog.h"
#endif
#ifdef LATLOG
#include "latlog.h"
#endif
#ifdef QLOG
#include "qlog.h"
#else
#include "pace.h"
#include "cover.h"
#include "keepsets.h"
#include "maproom.h"
#include "latenotice.h"
#endif
#include "screens.h"
#include "runagain.h"
#include "links.h"
#include "tryagain.h"
#ifdef SHARE
#include "share.h"
#endif
#ifdef LOADPROF
#include "loadprof.h"
#endif

static void stop(const char *why) {
    say("STOP: %s", why);
    MessageBoxA(NULL, why, "ReSkate loader", MB_ICONERROR | MB_OK);
    ExitProcess(70);
}

/* reskate-loader.txt beside Skate.exe: NAME=value lines, # for comments. The environment still wins. */
static void read_settings(const wchar_t *dir) {
    wchar_t path[4200]; static char text[16384]; DWORD n = 0; int count = 0;
    _snwprintf(path, 4200, L"%ls\\reskate-loader.txt", dir);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { say("no reskate-loader.txt"); return; }
    ReadFile(f, text, sizeof text - 1, &n, NULL); CloseHandle(f); text[n] = 0;
    for (char *line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char *eq = strchr(line, '='); wchar_t name[128], value[1024];
        if (*line == '#' || !eq || eq == line || eq - line > 120) continue;
        *eq = 0;
        if (!MultiByteToWideChar(CP_UTF8, 0, line, -1, name, 128) || !MultiByteToWideChar(CP_UTF8, 0, eq + 1, -1, value, 1024)) continue;
        set_default(name, value); count++;
    }
    say("reskate-loader.txt: %d settings", count);
    /* ReSkate's window follows the app's Resolution (1080p, 1440p, 4K), so that is the one place to change it. RESKATE_LOADER_SCREEN_SIZE=0: the two RESKATE_WINDOW lines above. */
    { wchar_t v[8] = L"", t[12]; DEVMODEW now; memset(&now, 0, sizeof now); now.dmSize = sizeof now; GetEnvironmentVariableW(L"RESKATE_LOADER_SCREEN_SIZE", v, 8);
      int ww = number_from(L"RESKATE_WINDOW_WIDTH"), wh = number_from(L"RESKATE_WINDOW_HEIGHT"), ours = (ww < 0 && wh < 0) || (ww == 2560 && wh == 1440);   /* any other size is someone's own */
      if (v[0] != L'0' && ours && EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &now) && now.dmPelsWidth >= 1280 && now.dmPelsHeight >= 720) {
          _snwprintf(t, 12, L"%lu", now.dmPelsWidth); SetEnvironmentVariableW(L"RESKATE_WINDOW_WIDTH", t); _snwprintf(t, 12, L"%lu", now.dmPelsHeight); SetEnvironmentVariableW(L"RESKATE_WINDOW_HEIGHT", t);
          say("window follows the screen: %lux%lu", now.dmPelsWidth, now.dmPelsHeight); } }
}


/* Memory. ReSkate enlarges some of the game's pools for full lobbies and huge custom maps, whatever is being played.
 * On a console that memory is missed. RESKATE_LOADER_MORPH_MB: size of each of the two body and clothes pools in graphics
 * memory (ReSkate: 256; 0 = the game's own). RESKATE_LOADER_BODIES: solid objects a physics world has room for (ReSkate:
 * 65000; 0 = the game's own 8200). Not set: ReSkate's sizes. Only the exact ReSkate.dll these were read from is changed. */
struct spot { unsigned at; unsigned char before[4]; unsigned len; unsigned now; int add; };
static BOOL set_spots(HMODULE mod, const struct spot *s, int n, unsigned value) {
    unsigned char *b = (unsigned char *)mod; IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); DWORD old, ignored;
    for (int i = 0; i < n; i++) if (s[i].at + 8 > nt->OptionalHeader.SizeOfImage || memcmp(b + s[i].at, s[i].before, s[i].len)
        || memcmp(b + s[i].at + s[i].len, &s[i].now, 4)) return FALSE;
    for (int i = 0; i < n; i++) { unsigned char *p = b + s[i].at + s[i].len; unsigned v = value ? value + s[i].add : (i ? s[i].now : 0);
        if (!VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
        memcpy(p, &v, 4); VirtualProtect(p, 4, old, &ignored); FlushInstructionCache(GetCurrentProcess(), p, 4); }
    return TRUE;
}
static int number_from(const wchar_t *name) {                        /* -1: not set */
    wchar_t v[16]; DWORD n = GetEnvironmentVariableW(name, v, 16); return n && n < 16 ? _wtoi(v) : -1;
}
/* Custom maps: ReSkate reserves 520 MB + 1.5 x the map's models for them, and 520 MB + 0.5 x under Wine on a Mac, where memory
 * is shared with the rest of the machine as it is on a console. RESKATE_LOADER_LIGHT_POOL=1 takes the Mac's formula: one jump
 * (jne to jmp) in the exact ReSkate.dll it was read from. RESKATE_MAP_MESH_POOL_MB must not be set, or that fixed size wins. */
#include "lightpool.h"
static void light_map_pool(HMODULE mod) {
    if (number_from(L"RESKATE_LOADER_LIGHT_POOL") != 1) return;
    say("lighter map model memory: %s", light_pool_set(mod) ? "set" : "NOT this ReSkate version, left alone");
}
static void smaller_pools(HMODULE mod) {
    static const struct spot morph[] = {{0xe0c45d, {0x48, 0x3d}, 2, 0x0ffffffe, -2}, {0xe0c467, {0x48, 0xc7, 0x45, 0x30}, 4, 0x10000000, 0}};
    static const struct spot bodies[] = {{0xe109e7, {0x3d}, 1, 0xfde6, -2}, {0xe109f2, {0x8d, 0x81}, 2, 0xfde7, -1}, {0xe10a26, {0xb8}, 1, 0xfde8, 0}};
    int m = number_from(L"RESKATE_LOADER_MORPH_MB"), p = number_from(L"RESKATE_LOADER_BODIES");
    if (m >= 0 && m < 256) say("body and clothes pools %d MB each: %s", m, set_spots(mod, morph, 2, (unsigned)m << 20) ? "set" : "NOT this ReSkate version, left alone");
    if (p >= 0 && p < 65000) say("physics bodies %d: %s", p, set_spots(mod, bodies, 3, (unsigned)p) ? "set" : "NOT this ReSkate version, left alone");
}

/* ReSkate's launcher installs its game data cache in the user's folder. Here it comes from
 * reskate-appdata\ in the game folder. Files that already exist are never replaced. */
static int copied, copy_failed;
static void copy_missing(const wchar_t *from, const wchar_t *to) {
    wchar_t a[4200], b[4200]; WIN32_FIND_DATAW d;
    CreateDirectoryW(to, NULL);
    _snwprintf(a, 4200, L"%ls\\*", from);
    HANDLE h = FindFirstFileW(a, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
        _snwprintf(a, 4200, L"%ls\\%ls", from, d.cFileName); _snwprintf(b, 4200, L"%ls\\%ls", to, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copy_missing(a, b);
        else if (GetFileAttributesW(b) == INVALID_FILE_ATTRIBUTES) { if (CopyFileW(a, b, TRUE)) copied++; else copy_failed++; }
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
static void place_appdata(const wchar_t *dir) {
    wchar_t from[4200], to[4200], local[2048];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, 2048);
    _snwprintf(from, 4200, L"%ls\\reskate-appdata", dir);
    if (GetFileAttributesW(from) == INVALID_FILE_ATTRIBUTES) { say("no reskate-appdata folder"); return; }
    if (!n || n >= 2048) { say("LOCALAPPDATA is not set, game data not placed"); return; }
    _snwprintf(to, 4200, L"%ls\\ReSkate", local);
    copy_missing(from, to);
    say("game data in %ls: %d copied, %d failed", to, copied, copy_failed);
}

/* On the main thread, outside the loader lock, before the game's first instruction. */
__attribute__((used)) void at_entry(void) {
    if (!write_entry(saved) || memcmp(game_entry, saved, sizeof saved)) stop("The game's first bytes could not be put back.");
    wchar_t dir[4096], path[4200];
    DWORD n = GetModuleFileNameW(NULL, dir, 4096);
    if (!n || n >= 4096) stop("The game's folder could not be found.");
    wchar_t *slash = wcsrchr(dir, L'\\'); if (!slash) stop("The game's folder could not be found.");
    *slash = 0;
    _snwprintf(path, 4200, L"%ls\\logs", dir); CreateDirectoryW(path, NULL);
    read_settings(dir);
    place_appdata(dir);
#ifdef MEMLOG
    mem_start(dir);
#endif
#ifdef LATLOG
    lat_start(dir);
#endif
#ifdef QLOG
    q_start(dir);
#else
    { int mode = number_from(L"RESKATE_LOADER_PACE"), spare = number_from(L"RESKATE_LOADER_SPARE_MS"), stats = number_from(L"RESKATE_LOADER_STATS"); wchar_t file[4300];
      if (mode < 0) mode = 2;
      if (spare < 0) spare = 27;
      _snwprintf(file, 4300, L"%ls\\pace.txt", path);
      if (mode || stats) say("less input delay: %d, way %d, spare %d ms, log %d", pace_start(mode, spare, stats ? file : NULL, stats), mode, spare, stats != 0); }
#endif
    { int slot = number_from(L"RESKATE_LOADER_SCREEN_SLOT"); if (slot) say("screen list fix: %d", sc_start(slot < 0 ? 14 : slot)); }
    set_default(L"SteamAppId", L"3354750");
    set_default(L"SteamGameId", L"3354750");
    set_default(L"RESKATE_LOG_DIRECTORY", path);
    set_default(L"RESKATE_GLOBAL_OFFLINE", L"1");
    set_default(L"RESKATE_DEBUG_TEST_GLOBAL_OFFLINE", L"1");   /* the name up to 2.1.1 */
    set_default(L"RESKATE_OFFLINE", L"1");
    set_default(L"RESKATE_LOOSE_FILES", L"0");
    set_default(L"RESKATE_LOG_CONSOLE", L"0");
    set_default(L"RESKATE_LOG_LEVEL", L"info");
    set_default(L"RESKATE_FORCE_WINDOWED", L"0");
    set_default(L"RESKATE_GPU_DIAGNOSTICS", L"0");
    set_default(L"RESKATE_DISCORD", L"0");
    set_default(L"RESKATE_CRASH_REPORTING", L"0");
    set_default(L"RESKATE_MENU_KEY", L"45");
    set_default(L"RESKATE_CONSOLE_KEY", L"192");

    _snwprintf(path, 4200, L"%ls\\ReSkate.dll", dir);
    say("entry reached, loading ReSkate.dll");
    HMODULE mod = LoadLibraryW(path);
    if (!mod) { say("LoadLibraryW error %lu", GetLastError()); stop("ReSkate.dll could not be loaded."); }
    BOOL (WINAPI *init)(void) = (void *)GetProcAddress(mod, "DingoSDKDebugInitialize");
    const char *why = (const char *)GetProcAddress(mod, "DingoSDKStartupFailure");
    if (!GetEnvironmentVariableW(L"RESKATE_LOADER_PAUSE_ALL", NULL, 0)) {
        IMAGE_NT_HEADERS64 *nt = (void *)((char *)GetModuleHandleW(NULL) + ((IMAGE_DOS_HEADER *)GetModuleHandleW(NULL))->e_lfanew);
        game_low = (unsigned char *)GetModuleHandleW(NULL); game_high = game_low + nt->OptionalHeader.SizeOfImage;
        int a = replace_import(mod, "SuspendThread", pause_thread), b = replace_import(mod, "ResumeThread", resume_thread),
            c = replace_import(mod, "GetThreadContext", thread_context);
        sh_on = number_from(L"RESKATE_LOADER_SURE_HOOK") != 0;
        say("safe pausing: %d %d %d, tried again: %d", a, b, c, sh_on ? replace_import(mod, "VirtualProtect", sh_protect) : 0);
        if (!a || !b || !c) stop("ReSkate.dll is not the expected version (thread imports).");
    }
    fast_reads = number_from(L"RESKATE_LOADER_FAST_READ") != 0;
#ifdef QLOG
    q_say("main sleep hook %d", replace_import(mod, "SetWaitableTimer", q_main_timer));
    q_say("pad read hook %d", replace_import(mod, "GetProcAddress", q_gpa));
#endif
    if (number_from(L"RESKATE_LOADER_FAST_SHA") != 0) { int q = sh2_start(mod); say("file fingerprints by the processor: %s", q > 0 ? "on" : q ? "NOT this ReSkate version, left alone" : "not on this processor, left alone"); }
    say("fast memory reads %s: %d", fast_reads ? "on" : "off", replace_import(mod, "ReadProcessMemory", read_memory));
#ifdef READSTATS
    CloseHandle(CreateThread(NULL, 0, read_stats, NULL, 0, NULL));
#endif
    if (number_from(L"RESKATE_LOADER_RUN_AGAIN") != 0) say("refused code runs again: %d", AddVectoredExceptionHandler(1, run_again) != NULL);
    smaller_pools(mod); light_map_pool(mod);
    /* The open ReSkate menu reads every mod's folder again each 1.5 s; here each so many seconds. A change made in the menu is still read at once. */
    { static const struct spot scan[] = {{0xd525a9, {0x48, 0x05}, 2, 1500, 0}}; int q = number_from(L"RESKATE_LOADER_MENU_SCAN_S"); if (q < 0) q = 4;
      if (q > 0 && q <= 60) say("menu reads the mods every %d s: %s", q, set_spots(mod, scan, 1, (unsigned)q * 1000) ? "set" : "NOT this ReSkate version, left alone"); }
    { int links = number_from(L"RESKATE_LOADER_LINKS"); if (links != 0) say("mods linked, not copied: %d", lk_start(mod, links == 2)); }
    if (number_from(L"RESKATE_LOADER_TRY_AGAIN") != 0) say("refused writes tried again: %d", ta_start(mod));
#ifndef QLOG
    if (number_from(L"RESKATE_LOADER_MAP_ROOM") != 0) say("more room for big maps: %d", mr_start(mod));
    if (number_from(L"RESKATE_LOADER_LATE_NOTICE") != 0) say("\"not loading\" message after 180 s, not 30: %d", late_notice_set(mod));
    ks_on = number_from(L"RESKATE_LOADER_KEEP_SETS") != 0; lt_on = number_from(L"RESKATE_LOADER_LATE_SETS") != 0; lt_listed = number_from(L"RESKATE_LOADER_LATE_LIST") != 0; { int b = number_from(L"RESKATE_LOADER_LATE_BACK"); if (b >= 0) lt_back = b; } { int w = number_from(L"RESKATE_LOADER_LATE_HOLD_S"); if (w >= 0 && w <= 600) lt_hold = (ULONG64)w * 1000; } _snwprintf(lt_file, 4300, L"%ls\\logs\\sets.bin", dir);
    { wchar_t logs[4200]; _snwprintf(logs, 4200, L"%ls\\logs", dir); p_first = number_from(L"RESKATE_LOADER_COVER_FIRST") != 0;
      if (number_from(L"RESKATE_LOADER_COVER") != 0) say("start picture: %d", cv_start(mod, logs)); }
#endif
    if (!init) stop("ReSkate.dll has no start function.");
    say("ReSkate.dll at %p, starting it", (void *)mod);
    if (!init()) stop(why && *why ? why : "ReSkate did not start.");
#ifdef SHARE
    { wchar_t sp[4300]; _snwprintf(sp, 4300, L"%ls\\logs\\share.txt", dir); sa_start(sp, number_from(L"RESKATE_LOADER_SHARE")); say("processor shares: on"); sg_start(number_from(L"RESKATE_LOADER_SET_GATE")); }
#endif
#ifdef LOADPROF
    { wchar_t lp[4300]; _snwprintf(lp, 4300, L"%ls\\logs", dir); lp_start(lp); }
#endif
    say("ReSkate is ready, starting the game (threads held %ld, let go %ld)", n_paused, n_let_go);
}

/* Keeps every register the game may read at its first instruction. */
__asm__(
    ".globl entry_stub\n"
    "entry_stub:\n"
    "  pushfq\n  pushq %rax\n  pushq %rcx\n  pushq %rdx\n  pushq %rbx\n  pushq %rbp\n  pushq %rsi\n  pushq %rdi\n"
    "  pushq %r8\n  pushq %r9\n  pushq %r10\n  pushq %r11\n"
    "  movq %rsp, %rbx\n  andq $-16, %rsp\n  subq $32, %rsp\n  cld\n"
    "  call at_entry\n"
    "  movq %rbx, %rsp\n"
    "  popq %r11\n  popq %r10\n  popq %r9\n  popq %r8\n"
    "  popq %rdi\n  popq %rsi\n  popq %rbp\n  popq %rbx\n  popq %rdx\n  popq %rcx\n  popq %rax\n  popfq\n"
    "  jmp *game_entry(%rip)\n");
extern void entry_stub(void);

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
#ifndef QLOG
    cv_self = self;
#endif
    wchar_t exe[4096]; DWORD n = GetModuleFileNameW(NULL, exe, 4096);
    wchar_t *name = n && n < 4096 ? wcsrchr(exe, L'\\') : NULL;
    if (!name || _wcsicmp(name + 1, L"Skate.exe")) return TRUE;    /* any other program: do nothing */
    wcscpy(name + 1, L"reskate-loader.log");
    log_file = CreateFileW(exe, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    unsigned char *base = (unsigned char *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS64 *nt = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    game_entry = base + nt->OptionalHeader.AddressOfEntryPoint;
    memcpy(saved, game_entry, sizeof saved);
    unsigned char jump[14] = {0xff, 0x25, 0, 0, 0, 0};             /* jmp [rip+0]; address */
    void *target = (void *)entry_stub; memcpy(jump + 6, &target, 8);
    BOOL ok = write_entry(jump);
    say("game at %p, entry %p, hold %s", (void *)base, game_entry, ok ? "set" : "FAILED");
    return ok;
}
