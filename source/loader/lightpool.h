/* One jump in ReSkate.dll 20261215 (rva 0x9ce7f0, jne to jmp): a custom map's model memory becomes 520 MB + 0.5 x its models
 * instead of 520 MB + 1.5 x. 1 when changed (or already changed), 0 when the bytes are not the ones expected. */
static int light_pool_set(HMODULE mod) {
    static const unsigned char rest[9] = {0x04, 0x48, 0x8d, 0x14, 0x5b, 0x48, 0xc1, 0xea, 0x0b}; const unsigned at = 0x9ce7f0;
    unsigned char *b = (unsigned char *)mod; IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); DWORD old, ignored;
    if (at + 10 > nt->OptionalHeader.SizeOfImage || memcmp(b + at + 1, rest, 9) || (b[at] != 0x75 && b[at] != 0xeb)) return 0;
    if (b[at] == 0xeb) return 1;
    if (!VirtualProtect(b + at, 1, PAGE_EXECUTE_READWRITE, &old)) return 0;
    b[at] = 0xeb; VirtualProtect(b + at, 1, old, &ignored); FlushInstructionCache(GetCurrentProcess(), b + at, 1); return 1;
}
