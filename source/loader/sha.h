/* ReSkate takes the SHA-256 of Skate.exe (145 MB) twice at each start, and of other files. Wine does the sum in plain C: about 0.85 s each time on the
 * PS5. Its processor has instructions for it (SHA-NI). Same sum, same checks: only ReSkate's own BCrypt calls for plain SHA-256 come here; HMAC and
 * every other kind go to Windows as before, and so does everything on a processor without them. Off: RESKATE_LOADER_FAST_SHA=0. */
#include <immintrin.h>
#include <cpuid.h>
#include <stdint.h>
#ifdef SHA_BY_HAND   /* the test on a processor without them: the three instructions in C, from Intel's description */
#define SHA_TARGET __attribute__((target("sse4.1,ssse3")))
static uint32_t sh2_r(uint32_t x, int n) { return x >> n | x << (32 - n); }
static __m128i SHA_TARGET sh2_rnds2(__m128i cdgh, __m128i abef, __m128i k) {
    uint32_t a[4], c[4], w[4]; _mm_storeu_si128((void *)a, abef); _mm_storeu_si128((void *)c, cdgh); _mm_storeu_si128((void *)w, k);
    uint32_t A = a[3], B = a[2], E = a[1], F = a[0], C = c[3], D = c[2], G = c[1], H = c[0];
    for (int i = 0; i < 2; i++) { uint32_t t = ((E & F) ^ (~E & G)) + (sh2_r(E, 6) ^ sh2_r(E, 11) ^ sh2_r(E, 25)) + w[i] + H, u = ((A & B) ^ (A & C) ^ (B & C)) + (sh2_r(A, 2) ^ sh2_r(A, 13) ^ sh2_r(A, 22));
        H = G; G = F; F = E; E = t + D; D = C; C = B; B = A; A = t + u; }
    return _mm_set_epi32((int)A, (int)B, (int)E, (int)F);
}
static __m128i SHA_TARGET sh2_msg1(__m128i x, __m128i y) { uint32_t a[4], b[4]; _mm_storeu_si128((void *)a, x); _mm_storeu_si128((void *)b, y); uint32_t w[5] = {a[0], a[1], a[2], a[3], b[0]};
    for (int i = 0; i < 4; i++) a[i] = w[i] + (sh2_r(w[i + 1], 7) ^ sh2_r(w[i + 1], 18) ^ w[i + 1] >> 3); return _mm_loadu_si128((void *)a); }
static __m128i SHA_TARGET sh2_msg2(__m128i x, __m128i y) { uint32_t a[4], b[4]; _mm_storeu_si128((void *)a, x); _mm_storeu_si128((void *)b, y);
#define S1(v) (sh2_r(v, 17) ^ sh2_r(v, 19) ^ (v) >> 10)
    a[0] += S1(b[2]); a[1] += S1(b[3]); a[2] += S1(a[0]); a[3] += S1(a[1]); return _mm_loadu_si128((void *)a); }
