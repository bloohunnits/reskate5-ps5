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
#include "../../sysmem.h"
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
