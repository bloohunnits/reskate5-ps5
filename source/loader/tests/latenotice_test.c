/* latenotice_test.exe <ReSkate.dll> <other dll>: the real file mapped, its code not run: the number is found and changed, another DLL is refused. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../latenotice.h"
int wmain(int c, wchar_t **v) { if (c < 3) return 2;
    HMODULE m = LoadLibraryExW(v[1], NULL, DONT_RESOLVE_DLL_REFERENCES), o = LoadLibraryExW(v[2], NULL, DONT_RESOLVE_DLL_REFERENCES); if (!m || !o) { printf("FAIL: not loaded %lu\n", GetLastError()); return 1; }
    DWORD a, b; memcpy(&a, (char *)m + 0xf6dcd3, 4); int r = late_notice_set(m), again = late_notice_set(m), other = late_notice_set(o); memcpy(&b, (char *)m + 0xf6dcd3, 4);
    printf("%lu to %lu, set %d again %d other %d\n", a, b, r, again, other); int ok = a == 30000 && b == 180000 && r == 1 && again == 1 && !other; puts(ok ? "ALL PASSED" : "FAILED"); return !ok; }
