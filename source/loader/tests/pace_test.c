/* pace.h itself around a made-up swapchain and TV (3 pictures, 59.94 Hz), in real time. usage: pace_test <way> <seconds> <stats file> */
#define P_EVERY 13000
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "../../pace.h"
static HANDLE ev, work; static double vb0, F[256], Pt[256]; static volatile LONG fed, eaten; static long rep; static double sum; static long cnt; static volatile int counting;
static void until(double t){ static __thread HANDLE h; if(!h)h=CreateWaitableTimerExW(0,0,2,TIMER_ALL_ACCESS); double l=t-p_now(); if(l>3){LARGE_INTEGER d; d.QuadPart=-(LONGLONG)((l-2.5)*1e4); SetWaitableTimer(h,&d,0,0,0,0); WaitForSingleObject(h,60);} while(p_now()<t)YieldProcessor(); }
static DWORD WINAPI gpu(void*x){ (void)x; double last=0; for(;;){ WaitForSingleObject(work,INFINITE); LONG i=eaten; double d=Pt[i&255]+8; if(i>=2&&F[(i-2)&255]+1.5>d)d=F[(i-2)&255]+1.5; until(d); d=p_now();
  double f=vb0+ceil((d-vb0)/LN_TV)*LN_TV; if(last&&f<last+LN_TV-.01)f=last+LN_TV; if(last&&counting){rep+=(long)((f-last)/LN_TV+.5)-1; sum+=f-Pt[i&255]; cnt++;} last=f; F[i&255]=f; eaten=i+1; ReleaseSemaphore(ev,1,0);} }
static HRESULT STDMETHODCALLTYPE f_present(IDXGISwapChain3*s,UINT a,UINT f){ (void)s;(void)a;(void)f; while(fed-eaten>=3)Sleep(1); Pt[fed&255]=p_now(); fed++; ReleaseSemaphore(work,1,0); return S_OK; }
static HANDLE STDMETHODCALLTYPE f_wait(IDXGISwapChain3*s){ (void)s; return ev; }
int main(int c,char**v){ (void)c; int way=atoi(v[1]); double secs=atof(v[2]); wchar_t file[300]; MultiByteToWideChar(0,0,v[3],-1,file,300); QueryPerformanceFrequency(&p_f); timeBeginPeriod(1);
  p_mode=way; p_line.spare=27; p_file=CreateFileW(file,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,0,0);
  ev=CreateSemaphoreW(0,0,99,0); work=CreateSemaphoreW(0,0,99,0); vb0=p_now(); CloseHandle(CreateThread(0,0,gpu,0,0,0));
  static void *vt[40]; vt[8]=f_present; vt[22]=f_present; vt[33]=f_wait; void **obj=vt; IDXGISwapChain3 *s=(void*)&obj; static IDXGISwapChain1 *one; one=(void*)s; void **t=vt;
  p_slot(t,8,p_my_present,(void**)&p_present); p_slot(t,33,p_my_waitable,(void**)&p_waitable);
  s->lpVtbl->GetFrameLatencyWaitableObject(s); double t0=p_now(), p=t0; for(int i=1;p_now()-t0<secs*1000;i++){ p+=16.44; if(i%61==0)p+=13.83; double n=p_now(); if(p<n)p=n; else until(p); s->lpVtbl->Present(s,1,0); if(p-t0>15000)counting=1; }
  printf("way %d: repeats %ld in %.0f s, Present to TV %.1f ms, %.2f frames/s, own count %ld\n",way,rep,secs-15,sum/cnt,cnt/(secs-15),p_line.repeats); fflush(stdout); ExitProcess(0); }