#else
#define SHA_TARGET __attribute__((target("sha,sse4.1,ssse3")))
#define sh2_rnds2 _mm_sha256rnds2_epu32
#define sh2_msg1 _mm_sha256msg1_epu32
#define sh2_msg2 _mm_sha256msg2_epu32
#endif
static const uint32_t sh2_k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
struct sh2 { uint64_t mark, n; uint32_t s[8]; unsigned char b[64]; };
#define SH2_MARK 0x35322d4148533552ull
static void SHA_TARGET sh2_blocks(uint32_t s[8], const unsigned char *p, size_t n) {
    const __m128i turn = _mm_set_epi64x(0x0c0d0e0f08090a0bll, 0x0405060700010203ll);
    __m128i t = _mm_shuffle_epi32(_mm_loadu_si128((void *)s), 0xb1), y = _mm_shuffle_epi32(_mm_loadu_si128((void *)(s + 4)), 0x1b), x = _mm_alignr_epi8(t, y, 8);
    y = _mm_blend_epi16(y, t, 0xf0);
    for (; n; n--, p += 64) {
        __m128i w[4], x0 = x, y0 = y;
        for (int i = 0; i < 16; i++) {
            __m128i m;
            if (i < 4) m = w[i] = _mm_shuffle_epi8(_mm_loadu_si128((void *)(p + 16 * i)), turn);
            else { __m128i l = w[(i + 3) & 3];   /* the four words before */
                m = _mm_add_epi32(sh2_msg1(w[i & 3], w[(i + 1) & 3]), _mm_alignr_epi8(l, w[(i + 2) & 3], 4)); m = w[i & 3] = sh2_msg2(m, l); }
            m = _mm_add_epi32(m, _mm_loadu_si128((void *)(sh2_k + 4 * i)));
            y = sh2_rnds2(y, x, m); x = sh2_rnds2(x, y, _mm_shuffle_epi32(m, 0x0e));
        }
        x = _mm_add_epi32(x, x0); y = _mm_add_epi32(y, y0);
    }
    t = _mm_shuffle_epi32(x, 0x1b); y = _mm_shuffle_epi32(y, 0xb1);
    _mm_storeu_si128((void *)s, _mm_blend_epi16(t, y, 0xf0)); _mm_storeu_si128((void *)(s + 4), _mm_alignr_epi8(y, t, 8));
}
static void sh2_begin(struct sh2 *h) { static const uint32_t s[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; memcpy(h->s, s, 32); h->n = 0; h->mark = SH2_MARK; }
static void sh2_add(struct sh2 *h, const unsigned char *p, size_t n) {
    size_t a = h->n & 63; h->n += n;
    if (a) { size_t k = 64 - a < n ? 64 - a : n; memcpy(h->b + a, p, k); p += k; n -= k; if (a + k < 64) return; sh2_blocks(h->s, h->b, 1); }
    if (n >> 6) { sh2_blocks(h->s, p, n >> 6); p += n & ~(size_t)63; n &= 63; }
    if (n) memcpy(h->b, p, n);
}
static void sh2_end(struct sh2 *h, unsigned char out[32]) {
    uint64_t bits = h->n * 8; size_t a = h->n & 63; h->b[a++] = 0x80;
    if (a > 56) { memset(h->b + a, 0, 64 - a); sh2_blocks(h->s, h->b, 1); a = 0; }
    memset(h->b + a, 0, 56 - a); for (int i = 0; i < 8; i++) h->b[63 - i] = (unsigned char)(bits >> 8 * i);
    sh2_blocks(h->s, h->b, 1); for (int i = 0; i < 32; i++) out[i] = (unsigned char)(h->s[i / 4] >> (24 - 8 * (i & 3)));
}
static int sh2_can(void) {
#ifdef SHA_BY_HAND
    return 1;
#endif
    unsigned a, b, c, d; if (!__get_cpuid(1, &a, &b, &c, &d) || !(c & 1 << 19) || !(c & 1 << 9)) return 0; return __get_cpuid_count(7, 0, &a, &b, &c, &d) && (b >> 29 & 1); }
#ifndef SHA_CORE_ONLY
#include <bcrypt.h>
static LONG sh2_n; static LONG64 sh2_bytes;
static NTSTATUS (WINAPI *sh2_create)(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG), (WINAPI *sh2_data)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG),
    (WINAPI *sh2_finish)(BCRYPT_HASH_HANDLE, PUCHAR, ULONG, ULONG), (WINAPI *sh2_destroy)(BCRYPT_HASH_HANDLE), (WINAPI *sh2_prop)(BCRYPT_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG *, ULONG);
