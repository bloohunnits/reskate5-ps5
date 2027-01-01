/* Mods without a second copy. ReSkate links each mod's archives into its merged folder (Mods/.reskate) and copies them when
 * the system has no links. A PS5 title has none: 35 mods were 5.2 GB copied in 325 s, and as much disk again. Here a link that
 * is refused becomes a small note in the archive's place, naming the mod's own file; a program that opens the note only to
 * read gets that file. Writing, deleting and renaming are never passed on: they meet the note, so a mod's own file is safe.
 * Off: RESKATE_LOADER_LINKS=0 (copies as before). 2: notes even where links work (tests). */
#include <winternl.h>
#define LK_HEAD L"ReSkate 5 link\n"
#define LK_MOST 2400
typedef NTSTATUS (NTAPI *lk_create_t)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
static lk_create_t lk_create; static int lk_always; static volatile LONG lk_made, lk_opened;
static struct { DWORD volume, high, low; } lk_from[512]; static volatile LONG lk_from_n;

static int lk_ends(const WCHAR *s, unsigned n, const WCHAR *end) { unsigned k = (unsigned)wcslen(end); return n >= k && !_wcsnicmp(s + n - k, end, k); }
static int lk_at(const WCHAR *s, unsigned n, const WCHAR *what) { unsigned k = (unsigned)wcslen(what); for (unsigned i = 0; i + k <= n; i++) if (!_wcsnicmp(s + i, what, k)) return (int)i; return -1; }
static int lk_has(const WCHAR *s, unsigned n, const WCHAR *what) { return lk_at(s, n, what) >= 0; }

