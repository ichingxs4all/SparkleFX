// Desktop test: renders the effects to WAV files and runs sanity checks.
//   c++ -std=c++11 -O2 -I../../src host_test.cpp ../../src/sparkle/*.cpp -o host_test && ./host_test
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include "SparkleFX.h"

using namespace sparkle;

static void writeWav(const char* path, const std::vector<int16_t>& s, int sr) {
  FILE* f = fopen(path, "wb");
  if (!f) return;
  uint32_t data = (uint32_t)s.size() * 2, riff = 36 + data, br = sr * 4, fmt = 16;
  uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
  fwrite(s.data(), 2, s.size(), f);
  fclose(f);
}

static double rms(const std::vector<int16_t>& s, size_t from, size_t to) {
  double acc = 0;
  for (size_t i = from; i < to; ++i) acc += (double)s[i] * s[i];
  return sqrt(acc / (double)(to - from));
}

static int failures = 0;
static void check(bool ok, const char* what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

// A plucked note: a sawtooth through the voice low-pass gate with a decaying
// envelope, several notes over the first second.
static std::vector<int16_t> pluckSequence(int sr, int seconds) {
  std::vector<int16_t> out((size_t)sr * seconds * 2, 0);
  ResonantLowPassGate lpg;
  lpg.setResonance(0.3f);
  lpg.setDrive(0.5f);
  const float notes[] = {220.f, 277.18f, 329.63f, 440.f};
  for (int n = 0; n < 4; ++n) {
    float phase = 0.f, env = 1.f;
    size_t start = (size_t)(n * sr / 4);
    for (size_t i = start; i < (size_t)sr * seconds && env > 1e-4f; ++i) {
      phase += notes[n] / sr;
      if (phase >= 1.f) phase -= 1.f;
      float saw = (2.f * phase - 1.f) * 32767.f;
      int16_t y = lpg.process16((int16_t)saw, env * 0.5f);
      env *= 0.9996f;
      out[2 * i] = sat16(out[2 * i] + y);
      out[2 * i + 1] = sat16(out[2 * i + 1] + y);
    }
  }
  return out;
}

int main() {
  const int sr = 32000, secs = 6;

  // Saturator shape
  check(saturate(0) == 0, "saturate(0) == 0");
  check(saturate(32767) > 16000 && saturate(32767) < 16500, "saturate limits near 16400");
  check(saturate(-32768) < -16000, "saturate negative limit");
  check(saturate(1000) > 1800 && saturate(1000) < 2100, "saturate gain ~2 near zero");

  std::vector<int16_t> dry = pluckSequence(sr, secs);
  writeWav("dry.wav", dry, sr);
  double dryRms = rms(dry, 0, (size_t)sr * 2);
  check(dryRms > 200, "voice filter produces signal");

  // Full chain at the reference rate
  {
    FxChain fx;
    check(fx.begin(sr), "FxChain begin at 32 kHz");
    fx.setDelaySend(0.5f);
    fx.setReverbSend(0.5f);
    fx.setReverbTime(0.7f);
    fx.setReverbShimmer(0.5f);
    std::vector<int16_t> wet = dry;
    for (size_t i = 0; i < wet.size() / 2; i += 128) {
      size_t n = wet.size() / 2 - i < 128 ? wet.size() / 2 - i : 128;
      fx.process(&wet[2 * i], n);
    }
    writeWav("chain_32k.wav", wet, sr);
    double tail = rms(wet, (size_t)sr * 2 * 2, (size_t)sr * 2 * 3);   // 2..3 s
    double late = rms(wet, (size_t)sr * 2 * 5, (size_t)sr * 2 * 6);   // 5..6 s
    printf("     tail rms 2-3 s: %.1f, 5-6 s: %.1f\n", tail, late);
    check(tail > 50, "delay/reverb tail present after the notes end");
    check(late < tail, "tail decays");
  }

  // Chain at 44.1 kHz with float API
  {
    const int sr2 = 44100;
    FxChain fx;
    check(fx.begin(sr2), "FxChain begin at 44.1 kHz");
    check(FxChain::recommendedReverbLength(sr2) == 32768, "reverb buffer 32768 at 44.1 kHz");
    fx.setReverbSend(0.6f);
    std::vector<float> l(sr2 * 3, 0.f), r(sr2 * 3, 0.f);
    for (int i = 0; i < 2000; ++i) l[i] = r[i] = (i % 100 < 50 ? 0.4f : -0.4f) * (1.f - i / 2000.f);
    for (size_t i = 0; i < l.size(); i += 256)
      fx.processFloat(&l[i], &r[i], &l[i], &r[i], 256 < l.size() - i ? 256 : l.size() - i);
    bool finite = true;
    double e = 0;
    for (size_t i = sr2; i < l.size(); ++i) {
      if (!std::isfinite(l[i]) || !std::isfinite(r[i])) finite = false;
      e += l[i] * l[i];
    }
    check(finite, "float output finite");
    check(e > 1e-3, "reverb tail at 44.1 kHz");
  }

  // Delay alone: an impulse comes back after the set time
  {
    std::vector<int16_t> buf(32768);
    TapeDelay d;
    check(d.begin(buf.data(), buf.size(), 16000.f), "TapeDelay begin");
    d.setSend(1.f);
    d.setFeedback(0.f);
    d.setWobble(0.f);
    d.setTimeSeconds(0.25f);
    int16_t l, r;
    // let the smoothed delay time settle
    for (int i = 0; i < 16000 * 2; ++i) d.process(0, 0, l, r);
    int peakAt = -1, peak = 0;
    for (int i = 0; i < 8000; ++i) {
      int16_t in = i == 0 ? 20000 : 0;
      d.process(in, in, l, r);
      if (abs(l) > peak) { peak = abs(l); peakAt = i; }
    }
    printf("     delay peak at %d samples (expected ~4000)\n", peakAt);
    check(peakAt > 3900 && peakAt < 4200, "delay time");
  }

  // High-pass removes DC
  {
    HighPass h(32000.f);
    h.setAmount(0.5f);
    float y = 0;
    for (int i = 0; i < 32000; ++i) y = h.processL(10000.f);
    check(fabsf(y) < 1.f, "high-pass blocks DC");
  }

  printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
  return failures ? 1 : 0;
}
