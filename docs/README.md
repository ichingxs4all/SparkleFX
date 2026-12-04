# SparkleFX documentation

SparkleFX is a port of the audio effects in the open-source Plinky synth firmware to a C++ library for Arduino and PlatformIO.

| Page | What it covers |
|---|---|
| [Getting started](getting-started.md) | Installing, the first sketch, audio formats, sample rates, memory, notes for each board |
| [FxChain](fxchain.md) | The whole effects bus: signal flow, every method and parameter, with the real values each knob produces |
| [Effects](effects.md) | `TapeDelay`, `ShimmerReverb`, `HighPass`, `saturate()`, `AutoLevel`, stereo width, used on their own |
| [Voice filters](voice-filters.md) | `ResonantLowPassGate`, `LowPassGate` and `VoiceDrive`, the per-voice drive, noise and low-pass gates |
| [Utilities](utilities.md) | The helpers in `Common.h`: parameter conversion, clipping, interpolation, random numbers, LFO |
| [Internals](internals.md) | Number formats, how faithful the port is, how it was verified, the differences from the firmware |

## Conventions used throughout

- **Namespace.** Everything is in `namespace sparkle`. Include `<SparkleFX.h>` to get all of it.
- **Samples.** Audio is signed 16 bit (`int16_t`, -32768..32767) unless a function says it takes floats. Stereo buffers are interleaved: L, R, L, R...
- **Parameters.** Setters take the Plinky UI value divided by 100: `0..1`, or `-1..1` for parameters that are signed on Plinky. Values outside the range are clamped.
- **Wet and dry.** The individual effects (`TapeDelay`, `ShimmerReverb`) return only the wet signal; you mix it with the dry signal yourself. `FxChain` does the mixing for you.
- **Rates.** "Reference rate" means 32 kHz, the rate Plinky runs its synth at. Plinky runs the delay and reverb at half that, 16 kHz.
- **Measured values.** Tables of times, frequencies and decays on these pages were computed from the library code itself, not copied from the Plinky manual.
