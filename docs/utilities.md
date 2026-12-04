# Utilities

`#include "sparkle/Common.h"` (included by every other header). Small helpers the effects use, all in `namespace sparkle`. They are inline and have no state unless noted.

## Constants

| Name | Value | Meaning |
|---|---|---|
| `kReferenceSampleRate` | 32000.f | The rate Plinky runs at. Defaults use it, and everything is tuned relative to it. |
| `kSigmoidTable[1025]` | in `SigmoidTable.h` | The saturator curve sampled every 64 input steps. |

## Functions

| Function | Description |
|---|---|
| `int paramToInt(float v, bool isSigned)` | Converts a 0..1 (or -1..1 when `isSigned`) parameter to Plinky's integer scale, where 65536 is 100 %. Clamps first. |
| `int16_t sat16(int32_t a)` | Clips to -32768..32767. Use it whenever you add 16-bit signals. |
| `int clampi(int x, int lo, int hi)`, `float clampf(float x, float lo, float hi)` | Clamping. |
| `int maxi(int a, int b)` | Larger of two ints. |
| `int16_t readInterp(const int16_t* buf, uint32_t mask, int base, int pos)` | Reads a circular buffer `pos / 4096` samples behind index `base`, with linear interpolation. `pos` is a 20.12 fixed-point delay; `mask` is buffer length - 1. This is how the delay and the modulated allpasses read fractional positions. |
| `float pitchCurve(int x)` | `2^((x - 32768) / 6144)` for x in 0..65535: ten octaves centred on 1.0. It replaces Plinky's `pitches` table and is used for the drive and resonance curves. |

## Rng

A 32-bit xorshift random generator. It replaces the C library `rand()` the firmware used, so every board produces the same sequence.

| Member | Description |
|---|---|
| `void seed(uint32_t v)` | Sets the state. 0 is replaced by the default seed. |
| `uint32_t next()` | The next number, 31 bits (0..2^31-1), like `rand()`. |

## Lfo

A quadrature sine oscillator: two multiply-adds per sample, no table and no trig calls, as in the firmware's `lfo.h`.

| Member | Description |
|---|---|
| `void setHz(float hz, float sampleRate)` | Frequency in Hz. Fine for slow LFOs (it drifts slightly from a perfect sine at high frequencies). |
| `void setRaw(float f)` | Sets the firmware's raw coefficient (the step is `2f` radians per sample). |
| `float next()` | Advances one sample and returns the sine output, -1..1. |
| `float r, i, a` | The state (cosine, sine) and the step. Set `r = 1, i = 0` to restart the phase. |
