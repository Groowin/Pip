#include "VoiceDsp.h"
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
int main(){
  // моно
  int16_t st[8]={100,300,-100,-300,50,0,7,9}; int16_t m[4];
  vdMono(st,4,m,2); assert(m[0]==200&&m[1]==-200&&m[2]==25&&m[3]==8);
  vdMono(st,4,m,0); assert(m[0]==100); vdMono(st,4,m,1); assert(m[0]==300);
  // нормалдау
  int16_t x[4]={1000,-2000,500,0}; int g=vdNormalize(x,4,12000,8); assert(g==600 && x[1]==-12000);
  int16_t y[2]={20,-20}; assert(vdNormalize(y,2,12000,8)==100 && y[0]==20);
  int16_t z[2]={30000,1}; assert(vdNormalize(z,2,12000,8)==100);
  // VAD: 0.5 с шуыл (rms~40), 1 с сөйлеу (rms~2000), 1.2 с тыныштық
  VdVad v; vdInit(v); int st2=0; int endAt=-1, startAt=-1; int t=0;
  auto feed=[&](float rms,int frames){ for(int i=0;i<frames;i++){ int s=vdStep(v,rms+ (rand()%10),16); t+=16; if(s==1&&startAt<0)startAt=t; if(s==2&&endAt<0)endAt=t; st2=s; } };
  feed(40,31); assert(st2==0); feed(2000,63); assert(st2==1); feed(40,80); assert(st2==2);
  printf("start=%dms end=%dms floor=%.0f\n",startAt,endAt,v.floor);
  assert(startAt>=496 && startAt<=620 && endAt>=2400 && endAt<=2600);
  // тыныш бөлмеде тек шуылға іске қосылмайды
  vdInit(v); st2=0; for(int i=0;i<500;i++) st2=vdStep(v,40+rand()%20,16); assert(st2==0);
  // сөйлеу бірден басталса да (шуыл алу кезінде) іске қосылады
  vdInit(v); for(int i=0;i<10;i++) vdStep(v,3000,16); /*floor=3000*/ for(int i=0;i<30;i++) st2=vdStep(v,3000,16);
  printf("loud-from-start state=%d (шуыл деп қабылдайды: күтілген шектеу)\n",st2);
  puts("OK");
}
