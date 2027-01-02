/* links.h: notes in place of copies; reading goes to the mod's file, and nothing done to a note reaches it. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
static int replace_import(HMODULE mod, const char *name, void *with) {
    unsigned char *b = (unsigned char *)mod; int done = 0; IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY *d = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (IMAGE_IMPORT_DESCRIPTOR *m = (void *)(b + d->VirtualAddress); m->Name; m++) { if (!m->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA64 *n = (void *)(b + m->OriginalFirstThunk), *f = (void *)(b + m->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) { if (IMAGE_SNAP_BY_ORDINAL64(n->u1.Ordinal) || strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, name)) continue;
            DWORD o; VirtualProtect(&f->u1.Function, 8, PAGE_READWRITE, &o); f->u1.Function = (ULONGLONG)(ULONG_PTR)with; VirtualProtect(&f->u1.Function, 8, o, &o); done++; } }
    return done; }
#include "../../links.h"
static int bad;
#define T(x) do { int k_ = !!(x); bad += !k_; printf("%s %s\n", k_ ? "ok  " : "FAIL", #x); } while (0)
static int put(const WCHAR *p, const char *t, DWORD how) { DWORD w; HANDLE h = CreateFileW(p, how == OPEN_ALWAYS ? FILE_APPEND_DATA : GENERIC_WRITE, 0, NULL, how, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0; WriteFile(h, t, (DWORD)strlen(t), &w, NULL); CloseHandle(h); return 1; }
static const char *get(const WCHAR *p) { static char b[5000]; DWORD n = 0; HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); b[0] = 0; if (h == INVALID_HANDLE_VALUE) return "(none)"; ReadFile(h, b, 4999, &n, NULL); b[n] = 0; CloseHandle(h); return b; }
int main(void) {
    WCHAR d[300], a[400], b[400], c[400], t[400]; GetTempPathW(200, d); wcscat(d, L"lktest"); CreateDirectoryW(d, NULL); SetCurrentDirectoryW(d);
    CreateDirectoryW(L"Mods", NULL); CreateDirectoryW(L"Mods\\Map", NULL); CreateDirectoryW(L"Mods\\.reskate", NULL);
    _snwprintf(a, 400, L"\\\\?\\%ls\\Mods\\Map\\cas_02.cas", d); _snwprintf(b, 400, L"\\\\?\\%ls\\Mods\\.reskate\\cas_05.cas", d); _snwprintf(c, 400, L"\\\\?\\%ls\\Mods\\.reskate\\cas_06.cas", d); _snwprintf(t, 400, L"%ls.unshared", b);
    DeleteFileW(b); DeleteFileW(c); DeleteFileW(t); T(put(a, "the mod's own bytes, longer than nothing", CREATE_ALWAYS));
    HMODULE k = GetModuleHandleW(L"kernelbase.dll"), nt = GetModuleHandleW(L"ntdll.dll"); lk_create = (void *)GetProcAddress(nt, "NtCreateFile"); lk_always = 1;
    T(k && replace_import(k, "NtCreateFile", lk_open) >= 1);
    WIN32_FILE_ATTRIBUTE_DATA z; BY_HANDLE_FILE_INFORMATION i;
    T(lk_link(b, a, NULL) && lk_made == 1);
    T(GetFileAttributesExW(b, GetFileExInfoStandard, &z) && z.nFileSizeLow > 20 && z.nFileSizeLow < 2000);
    T(!strcmp(get(b), "the mod's own bytes, longer than nothing"));
    T(!strcmp(get(L"Mods\\.reskate\\CAS_05.cas"), "the mod's own bytes, longer than nothing"));
    HANDLE m = CreateFileW(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL), mm = CreateFileMappingW(m, NULL, PAGE_READONLY, 0, 0, NULL); char *v = mm ? MapViewOfFile(mm, FILE_MAP_READ, 0, 0, 0) : NULL;
    T(v && !memcmp(v, "the mod's", 9)); T(lk_info(m, &i) && i.nNumberOfLinks == 2); if (v) UnmapViewOfFile(v); CloseHandle(mm); CloseHandle(m);
    /* ReSkate's own copy before adding: copy, replace, append. */
    T(CopyFileW(b, t, FALSE) && MoveFileExW(t, b, MOVEFILE_REPLACE_EXISTING) && put(b, " and more", OPEN_ALWAYS));
    T(!strcmp(get(b), "the mod's own bytes, longer than nothing and more")); T(!strcmp(get(a), "the mod's own bytes, longer than nothing"));
    /* Writing, adding, emptying and deleting meet the note. */
    T(lk_link(c, a, NULL)); T(put(c, "x", OPEN_ALWAYS)); T(!strcmp(get(a), "the mod's own bytes, longer than nothing"));
    T(DeleteFileW(c) && lk_link(c, a, NULL) && put(c, "new", CREATE_ALWAYS) && !strcmp(get(c), "new") && !strcmp(get(a), "the mod's own bytes, longer than nothing"));
    T(DeleteFileW(c) && lk_link(c, a, NULL)); T(DeleteFileW(c) && GetFileAttributesW(c) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(a) != INVALID_FILE_ATTRIBUTES);
    /* The whole folder moved. */
    { WCHAR e[300], q[400]; _snwprintf(e, 300, L"%ls-moved", d); T(lk_link(c, a, NULL)); SetCurrentDirectoryW(L"C:\\"); T(MoveFileW(d, e)); _snwprintf(q, 400, L"%ls\\Mods\\.reskate\\cas_06.cas", e);
      T(!strcmp(get(q), "the mod's own bytes, longer than nothing")); T(MoveFileW(e, d)); SetCurrentDirectoryW(d); DeleteFileW(c); }
    /* The mod gone: the note opens nothing. Other names are left alone. */
    T(lk_link(c, a, NULL)); DeleteFileW(a); T(!strcmp(get(c), "(none)")); T(!lk_link(c, a, NULL));
    T(put(a, "again", CREATE_ALWAYS)); T(!lk_link(L"Mods\\Map\\other.cas", a, NULL) && GetFileAttributesW(L"Mods\\Map\\other.cas") == INVALID_FILE_ATTRIBUTES);
    DeleteFileW(b); DeleteFileW(c); DeleteFileW(a); printf(bad ? "%d FAILED\n" : "ALL PASSED\n", bad); return bad;
}
