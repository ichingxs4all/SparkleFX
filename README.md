# SparkleFX

The audio effects of the [Plinky](https://github.com/plinkysynth/plinky_public) synth, ported from its firmware into a library for **Arduino** and **PlatformIO**.

> SparkleFX is an independent port. It is not made, endorsed or supported by the Plinky team, so please don't ask them about it. It has its own name because the Plinky author asks derived works not to use the Plinky name (see [LICENSE](LICENSE)).

## Documentation

The full guide and API reference are in [docs/](docs/README.md): [getting started](docs/getting-started.md), [FxChain](docs/fxchain.md), [effects](docs/effects.md), [voice filters](docs/voice-filters.md), [utilities](docs/utilities.md) and [internals](docs/internals.md).

## What's in it

| Class / function | What it is | Plinky parameters it covers |
|---|---|---|
| `sparkle::FxChain` | The whole effects bus in one object, wired exactly as in the firmware | all of the below |
| `sparkle::ShimmerReverb` | Plate reverb (Griesinger/Dattorro style loop) with octave-up shimmer and LFO wobble | Reverb Send, Time, Shimmer, Wobble |
| `sparkle::TapeDelay` | Stereo delay with tempo sync, a second tap for the right side, saturating feedback and random wow/flutter | Delay Send, Time, Feedback, Wobble, 2nd Tap |
| `sparkle::saturate()` | tanh soft clipper with a touch of even harmonics (gain 2 at low level) | the drive stage on the synth bus |
| `sparkle::HighPass` | Stereo 12 dB/oct zero-delay-feedback state variable high-pass | High Pass |
| `sparkle::AutoLevel` | Peak-tracking level control ("compressor") | Synth Level |
| `sparkle::widthToMidSide()`, `midSideScale()` | Mid/side stereo width | Stereo Width |
| `sparkle::ResonantLowPassGate` | The oscillator voice filter: 2-pole resonant low-pass gate with drive and noise | Distort, Resonance, Noise |
| `sparkle::LowPassGate` | The sampler voice 1-pole low-pass gate | Distort, Noise |

Not included, because they are instruments or controls rather than effects: the oscillators, the granular sampler, envelopes, LFOs, arpeggiator and sequencer.

## How faithful is it?

At 32 kHz (Plinky's rate) the reverb and the whole effects bus produce **bit-identical output** to the original firmware code, checked by compiling the firmware's own functions next to the library and comparing them sample by sample (for the bus, with the same saturator table on both sides). The only intentional differences:

- The saturator uses a 2 KB table with interpolation instead of the original 128 KB table. It is within 1 LSB of the original; on a full mix with delay and reverb feedback the difference stays more than 60 dB below the signal.
- Where the original 16-bit mix could wrap around on overload, this port clips instead.
- The firmware's `rand()` is replaced by a small built-in generator so every board behaves the same.

At other sample rates the reverb loop lengths, LFO speeds, delay wobble and high-pass cutoff are rescaled so it sounds the same.

## Requirements

A 32-bit board with an FPU is best. Memory for the full `FxChain`:

| Sample rate | Delay buffer | Reverb buffer | Total |
|---|---|---|---|
| 32 kHz | 64 KB (2.0 s) | 32 KB | 96 KB |
| 44.1 / 48 kHz | 64 KB (1.5 / 1.4 s) | 64 KB | 128 KB |

Good fits: Teensy 4.x, ESP32 / ESP32-S3, Raspberry Pi Pico 2 (RP2350), STM32F4/F7/H7, SAMD51. The RP2040 works but has no FPU, so overclock it or use a lower rate. 8-bit AVR boards and the UNO R4 do not have enough RAM for the delay and reverb, though the saturator, filters and low-pass gates run anywhere.

You can pass your own buffers to `begin()`, for example in PSRAM on an ESP32 or `DMAMEM` on a Teensy, and use a smaller delay buffer (any power of two from 1024 samples).

## Quick start

```cpp
#include <SparkleFX.h>

sparkle::FxChain fx;
int16_t block[64 * 2];  // interleaved stereo

void setup() {
  fx.begin(32000);           // allocates the buffers
  fx.setReverbSend(0.5f);    // 0..1, like the Plinky UI / 100
  fx.setReverbShimmer(0.4f);
  fx.setDelaySend(0.3f);
  fx.setDelayTime(-0.5f);    // negative = synced to tempo
  fx.setTempo(120);
}

void loop() {
  // ... fill block with your synth ...
  fx.process(block, 64);     // in place
  // ... send block to your DAC ...
}
```

There is also `processFloat(inL, inR, outL, outR, frames)` for float audio in -1..1.

### Parameters

All setters take the Plinky UI value divided by 100: 0..1, or -1..1 for the signed ones. Defaults are Plinky's init patch.

| Setter | Range | Default |
|---|---|---|
| `setSynthLevel` | 0..1 | 0.5 |
| `setStereoWidth` | -1..1 (0 mono, 0.5 as is, 1 very wide) | 0.4375 |
| `setWetDry` | -1 (dry) .. 1 (wet) | 0 |
| `setHighPass` | 0..1 | 0 |
| `setInputLevel`, `setInputWetDry` | for the optional audio input | 0.5, 0 |
| `setDelaySend` | 0..1 | 0 |
| `setDelayTime` | -1..0 synced (1/32 to 1 bar), 0..1 free | 0.4375 |
| `setDelayFeedback`, `setDelayWobble`, `setDelayRatio` | 0..1 | 0.5, 0.25, 1 |
| `setTempo` | BPM | 120 |
| `setReverbSend`, `setReverbTime`, `setReverbShimmer`, `setReverbWobble` | 0..1 | 0.25, 0.5, 0.25, 0.25 |

## Examples

- **FxChainBenchmark**: runs the bus on a synthetic melody and prints the CPU load. Any 32-bit board.
- **SingleEffects**: the delay, reverb, saturator and high-pass on their own at 44.1 kHz.
- **ESP32_I2S**: a plucked synth through the bus to an I2S DAC (ESP32 core 3.x).
- **RP2040_I2S**: the same on a Pico / Pico 2 (arduino-pico core).
- **Teensy_AudioLibrary**: an `AudioStream` wrapper to patch the bus into the Teensy Audio Library.
- **extras/platformio_example**: a PlatformIO project for ESP32, Teensy 4.1 and Pico 2.
- **extras/reference_check**: `run.sh /path/to/plinky_public` rebuilds the bit-exact comparison against the original firmware code.
- **extras/host_test**: a desktop test that renders WAV files and checks the effects. Run it with
  `c++ -std=c++11 -O2 -Isrc extras/host_test/host_test.cpp src/sparkle/*.cpp -o host_test && ./host_test`

## Installing

- **Arduino IDE**: copy this folder into your `Arduino/libraries` folder, or use Sketch > Include Library > Add .ZIP Library.
- **PlatformIO**: `lib_deps = https://github.com/ichingxs4all/SparkleFX.git`, or `lib_deps = symlink:///path/to/plinky_fxlib` for a local copy.

## License

MIT, like the Plinky software it comes from. See [LICENSE](LICENSE). Original DSP code by Alex Evans (mmalex).
