// SparkleFX - stereo tape-style delay. See TapeDelay.h.
// Port of the Plinky firmware delay (plinky.c). Original code (c) Alex Evans
// (mmalex), MIT License.
#include "TapeDelay.h"

#include <string.h>

#include "Saturator.h"

namespace sparkle {

namespace {
// The firmware updates its delay parameters once per 64-sample synth block,
// which is 32 samples at the half rate the delay runs at.
const int kBlock = 32;
const int kMinDelay = 64;
const uint16_t kDivisions[13] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32};
}  // namespace

bool TapeDelay::begin(int16_t* buffer, size_t lengthPow2, float sampleRate) {
  if (!buffer || lengthPow2 < 1024 || lengthPow2 > 262144 ||
      (lengthPow2 & (lengthPow2 - 1)) != 0)
    return false;
  buf_ = buffer;
  mask_ = (uint32_t)lengthPow2 - 1;
  sr_ = sampleRate;
  rateScale_ = sampleRate / (kReferenceSampleRate / 2.f);
  reset();
  return true;
}

void TapeDelay::reset() {
  if (buf_) memset(buf_, 0, (mask_ + 1) * sizeof(int16_t));
  blockCounter_ = 0;
  pos_ = 0;
  targetTime_ = delayTime_ = kMinDelay << 12;
  wobPos_ = dWobPos_ = wobCount_ = 0;
  fb_ = 0.f;
  lpf_ = dc_ = 0.f;
}

void TapeDelay::updateBlock() {
  const int maxDelay = (int)mask_ - 64;
  int t = time_;
  if (timeSeconds_ >= 0.f) {
    t = (int)(timeSeconds_ * sr_);
  } else if (t > 0) {
    // free timing, on a curve
    t = (((t + 255) >> 8) * t) >> 8;
    t = (int)(((int64_t)t * maxDelay) >> 16);
  } else {
    int div = kDivisions[clampi((-t * 13) >> 16, 0, 12)];  // 1..32
    // the longest delay that fits, in a beat synced scenario
    int maxSync = (int)(2.f * sr_ * 2400.f / (float)maxi(150, bpm10x_));
    while (maxSync > maxDelay) maxSync >>= 1;
    t = (maxSync * div) >> 5;
  }
  targetTime_ = clampi(t, kMinDelay, maxDelay) << 12;

  if (wobCount_ <= 0) {
    int newTarget = (int)(((int)(rng_.next() & 8191) * (int64_t)wobble_) >> 8);
    newTarget = (int)(newTarget * rateScale_);
    if (newTarget > targetTime_ / 2) newTarget = targetTime_ / 2;
    wobCount_ = ((int)(rng_.next() & 8191) + 8192) & ~63;
    dWobPos_ = (newTarget - wobPos_ + wobCount_ / 2) / wobCount_;
  }
  wobCount_ -= 2 * kBlock;
}

void TapeDelay::process(int16_t inL, int16_t inR, int16_t& outL,
                        int16_t& outR) {
  if (!buf_) {
    outL = outR = 0;
    return;
  }
  if (blockCounter_ == 0) updateBlock();
  if (++blockCounter_ >= kBlock) blockCounter_ = 0;

  int targetDt = targetTime_ + 2048 - wobPos_;
  wobPos_ += dWobPos_;
  delayTime_ += (targetDt - delayTime_) >> 10;

  int16_t retL = readInterp(buf_, mask_, (int)pos_, delayTime_);
  int16_t retR =
      readInterp(buf_, mask_, (int)pos_, ((delayTime_ >> 4) * ratio_) >> 4);

  int s = (int)((retL + (retR >> 1)) * fb_);
  s += ((inL + inR) * send_) >> 8;
  lpf_ += ((float)s - lpf_) * 0.75f;
  dc_ += (lpf_ - dc_) * 0.05f;
  s = (int)(lpf_ - dc_);
  s = saturate(s);  // compressor in the feedback loop

  fb_ += (targetFb_ - fb_) * 0.001f;

  pos_ &= mask_;
  buf_[pos_] = (int16_t)s;
  pos_++;

  outL = retL;
  outR = retR;
}

}  // namespace sparkle
