# Voice filters: drive, noise and low-pass gates

`#include "sparkle/VoiceFilter.h"`

On Plinky every voice ends in a **low-pass gate**: a filter whose cutoff and volume are both driven by the voice's envelope, so notes get darker as they get quieter, like a vactrol-based gate. Before the filter, the oscillator is scaled by the **Distort** (drive) control and white **Noise** can be added. These classes are that stage, one object per voice.

There are two versions, as in the firmware:

| Class | Used on Plinky for | Filter |
|---|---|---|
| `ResonantLowPassGate` | the oscillator (wavetable and saw) voices | 2-pole low-pass with resonance |
| `LowPassGate` | the sampler voices | 1-pole low-pass, plus a straight VCA |

They are not effects you put on a finished mix: you run each voice through one before summing the voices and sending the sum into [`FxChain`](fxchain.md).

## ResonantLowPassGate

```cpp
sparkle::ResonantLowPassGate lpg;   // one per voice
lpg.setResonance(0.4f);
lpg.setDrive(0.3f);
lpg.setNoise(0.1f);

// per sample:
int16_t y = lpg.process16(oscSample, envelope);   // envelope 0..1
```

| Method | Description |
|---|---|
| `void setDrive(float d)` | -1..1, Plinky's Distort. Scales the input into the filter (table below). Positive drive also raises the noise level by the same factor. Default 0. |
| `void setNoise(float n)` | 0..1, Plinky's Noise. White noise level, squared: 0.5 gives a quarter. At 1 the noise peaks at full 16-bit scale going into the filter, much louder than the oscillator at drive 0. Default 0. |
| `void setResonance(float r)` | 0..1, Plinky's Resonance. Sets the feedback coefficient `k` (table below). Drive is reduced by `2 / (k + 2)` as resonance rises, to keep the level steady. Default 0. |
| `void setOutputGain(float g)` | A plain gain on the output. Not in the firmware; default 1. |
| `void seed(uint32_t s)` | Seeds the noise generator. Give each voice a different seed if you want their noise uncorrelated. |
| `void reset()` | Clears the filter. |
| `float process(float in, float env)` | One sample. `in` is in 16-bit units (±32767). `env` is the envelope, 0..1: it is both the filter coefficient and the gain. Returns the output, unclipped. |
| `int16_t process16(int16_t in, float env)` | The same, clipped to 16 bits. |

**The filter.** Per sample, with `x = in × 4096 × drive + noise`:

```
y1 += (x - k × (y2 - y1) - y1) × env;   y1 *= 0.999
y2 += (y1 - y2) × env;                   y2 *= 0.999
out = y2
```

So `env` = 1 is wide open, and as `env` falls the cutoff drops along with the level. The `× 0.999` terms are a slight leak that keeps the filter stable and lets it settle to silence.

**Drive.** `drive = 2^((d × 32768 - 2048) / 6144) × 0.75 / 65536` (with the step from -1 to -0.97 going smoothly to silence):

| Distort | Gain into the filter (relative) |
|---|---|
| -1 | silent |
| -0.5 | -18 dB |
| 0 | -2 dB |
| 0.5 | +14 dB |
| 1 | +30 dB |

**Resonance.**

| Resonance | k |
|---|---|
| 0 | 0 |
| 0.25 | 1.77 |
| 0.5 | 2.05 |
| 0.75 and up | about 2.1 |

**Levels.** The firmware sums two oscillators per voice and up to eight voices, so a single voice is quiet by design: a full-scale input with drive 0 comes out about 28 dB down. That is the right level to feed `FxChain`, whose saturators and auto level expect a sum of voices. For a single, louder voice raise the drive or use `setOutputGain()`.

**Noise.** The firmware ramps the noise level linearly across each 64-sample block; this port smooths it with a one-pole filter over about 64 samples instead. The difference is inaudible.

## LowPassGate

```cpp
sparkle::LowPassGate gate;
gate.setDrive(0.2f);
float y = gate.process(sampleValue, envelope);
```

| Method | Description |
|---|---|
| `void setDrive(float d)` | -1..1, as above. |
| `void setNoise(float n)` | 0..1, as above. |
| `void setOutputGain(float g)` | Output gain, default 1. |
| `void seed(uint32_t s)` | Seeds the noise. |
| `void reset()` | Clears the filter. |
| `float process(float in, float env)` | One sample, `in` in 16-bit units, `env` 0..1. |
| `int16_t process16(int16_t in, float env)` | The same, clipped to 16 bits. |

**The filter.** With `x = in × 32767 × drive + noise`:

```
cutoff = 1 - max(0, 1 - 1.1 × env)²
y += (x - y) × cutoff
out = y × env
```

The cutoff is fully open once `env` passes 0.91 and closes smoothly below that, and `env` also works as a VCA. With drive 0, a full-scale input comes out about 10 dB down at `env` = 1.

## VoiceDrive

The helper both classes use to turn the Distort and Noise knobs into numbers. You only need it if you write your own voice filter.

| Member | Description |
|---|---|
| `void update(float driveParam, float noiseParam, float resonance)` | Computes the fields below. Pass `resonance` = 0 when there is none. |
| `float drive` | Input gain, including the `0.75 / 65536` scaling and the resonance compensation. |
| `float noise` | Noise level (multiply by a 16-bit white noise sample). |
| `float fdrive` | The raw drive curve, 0..32 (0.79 at Distort 0). |
