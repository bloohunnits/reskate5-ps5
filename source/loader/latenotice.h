/* ReSkate says "This map is not loading" when a custom map is not up 30 s after it was asked for. On the PS5 a big map takes 31 to 33 s and then
 * works (log, 2027-01-01), so the message was wrong every time. One number in ReSkate.dll 20261215 (rva 0xf6dcd3): 30000 ms becomes 180000 (a first start on a PS5 took 84.8 s).
 * 1 when changed or already so, 0 when the bytes are not the ones expected. Off: RESKATE_LOADER_LATE_NOTICE=0. */
static int late_notice_set(HMODULE mod) {
    static const unsigned char here[] = {0x4c, 0x2b, 0xf8, 0x49, 0x81, 0xff}, after[] = {0x0f, 0x82, 0x71, 0x09, 0x00, 0x00}; const unsigned at = 0xf6dcd3; const DWORD from = 30000, to = 180000;
    unsigned char *b = (unsigned char *)mod; IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); DWORD old, ignored, is;
    if (at + 10 > nt->OptionalHeader.SizeOfImage || memcmp(b + at - 6, here, 6) || memcmp(b + at + 4, after, 6)) return 0;
    memcpy(&is, b + at, 4); if (is == to) return 1;
    if (is != from || !VirtualProtect(b + at, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(b + at, &to, 4); VirtualProtect(b + at, 4, old, &ignored); FlushInstructionCache(GetCurrentProcess(), b + at, 4); return 1;
}
