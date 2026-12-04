// SparkleFX - shared helpers.
// Ported from the Plinky synth firmware (sw/Core/Src/audiointrin.h, lfo.h,
// plinky.c). Original code (c) Alex Evans (mmalex), MIT License.
// See LICENSE in the library root.
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <math.h>

namespace sparkle {

// The original firmware runs its synth at 32 kHz and the delay/reverb bus at
// half that rate. All defaults in this library reproduce that tuning.
static const float kReferenceSampleRate = 32000.f;

// Plinky parameters are integers where 65536 means 100 %.
static inline int paramToInt(float v, bool isSigned) {
  if (v > 1.f) v = 1.f;
  if (v < (isSigned ? -1.f : 0.f)) v = isSigned ? -1.f : 0.f;
  return (int)lrintf(v * 65536.f);
}

static inline int16_t sat16(int32_t a) {
  if (a < -32768) return -32768;
  if (a > 32767) return 32767;
  return (int16_t)a;
}

static inline int clampi(int x, int lo, int hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}

static inline float clampf(float x, float lo, float hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}

static inline int maxi(int a, int b) { return a > b ? a : b; }

// Reads buf[base - pos/4096] with linear interpolation, where pos is a
// 20.12 fixed point delay. Port of LINEARINTERPDL / LINEARINTERPRV.
static inline int16_t readInterp(const int16_t* buf, uint32_t mask, int base,
                                 int pos) {
  base -= pos >> 12;
  pos &= 0xfff;
  int a0 = buf[base & mask];
  int a1 = buf[(base - 1) & mask];
  return (int16_t)((a0 * (0x1000 - pos) + a1 * pos) >> 12);
}

// 2^((x - 32768) / 6144): the firmware's "pitches" table, 10 octaves over a
// 16 bit input, centred on 1.0.
static inline float pitchCurve(int x) {
  if (x < 0) x = 0;
  if (x > 65535) x = 65535;
  return exp2f((float)(x - 32768) * (1.f / 6144.f));
}

// Small, fast random number generator. Replaces the C library rand() used
// by the firmware so results do not depend on the platform.
struct Rng {
  uint32_t s = 0x9E3779B9u;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() {  // xorshift32, returns 31 bits like rand()
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s & 0x7fffffffu;
  }
};

// Quadrature sine oscillator (port of lfo.h). freq is in cycles per sample
// times 2*pi/2 as in the firmware: use Lfo::forHz() for a frequency in Hz.
struct Lfo {
  float r = 1.f, i = 0.f, a = 0.f;
  void setRaw(float f) { a = f + f; }
  void setHz(float hz, float sampleRate) {
    a = 2.f * 3.14159265f * hz / sampleRate;
  }
  float next() {
    r -= a * i;
    i += a * r;
    return r;
  }
};

}  // namespace sparkle
