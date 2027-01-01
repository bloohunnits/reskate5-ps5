/* One refused write while ReSkate merges the mods makes it start with none at all: seen on the PS5 2027-01-01, when several threads
 * wrote the maps' .toc files at once ("Cannot write ...toc.tmp"). Here ReSkate's own opens for writing in Mods/.reskate, and its writes
 * to them, are tried again for up to two seconds, and the reason is put in the log. Off: RESKATE_LOADER_TRY_AGAIN=0. */
static volatile LONG ta_said; static HANDLE ta_mine[64]; static SRWLOCK ta_lock = SRWLOCK_INIT;
static void ta_keep(HANDLE h, int on) { AcquireSRWLockExclusive(&ta_lock); for (int i = 0; i < 64; i++) if (on ? !ta_mine[i] : ta_mine[i] == h) { ta_mine[i] = on ? h : NULL; break; } ReleaseSRWLockExclusive(&ta_lock); }
static int ta_has(HANDLE h) { int r = 0; AcquireSRWLockShared(&ta_lock); for (int i = 0; i < 64 && !r; i++) r = ta_mine[i] == h; ReleaseSRWLockShared(&ta_lock); return r; }
static HANDLE WINAPI ta_open(LPCWSTR f, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD fl, HANDLE t) {
    HANDLE h = CreateFileW(f, a, sh, sa, how, fl, t); DWORD e = GetLastError(), first = e;
    if (!f || how == OPEN_EXISTING || how == CREATE_NEW || !(a & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)) || !wcsstr(f, L"\\Mods\\.reskate\\")) { SetLastError(e); return h; }
    int n = 0; for (; h == INVALID_HANDLE_VALUE && n < 40; n++) { Sleep(50); h = CreateFileW(f, a, sh, sa, how, fl, t); e = GetLastError(); }
    if (n && InterlockedIncrement(&ta_said) <= 12) say("writing %ls was refused (error %lu), %s after %d tries", f, first, h == INVALID_HANDLE_VALUE ? "still refused" : "done", n);
    if (h != INVALID_HANDLE_VALUE) ta_keep(h, 1);
    SetLastError(e); return h;
}
static BOOL WINAPI ta_write(HANDLE h, LPCVOID b, DWORD k, LPDWORD w, LPOVERLAPPED o) {
    BOOL r = WriteFile(h, b, k, w, o); DWORD e = GetLastError(), first = e; int n = 0;
    if (!r && !o && w && !*w && ta_has(h)) {
        for (; !r && !*w && n < 40; n++) { Sleep(50); r = WriteFile(h, b, k, w, o); e = GetLastError(); }
        if (InterlockedIncrement(&ta_said) <= 12) say("a write of %lu bytes was refused (error %lu), %s after %d tries", k, first, r ? "done" : "still refused", n);
    }
    SetLastError(e); return r;
}
static BOOL WINAPI ta_close(HANDLE h) { if (ta_has(h)) ta_keep(h, 0); return CloseHandle(h); }
static int ta_start(HMODULE mod) { return replace_import(mod, "CreateFileW", ta_open) && replace_import(mod, "WriteFile", ta_write) && replace_import(mod, "CloseHandle", ta_close); }
