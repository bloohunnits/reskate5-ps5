/* Memory of the PS5's own that Windows knows nothing of: the system's libraries (from 0x800000000), libc.prx (0x80000000) and the
 * start program (0x100400000). Their code is execute only: the console closes a program that reads it, at once, no handler is asked.
 * ReSkate follows stray pointers through ReadProcessMemory, and one of them pointed into libkernel (PS5, 2027-01-01 23:40, SYSTEM_XO_VIOLATION
 * at 0x800020411 in the city load). Windows would say "not readable", so that is the answer here. Only asked for what Windows itself does
 * not count as readable, so the game's own memory in these places is not touched. */
static int system_memory(const void *from, SIZE_T n) {
    static const struct { ULONG64 from, to; } own[] = { { 0x80000000ULL, 0x140000000ULL }, { 0x800000000ULL, 0x900000000ULL } };
    ULONG64 a = (ULONG_PTR)from, e = a + n; if (e < a) return 1;
    for (int i = 0; i < 2; i++) if (a < own[i].to && e > own[i].from) return 1;
    return 0;
}
