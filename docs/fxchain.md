# FxChain: the whole Plinky effects bus

```cpp
#include <SparkleFX.h>
sparkle::FxChain fx;
```

`FxChain` is the effects section of the Plinky firmware in one object: the drive stage, high-pass, auto level, stereo width, tape delay, shimmer reverb and the wet/dry mix, wired exactly as on Plinky. At 32 kHz its output is identical to the firmware code (see [Internals](internals.md)).

## Signal flow

```
 synth in (stereo) ──► saturate ──► HighPass ──► saturate ──► AutoLevel ──► stereo width ──┬──────────────► × dry level ──┐
                     (full rate)  (full rate)                                               │                              │
                                                                         ┌──── 2:1 (average of each pair of frames) ◄─────┤
 audio in (optional) ─► × input wet level ─────────────────────────────►(+)                                               │
                     │                                                    │ dry2wet                                         │
                     │                                         ┌──────────┴───────────┐                                     │
                     │                                         ▼                      │                                     │
                     │                                  TapeDelay (send) ──► return ──┤                                     │
                     │                                                                ▼                                     │
                     │                                         ShimmerReverb ◄── average(return, dry2wet)                   │
                     │                                                │                                                     │
                     │                                    return + reverb ──► × wet level ──► 1:2 (linear) ──► (+) ◄──────────┘
                     └──► × input dry level ──► saturate ─────────────────────────────────────────────────────► (+) ──► out
```

What this means in practice:

- The synth input is saturated **twice** (before and after the high-pass). Each pass has a gain of about 2 at low levels and limits at about ±16400, so the bus adds warmth and leaves 6 dB of headroom. Feed it the raw sum of your voices; it is designed to take hot levels.
- The delay and reverb only hear the signal after the auto level and width stages, plus the audio input's wet part.
- The reverb is fed with the delay return as well as the dry signal, so delay repeats get reverb on them.
- The wet signal is computed at half rate and upsampled by averaging. This rolls off the very top of the wet signal, which is part of the Plinky sound.

## Setting up

### `bool begin(float sampleRate = 32000, int16_t* delayBuf = nullptr, size_t delayLen = 0, int16_t* reverbBuf = nullptr, size_t reverbLen = 0)`

Prepares the bus. Call it once, before `process()`.

| Argument | Meaning |
|---|---|
| `sampleRate` | The full audio rate in Hz. 32000 reproduces Plinky exactly. The delay and reverb run at half this. |
| `delayBuf`, `delayLen` | Delay memory, `delayLen` samples. `nullptr` means allocate with `malloc`. `0` means `recommendedDelayLength()` (32768). Must be a power of two, 1024 to 262144. |
| `reverbBuf`, `reverbLen` | Reverb memory. `nullptr` means allocate. `0` means `recommendedReverbLength(sampleRate)`. Must be a power of two and at least that size. |

Returns `false` if memory could not be allocated or a buffer is unusable. Then `process()` does nothing. Memory that `begin()` allocated is freed by the destructor. Buffers you pass in stay yours. `begin()` also calls `reset()`. Parameters you set before `begin()` are kept.

### `static size_t recommendedDelayLength(float sampleRate)`

Returns 32768 (64 KB) at every rate. That gives 2.04 s of delay at 32 kHz, 1.48 s at 44.1 kHz and 1.36 s at 48 kHz. Use 65536 at 44.1/48 kHz if you want the full Plinky delay length and tempo-sync range.

### `static size_t recommendedReverbLength(float sampleRate)`

The smallest reverb buffer for that full sample rate: 16384 samples at 32 kHz, 32768 at 44.1 or 48 kHz, 8192 at 16 kHz.

### `void reset()`

Clears the delay and reverb memory and all filter states. Use it to silence tails at once, for example on a preset change. It does not change parameters. It writes the whole buffers, so it takes a moment (about 100 KB of memory writes).

## Processing

### `void process(int16_t* interleaved, size_t frames, const int16_t* audioIn = nullptr)`

Processes `frames` stereo frames in place. The buffer holds `2 * frames` samples, L R L R...

- `frames` should be even. An odd last frame is left as it was.
- `audioIn` is optional: a second interleaved stereo buffer with the same number of frames, mixed in like Plinky's audio input jack (see `setInputLevel()` and `setInputWetDry()`). Pass `nullptr` when you have no input; the input path is then silent.
- Does nothing if `begin()` failed or was not called.

### `void processFloat(const float* inL, const float* inR, float* outL, float* outR, size_t frames)`

The same with separate float channels in -1..1. Inputs are clamped to ±1 and converted to 16 bit; outputs are 16 bit values divided by 32768. The output pointers may be the same as the input pointers. There is no audio input in this version. It processes in chunks of 64 frames on a small buffer on the stack.

