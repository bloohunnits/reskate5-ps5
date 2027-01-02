/* sha.h through real BCrypt calls in Wine: our sums, Wine's sums, and keyed ones that must still go to Wine. Built with SHA_BY_HAND (no such processor here). */
#include <windows.h>
#include <stdio.h>
static int replace_import(HMODULE mod, const char *name, void *with) {
    unsigned char *b = (unsigned char *)mod; int done = 0; IMAGE_NT_HEADERS64 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_DATA_DIRECTORY *d = &nt->OptionalHeader.DataDirectory[1];
    for (IMAGE_IMPORT_DESCRIPTOR *m = (void *)(b + d->VirtualAddress); m->Name; m++) { IMAGE_THUNK_DATA64 *n = (void *)(b + m->OriginalFirstThunk), *f = (void *)(b + m->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) { if (IMAGE_SNAP_BY_ORDINAL64(n->u1.Ordinal) || strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, name)) continue;
            DWORD o; VirtualProtect(&f->u1.Function, 8, PAGE_READWRITE, &o); f->u1.Function = (ULONGLONG)(ULONG_PTR)with; done++; } }
    return done; }
#include "../../sha.h"
static unsigned char d[300000];
static int sum(LPCWSTR alg, ULONG fl, PUCHAR key, ULONG kn, size_t n, unsigned char *o, ULONG on, int obj) { BCRYPT_ALG_HANDLE a; BCRYPT_HASH_HANDLE h; static UCHAR st[4096];
    if (BCryptOpenAlgorithmProvider(&a, alg, NULL, fl)) return 1; if (BCryptCreateHash(a, &h, obj ? st : NULL, obj ? sizeof st : 0, key, kn, 0)) return 2;
    for (size_t at = 0; at < n; at += 65536) if (BCryptHashData(h, d + at, (ULONG)(n - at < 65536 ? n - at : 65536), 0)) return 3;
    int r = BCryptFinishHash(h, o, on, 0) ? 4 : 0; BCryptDestroyHash(h); BCryptCloseAlgorithmProvider(a, 0); return r; }
int main(void) { static const size_t L[] = {0, 1, 55, 56, 63, 64, 65, 119, 120, 65535, 65536, 65537, 300000}; unsigned char w[13][4][64], o[64]; int bad = 0; UCHAR key[] = "password";
    for (size_t i = 0; i < sizeof d; i++) d[i] = (unsigned char)(i * 2654435761u >> 11); memset(w, 0, sizeof w);
#define ALL(out, i) { memset(out[0], 0, sizeof out); bad += !!sum(BCRYPT_SHA256_ALGORITHM, 0, NULL, 0, L[i], out[0], 32, 0) + !!sum(BCRYPT_SHA256_ALGORITHM, 0, NULL, 0, L[i], out[1], 32, 1) + !!sum(BCRYPT_SHA256_ALGORITHM, BCRYPT_ALG_HANDLE_HMAC_FLAG, key, 8, L[i], out[2], 32, 0) + !!sum(BCRYPT_SHA1_ALGORITHM, 0, NULL, 0, L[i], out[3], 20, 0); }
    for (int i = 0; i < 13; i++) ALL(w[i], i)
    int on = sh2_start(GetModuleHandleW(NULL)); (void)o; for (int i = 0; i < 13; i++) { unsigned char t[4][64]; ALL(t, i) bad += memcmp(t, w[i], sizeof t) != 0; }
    printf("on %d, ours made %ld sums (26 wanted), problems %d\n", on, sh2_n, bad); return !(on == 1 && sh2_n == 26 && !bad); }
