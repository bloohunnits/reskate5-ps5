#include <windows.h>
#include <stdio.h>
#include <string.h>
static void say(const char *f, ...) { (void)f; }
#include "../../runagain.h"
static LONG fire(void *at, DWORD code, ULONG_PTR kind, DWORD64 *rip) { EXCEPTION_RECORD r = {0}; CONTEXT c; memset(&c,0,sizeof c); EXCEPTION_POINTERS e = {&r,&c};
  r.ExceptionCode = code; r.NumberParameters = 2; r.ExceptionInformation[0] = kind; r.ExceptionInformation[1] = (ULONG_PTR)at; c.Rip = (ULONG_PTR)at; LONG v = run_again(&e); *rip = c.Rip; return v; }
int main(void) { DWORD o; DWORD64 ip; MEMORY_BASIC_INFORMATION m; int bad = 0;
#define T(x) do { int k = (x); bad += !k; printf("%s %s\n", k ? "ok  " : "FAIL", #x); } while (0)
  unsigned char *p = VirtualAlloc(0,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE); unsigned char code[] = {0xb8,42,0,0,0,0xc3}; memcpy(p+16,code,6);
  T(fire(p+16,EXCEPTION_ACCESS_VIOLATION,8,&ip) == EXCEPTION_CONTINUE_SEARCH);
  VirtualProtect(p,4096,PAGE_EXECUTE_READ,&o);
  T(fire(p+16,EXCEPTION_ACCESS_VIOLATION,0,&ip) == EXCEPTION_CONTINUE_SEARCH); T(fire(p+16,EXCEPTION_BREAKPOINT,8,&ip) == EXCEPTION_CONTINUE_SEARCH);
  T(fire(p+16,EXCEPTION_ACCESS_VIOLATION,8,&ip) == EXCEPTION_CONTINUE_EXECUTION && ip == (ULONG_PTR)(p+16)); VirtualQuery(p,&m,sizeof m); T(m.Protect == PAGE_EXECUTE_READ); T(((int(*)(void))(p+16))() == 42);
  T(fire(p+16,EXCEPTION_ACCESS_VIOLATION,8,&ip) == EXCEPTION_CONTINUE_EXECUTION && ip != (ULONG_PTR)(p+16)); T(((int(*)(void))(ULONG_PTR)ip)() == 42);
  T(fire(p+16,EXCEPTION_ACCESS_VIOLATION,8,&ip) == EXCEPTION_CONTINUE_SEARCH); T(fire(0,EXCEPTION_ACCESS_VIOLATION,8,&ip) == EXCEPTION_CONTINUE_SEARCH);
  puts(bad ? "FAILED" : "ALL PASSED"); return bad; }
