#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "SparkleFX.h"
typedef int16_t s16; typedef uint16_t u16; typedef int32_t s32; typedef uint32_t u32; typedef uint8_t u8;
#define EMU
#include "audiointrin.h"
#include "lfo.h"
static sparkle::Rng g_rng;
#define rand() ((int)g_rng.next())
static int reverbpos = 0;
static int k_reverb_fade = 240;
static int k_reverb_shim = 240;
static float k_reverb_wob = 0.5f;
static int k_reverbsend=0;
static int shimmerpos1 = 2000;
static int shimmerpos2 = 1000;
static int shimmerfade = 0;
static int dshimmerfade = 32768/4096;
static lfo aplfo = LFOINIT(1.f / 32777.f * 9.4f);
static lfo aplfo2= LFOINIT(1.3f / 32777.f * 3.15971f);
#include "reverb_orig.inc"
static s16 rvbuf[RVMASK+1];
int main(){
  static int16_t mybuf[16384];
  sparkle::ShimmerReverb rv; rv.begin(mybuf,16384,16000.f);
  rv.setSend(0.7f); rv.setTime(0.8f); rv.setShimmer(0.6f); rv.setWobble(0.4f);
  k_reverbsend=sparkle::paramToInt(0.7f,false);
  float f=1.f-0.8f; f*=f; f*=f; k_reverb_fade=(int)(250*(1.f-f));
  k_reverb_shim=sparkle::paramToInt(0.6f,false)>>9; k_reverb_wob=0.4f;
  sparkle::Rng src; int maxd=0; long n=0;
  for(int i=0;i<16000*8;++i){
    int16_t l = i<16000 ? (int16_t)((int)(src.next()&0xffff)-32768)/4 : 0;
    int16_t r = i<16000 ? (int16_t)((int)(src.next()&0xffff)-32768)/4 : 0;
    u32 o=Reverb2(STEREOPACK(l,r), rvbuf);
    int16_t ol,or_; rv.process(l,r,ol,or_);
    int d=abs((s16)o-ol); if(abs((s16)(o>>16)-or_)>d) d=abs((s16)(o>>16)-or_);
    if(d>maxd) maxd=d; if(d) n++;
  }
  printf("reverb: max diff %d, samples differing %ld of %d\n",maxd,n,16000*8);
}