static int sh2_mine(BCRYPT_HASH_HANDLE h) { return h && ((struct sh2 *)h)->mark == SH2_MARK; }   /* Windows' own are addresses of its blocks too */
static NTSTATUS WINAPI sh2_my_create(BCRYPT_ALG_HANDLE a, BCRYPT_HASH_HANDLE *h, PUCHAR o, ULONG on, PUCHAR k, ULONG kn, ULONG f) {
    wchar_t name[16] = L""; ULONG got = 0; struct sh2 *m;
    if (h && !k && !kn && !f && !sh2_prop(a, BCRYPT_ALGORITHM_NAME, (PUCHAR)name, sizeof name - 2, &got, 0) && !wcscmp(name, L"SHA256") && (m = HeapAlloc(GetProcessHeap(), 0, sizeof *m))) { sh2_begin(m); *h = m; return 0; }
    return sh2_create(a, h, o, on, k, kn, f);
}
static NTSTATUS WINAPI sh2_my_data(BCRYPT_HASH_HANDLE h, PUCHAR p, ULONG n, ULONG f) { if (!sh2_mine(h)) return sh2_data(h, p, n, f); if (n && p) sh2_add(h, p, n); return 0; }
static NTSTATUS WINAPI sh2_my_finish(BCRYPT_HASH_HANDLE h, PUCHAR o, ULONG n, ULONG f) {
    if (!sh2_mine(h)) return sh2_finish(h, o, n, f);
    if (!o || n != 32) return (NTSTATUS)0xC000000D;
    InterlockedIncrement(&sh2_n); InterlockedAdd64(&sh2_bytes, (LONG64)((struct sh2 *)h)->n); sh2_end(h, o); sh2_begin(h); return 0;
}
static NTSTATUS WINAPI sh2_my_destroy(BCRYPT_HASH_HANDLE h) { if (!sh2_mine(h)) return sh2_destroy(h); ((struct sh2 *)h)->mark = 0; HeapFree(GetProcessHeap(), 0, h); return 0; }
/* 5,000 bytes in uneven pieces, by us and by Windows: different means ours is not used. */
static int sh2_agrees(HMODULE b) {
    NTSTATUS (WINAPI *open)(BCRYPT_ALG_HANDLE *, LPCWSTR, LPCWSTR, ULONG) = (void *)GetProcAddress(b, "BCryptOpenAlgorithmProvider"), (WINAPI *shut)(BCRYPT_ALG_HANDLE, ULONG) = (void *)GetProcAddress(b, "BCryptCloseAlgorithmProvider");
    static unsigned char d[5000]; unsigned char x[32] = {0}, y[32] = {1}; BCRYPT_ALG_HANDLE a = NULL; BCRYPT_HASH_HANDLE h = NULL; struct sh2 t; int ok = 0;
    for (unsigned i = 0; i < sizeof d; i++) d[i] = (unsigned char)(i * 2654435761u >> 13);
    sh2_begin(&t); for (unsigned at = 0, n = 1; at < sizeof d; at += n, n = n * 3 + 1) { if (n > sizeof d - at) n = sizeof d - at; sh2_add(&t, d + at, n); } sh2_end(&t, x);
    if (!open || !shut || open(&a, BCRYPT_SHA256_ALGORITHM, NULL, 0)) return 0;
    if (!sh2_create(a, &h, NULL, 0, NULL, 0, 0)) { ok = !sh2_data(h, d, sizeof d, 0) && !sh2_finish(h, y, 32, 0) && !memcmp(x, y, 32); sh2_destroy(h); }
    shut(a, 0); return ok;
}
static int sh2_start(HMODULE mod) {   /* 1 = on, 0 = this processor can't, -1 = not this ReSkate; then nothing is changed */
    unsigned char out[32]; struct sh2 t; HMODULE b = GetModuleHandleW(L"bcrypt.dll");
    static const unsigned char abc[32] = {0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    if (!sh2_can()) return 0;
    sh2_begin(&t); sh2_add(&t, (const unsigned char *)"abc", 3); sh2_end(&t, out); if (memcmp(out, abc, 32)) return 0;
    if (!b || !(sh2_create = (void *)GetProcAddress(b, "BCryptCreateHash")) || !(sh2_data = (void *)GetProcAddress(b, "BCryptHashData")) || !(sh2_finish = (void *)GetProcAddress(b, "BCryptFinishHash")) ||
        !(sh2_destroy = (void *)GetProcAddress(b, "BCryptDestroyHash")) || !(sh2_prop = (void *)GetProcAddress(b, "BCryptGetProperty"))) return -1;
    if (!sh2_agrees(b)) return 0;
    /* the three that take a handle first, so one of ours never reaches Windows */
    if (!replace_import(mod, "BCryptDestroyHash", sh2_my_destroy) || !replace_import(mod, "BCryptFinishHash", sh2_my_finish) || !replace_import(mod, "BCryptHashData", sh2_my_data)) return -1;
    return replace_import(mod, "BCryptCreateHash", sh2_my_create) ? 1 : -1;
}
#endif
