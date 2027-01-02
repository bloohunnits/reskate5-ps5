/* Test builds only (-DSHARE): is building shader sets held up by threads queuing for one lock? While they are built, how many may be at it at
 * once changes every second: no limit, 1, 2, 4, 6, and round again. For each, sets finished and processors busy are logged. The first 200 ms of
 * every second are left out. Off: RESKATE_LOADER_SET_GATE=0. */
static const int sg_most[5] = {0, 1, 2, 4, 6}; static HANDLE sg_sem[5]; static volatile LONG sg_on, sg_done, sg_in; static volatile ULONG64 sg_from;
static struct { LONG sets; double ms, cpu, in; } sg_sum[5];
static int sg_phase(void) { return (int)((GetTickCount64() - sg_from) / 1000 % 5); }
static int sg_enter(void) { if (!sg_on) return -1; if (!sg_from) InterlockedCompareExchange64((volatile LONG64 *)&sg_from, (LONG64)GetTickCount64(), 0); int q = sg_phase(); if (sg_most[q]) WaitForSingleObject(sg_sem[q], 5000); InterlockedIncrement(&sg_in); return q; }
static void sg_leave(int q) { if (q < 0) return; InterlockedDecrement(&sg_in); InterlockedIncrement(&sg_done); if (sg_most[q]) ReleaseSemaphore(sg_sem[q], 1, NULL); }
static double sg_cpu(void) { FILETIME c, x, k, u; if (!GetProcessTimes(GetCurrentProcess(), &c, &x, &k, &u)) return 0; return ((((ULONG64)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONG64)u.dwHighDateTime << 32) | u.dwLowDateTime)) / 1e4; }
static DWORD WINAPI sg_watch(void *x) { (void)x; LONG told = 0, was = 0; for (;;) { Sleep(20); if (!sg_from) continue; ULONG64 at = (GetTickCount64() - sg_from) % 1000;
        if (at < 200 || at > 700) { if (sg_done != was) { was = sg_done; continue; } if (sg_done > told + 3000 && !sg_in) { Sleep(1500); if (sg_done != was) continue; told = sg_done;
                for (int i = 0; i < 5; i++) if (sg_sum[i].ms > 0) say("sets at once: %s%d: %.0f a second, %.1f processors busy, %.1f threads at it, over %.1f s", sg_most[i] ? "at most " : "no limit ", sg_most[i], sg_sum[i].sets * 1e3 / sg_sum[i].ms, sg_sum[i].cpu / sg_sum[i].ms, sg_sum[i].in / sg_sum[i].ms, sg_sum[i].ms / 1e3);
                memset(sg_sum, 0, sizeof sg_sum); } continue; }
        int q = sg_phase(); LONG a = sg_done; double c = sg_cpu(), t = p_now(), in = 0; int n = 0; while (sg_phase() == q && (GetTickCount64() - sg_from) % 1000 < 960) { Sleep(10); in += sg_in; n++; }
        double ms = p_now() - t; if (sg_done - a > 20) { sg_sum[q].sets += sg_done - a; sg_sum[q].ms += ms; sg_sum[q].cpu += sg_cpu() - c; sg_sum[q].in += n ? in / n * ms : 0; } }
    return 0; }
static void sg_start(int want) { if (!want) return; for (int i = 0; i < 5; i++) if (sg_most[i]) sg_sem[i] = CreateSemaphoreW(NULL, sg_most[i], sg_most[i], NULL); sg_on = 1; CloseHandle(CreateThread(NULL, 0, sg_watch, NULL, 0, NULL)); }
