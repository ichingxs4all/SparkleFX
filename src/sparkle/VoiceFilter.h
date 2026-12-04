// SparkleFX - per-voice drive, noise and low-pass gate filters.
// Port of the voice output stage of the Plinky firmware (plinky.c).
// Original code (c) Alex Evans (mmalex), MIT License.
//
// In the firmware every voice goes through a 2-pole resonant low-pass whose
// cutoff and gain are both driven by the voice envelope: a "low-pass gate".
// Drive scales the oscillator into the filter and white noise can be mixed in
// before it. Sampler voices use a gentler 1-pole low-pass gate instead.
//
// Levels: input samples are in 16 bit units (+-32767 full scale). With drive
// at 0 a full-scale input leaves about 28 dB quieter, as in the firmware,
// which sums two oscillators per voice and up to eight voices before its
// saturator. Raise the drive or use setOutputGain() for a hotter single voice.
#pragma once

#include "Common.h"

namespace sparkle {

// Drive and noise amounts, shared by both filters. Call update() whenever a
// parameter changes, once per block is plenty.
struct VoiceDrive {
  float drive = 0.f;  // gain applied to the input
  float noise = 0.f;  // noise level (before the per-sample ramp)
  float fdrive = 1.f;

  // driveParam: Plinky "Distort", -1..1. noiseParam: Plinky "Noise", 0..1.
  // resonance: the filter's resonance coefficient (used to keep the level
  // steady as resonance rises; pass 0 for the low-pass gate).
  void update(float driveParam, float noiseParam, float resonance) {
    int d = paramToInt(driveParam, true);
    fdrive = pitchCurve((32768 - 2048) + d / 2);
    if (d < -65536 + 2048) fdrive *= (float)(d + 65536) * (1.f / 2048.f);
    drive = fdrive * (0.75f / 65536.f);
    float n = clampf(noiseParam, 0.f, 1.f);
    n *= n;
    if (d > 0) n *= fdrive;
    noise = n;
    drive *= 2.f / (resonance + 2.f);
  }
};

// 2-pole resonant low-pass gate used by the oscillator voices.
class ResonantLowPassGate {
 public:
  ResonantLowPassGate() { update(); }

  // Plinky "Distort", -1..1 (0 = clean, negative = quieter).
  void setDrive(float d) { driveParam_ = d; update(); }
  // Plinky "Noise", 0..1.
  void setNoise(float n) { noiseParam_ = n; update(); }
  // Plinky "Resonance", 0..1.
  void setResonance(float r) {
    int ri = 65536 - paramToInt(r, false);
    res_ = 2.1f - pitchCurve(ri) * (2.1f / pitchCurve(65535));
    update();
  }
  void setOutputGain(float g) { outGain_ = g; }
  void seed(uint32_t s) { rng_.seed(s); }
  void reset() { y1_ = y2_ = 0.f; noiseNow_ = drv_.noise; }

  // in: input sample (16 bit units). env: 0..1, the envelope, which sets
  // both the cutoff and the level, as on Plinky. Returns the output sample
  // (not clipped).
  inline float process(float in, float env) {
    // the firmware feeds the filter with oscillator samples scaled by 4096
    float n = (float)(int16_t)(rng_.next() >> 15);
    noiseNow_ += (drv_.noise - noiseNow_) * (1.f / 64.f);
    float x = in * 4096.f * drv_.drive + n * noiseNow_;
    y1_ += (x - (y2_ - y1_) * res_ - y1_) * env;
    y1_ *= 0.999f;
    y2_ += (y1_ - y2_) * env;
    y2_ *= 0.999f;
    return y2_ * outGain_;
  }

  inline int16_t process16(int16_t in, float env) {
    return sat16((int32_t)process((float)in, env));
  }

 private:
  void update() { drv_.update(driveParam_, noiseParam_, res_); }

  VoiceDrive drv_;
  Rng rng_;
  float driveParam_ = 0.f, noiseParam_ = 0.f;
  float res_ = 0.f;
  float y1_ = 0.f, y2_ = 0.f;
  float noiseNow_ = 0.f;
  float outGain_ = 1.f;
};

// 1-pole low-pass gate used by the sampler voices: the cutoff closes as the
// envelope falls, and the envelope also works as a VCA.
class LowPassGate {
 public:
  LowPassGate() { drv_.update(0.f, 0.f, 0.f); }

  void setDrive(float d) { driveParam_ = d; drv_.update(d, noiseParam_, 0.f); }
  void setNoise(float n) { noiseParam_ = n; drv_.update(driveParam_, n, 0.f); }
  void setOutputGain(float g) { outGain_ = g; }
  void seed(uint32_t s) { rng_.seed(s); }
  void reset() { y1_ = 0.f; noiseNow_ = drv_.noise; }

  inline float process(float in, float env) {
    float n = (float)(int16_t)(rng_.next() >> 15);
    noiseNow_ += (drv_.noise - noiseNow_) * (1.f / 64.f);
    // the firmware feeds the filter with sampler output scaled by 32767
    float x = in * 32767.f * drv_.drive + n * noiseNow_;
    float c = 1.f - env * 1.1f;
    if (c < 0.f) c = 0.f;
    float cutoff = 1.f - c * c;
    y1_ += (x - y1_) * cutoff;
    return y1_ * env * outGain_;
  }

  inline int16_t process16(int16_t in, float env) {
    return sat16((int32_t)process((float)in, env));
  }

 private:
  VoiceDrive drv_;
  Rng rng_;
  float driveParam_ = 0.f, noiseParam_ = 0.f;
  float y1_ = 0.f;
  float noiseNow_ = 0.f;
  float outGain_ = 1.f;
};

}  // namespace sparkle
