/* The sums of sha.h against the Mac's own CommonCrypto: every length 0 to 300, cut in random pieces, and 64 MB. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <CommonCrypto/CommonDigest.h>
#define SHA_CORE_ONLY
#include "../../sha.h"
static unsigned char a[32], b[32];
int main(void) { int bad = 0, n = 0; size_t big = 64u << 20; unsigned char *d = malloc(big); srand(7); for (size_t i = 0; i < big; i++) d[i] = (unsigned char)(i * 2654435761u >> 13);
    printf("this processor has the instructions: %d\n", sh2_can());
    for (size_t L = 0; L <= 300; L++) for (int k = 0; k < 4; k++, n++) { struct sh2 h; sh2_begin(&h); for (size_t at = 0; at < L;) { size_t p = k ? 1 + rand() % 90 : L; if (p > L - at) p = L - at; sh2_add(&h, d + at, p); at += p; } sh2_end(&h, a); CC_SHA256(d, (CC_LONG)L, b); bad += memcmp(a, b, 32) != 0; }
    struct sh2 h; clock_t t = clock(); sh2_begin(&h); for (size_t at = 0; at < big; at += 65536) sh2_add(&h, d + at, 65536); sh2_end(&h, a); t = clock() - t; CC_SHA256(d, (CC_LONG)big, b); bad += memcmp(a, b, 32) != 0;
    printf("%d sums and one of 64 MB (%.2f s), wrong: %d\n", n, (double)t / CLOCKS_PER_SEC, bad); return bad != 0; }
