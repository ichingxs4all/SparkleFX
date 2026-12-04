// SparkleFX - stereo tape-style delay.
// Port of the Plinky firmware delay (plinky.c). Original code (c) Alex Evans
// (mmalex), MIT License.
//
// Features of the original: free or tempo-synced time, a second tap for the
// right channel at a ratio of the first, feedback with a band-limiting filter
// and the soft saturator in the loop, and random "wobble" of the delay time
// with smooth glides between targets (tape flutter / wow).
//
// In the firmware this runs at half the synth rate (16 kHz). Call process()
// once per sample at whatever rate you run it at, and tell begin() that rate.
#pragma once

#include "Common.h"

namespace sparkle {

class TapeDelay {
 public:
  // buffer: lengthPow2 int16 samples, a power of two between 1024 and
  // 262144. The firmware uses 32768 samples at 16 kHz (about 2 s).
  // sampleRate: the rate process() is called at.
  bool begin(int16_t* buffer, size_t lengthPow2, float sampleRate);

  // Plinky "Time", -1..1. Positive: free time, rising on a curve up to the
  // whole buffer. Negative: synced to the tempo, 13 steps of 1..32 32nds.
  void setTime(float t) { time_ = paramToInt(t, true); }
  // Fixed time in seconds (overrides setTime). Pass a negative value to go
  // back to setTime().
  void setTimeSeconds(float s) { timeSeconds_ = s; }
  // Plinky "Feedback", 0..1.
  void setFeedback(float f) { targetFb_ = clampf(f, 0.f, 1.f) * 0.35f; }
  // Plinky "Wobble", 0..1: depth of the random time modulation.
  void setWobble(float w) { wobble_ = paramToInt(w, false); }
  // Plinky "2nd Tap", 0..1: right tap time as a fraction of the left tap.
  void setRatio(float r) { ratio_ = paramToInt(r, false) >> 8; }
  // Plinky delay "Send", 0..1: how much input goes into the delay.
  void setSend(float s) { send_ = paramToInt(s, false) >> 9; }
  // Tempo for synced times.
  void setTempo(float bpm) { bpm10x_ = (int)(bpm * 10.f); }

  void seed(uint32_t s) { rng_.seed(s); }
  void reset();

  // One sample in, one stereo pair of delay returns out (wet only).
  void process(int16_t inL, int16_t inR, int16_t& outL, int16_t& outR);

  // The sample count of the full buffer.
  size_t length() const { return mask_ + 1; }

 private:
  void updateBlock();

  int16_t* buf_ = nullptr;
  uint32_t mask_ = 0;
  float sr_ = kReferenceSampleRate / 2.f;
  float rateScale_ = 1.f;

  int time_ = paramToInt(0.4375f, true);
  float timeSeconds_ = -1.f;
  float targetFb_ = 0.5f * 0.35f;
  int wobble_ = paramToInt(0.25f, false);
  int ratio_ = 256;
  int send_ = 0;
  int bpm10x_ = 1200;

  // state
  Rng rng_;
  int blockCounter_ = 0;
  uint32_t pos_ = 0;
  int targetTime_ = 64 << 12;
  int delayTime_ = 64 << 12;
  int wobPos_ = 0, dWobPos_ = 0, wobCount_ = 0;
  float fb_ = 0.f;
  float lpf_ = 0.f, dc_ = 0.f;
};

}  // namespace sparkle
