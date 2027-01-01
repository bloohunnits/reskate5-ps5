/* On the PS5 a page that Windows lists as runnable can still be refused by the console: seen on the first start after a
 * ReSkate update, when a small jump ReSkate had just made was called (PC5 2.7.5). The page's rights are set again, through
 * "may also be written" so that the request can't be skipped as unchanged, and the call goes on. If it is refused once
 * more, a copy of the small block runs instead. Faults of any other kind are not touched. Off: RESKATE_LOADER_RUN_AGAIN=0. */
#define RA_KEPT 32
static struct { void *at; LONG tries; } ra_seen[RA_KEPT];
static volatile LONG ra_lock;

static int ra_try(void *at) {                       /* how often this address was refused before; -1: no room */
    int r = -1;
    while (InterlockedExchange(&ra_lock, 1)) Sleep(0);
    for (int i = 0; i < RA_KEPT; i++) {
        if (!ra_seen[i].at) ra_seen[i].at = at;
        if (ra_seen[i].at == at) { r = ra_seen[i].tries++; break; }
    }
    InterlockedExchange(&ra_lock, 0);
    return r;
}

static LONG CALLBACK run_again(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *r = e->ExceptionRecord; MEMORY_BASIC_INFORMATION m; DWORD old, ignored;
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->NumberParameters < 2 || r->ExceptionInformation[0] != 8) return EXCEPTION_CONTINUE_SEARCH;
    unsigned char *at = (unsigned char *)r->ExceptionInformation[1];
    if ((DWORD64)(ULONG_PTR)at != e->ContextRecord->Rip || !VirtualQuery(at, &m, sizeof m) || m.State != MEM_COMMIT
        || !(m.Protect & 0xf0) || (m.Protect & PAGE_GUARD)) return EXCEPTION_CONTINUE_SEARCH;   /* truly not runnable */
    int t = ra_try(at);
    if (t == 0) {
        void *page = (void *)((ULONG_PTR)at & ~(ULONG_PTR)4095);
        BOOL ok = VirtualProtect(page, 4096, PAGE_EXECUTE_READWRITE, &old) && VirtualProtect(page, 4096, old, &ignored);
        say("code at %p was refused, rights %lx set again: %d", at, m.Protect, ok);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (t == 1 && m.RegionSize <= 65536 && m.Type == MEM_PRIVATE) {
        unsigned char *copy = VirtualAlloc(NULL, m.RegionSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        say("code at %p was refused again, a copy at %p runs", at, (void *)copy);
        if (!copy) return EXCEPTION_CONTINUE_SEARCH;
        memcpy(copy, m.BaseAddress, m.RegionSize);
        e->ContextRecord->Rip = (DWORD64)(ULONG_PTR)(copy + (at - (unsigned char *)m.BaseAddress));
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
