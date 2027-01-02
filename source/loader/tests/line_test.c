/* Runs pace v1, no pace and v2 (line.h itself) against a model of the PS5's queue: 3 pictures, 59.94 Hz, game 60.00 with one late frame every 61, plus hitches. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../../line.h"
static double rnd(void){return rand()/(double)RAND_MAX;}
typedef struct {double rep,delay,wmin,fps,est;} R;
static R run(int mode,double spare,double gpu,double hitch_every,double phase,unsigned seed,int secs){
  srand(seed); LINE l={0}; l.spare=spare; l.gap=16.7; double T=LN_TV,F[4]={0},lag=10; int piled=0; double nx=0;
  double end=0,Dp=0,Fp=0,sum=0,wmin=99; long rep=0,cnt=0; double hitch=1000+hitch_every*1000*rnd(); int slip=(int)(rnd()*61); double *P=calloc(secs*70+10,8),*Dn=calloc(secs*70+10,8); long done=0,rep0=0;
  double pp=1000; for(long i=0;;i++){ /* measured: frames 16.44 ms apart, every 61st 30 ms, so 60.00 on average */
    double p=pp+16.44+(rnd()-.5)*.6; if((i+slip)%61==0)p+=13.83; if(p<end+7)p=end+7;
    if(hitch_every&&p>hitch){p+=20+25*rnd();hitch=p+hitch_every*2000*rnd();}
    if(i>=3&&p<Dn[i-3])p=Dn[i-3]; /* no more than 3 frames in line */
    pp=p;
    if(p>1000+secs*1000.)break; 
    /* picture free: the one shown before the previous flip */
    double freeat=i>=2?F[(i-2)&3]:0; double d=p+gpu+(rnd()-.5)*2; if(d<Dp+gpu*.7)d=Dp+gpu*.7; if(d<freeat+1.5)d=freeat+1.5; Dp=d;
    double f=ceil((d-phase)/T)*T+phase; if(Fp&&f<Fp+T-.001)f=Fp+T; if(Fp&&p>61000){rep+=lround((f-Fp)/T)-1;} Fp=f;F[i&3]=f; F[(i+1)&3]=F[(i+1)&3];
    P[i]=p;Dn[i]=d; if(p>61000){sum+=f-p;cnt++;if(f-d<wmin)wmin=f-d;}
    double t=p+.02;
    while(done<=i&&Dn[done]<=t){lag+=(Dn[done]-P[done]-lag)*.1;ln_done(&l,P[done],Dn[done]);done++;}
    if(p<61000)rep0=l.repeats;
    double left=0;
    if(mode==1){piled=lag>15?1:lag<12?0:piled;double s=piled?16.85:16.697;if(!nx||t>nx+s){nx=t+s;}else{left=nx-t;nx+=s;if(left<0)left=0;}}
    if(mode==2)left=ln_next(&l,t);
    end=t+left; }
  free(P);free(Dn); double S=secs-60; return (R){rep/S*60,sum/cnt,wmin,cnt/S,(l.repeats-rep0)/S*60};
}
int main(void){ const char*nm[]={"off (PC5)","v1 (now)","v2 24","v2 30","v2 36"}; int md[]={0,1,2,2,2}; double sp[]={0,0,24,30,36}; int bad=0;
  double G[]={8,11,14}, H[]={0,20}; double keep[5][6];
  for(int h=0;h<2;h++)for(int g=0;g<3;g++){printf("graphics %.0f ms, %s\n",G[g],H[h]?"hitches of 20 to 45 ms about every 20 s":"smooth skating");
    for(int m=0;m<5;m++){double r=0,rx=0,d=0,f=0,e=0;for(int k=0;k<16;k++){R q=run(md[m],sp[m],G[g],H[h],k*LN_TV/16,k+1,360);r+=q.rep/16;d+=q.delay/16;f+=q.fps/16;e+=q.est/16;if(q.rep>rx)rx=q.rep;}
      keep[m][h*3+g]=r; printf("  %-10s repeats a minute %5.2f (worst %5.2f)  Present to TV %5.1f ms  frames %.2f/s%s",nm[m],r,rx,d,f,m>1?"":"\n"); if(m>1)printf("  own count %.2f\n",e);}}
  for(int c=0;c<6;c++)if(keep[3][c]>keep[1][c]*.7)bad++; printf("%s\n",bad?"FAIL":"PASS: v2 repeats less than v1 everywhere"); return bad; }