## Mix parameters

| Method | Range | Default | Plinky name |
|---|---|---|---|
| `setSynthLevel(v)` | 0..1 | 0.5 | Synth Lvl |
| `setStereoWidth(v)` | -1..1 | 0.4375 | Stereo Width |
| `setWetDry(v)` | -1..1 | 0 | Main Wet/Dry |
| `setHighPass(v)` | 0..1 | 0 | High Pass |
| `setInputLevel(v)` | 0..1 | 0.5 | Input Lvl |
| `setInputWetDry(v)` | -1..1 | 0 | In Wet/Dry |

**`setSynthLevel`** sets the level of the synth input into the mix. It works together with the auto level stage: the actual gain is `level × 2.5 / peak`, where `peak` follows the signal with a fast attack (time constant about 100 pairs of frames, 6 ms at 32 kHz) and a slow release (about 5000 pairs, 0.3 s). Quiet signals get 2.5 × level; loud ones are pulled down. `autoLevelGain()` reads the current `2.5 / peak` factor.

**`setStereoWidth`** sets mid and side gains:

| Width | Result |
|---|---|
| 0 | mono |
| 0.25 | half width |
| 0.5 | stereo unchanged |
| 0.75 | mid at half level, side at full: wider |
| 1 | side only (no centre) |
| negative | the same, with left and right swapped |

**`setWetDry`** is a crossfade where both are full at 0:

| Value | Dry level | Wet level |
|---|---|---|
| -1 | 100 % | 0 % |
| -0.5 | 100 % | 50 % |
| 0 | 100 % | 100 % |
| 0.5 | 50 % | 100 % |
| 1 | 0 % | 100 % |

**`setHighPass`** sets a 12 dB/octave high-pass (Q 0.5) on the synth input. The cutoff rises with the fourth power of the knob:

| Value | Cutoff |
|---|---|
| 0 | 3 Hz (DC blocker) |
| 0.25 | 43 Hz |
| 0.5 | 640 Hz |
| 0.75 | 3.1 kHz |
| 1 | 8 kHz |

For an exact cutoff in Hz, use `fx.highPass().setCutoffHz(hz)`.

**`setInputLevel`** and **`setInputWetDry`** control the optional `audioIn` signal. Input wet/dry works like `setWetDry` but only for the input: the dry part is also scaled by the main dry level and goes through the saturator; the wet part is averaged to half rate and sent into the delay and reverb together with the synth.

## Delay parameters

| Method | Range | Default | Plinky name |
|---|---|---|---|
| `setDelaySend(v)` | 0..1 | 0 | Send |
| `setDelayTime(v)` | -1..1 | 0.4375 | Time |
| `setDelayFeedback(v)` | 0..1 | 0.5 | Feedback |
| `setDelayWobble(v)` | 0..1 | 0.25 | Wobble |
| `setDelayRatio(v)` | 0..1 | 1 | 2nd Tap |
| `setTempo(bpm)` | BPM | 120 | (Tempo) |

The delay is silent at the default send of 0, as on Plinky. Raise `setDelaySend()` to hear it.

**`setDelayTime`, positive values: free time.** The time follows a curve: at 32 kHz with the default buffer,

| Time | Delay |
|---|---|
| 0.05 | 5 ms |
| 0.1 | 21 ms |
| 0.25 | 128 ms |
| 0.4375 (default) | 391 ms |
| 0.5 | 511 ms |
| 0.75 | 1.15 s |
| 1 | 2.04 s (the whole buffer) |

The curve scales with the buffer length: half the buffer, half the times. The minimum is 64 samples (4 ms at 16 kHz).

**`setDelayTime`, zero and negative values: tempo sync.** The range is cut into 13 steps. Step `k` covers values from `-k/13` down to just above `-(k+1)/13`; -1 is step 12.

| Step | Value range | 32nds | At 120 BPM |
|---|---|---|---|
| 0 | 0 to -0.077 | 1 | 1/32 bar, 62 ms |
| 1 | to -0.154 | 2 | 1/16, 125 ms |
| 2 | to -0.231 | 3 | dotted 1/16, 188 ms |
| 3 | to -0.308 | 4 | 1/8, 250 ms |
| 4 | to -0.385 | 5 | 5/32, 312 ms |
| 5 | to -0.462 | 6 | dotted 1/8, 375 ms |
| 6 | to -0.538 | 8 | 1/4, 500 ms |
| 7 | to -0.615 | 10 | 5/16, 625 ms |
| 8 | to -0.692 | 12 | dotted 1/4, 750 ms |
| 9 | to -0.769 | 16 | 1/2, 1.0 s |
| 10 | to -0.846 | 20 | 5/8, 1.25 s |
| 11 | to -0.923 | 24 | dotted 1/2, 1.5 s |
| 12 | to -1 | 32 | 1 bar, 2.0 s |

