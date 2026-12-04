// SparkleFX - soft saturator ("sigmoid").
// Port of STEREOSIGMOID / MONOSIGMOID and sigmoid.h from the Plinky firmware.
// Original code (c) Alex Evans (mmalex), MIT License.
//
// The curve is tanh with a touch of even-order distortion. It has a gain of
// about 2 near zero and limits to about +-16400, so it both drives and leaves
// headroom. The firmware used a 128 KB table; this port uses a 2 KB table with
// linear interpolation that stays within 1 LSB of the original.
#pragma once

#include "Common.h"
#include "SigmoidTable.h"

namespace sparkle {

// Saturates a 16 bit sample (the input is clamped to 16 bits first).
static inline int16_t saturate(int32_t x) {
  int u = (int)sat16(x) + 32768;  // 0..65535
  int idx = u >> 6;
  int frac = u & 63;
  int a = kSigmoidTable[idx];
  int b = kSigmoidTable[idx + 1];
  return (int16_t)(a + (((b - a) * frac) >> 6));
}

// Float version: x in -1..1, result in about -0.5..0.5 (the same curve).
static inline float saturateFloat(float x) {
  float fx = clampf(x, -1.f, 1.f) * 4.f;
  return (32500.f / 65536.f) * (tanhf(fx) + tanhf(fx * fx * 0.0006f));
}

}  // namespace sparkle
