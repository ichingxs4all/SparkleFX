// SparkleFX - shimmer reverb.
// Port of Reverb2() from the Plinky firmware (plinky.c). Original code
// (c) Alex Evans (mmalex), MIT License.
//
// A Griesinger / Dattorro style plate: four input allpasses, then a figure-8
// loop of allpasses and delays with damping, two of the allpasses modulated by
// slow sine LFOs ("wobble"). The "shimmer" reads the loop memory with two
// moving taps that cross-fade, which pitches the tail up an octave.
//
// In the firmware this runs at half the synth rate (16 kHz) with a buffer of
// 16384 samples. At other rates the loop lengths are scaled so that it sounds
// the same; the buffer then needs to be at least 16384 * rate / 16000
// samples, rounded up to a power of two (32768 at 22.05 or 24 kHz).
#pragma once

#include "Common.h"

namespace sparkle {

class ShimmerReverb {
 public:
  // Smallest buffer (in samples) for a given processing rate.
  static size_t bufferSizeFor(float sampleRate);

  // buffer: lengthPow2 int16 samples. sampleRate: the rate process() is
  // called at. Returns false if the buffer is too small.
  bool begin(int16_t* buffer, size_t lengthPow2, float sampleRate);

  // Plinky reverb "Send", 0..1: input gain into the reverb.
  void setSend(float s) { send_ = paramToInt(s, false); }
  // Plinky reverb "Time", 0..1: decay time.
  void setTime(float t) {
    float f = 1.f - clampf(t, 0.f, 1.f);
    f *= f;
    f *= f;
    fade_ = (int)(250.f * (1.f - f));
  }
  // Plinky "Shimmer", 0..1.
  void setShimmer(float s) { shim_ = paramToInt(s, false) >> 9; }
  // Plinky reverb "Wobble", 0..1: depth of the allpass modulation.
  void setWobble(float w) { wob_ = clampf(w, 0.f, 1.f); }

  void seed(uint32_t s) { rng_.seed(s); }
  void reset();

  // One stereo sample in, one stereo sample out (wet only).
  void process(int16_t inL, int16_t inR, int16_t& outL, int16_t& outR);

 private:
  enum {
    kAp142, kAp379, kAp107, kAp277, kAp672, kAp1800, kDl4453,
    kAp908, kAp2656, kDl3163, kNumLens
  };

  int16_t* buf_ = nullptr;
  uint32_t mask_ = 0;
  float scale_ = 1.f;
  int len_[kNumLens] = {};

  int send_ = paramToInt(0.25f, false);
  int fade_ = 234;  // setTime(0.5)
  int shim_ = paramToInt(0.25f, false) >> 9;
  float wob_ = 0.25f;

  Rng rng_;
  Lfo lfo1_, lfo2_;
  int pos_ = 0;
  int fb1_ = 0;
  int shimPos1_, shimPos2_, shimFade_, dShimFade_;
  float lpf_ = 0.f, dc_ = 0.f, lpf2_ = 0.f;
};

}  // namespace sparkle
