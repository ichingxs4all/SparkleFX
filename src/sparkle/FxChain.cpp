// SparkleFX - the complete Plinky effects bus. See FxChain.h.
// Port of the "half rate fx" section of the Plinky firmware (plinky.c).
// Original code (c) Alex Evans (mmalex), MIT License.
#include "FxChain.h"

#include <stdlib.h>
#include <string.h>

namespace sparkle {

namespace {
const int kBlockFrames = 64;  // the firmware's BLOCK_SAMPLES

inline int16_t scale16(int x, int s) { return sat16((x * s) >> 16); }
inline int16_t avg16(int a, int b) { return (int16_t)((a + b) >> 1); }
inline int16_t addSat(int a, int b) { return sat16(a + b); }
}  // namespace

FxChain::~FxChain() {
  free(ownDelay_);
  free(ownReverb_);
}

size_t FxChain::recommendedDelayLength(float) { return 32768; }

size_t FxChain::recommendedReverbLength(float sampleRate) {
  return ShimmerReverb::bufferSizeFor(sampleRate / 2.f);
}

bool FxChain::begin(float sampleRate, int16_t* delayBuf, size_t delayLen,
                    int16_t* reverbBuf, size_t reverbLen) {
  ready_ = false;
  sr_ = sampleRate;
  const float half = sampleRate / 2.f;

  if (!delayLen) delayLen = recommendedDelayLength(sampleRate);
  if (!reverbLen) reverbLen = recommendedReverbLength(sampleRate);

  if (!delayBuf) {
    free(ownDelay_);
    ownDelay_ = (int16_t*)malloc(delayLen * sizeof(int16_t));
    delayBuf = ownDelay_;
  }
  if (!reverbBuf) {
    free(ownReverb_);
    ownReverb_ = (int16_t*)malloc(reverbLen * sizeof(int16_t));
    reverbBuf = ownReverb_;
  }
  if (!delayBuf || !reverbBuf) return false;
  if (!delay_.begin(delayBuf, delayLen, half)) return false;
  if (!reverb_.begin(reverbBuf, reverbLen, half)) return false;
  hpf_.setSampleRate(sampleRate);
  reset();
  ready_ = true;
  return true;
}

void FxChain::reset() {
  delay_.reset();
  reverb_.reset();
  hpf_.reset();
  autoLevel_.reset();
  prevWetL_ = prevWetR_ = 0;
}

void FxChain::process(int16_t* io, size_t frames, const int16_t* audioIn) {
  if (!ready_) return;
  frames &= ~(size_t)1;
  while (frames > 0) {
    int n = frames > (size_t)kBlockFrames ? kBlockFrames : (int)frames;
    processBlock(io, n, audioIn);
    io += 2 * n;
    if (audioIn) audioIn += 2 * n;
    frames -= n;
  }
}

void FxChain::processFloat(const float* inL, const float* inR, float* outL,
                           float* outR, size_t frames) {
  int16_t tmp[2 * kBlockFrames];
  frames &= ~(size_t)1;
  while (frames > 0) {
    int n = frames > (size_t)kBlockFrames ? kBlockFrames : (int)frames;
    for (int i = 0; i < n; ++i) {
      tmp[2 * i] = sat16((int32_t)lrintf(clampf(inL[i], -1.f, 1.f) * 32767.f));
      tmp[2 * i + 1] =
          sat16((int32_t)lrintf(clampf(inR[i], -1.f, 1.f) * 32767.f));
    }
    if (ready_) processBlock(tmp, n, nullptr);
    for (int i = 0; i < n; ++i) {
      outL[i] = tmp[2 * i] * (1.f / 32768.f);
      outR[i] = tmp[2 * i + 1] * (1.f / 32768.f);
    }
    inL += n; inR += n; outL += n; outR += n;
    frames -= n;
  }
}

void FxChain::processBlock(int16_t* io, int frames, const int16_t* ain) {
  // --- per-block mix levels, as in the firmware ---
  int lvlMid, lvlSide;
  widthToMidSide(synthLevel_, width_, lvlMid, lvlSide);
  const int wetLvl = 65536 - maxi(-wetDry_, 0);
  const int dryLvl = 65536 - maxi(wetDry_, 0);
  int ainWetLvl = 65536 - maxi(-inWetDry_, 0);
  const int ainDryLvl = 65536 - maxi(inWetDry_, 0);
  ainWetLvl = ((ainWetLvl >> 4) * (inLevel_ >> 4)) >> 8;
  int ainLvl = ((inLevel_ >> 4) * (dryLvl >> 4)) >> 8;  // prescale by dry
  ainLvl = ((ainLvl >> 4) * (ainDryLvl >> 4)) >> 8;    // and by fx dry

  // --- full rate: saturate, then high-pass ---
  for (int i = 0; i < frames; ++i) {
    int16_t l = saturate(io[2 * i]);
    int16_t r = saturate(io[2 * i + 1]);
    hpf_.process(l, r);
    io[2 * i] = l;
    io[2 * i + 1] = r;
  }

  if (!fxOn_) return;

  // --- half rate bus ---
  for (int i = 0; i < frames; i += 2) {
    int16_t* s0 = io + 2 * i;
    int16_t* s1 = s0 + 2;

    // soft clipper due to drive; halves the range, leaving headroom
    int16_t d0l = saturate(s0[0]), d0r = saturate(s0[1]);
    int16_t d1l = saturate(s1[0]), d1r = saturate(s1[1]);

    // compressor
    int al = avg16(d0l, d1l), ar = avg16(d0r, d1r);
    int pk = maxi(al < 0 ? -al : al, ar < 0 ? -ar : ar);
    float recip = autoLevel_.process(pk, synthLevel_);
    int mid = (int)(lvlMid * recip);
    int side = (int)(lvlSide * recip);
    midSideScale(d0l, d0r, mid, side);
    midSideScale(d1l, d1r, mid, side);

    // audio input
    int a0l = 0, a0r = 0, a1l = 0, a1r = 0;
    if (ain) {
      a0l = ain[2 * i]; a0r = ain[2 * i + 1];
      a1l = ain[2 * i + 2]; a1r = ain[2 * i + 3];
    }
    int16_t inWetL = scale16(avg16(a0l, a1l), ainWetLvl);
    int16_t inWetR = scale16(avg16(a0r, a1r), ainWetLvl);
    int16_t dwL = addSat(avg16(d0l, d1l), inWetL);
    int16_t dwR = addSat(avg16(d0r, d1r), inWetR);

    // delay
    int16_t wetL, wetR;
    delay_.process(dwL, dwR, wetL, wetR);

    // reverb, fed with the delay return and the dry send
    int16_t rvL, rvR;
    reverb_.process(avg16(wetL, dwL), avg16(wetR, dwR), rvL, rvR);
    wetL = addSat(wetL, rvL);
    wetR = addSat(wetR, rvR);

    // output, with a simple 2x upsample of the wet signal
    wetL = scale16(wetL, wetLvl);
    wetR = scale16(wetR, wetLvl);
    int16_t midL = avg16(wetL, prevWetL_), midR = avg16(wetR, prevWetR_);
    prevWetL_ = wetL;
    prevWetR_ = wetR;

    int16_t in0l = 0, in0r = 0, in1l = 0, in1r = 0;
    if (ain) {
      in0l = saturate(scale16(a0l, ainLvl)); in0r = saturate(scale16(a0r, ainLvl));
      in1l = saturate(scale16(a1l, ainLvl)); in1r = saturate(scale16(a1r, ainLvl));
    }
    s0[0] = addSat(addSat(scale16(d0l, dryLvl), in0l), midL);
    s0[1] = addSat(addSat(scale16(d0r, dryLvl), in0r), midR);
    s1[0] = addSat(addSat(scale16(d1l, dryLvl), in1l), wetL);
    s1[1] = addSat(addSat(scale16(d1r, dryLvl), in1r), wetR);
  }
}

}  // namespace sparkle