How the steps are sized: the firmware starts from 8 beats at the current tempo, halves that until it fits in the delay buffer, and each step is `32nds/32` of the result. With the default buffer at 32 kHz (2.04 s), "32" means:

| Tempo | 32 steps equal |
|---|---|
| 235 BPM and up | 8 beats |
| 117.4 to 235 BPM | 4 beats (one bar of 4/4, as in the table) |
| 58.7 to 117.4 BPM | 2 beats |
| below 58.7 BPM | 1 beat |

So at 100 BPM every synced time is half of what the musical name in the table says. This jump is in the original firmware too. A longer delay buffer moves the thresholds down (with 65536 samples at 32 kHz, 4 beats fit down to 59 BPM). Tempos under 15 BPM are treated as 15.

**`setDelayFeedback`** sets how much of the return goes back in. The loop gain is `0.35 × feedback` applied to `left return + right return / 2`, so at most about 0.53 before the filters. Changes glide over about 60 ms. The feedback path has a gentle low-pass, a DC blocker and the saturator, so high feedback compresses and darkens instead of running away.

**`setDelayWobble`** adds random wow and flutter. Every 0.26 to 0.51 s (at the 16 kHz bus rate) it picks a new random offset of up to `wobble × 512` samples (32 ms at 16 kHz), never more than half the delay time, and glides toward it. On top of that, any change of delay time is smoothed with a 64 ms one-pole glide, so moving the time knob pitches the repeats like tape.

**`setDelayRatio`** sets the right channel's tap as a fraction of the left one: 1 = same time (mono echoes), 0.5 = right repeats twice as often, 0.75 = a polyrhythmic ping. Values very close to 0 put the right tap at the very end of the buffer instead (the full buffer length). That is how the firmware behaves.

**`setTempo`** is only used by synced times.

## Reverb parameters

| Method | Range | Default | Plinky name |
|---|---|---|---|
| `setReverbSend(v)` | 0..1 | 0.25 | Send |
| `setReverbTime(v)` | 0..1 | 0.5 | Time |
| `setReverbShimmer(v)` | 0..1 | 0.25 | Shimmer |
| `setReverbWobble(v)` | 0..1 | 0.25 | Wobble |

**`setReverbTime`** sets the loop gain. Decay time (RT60) measured with no shimmer:

| Time | RT60 |
|---|---|
| 0.1 | 0.9 s |
| 0.25 | 2.3 s |
| 0.5 | 9 s |
| 0.75 and up | 25 s or more: close to a freeze |

**`setReverbShimmer`** mixes in a copy of the tail pitched up an octave, read from the reverb memory by two moving taps that cross-fade to new random positions every 0.13 to 0.26 s. It feeds back, so high shimmer with long times builds up rising, sparkling layers.

**`setReverbWobble`** sets the depth of two slow sine LFOs (about 1.5 Hz and 0.6 Hz) on two of the loop allpasses, swinging the tap up to ±4 ms. This gives a chorus-like, less metallic tail. At 0 the tail is static.

## Other methods

| Method | What it does |
|---|---|
| `void setFxEnabled(bool on)` | `false` skips the whole half-rate section: only the first saturator and the high-pass run, with no auto level, width, delay, reverb or wet/dry mix. The firmware does this while busy with USB. Default `true`. |
| `float autoLevelGain() const` | The current auto level factor (2.5 when quiet), for a gain-reduction meter. |
| `TapeDelay& delay()` | The delay object, for settings `FxChain` doesn't wrap: `fx.delay().setTimeSeconds(0.3f)`, `fx.delay().seed(42)`. |
| `ShimmerReverb& reverb()` | The reverb object, e.g. `fx.reverb().seed(7)`. |
| `HighPass& highPass()` | The high-pass, e.g. `fx.highPass().setCutoffHz(120)`. |

`FxChain` cannot be copied (it may own its buffers).

## A complete example with an audio input

```cpp
#include <SparkleFX.h>

sparkle::FxChain fx;
int16_t synth[128 * 2], adcIn[128 * 2];

void setup() {
  fx.begin(32000);
  fx.setInputLevel(0.8f);
  fx.setInputWetDry(0.0f);     // input both dry and into the effects
  fx.setWetDry(0.25f);         // dry at 75 %, wet full
  fx.setDelaySend(0.4f);
  fx.setDelayTime(-0.6f);      // dotted quarter at 120 BPM
  fx.setDelayRatio(0.75f);
  fx.setReverbTime(0.7f);
  fx.setReverbShimmer(0.6f);
}

void loop() {
  // fill synth[] and adcIn[] ...
  fx.process(synth, 128, adcIn);
  // send synth[] to the DAC ...
}
```
