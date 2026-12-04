#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include "SparkleFX.h"
typedef int16_t s16; typedef uint16_t u16; typedef int32_t s32; typedef uint32_t u32; typedef uint8_t u8;
#define EMU
#define BLOCK_SAMPLES 64
#include "audiointrin.h"
#include "lfo.h"
#ifdef USE_MY_SIGMOID
static inline s16 sig(int x){ return sparkle::saturate(x);} 
u32 STEREOSIGMOID(u32 in){ return STEREOPACK(sig((s16)in), sig((s16)(in>>16))); }
s16 MONOSIGMOID(int in){ return sig(in); }
#else
#include "sigmoid.h"
u32 STEREOSIGMOID(u32 in) { u16 l = sigmoid[(u16) in]; u16 r = sigmoid[in >> 16]; return STEREOPACK(l, r); }
s16 MONOSIGMOID(int in) { in=SATURATE16(in); return sigmoid[(u16) in]; }
#endif
static inline int clampi(int x,int a,int b){return x<a?a:x>b?b:x;}
static inline int maxi(int a,int b){return a>b?a:b;}
static inline float maxf(float a,float b){return a>b?a:b;}
static inline float clampf(float x,float a,float b){return x<a?a:x>b?b:x;}
static sparkle::Rng g_rng_rv, g_rng_dl;
#define rand() ((int)g_rng_rv.next())
static int reverbpos = 0;
static int k_reverb_fade = 240, k_reverb_shim = 240; static float k_reverb_wob = 0.5f; static int k_reverbsend=0;
static int shimmerpos1 = 2000, shimmerpos2 = 1000, shimmerfade = 0, dshimmerfade = 32768/4096;
static lfo aplfo = LFOINIT(1.f / 32777.f * 9.4f);
static lfo aplfo2= LFOINIT(1.3f / 32777.f * 3.15971f);
#include "reverb_orig.inc"
#undef rand
#define rand() ((int)g_rng_dl.next())
u16 const divisions[22] = { 1,2, 3,4,5, 6,8,10, 12,16,20, 24,32,40, 48,64,80, 96,128,160, 192, 256 };
enum { P_DLFB, P_DLTIME, P_DLSEND, P_DLWOB, P_MIXHPF, P_RVTIME, P_RVSHIM, P_RVWOB, P_RVSEND, P_MIXSYNTH, P_MIX_WIDTH, P_MIXINWETDRY, P_MIXWETDRY, P_DLRATIO, P_N };
static int params[P_N];
int param_eval_int(int p,int,int,int){return params[p];}
float param_eval_float(int p,int,int,int){return params[p]*(1.f/65536.f);}
static float m_compressor; static u32 scope[128]; static int any_rnd, env16, pressure16, bpm10x=1200, scopex=0, g_disable_fx=0;
static void putscopepixel(int,int){}
#define MONITORPEAK(a,b)
static s16 delaybuf[DLMASK+1], reverbbuf[RVMASK+1];
void fxblock(u32* dst, u32* audioin, int ainlvl) {
#include "fx_orig.inc"
}
int main(){
  struct { int id; float v; bool s; } set[] = {
    {P_DLFB,0.625f,0},{P_DLTIME,0.4375f,1},{P_DLSEND,0.5f,0},{P_DLWOB,0.25f,0},{P_MIXHPF,0.25f,0},
    {P_RVTIME,0.75f,0},{P_RVSHIM,0.375f,0},{P_RVWOB,0.25f,0},{P_RVSEND,0.5f,0},{P_MIXSYNTH,0.5f,0},
    {P_MIX_WIDTH,0.4375f,1},{P_MIXINWETDRY,0.f,1},{P_MIXWETDRY,0.f,1},{P_DLRATIO,0.75f,0}};
  for (auto& s: set) params[s.id]=sparkle::paramToInt(s.v,s.s);
  sparkle::FxChain fx; fx.begin(32000.f);
  fx.setDelayFeedback(0.625f); fx.setDelayTime(0.4375f); fx.setDelaySend(0.5f); fx.setDelayWobble(0.25f);
  fx.setHighPass(0.25f); fx.setReverbTime(0.75f); fx.setReverbShimmer(0.375f); fx.setReverbWobble(0.25f);
  fx.setReverbSend(0.5f); fx.setSynthLevel(0.5f); fx.setStereoWidth(0.4375f); fx.setDelayRatio(0.75f);
  fx.setInputLevel(0.5f);
  sparkle::Rng src; int maxd=0; long n=0, total=0; double err=0, sig=0;
  float ph=0;
  for (int b=0;b<500*8;++b){
    u32 a[64], ain[64]; int16_t m[128], mi[128];
    for(int i=0;i<64;++i){
      int t=b*64+i; ph+=0.01f; 
      int16_t l = t<32000*2 ? (int16_t)(sinf(ph)*3000*(1+(int)(src.next()&1))) : 0;
      int16_t r = t<32000*2 ? (int16_t)(sinf(ph*1.01f)*4000) : 0;
      int16_t il=(int16_t)((int)(src.next()&0x3fff)-8192), ir=(int16_t)((int)(src.next()&0x3fff)-8192);
      a[i]=STEREOPACK(l,r); m[2*i]=l; m[2*i+1]=r; ain[i]=STEREOPACK(il,ir); mi[2*i]=il; mi[2*i+1]=ir;
    }
    fxblock(a, ain, 32768);
    fx.process(m,64,mi);
    for(int i=0;i<64;++i){ int dl=abs((s16)a[i]-m[2*i]), dr=abs((s16)(a[i]>>16)-m[2*i+1]);
      int d=dl>dr?dl:dr;  if(d>maxd)maxd=d; if(d)n++; total++; err+=(double)dl*dl+(double)dr*dr; sig+=(double)(s16)a[i]*(s16)a[i]; }
  }
  printf("chain: max diff %d, samples differing %ld of %ld, error/signal %.2e\n",maxd,n,total, err/sig);
}
