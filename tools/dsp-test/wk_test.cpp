#include "WakeDsp.h"
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <assert.h>
#include <algorithm>
static float rnd(){ return rand()/(float)RAND_MAX; }
struct Seg { int type; float f1,f2,ms; }; // 0 vowel, 1 silence, 2 burst(noise), 3 voiced-low
struct Res { float y1=0,y2=0,a1=0,a2=0,b0=0; void set(float f,float bw,float fs=16000){ float r=expf(-M_PI*bw/fs); a1=2*r*cosf(2*M_PI*f/fs); a2=-r*r; b0=1-r; } float run(float x){ float y=b0*x+a1*y1+a2*y2; y2=y1; y1=y; return y; } };
static std::vector<int16_t> synth(const std::vector<Seg>& w, float speed, float f0, float fscale, float amp){
  std::vector<int16_t> out; float ph=0; Res r1,r2; 
  for(auto s:w){ int n=(int)(s.ms*16*speed); 
    if(s.type==0||s.type==3){ r1.set(s.f1*fscale,80); r2.set(s.f2*fscale,120); }
    for(int i=0;i<n;i++){ float env=std::min(1.0f, std::min(i,n-i)/120.0f); float x=0;
      if(s.type==0||s.type==3){ ph+=f0/16000; if(ph>=1){ph-=1; x=1;} x*=3; x=r1.run(x)*1.0f+r2.run(x)*0.7f; x*=env*(s.type==3?0.5f:1.0f)*8000*amp; }
      else if(s.type==2){ float nz=(rnd()-0.5f); static float hp=0; float y=nz-hp; hp=nz; x=y*6000*amp*env; }
      else x=0;
      x+= (rnd()-0.5f)*80; out.push_back((int16_t)std::max(-32000.f,std::min(32000.f,x))); } }
  return out; }
static std::vector<Seg> W(int id){
  switch(id){
   case 0: return {{0,530,1840,130},{1,0,0,40},{2,0,0,15},{0,300,2300,140},{1,0,0,50},{2,0,0,30}};     // «edit»
   case 1: return {{2,0,0,25},{0,300,2300,130},{1,0,0,50},{2,0,0,25}};                                    // «pip»
   case 2: return {{0,500,900,120},{2,0,0,20},{0,750,1200,150},{0,300,2300,120}};                         // «oka-i»
   case 3: return {{2,0,0,70},{0,530,1840,110},{3,350,1200,70},{0,500,900,160}};                          // «hello»
   case 4: return {{2,0,0,80},{1,0,0,30},{2,0,0,25},{0,750,1200,160},{1,0,0,40},{2,0,0,40}};             // «stat»
   default: return {{0,320,800,200},{3,300,1000,80},{0,500,1500,150}};                                    // «lumi»
  }}
static std::vector<int16_t> variant(int id,int spk){
  float speed=0.85f+rnd()*0.35f, f0=(spk?190:115)*(0.88f+rnd()*0.25f), fs=(spk?1.15f:1.0f)*(0.94f+rnd()*0.12f), amp=0.4f+rnd()*0.9f;
  auto p=synth(W(id),speed,f0,fs,amp);
  std::vector<int16_t> pad(3200,0); for(auto&v:pad) v=(rnd()-0.5f)*60; p.insert(p.begin(),pad.begin(),pad.end()); p.insert(p.end(),pad.begin(),pad.end()); return p; }
static int16_t T[WK_TPL][WK_MAXF*WK_NC]; static uint8_t L[WK_TPL];
int main(){
  srand(7);
  for(int spk=0;spk<2;spk++){
    int k=0; while(k<WK_TPL){ auto p=variant(0,spk); static int16_t f[WK_MAXF*WK_NC]; int n=wkFeatures(p.data(),p.size(),f); if(n>0){ memcpy(T[k],f,n*WK_NC*2); L[k]=n; k++; } else printf("rej %d\n",n);} 
    float thr=wkAutoThreshold(T,L,WK_TPL);
    auto score=[&](int id,int sp){ auto p=variant(id,sp); static int16_t f[WK_MAXF*WK_NC]; int n=wkFeatures(p.data(),p.size(),f); if(n<=0) return 1e9f; float m=1e9f; for(int t=0;t<WK_TPL;t++) m=std::min(m,wkDtw(f,n,T[t],L[t])); return m; };
    printf("speaker %d: frames=%d,%d,%d thr=%.2f\n",spk,L[0],L[1],L[2],thr);
    for(int id=0;id<6;id++){ std::vector<float> d; for(int i=0;i<40;i++) d.push_back(score(id,spk)); std::sort(d.begin(),d.end()); int acc=0; for(float v:d) if(v<thr) acc++; printf("  word %d same-speaker: min=%.2f med=%.2f max=%.2f accepted=%d/40\n",id,d[0],d[20],d[39],acc); }
    // басқа дауыс (шалғай): сол сөз, жаттықтырылмаған спикер
    std::vector<float> d; for(int i=0;i<40;i++) d.push_back(score(0,1-spk)); std::sort(d.begin(),d.end()); int acc=0; for(float v:d) if(v<thr) acc++; printf("  word 0 OTHER speaker: min=%.2f med=%.2f accepted=%d/40\n",d[0],d[20],acc);
  }
  // DTW өзімен = 0
  assert(wkDtw(T[0],L[0],T[0],L[0])<1e-3);
  puts("OK");
}
