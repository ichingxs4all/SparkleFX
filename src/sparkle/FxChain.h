// SparkleFX - the complete Plinky effects bus in one object.
// Port of the "half rate fx" section of the Plinky firmware (plinky.c).
// Original code (c) Alex Evans (mmalex), MIT License.
//
// Signal flow, as in the firmware:
//
//   synth in -> saturator -> high-pass -+-> saturator -> auto level
//                                       |      -> stereo width -> dry ---+
//   audio in (optional) ----------------+-> input level ----------------+
//                                       v                               |
//                           2:1 downsample (half rate)                  |
//                              -> tape delay -> + -> wet level           |
//                              -> shimmer reverb ^      -> 1:2 upsample -+-> out
//
// The delay and reverb run at half the sample rate, which saves CPU and
// memory and is part of the sound. Parameters use the same ranges as the
// Plinky UI, divided by 100: 0..1, or -1..1 for the signed ones.
#pragma once

#include "Common.h"
#include "HighPass.h"
#include "Mixer.h"
#include "Saturator.h"
#include "ShimmerReverb.h"
#include "TapeDelay.h"

namespace sparkle {

class FxChain {
 public:
  FxChain() = default;
  ~FxChain();
  FxChain(const FxChain&) = delete;
  FxChain& operator=(const FxChain&) = delete;

  // sampleRate: the full audio rate (32000 is what Plinky uses).
  // Buffers are optional. Pass nullptr to have the library allocate them
  // with malloc. delayLen and reverbLen are sample counts (powers of two).
  // Defaults: a 32768 sample delay (about 2 s at 32 kHz, 1.5 s at 44.1 kHz),
  // and the reverb size from recommendedReverbLength().
  // Returns false if a buffer could not be allocated or is unusable.
  bool begin(float sampleRate = kReferenceSampleRate,
             int16_t* delayBuf = nullptr, size_t delayLen = 0,
             int16_t* reverbBuf = nullptr, size_t reverbLen = 0);

  static size_t recommendedDelayLength(float sampleRate);
  static size_t recommendedReverbLength(float sampleRate);

  // Processes interleaved stereo int16 audio in place. frames should be
  // even (the bus works on pairs of frames); a trailing odd frame is left
  // untouched. audioIn, if given, is an interleaved stereo input mixed in
  // like Plinky's audio input jack.
  void process(int16_t* interleaved, size_t frames,
               const int16_t* audioIn = nullptr);

  // Float convenience version, samples in -1..1. In and out may alias.
  void processFloat(const float* inL, const float* inR, float* outL,
                    float* outR, size_t frames);

  // --- Mix ---
  void setSynthLevel(float v) { synthLevel_ = paramToInt(v, false); }  // 0.5
  void setStereoWidth(float v) { width_ = paramToInt(v, true); }  // 0.4375
  // -1 = dry only, 0 = both full, 1 = wet only.
  void setWetDry(float v) { wetDry_ = paramToInt(v, true); }  // 0
  void setHighPass(float v) { hpf_.setAmount(v); }  // 0
  void setInputLevel(float v) { inLevel_ = paramToInt(v, false); }  // 0.5
  void setInputWetDry(float v) { inWetDry_ = paramToInt(v, true); }  // 0

  // --- Delay ---
  void setDelaySend(float v) { delay_.setSend(v); }  // 0
  void setDelayTime(float v) { delay_.setTime(v); }  // 0.4375
  void setDelayFeedback(float v) { delay_.setFeedback(v); }  // 0.5
  void setDelayWobble(float v) { delay_.setWobble(v); }  // 0.25
  void setDelayRatio(float v) { delay_.setRatio(v); }  // 1
  void setTempo(float bpm) { delay_.setTempo(bpm); }  // 120

  // --- Reverb ---
  void setReverbSend(float v) { reverb_.setSend(v); }  // 0.25
  void setReverbTime(float v) { reverb_.setTime(v); }  // 0.5
  void setReverbShimmer(float v) { reverb_.setShimmer(v); }  // 0.25
  void setReverbWobble(float v) { reverb_.setWobble(v); }  // 0.25

  // Turn the delay+reverb bus off (dry path only), like the firmware does
  // while it is busy with USB.
  void setFxEnabled(bool on) { fxOn_ = on; }

  void reset();

  TapeDelay& delay() { return delay_; }
  ShimmerReverb& reverb() { return reverb_; }
  HighPass& highPass() { return hpf_; }
  // Current gain of the auto level stage (for meters).
  float autoLevelGain() const { return 2.5f / autoLevel_.peak(); }

 private:
  void processBlock(int16_t* io, int frames, const int16_t* ain);

  float sr_ = kReferenceSampleRate;
  TapeDelay delay_;
  ShimmerReverb reverb_;
  HighPass hpf_;
  AutoLevel autoLevel_;
  int16_t* ownDelay_ = nullptr;
  int16_t* ownReverb_ = nullptr;

  int synthLevel_ = paramToInt(0.5f, false);
  int width_ = paramToInt(0.4375f, true);
  int wetDry_ = 0;
  int inLevel_ = paramToInt(0.5f, false);
  int inWetDry_ = 0;
  bool fxOn_ = true;
  bool ready_ = false;

  int16_t prevWetL_ = 0, prevWetR_ = 0;
};

}  // namespace sparkle
