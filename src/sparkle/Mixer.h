// SparkleFX - output-stage helpers: peak-tracking auto level ("compressor")
// and mid/side stereo width.
// Port of the mix section of the Plinky firmware (plinky.c, audiointrin.h).
// Original code (c) Alex Evans (mmalex), MIT License.
#pragma once

#include "Common.h"

namespace sparkle {

// The firmware's synth-level compressor. It follows the peak level of the
// (already saturated) synth signal with a fast attack and slow release, and
// returns a gain multiplier that keeps loud passages from clipping while
// lifting quiet ones.
class AutoLevel {
 public:
  void reset() { peak_ = 1.f; }

  // peakAbs: absolute peak of the current sample (16 bit units).
  // level: the synth level, 0..65536.
  // Returns the gain to apply on top of level (2.5 when quiet).
  inline float process(int peakAbs, int level) {
    float peaky = (1.f / 4096.f / 65536.f) * (float)peakAbs * (float)level;
    if (peaky > peak_) {
      peak_ += (peaky - peak_) * 0.01f;
    } else {
      peak_ += (peaky - peak_) * 0.0002f;
      if (peak_ < 1.f) peak_ = 1.f;
    }
    return 2.5f / peak_;
  }

  float peak() const { return peak_; }

 private:
  float peak_ = 1.f;
};

// Splits a level and a width (-1..1 as Plinky's "Stereo Width", 65536 units)
// into mid and side gains, as the firmware does. Width 0 is mono, 0.5 leaves
// the stereo image as it is, 1 keeps only the side signal (very wide).
// Negative widths flip the sides.
static inline void widthToMidSide(int level, int width, int& mid, int& side) {
  int aw = width < 0 ? -width : width;
  if (aw <= 32768) {
    mid = level;
    side = (int)(((int64_t)width * level) >> 15);
  } else {
    side = (width < 0) ? -level : level;
    aw = 65536 - aw;
    mid = (int)(((int64_t)aw * level) >> 15);
  }
}

// Applies mid/side gains (65536 = unity on each of mid and side).
static inline void midSideScale(int16_t& l, int16_t& r, int midScale,
                                int sideScale) {
  int64_t mid = (int64_t)(l + r) * midScale >> 17;
  int64_t side = (int64_t)(l - r) * sideScale >> 17;
  l = sat16((int32_t)(mid + side));
  r = sat16((int32_t)(mid - side));
}

}  // namespace sparkle
