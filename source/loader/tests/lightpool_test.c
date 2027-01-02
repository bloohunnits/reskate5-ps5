/* lightpool_test.exe <ReSkate.dll> <other dll>: the real file mapped as an image (its code is not run): the jump is found and changed;
 * another DLL is refused. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../lightpool.h"
int wmain(int c, wchar_t **v) {
    if (c < 3) return 2;
    HMODULE m = LoadLibraryExW(v[1], NULL, DONT_RESOLVE_DLL_REFERENCES), o = LoadLibraryExW(v[2], NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!m || !o) { printf("FAIL: not loaded %lu\n", GetLastError()); return 1; }
    unsigned char *b = (unsigned char *)m + 0x9ce7f0; int before = b[0], r = light_pool_set(m), after = b[0], again = light_pool_set(m), other = light_pool_set(o);
    printf("before %02x set %d after %02x again %d other dll %d next bytes %02x %02x %02x %02x\n", before, r, after, again, other, b[1], b[2], b[3], b[4]);
    int ok = before == 0x75 && r == 1 && after == 0xeb && again == 1 && other == 0;
    printf(ok ? "PASS\n" : "FAIL\n"); return !ok;
}
