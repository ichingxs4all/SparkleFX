# Internals

How the port is put together, how close it is to the firmware, and how that was checked.

## Where each part came from

All of it comes from the Plinky firmware in `plinky_public/sw/Core/Src` (the October 2025 public source).

| SparkleFX | Firmware source |
|---|---|
| `ShimmerReverb` | `Reverb2()` in `plinky.c` |
| `TapeDelay` | the delay part of the "half rate fx" section of `DoAudio()` in `plinky.c` |
| `FxChain` | the whole "half rate fx" section and the high-pass loop before it in `DoAudio()` |
| `HighPass` | the `P_MIXHPF` filter loop in `DoAudio()` |
| `AutoLevel` | the "COMPRESSOR" block in `DoAudio()` |
| `widthToMidSide`, `midSideScale` | the `P_MIX_WIDTH` code in `DoAudio()`, `MIDSIDESCALE` in `audiointrin.h` |
| `saturate()` | `STEREOSIGMOID`, `MONOSIGMOID` and the table in `sigmoid.h` |
| `ResonantLowPassGate`, `LowPassGate`, `VoiceDrive` | the voice render loops in `plinky.c` (oscillator and grain paths) |
| `readInterp`, `sat16` | `LINEARINTERPDL`, `LINEARINTERPRV`, `SATURATE16` in `audiointrin.h` |
| `Lfo` | `lfo.h` |
| `pitchCurve` | the `pitches` table in `tables.h` |

## Number formats

The port keeps the firmware's mix of fixed and floating point, because that is part of the sound and what makes a bit-exact match possible:

- Audio: 16-bit integers. Sums are clipped with `sat16`.
- Parameters: integers where 65536 is 100 %, as Plinky's `param_eval_int()` returns.
- Delay times: 20.12 fixed point (4096 = one sample), so times can glide below a sample.
- Gains inside the delay and reverb: shifts and integer multiplies, e.g. the reverb decay is `acc × fade >> 8` with `fade` 0..250.
- Floats where the firmware uses floats: the high-pass, the auto level, the damping and DC-blocking filters, the LFOs and the voice filters.

The firmware's ARM assembly (`ssat`, `qadd16`, `shadd16`, `smuad`, `pkhbt`) is replaced by plain C++ that gives the same results, so the code builds on any processor.

## Verification

`extras/reference_check/run.sh /path/to/plinky_public` compiles the firmware's own `Reverb2()` and the "half rate fx" block next to the library and feeds both the same signal:

| Test | Result |
|---|---|
| `ShimmerReverb` vs `Reverb2()`, 1 s of noise then 7 s of tail, shimmer and wobble on | identical, 0 of 128,000 samples differ |
| `FxChain` vs the firmware bus, 8 s of synth input (2 s of tones, then tails) plus noise on the audio input, every effect on, same saturator table on both sides | identical, 0 of 256,000 samples differ |
| The same with the firmware's original 128 KB saturator table | largest difference 14 LSB; error power 4.8 × 10⁻⁷ of the signal (63 dB below) |

For these runs the firmware's `rand()` is redirected to the library's `Rng`, and the firmware parameters are set from the same float values. Parameter values that are exact binary fractions (0.25, 0.375, 0.625...) were used, because the firmware quantises parameters to 1/65536 and a value such as 0.2 then differs in the last bit.

`extras/host_test` is a separate desktop test that renders `dry.wav` and `chain_32k.wav` and checks basic behaviour: the saturator's shape, that tails exist and decay, the delay time of an impulse, the 44.1 kHz path and that the high-pass blocks DC.

## Differences from the firmware

| What | Firmware | SparkleFX | Why |
|---|---|---|---|
| Saturator table | 65536 entries, 128 KB | 1025 points with interpolation, 2 KB | Fits small boards. Within 1 LSB. |
| Overload in the mix | some 16-bit sums wrap around | they clip | A wrap-around is a loud click; clipping is the intent. Only happens when the auto level is overdriven. |
| Mid/side maths | 32-bit, can overflow at extreme gains | 64-bit intermediate | Same as above. |
| Random numbers | C library `rand()` shared by everything | one `Rng` per effect | Same results on every board, and repeatable with `seed()`. |
| Noise ramp in the voice filters | linear per 64-sample block | one-pole, about 64 samples | Works without a block structure. |
| Sample rate | 32 kHz only | any; loop lengths, LFOs, wobble and cutoffs are rescaled | Arduino audio often runs at 44.1 or 48 kHz. |
| Delay memory | 32768 samples, fixed | any power of two from 1024 | Lets small boards run a shorter delay. |
| Delay time | Plinky knob only | also `setTimeSeconds()` | Convenience. |
| High-pass | knob only | also `setCutoffHz()` | Convenience. |

Left out on purpose: the oscilloscope and level meters that share the loop in the firmware, and the oscillators, sampler, envelopes, LFOs, arpeggiator and sequencer, which are instrument parts rather than effects.

## Regenerating the saturator table

```bash
python3 tools/gen_sigmoid.py src/sparkle/SigmoidTable.h
```

The script documents the curve. Change it there if you want a different saturation shape.

## License

MIT, inherited from the Plinky software (copyright Alex Evans). The Plinky logo and panel graphics (CC BY-SA) are not part of this library. See `LICENSE` for the full text and the original author's requests about derived works.