/* The file a note names, from the Mods folder on (so the game folder can be moved); 0 when the handle is no note. */
static int lk_read(HANDLE h, WCHAR *to) {
    WCHAR t[LK_MOST]; DWORD n = 0, head = (DWORD)wcslen(LK_HEAD); LARGE_INTEGER z; OVERLAPPED o = {0};
    if (!GetFileSizeEx(h, &z) || z.QuadPart < (LONGLONG)(head + 4) * 2 || z.QuadPart >= (LONGLONG)sizeof t) return 0;
    if (!ReadFile(h, t, (DWORD)z.QuadPart, &n, &o) || n != z.QuadPart || (n & 1)) return 0;
    n /= 2; if (memcmp(t, LK_HEAD, head * 2) || t[n - 1] != L'\n') return 0;
    memcpy(to, t + head, (n - head - 1) * 2); to[n - head - 1] = 0; return 1;
}
static NTSTATUS NTAPI lk_open(PHANDLE h, ACCESS_MASK a, POBJECT_ATTRIBUTES o, PIO_STATUS_BLOCK s, PLARGE_INTEGER z, ULONG at, ULONG sh, ULONG d, ULONG f, PVOID e, ULONG el) {
    const ACCESS_MASK change = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES | DELETE | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL | MAXIMUM_ALLOWED;
    if ((a & (GENERIC_READ | FILE_READ_DATA)) && !(a & change) && d == FILE_OPEN && !(f & FILE_DELETE_ON_CLOSE) && o && o->ObjectName && !o->RootDirectory) {
        const WCHAR *p = o->ObjectName->Buffer; unsigned n = o->ObjectName->Length / 2;
        if (p && lk_ends(p, n, L".cas") && lk_has(p, n, L"\\Mods\\.reskate\\")) {
            OBJECT_ATTRIBUTES q = *o; IO_STATUS_BLOCK i; HANDLE t = NULL; WCHAR name[LK_MOST]; int note = 0; q.Attributes &= ~OBJ_INHERIT;
            if (lk_create(&t, GENERIC_READ | SYNCHRONIZE, &q, &i, NULL, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, NULL, 0) >= 0) {
                note = lk_read(t, name); CloseHandle(t); }
            if (note) {
                WCHAR real[2 * LK_MOST]; unsigned k = (unsigned)lk_at(p, n, L"\\Mods\\.reskate\\") + 6, m = (unsigned)wcslen(name); if (k >= LK_MOST) return lk_create(h, a, o, s, z, at, sh, d, f, e, el);
                memcpy(real, p, k * 2); memcpy(real + k, name, (m + 1) * 2); UNICODE_STRING u; u.Buffer = real; u.Length = (USHORT)((k + m) * 2); u.MaximumLength = u.Length + 2;
                q = *o; q.ObjectName = &u; InterlockedIncrement(&lk_opened); return lk_create(h, a, &q, s, z, at, sh, d, f, e, el);
            }
        }
    }
    return lk_create(h, a, o, s, z, at, sh, d, f, e, el);
}
static BOOL WINAPI lk_link(const WCHAR *to, const WCHAR *from, SECURITY_ATTRIBUTES *sa) {
    if (!lk_always && CreateHardLinkW(to, from, sa)) return TRUE;
    WCHAR full[LK_MOST - 64], there[LK_MOST - 64], t[LK_MOST]; unsigned n = (unsigned)wcslen(to); DWORD w; BY_HANDLE_FILE_INFORMATION b;
    if (!lk_ends(to, n, L".cas") || !lk_has(to, n, L"\\Mods\\.reskate\\") || lk_has(from, (unsigned)wcslen(from), L"\\Mods\\.reskate\\")) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    DWORD k = GetFullPathNameW(from, LK_MOST - 64, full, NULL); if (!k || k >= LK_MOST - 64) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return FALSE; }
    DWORD g = GetFullPathNameW(to, LK_MOST - 64, there, NULL); if (!g || g >= LK_MOST - 64) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return FALSE; }
    const WCHAR *x = wcsncmp(full, L"\\\\?\\", 4) ? full : full + 4, *y0 = wcsncmp(there, L"\\\\?\\", 4) ? there : there + 4; int root = lk_at(y0, (unsigned)wcslen(y0), L"\\Mods\\.reskate\\") + 6;
    if (root < 6 || _wcsnicmp(x, y0, (size_t)root)) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }   /* not in the same Mods folder: copied */
    int c = _snwprintf(t, LK_MOST, L"%ls%ls\n", LK_HEAD, x + root); if (c <= 0 || c >= LK_MOST - 1) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return FALSE; }
    HANDLE s = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (s == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER z; int ok = GetFileInformationByHandle(s, &b) && GetFileSizeEx(s, &z); CloseHandle(s); if (!ok) return FALSE;
    LONG i = InterlockedIncrement(&lk_from_n) - 1; if (i >= 512) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }   /* it is copied then */
    lk_from[i].volume = b.dwVolumeSerialNumber; lk_from[i].high = b.nFileIndexHigh; lk_from[i].low = b.nFileIndexLow;
    HANDLE h = CreateFileW(to, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return FALSE;
    ok = WriteFile(h, t, (DWORD)c * 2, &w, NULL) && w == (DWORD)c * 2; ok &= CloseHandle(h) != 0;
    /* Opened as the game will: the mod's own file, or the note goes and ReSkate copies. */
    HANDLE v = ok ? CreateFileW(to, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE; LARGE_INTEGER y = {0};
    ok = v != INVALID_HANDLE_VALUE && GetFileSizeEx(v, &y) && y.QuadPart == z.QuadPart; if (v != INVALID_HANDLE_VALUE) CloseHandle(v);
    if (!ok) { DeleteFileW(to); SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    InterlockedIncrement(&lk_made); return TRUE;
}
/* ReSkate gives an archive a copy of its own before adding to it, when its file has two names: a noted one counts as that. */
static BOOL WINAPI lk_info(HANDLE h, BY_HANDLE_FILE_INFORMATION *b) {
    if (!GetFileInformationByHandle(h, b)) return FALSE;
    LONG n = lk_from_n; if (n > 512) n = 512;
    for (LONG i = 0; b->nNumberOfLinks == 1 && i < n; i++) if (lk_from[i].low == b->nFileIndexLow && lk_from[i].high == b->nFileIndexHigh && lk_from[i].volume == b->dwVolumeSerialNumber) b->nNumberOfLinks = 2;
    return TRUE;
}
static int lk_start(HMODULE mod, int always) {
    HMODULE base = GetModuleHandleW(L"kernelbase.dll"), nt = GetModuleHandleW(L"ntdll.dll"); lk_always = always;
    lk_create = nt ? (lk_create_t)(void *)GetProcAddress(nt, "NtCreateFile") : NULL;
    if (!base || !lk_create || !replace_import(base, "NtCreateFile", lk_open)) return 0;
    return replace_import(mod, "GetFileInformationByHandle", lk_info) && replace_import(mod, "CreateHardLinkW", lk_link);
}
