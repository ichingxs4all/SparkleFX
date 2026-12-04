// SparkleFX - shimmer reverb. See ShimmerReverb.h.
// Port of Reverb2() from the Plinky firmware (plinky.c). Original code
// (c) Alex Evans (mmalex), MIT License.
#include "ShimmerReverb.h"

#include <string.h>

namespace sparkle {

namespace {
const float kRefRate = kReferenceSampleRate / 2.f;  // 16 kHz
const int kRefLen = 16384;
// Loop lengths at 32 kHz; the firmware halves them for its 16 kHz bus.
const int kLens[] = {142, 379, 107, 277, 672, 1800, 4453, 908, 2656, 3163};
const int kShimmerFadeLen = 32768;
}  // namespace

size_t ShimmerReverb::bufferSizeFor(float sampleRate) {
  float need = kRefLen * sampleRate / kRefRate;
  size_t n = 1024;
  while ((float)n < need - 0.5f) n <<= 1;
  return n;
}

bool ShimmerReverb::begin(int16_t* buffer, size_t lengthPow2,
                          float sampleRate) {
  if (!buffer || (lengthPow2 & (lengthPow2 - 1)) != 0 ||
      lengthPow2 < bufferSizeFor(sampleRate))
    return false;
  buf_ = buffer;
  mask_ = (uint32_t)lengthPow2 - 1;
  scale_ = sampleRate / kRefRate;
  for (int k = 0; k < kNumLens; ++k) {
    // exactly the firmware's integer halving at the reference rate
    len_[k] = (scale_ == 1.f) ? kLens[k] / 2
                              : (int)((float)kLens[k] * 0.5f * scale_ + 0.5f);
  }
  // LFO rates from the firmware, per sample at 16 kHz
  lfo1_.setRaw(1.f / 32777.f * 9.4f / scale_);
  lfo2_.setRaw(1.3f / 32777.f * 3.15971f / scale_);
  reset();
  return true;
}

void ShimmerReverb::reset() {
  if (buf_) memset(buf_, 0, (mask_ + 1) * sizeof(int16_t));
  lfo1_.r = lfo2_.r = 1.f;
  lfo1_.i = lfo2_.i = 0.f;
  pos_ = 0;
  fb1_ = 0;
  int n = (int)(mask_ + 1);
  shimPos1_ = 2000 * n / kRefLen;
  shimPos2_ = 1000 * n / kRefLen;
  shimFade_ = 0;
  dShimFade_ = kShimmerFadeLen / 4096;
  lpf_ = dc_ = lpf2_ = 0.f;
}

void ShimmerReverb::process(int16_t inL, int16_t inR, int16_t& outL,
                            int16_t& outR) {
  if (!buf_) {
    outL = outR = 0;
    return;
  }
  int16_t* const buf = buf_;
  const uint32_t mask = mask_;
  const int* L = len_;
  int i = pos_;
  int ol = 0, or_ = 0;

  // Wobble reaches up to 128 samples back from the tap at 16 kHz.
  float wob = lfo1_.next() * wob_;
  int apWobPos = (int)((wob + 1.f) * scale_ * (float)(1 << 18));
  wob = lfo2_.next() * wob_;
  int dlWobPos = (int)((wob + 1.f) * scale_ * (float)(1 << 18));

  int acc;
#define SFX_AP(len)                \
  {                                \
    int j = (i + (len)) & mask;    \
    int d = buf[j];                \
    acc -= d >> 1;                 \
    buf[i] = sat16(acc);           \
    acc = (acc >> 1) + d;          \
    i = j;                         \
  }
#define SFX_AP_WOBBLE(len, wobpos)              \
  {                                             \
    int j = (i + (len)) & mask;                 \
    int d = readInterp(buf, mask, j, (wobpos)); \
    acc -= d >> 1;                              \
    buf[i] = sat16(acc);                        \
    acc = (acc >> 1) + d;                       \
    i = j;                                      \
  }
#define SFX_DELAY(len)          \
  {                             \
    int j = (i + (len)) & mask; \
    buf[i] = sat16(acc);        \
    acc = buf[j];               \
    i = j;                      \
  }

  // Input diffusion; stereo is injected after the first allpass.
  acc = ((int)inL * send_) >> 17;
  SFX_AP(L[kAp142]);
  SFX_AP(L[kAp379]);
  acc += ((int)inR * send_) >> 17;
  SFX_AP(L[kAp107]);
  SFX_AP(L[kAp277]);
  const int reinject = acc;

  // First half of the loop.
  acc += fb1_;
  SFX_AP_WOBBLE(L[kAp672], apWobPos);
  SFX_AP(L[kAp1800]);
  SFX_DELAY(L[kDl4453]);

  // Shimmer: two taps walk backwards through the buffer twice as fast as the
  // write position (an octave up), cross-fading to a new random spot.
  {
    shimFade_ += dShimFade_;
    if (shimFade_ >= kShimmerFadeLen) {
      shimFade_ -= kShimmerFadeLen;
      shimPos1_ = shimPos2_;
      const int n = (int)(mask + 1);
      shimPos2_ = (int)(rng_.next() & (uint32_t)(n / 4 - 1)) + n / 2;
      dShimFade_ = (int)(rng_.next() & 7) + 8;
    }
    int s1 = (buf[(i + shimPos1_) & mask] + buf[(i + shimPos1_ + 1) & mask]) >> 1;
    int s2 = (buf[(i + shimPos2_) & mask] + buf[(i + shimPos2_ + 1) & mask]) >> 1;
    int shimo = s1 * ((kShimmerFadeLen - 1) - shimFade_) + s2 * shimFade_;
    shimo >>= 15;
    shimo *= shim_;
    shimo >>= 8;
    shimo >>= 1;
    acc += shimo;
    ol = shimo;
    or_ = shimo;
    shimPos1_--;
    shimPos2_--;
  }

  const float kColor = 0.95f;
  lpf_ += ((float)((acc * fade_) >> 8) - lpf_) * kColor;
  dc_ += (lpf_ - dc_) * 0.005f;
  acc = (int)(lpf_ - dc_);
  ol += acc;

  // Second half of the loop.
  acc += reinject;
  SFX_AP_WOBBLE(L[kAp908], dlWobPos);
  SFX_AP(L[kAp2656]);
  SFX_DELAY(L[kDl3163]);
  lpf2_ += ((float)((acc * fade_) >> 8) - lpf2_) * kColor;
  acc = (int)lpf2_;
  or_ += acc;

#undef SFX_AP
#undef SFX_AP_WOBBLE
#undef SFX_DELAY

  pos_ = (pos_ - 1) & (int)mask;
  fb1_ = (acc * fade_) >> 8;
  outL = sat16(ol);
  outR = sat16(or_);
}

}  // namespace sparkle
