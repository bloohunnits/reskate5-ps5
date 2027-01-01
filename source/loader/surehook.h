/* ReSkate patches the game's functions with every other thread paused. Once on the PS5 (2027-01-01, 1 start of about 30) one patch failed,
 * "Cannot enable local profile hook", and the start ended in a message box; the next start was fine. The reason was not in the log.
 * ReSkate waits up to 2 s for a thread that is just ending, but only when pausing it fails with "access denied". Here a pause that
 * fails is tried again for a moment, then handed on with that code, so ReSkate's own wait and its 16 tries apply. A page whose rights
 * can't be changed is tried again too. Both put the reason in the log. Off: RESKATE_LOADER_SURE_HOOK=0. */
static volatile LONG sh_said; static int sh_on;
static DWORD sh_pause(HANDLE t) {
    DWORD r = SuspendThread(t), first = GetLastError(); int n = 0;
    if (r != (DWORD)-1 || !sh_on) return r;
    for (; r == (DWORD)-1 && n < 5 && WaitForSingleObject(t, 0) != WAIT_OBJECT_0; n++) { Sleep(1); r = SuspendThread(t); }
    if (InterlockedIncrement(&sh_said) <= 12) say("pausing thread %lu failed (error %lu), %s after %d tries", GetThreadId(t), first, r != (DWORD)-1 ? "done" : "left to ReSkate", n);
    if (r == (DWORD)-1) SetLastError(ERROR_ACCESS_DENIED);
    return r;
}
static BOOL WINAPI sh_protect(LPVOID at, SIZE_T size, DWORD want, PDWORD old) {
    BOOL ok = VirtualProtect(at, size, want, old); DWORD e = GetLastError(), first = e; int n = 0;
    if (ok || !old || first == ERROR_INVALID_PARAMETER || first == ERROR_INVALID_ADDRESS) { SetLastError(e); return ok; }
    for (; !ok && n < 20; n++) { Sleep(1); ok = VirtualProtect(at, size, want, old); e = GetLastError(); }
    if (InterlockedIncrement(&sh_said) <= 12) say("rights %lx at %p refused (error %lu), %s after %d tries", want, at, first, ok ? "done" : "still refused", n);
    SetLastError(e); return ok;
}
