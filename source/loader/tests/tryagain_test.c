#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
static char said[2000]; static void say(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(said, sizeof said, f, a); va_end(a); puts(said); }
static int replace_import(HMODULE m, const char *n, void *w) { (void)m; (void)n; (void)w; return 1; }
#include "../../tryagain.h"
static WCHAR d[400], f[500]; static int bad;
#define T(x) do { int k_ = !!(x); bad += !k_; printf("%s %s\n", k_ ? "ok  " : "FAIL", #x); } while (0)
static DWORD WINAPI later(void *x) { Sleep(300); if (x) CloseHandle(x); else CreateDirectoryW(d, NULL); return 0; }
int main(void) {
    WCHAR b[300], m[350]; GetTempPathW(200, b); wcscat(b, L"tatest"); CreateDirectoryW(b, NULL); _snwprintf(m, 350, L"%ls\\Mods", b); CreateDirectoryW(m, NULL); wcscat(m, L"\\.reskate"); CreateDirectoryW(m, NULL);
    _snwprintf(d, 400, L"%ls\\late", m); _snwprintf(f, 500, L"%ls\\a.toc.tmp", d); DeleteFileW(f); RemoveDirectoryW(d); DWORD n;
    CreateThread(NULL, 0, later, NULL, 0, NULL); HANDLE h = ta_open(f, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    T(h != INVALID_HANDLE_VALUE && strstr(said, "done after")); T(ta_has(h) && ta_write(h, "abc", 3, &n, NULL) && n == 3); T(ta_close(h) && !ta_has(h));
    HANDLE x = CreateFileW(f, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CreateThread(NULL, 0, later, x, 0, NULL); said[0] = 0; h = ta_open(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); T(h != INVALID_HANDLE_VALUE && strstr(said, "error 32")); ta_close(h);
    ULONGLONG t = GetTickCount64(); WCHAR o[500]; _snwprintf(o, 500, L"%ls\\none\\x", b); T(ta_open(o, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == 3 && GetTickCount64() - t < 100);
    DeleteFileW(f); RemoveDirectoryW(d); puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
