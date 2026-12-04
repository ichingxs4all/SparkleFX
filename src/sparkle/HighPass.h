// SparkleFX - stereo high-pass filter.
// Port of the "High Pass" mix filter in the Plinky firmware (plinky.c).
// Original code (c) Alex Evans (mmalex), MIT License.
//
// A trapezoidal (zero-delay feedback) state variable filter with k = 2, so
// Q = 0.5: a smooth, non-resonant 12 dB/octave high-pass.
#pragma once

#include "Common.h"

namespace sparkle {

class HighPass {
 public:
  explicit HighPass(float sampleRate = kReferenceSampleRate)
      : sr_(sampleRate) {
    setAmount(0.f);
  }

  void setSampleRate(float sampleRate) {
    sr_ = sampleRate;
    setAmount(amount_);
  }

  // Plinky's "High Pass" knob, 0..1. 0 is about 3 Hz (DC blocking),
  // 0.5 is about 640 Hz, 1 is a very high cutoff.
  void setAmount(float amount) {
    amount_ = clampf(amount, 0.f, 1.f);
    float g = amount_ * amount_;
    g *= g;
    g += 10.f / kReferenceSampleRate;
    g *= kReferenceSampleRate / sr_;  // keep the cutoff the same at any rate
    setG(g);
  }

  // Direct cutoff in Hz.
  void setCutoffHz(float hz) {
    float w = clampf(hz / sr_, 0.f, 0.49f);
    setG(tanf(3.14159265f * w));
  }

  void reset() { ic1l_ = ic2l_ = ic1r_ = ic2r_ = 0.f; }

  inline float processL(float x) { return tick(x, ic1l_, ic2l_); }
  inline float processR(float x) { return tick(x, ic1r_, ic2r_); }

  inline void process(int16_t& l, int16_t& r) {
    l = sat16((int32_t)processL(l));
    r = sat16((int32_t)processR(r));
  }

 private:
  void setG(float g) {
    g_ = g;
    a1_ = 1.f / (1.f + g_ * (g_ + k_));
    a2_ = g_ * a1_;
  }

  inline float tick(float x, float& ic1, float& ic2) {
    float v1 = a1_ * ic1 + a2_ * (x - ic2);
    float v2 = ic2 + g_ * v1;
    ic1 = v1 + v1 - ic1;
    ic2 = v2 + v2 - ic2;
    return x - (k_ * v1 + v2);
  }

  float sr_;
  float amount_ = 0.f;
  float g_ = 0.f, a1_ = 1.f, a2_ = 0.f;
  const float k_ = 2.f;
  float ic1l_ = 0.f, ic2l_ = 0.f, ic1r_ = 0.f, ic2r_ = 0.f;
};

}  // namespace sparkle
