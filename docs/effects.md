# The effects on their own

Each part of the bus is a separate class or function, so you can build your own chain, run effects at the full sample rate, or use just one. All of them are in `namespace sparkle` and come with `#include <SparkleFX.h>`.

Contents: [TapeDelay](#tapedelay) · [ShimmerReverb](#shimmerreverb) · [HighPass](#highpass) · [saturate()](#saturate-and-saturatefloat) · [AutoLevel](#autolevel) · [Stereo width](#stereo-width-widthtomidside-and-midsidescale) · [Building a chain](#building-your-own-chain)

---

## TapeDelay

`#include "sparkle/TapeDelay.h"`. A stereo delay with free or tempo-synced time, a second tap for the right channel, random wow/flutter, and a saturating, filtered feedback loop. It returns only the wet signal.

```cpp
int16_t* mem = (int16_t*)malloc(32768 * 2);
sparkle::TapeDelay echo;
echo.begin(mem, 32768, 44100);   // runs at 44.1 kHz: 0.74 s maximum
echo.setSend(0.6f);
echo.setTimeSeconds(0.375f);
echo.setFeedback(0.7f);

int16_t wetL, wetR;
echo.process(inL, inR, wetL, wetR);
outL = sat16(inL + wetL);
outR = sat16(inR + wetR);
```

### Methods

| Method | Description |
|---|---|
| `bool begin(int16_t* buffer, size_t lengthPow2, float sampleRate)` | Gives the delay its memory and the rate `process()` will be called at. `lengthPow2` must be a power of two from 1024 to 262144. The longest delay is `lengthPow2 - 64` samples. Clears the buffer. Returns `false` (and stays silent) on a bad buffer. The buffer is not freed by the delay. |
| `void setTime(float t)` | -1..1, Plinky's delay Time. Positive: free time on a curve up to the whole buffer. Zero and negative: 13 tempo-synced steps. The tables in [FxChain](fxchain.md#delay-parameters) apply, with the times scaled by your buffer length and rate. Default 0.4375. |
| `void setTimeSeconds(float s)` | A fixed time in seconds, overriding `setTime()`. Clamped to 64 samples .. buffer - 64. Pass a negative number to go back to `setTime()`. |
| `void setFeedback(float f)` | 0..1. Loop gain is `0.35 × f` on `left return + right return / 2`. Glides over about 1000 samples. Default 0.5. |
| `void setWobble(float w)` | 0..1. Random time modulation of up to `w × 512` samples at a 16 kHz rate (32 ms, scaled with the rate), never more than half the delay time. Default 0.25. |
| `void setRatio(float r)` | 0..1. Right tap time = left time × r. 1 = both the same. Near 0 the right tap reads the oldest sample in the buffer (full buffer length), as in the firmware. Default 1. |
| `void setSend(float s)` | 0..1. Input gain: the delay takes `(L + R) / 2 × s`, so it is a mono-in, stereo-out delay. Default 0 (silent). |
| `void setTempo(float bpm)` | Tempo for synced times. Default 120. |
| `void seed(uint32_t s)` | Seeds the random generator behind the wobble, for repeatable renders. |
| `void reset()` | Clears the buffer and all state. Parameters stay. |
| `void process(int16_t inL, int16_t inR, int16_t& outL, int16_t& outR)` | One frame in, the left and right taps out. Call once per sample at the rate given to `begin()`. |
| `size_t length() const` | The buffer length in samples. |

### How it works

Each call reads both taps with linear interpolation (the time is in 20.12 fixed point, so it can glide smoothly), then writes `feedback × (left + right/2) + send × (in L + in R)/2` into the buffer after a one-pole low-pass (coefficient 0.75), a DC blocker and the [saturator](#saturate-and-saturatefloat). Every 32 calls (one firmware block) it updates the target time and, when due, picks a new wobble target. The actual time follows the target with a one-pole glide of 1024 samples, so changing the time bends the pitch of the repeats like a tape machine.

**Cost.** Per sample: two interpolated reads, one write, a handful of integer operations and four float operations. Memory: the buffer plus 96 bytes.

---

## ShimmerReverb

`#include "sparkle/ShimmerReverb.h"`. Plinky's plate reverb: four input allpasses, then a figure-8 loop of allpasses and delays with damping, two modulated allpasses and an octave-up shimmer. It returns only the wet signal.

```cpp
size_t n = sparkle::ShimmerReverb::bufferSizeFor(44100);   // 65536 at 44.1 kHz
int16_t* mem = (int16_t*)malloc(n * 2);
sparkle::ShimmerReverb verb;
verb.begin(mem, n, 44100);
verb.setSend(0.8f);
verb.setTime(0.6f);
verb.setShimmer(0.5f);

int16_t rl, rr;
verb.process(inL, inR, rl, rr);
```

Note: `bufferSizeFor()` takes the rate the reverb itself runs at. Inside `FxChain` that is half the audio rate; used on its own at 44.1 kHz it needs 65536 samples (128 KB). Running it at half rate, as Plinky does, halves the memory and the CPU.

### Methods

| Method | Description |
|---|---|
| `static size_t bufferSizeFor(float sampleRate)` | The smallest buffer for a rate: 16384 × rate / 16000, rounded up to a power of two (at least 1024). 16 kHz: 16384. 22.05/24 kHz: 32768. 44.1/48 kHz: 65536. |
| `bool begin(int16_t* buffer, size_t lengthPow2, float sampleRate)` | Gives the reverb its memory. Loop lengths, LFO speeds and the wobble depth are scaled from the 16 kHz original. A bigger buffer than needed is fine (it only spreads out the shimmer taps). Clears the buffer. Returns `false` if the buffer is too small or not a power of two. |
| `void setSend(float s)` | 0..1. Input gain; at 1 the input is halved going in. Left enters at the start of the input diffusion, right after the second allpass. Default 0.25. |
| `void setTime(float t)` | 0..1. Loop gain = `250 × (1 - (1 - t)^4) / 256`. See the decay table in [FxChain](fxchain.md#reverb-parameters). Default 0.5. |
| `void setShimmer(float s)` | 0..1. Level of the octave-up taps, which go both to the output and back into the loop. Default 0.25. |
| `void setWobble(float w)` | 0..1. LFO depth on two loop allpasses (about 1.5 Hz and 0.6 Hz, up to ±4 ms). Default 0.25. |
| `void seed(uint32_t s)` | Seeds the generator that picks the shimmer tap positions. |
| `void reset()` | Clears the buffer, LFOs and filters. Parameters stay. |
| `void process(int16_t inL, int16_t inR, int16_t& outL, int16_t& outR)` | One frame in, one wet frame out. |

### How it works

All the delay lines share one circular buffer, each stage writing at its own offset from a write position that moves back one sample per call: the same trick as the firmware, which keeps it to one buffer and one index.

1. Input diffusion: allpasses of 71, 189, 53 and 138 samples at 16 kHz (Griesinger's lengths halved), with the right channel added after the second.
2. Loop, first half: modulated allpass (336), allpass (900), delay (2226). Then the shimmer taps are added, the signal is damped (one-pole low-pass at coefficient 0.95 and a DC blocker) and scaled by the decay, and that is the **left** output.
3. Loop, second half: the input diffusion output is injected again, then modulated allpass (454), allpass (1328), delay (1581), damping, and that is the **right** output, which feeds back into step 2.
4. Shimmer: two read taps move through the buffer at twice the speed of the write position, which pitches what they read up an octave. They cross-fade, and when a fade ends a new tap position is chosen at random in the third quarter of the buffer, with a new fade speed.

**Cost.** Per sample: about ten buffer reads and writes, two interpolated reads, two LFO updates and about a dozen float operations. Memory: the buffer plus 136 bytes.

---

## HighPass

`#include "sparkle/HighPass.h"`. A stereo 12 dB/octave high-pass: a zero-delay-feedback (trapezoidal) state variable filter with Q = 0.5, so it has no resonant peak. Floating point.

```cpp
sparkle::HighPass hp(44100);
hp.setCutoffHz(80);
hp.process(l, r);           // int16_t& l, int16_t& r, in place
float y = hp.processL(x);   // or float, any scale
```

| Method | Description |
|---|---|
| `explicit HighPass(float sampleRate = 32000)` | Creates the filter at 3 Hz. |
| `void setSampleRate(float sampleRate)` | Changes the rate, keeping the `setAmount()` value. |
| `void setAmount(float amount)` | 0..1, Plinky's High Pass knob. Cutoff rises with the fourth power: 0 → 3 Hz, 0.25 → 43 Hz, 0.5 → 640 Hz, 0.75 → 3.1 kHz, 1 → 8 kHz at 32 kHz. At other rates the cutoffs stay close to these (1 gives about 8.4 kHz at 44.1 kHz). |
| `void setCutoffHz(float hz)` | An exact cutoff in Hz (prewarped). Limited to 0.49 × the sample rate. |
| `void reset()` | Clears the filter state. |
| `float processL(float x)`, `float processR(float x)` | One sample through the left or right filter. Input and output in the same units, whatever they are. |
| `void process(int16_t& l, int16_t& r)` | Both channels in place, with the result clipped to 16 bits. |

**Cost.** About 8 float operations per channel per sample. 40 bytes.

---

## saturate() and saturateFloat()

`#include "sparkle/Saturator.h"`. Plinky's soft clipper: `y = 16250 × (tanh(4x) + tanh(0.0006 × 16x²))` for x in -1..1. The second term adds a little even-harmonic warmth. It has a gain of about 2 for small signals and limits at about ±16400, half of full scale.

| Function | Description |
|---|---|
| `int16_t saturate(int32_t x)` | Clamps `x` to 16 bits, then applies the curve with a 1025-point table and linear interpolation. Within 1 LSB of the firmware's 65536-entry table. A few integer operations; no floating point. |
| `float saturateFloat(float x)` | The same curve computed with `tanhf`, for float audio in -1..1. Output is about -0.5..0.5. Slower; useful for checking or for float pipelines. |

| Input | Output |
|---|---|
| 1000 | 1973 |
| 4000 | 7360 |
| 8000 | 12222 |
| 16000 | 15646 |
| 24000 | 16241 |
| 32767 | 16394 |

Negative inputs give slightly smaller outputs (-16083 for -32768) because of the even term.

The table is `sparkle::kSigmoidTable` in `SigmoidTable.h`, made by `tools/gen_sigmoid.py`. It takes 2 KB of flash.

---

## AutoLevel

`#include "sparkle/Mixer.h"`. The firmware's synth compressor: it follows the peak of the signal and returns a gain that lifts quiet passages and holds back loud ones.

```cpp
sparkle::AutoLevel al;
int level = 32768;                                // 0.5 as 0..65536
float g = al.process(abs(sample), level);         // per sample (pair of frames in FxChain)
int16_t out = sparkle::sat16((int)(sample * (level / 65536.f) * g));
```

| Method | Description |
|---|---|
| `float process(int peakAbs, int level)` | `peakAbs`: absolute value of the current sample (16 bit units). `level`: the level the signal will be scaled by, 0..65536. Tracks `peak = peakAbs × level / 2^28` with attack coefficient 0.01 and release 0.0002, never below 1. Returns `2.5 / peak`. |
| `float peak() const` | The tracked peak (1 when quiet). |
| `void reset()` | Back to 1. |

With level 0.5 the gain starts to drop once the signal passes about 8192 (a quarter of full scale).

---

## Stereo width: widthToMidSide() and midSideScale()

`#include "sparkle/Mixer.h"`.

| Function | Description |
|---|---|
| `void widthToMidSide(int level, int width, int& mid, int& side)` | Converts a level (0..65536) and Plinky's Stereo Width (-65536..65536) into mid and side gains. See the width table in [FxChain](fxchain.md#mix-parameters). |
| `void midSideScale(int16_t& l, int16_t& r, int midScale, int sideScale)` | Applies them in place: `mid = (l + r) / 2 × midScale / 65536`, `side = (l - r) / 2 × sideScale / 65536`, then `l = mid + side`, `r = mid - side`, clipped. 65536 on both leaves the signal unchanged. |

```cpp
int mid, side;
sparkle::widthToMidSide(65536, sparkle::paramToInt(0.8f, true), mid, side);
sparkle::midSideScale(l, r, mid, side);   // wider than the original
```

---

## Building your own chain

Running the effects at full rate, with a reverb on the delay, the way `SingleEffects.ino` does:

```cpp
#include <SparkleFX.h>
using namespace sparkle;

const float kRate = 44100;
TapeDelay echo;
ShimmerReverb verb;
HighPass hp(kRate);

void setupFx() {
  echo.begin((int16_t*)malloc(32768 * 2), 32768, kRate);
  size_t n = ShimmerReverb::bufferSizeFor(kRate);      // 65536
  verb.begin((int16_t*)malloc(n * 2), n, kRate);
  echo.setSend(0.5f);
  echo.setTime(-0.6f);
  verb.setSend(0.7f);
  hp.setCutoffHz(100);
}

void processFrame(int16_t& l, int16_t& r) {
  int16_t dl, dr, rl, rr;
  hp.process(l, r);
  echo.process(l, r, dl, dr);
  verb.process(sat16(l + dl), sat16(r + dr), rl, rr);
  l = saturate(l + dl + rl);
  r = saturate(r + dr + rr);
}
```

Tips:

- The delay and reverb sound like Plinky only if they run at 16 kHz or are rescaled through `begin()`, which they always are. Running them at 16 kHz (averaging pairs of frames, as `FxChain` does) saves half the CPU and memory.
- The saturator halves the peak level, so add 6 dB of gain afterwards if you need full scale.
- Call each effect's `reset()` after `begin()` only if you need to clear it again later: `begin()` already does it.
