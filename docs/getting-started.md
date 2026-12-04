# Getting started

## Installing

**Arduino IDE.** Copy the `plinky_fxlib` folder into your sketchbook's `libraries` folder (on a Mac, `~/Documents/Arduino/libraries`), or zip it and use *Sketch > Include Library > Add .ZIP Library*. Restart the IDE. The examples appear under *File > Examples > SparkleFX*.

**arduino-cli.** Either copy it as above, or point at it when compiling:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 --library ~/Desktop/plinky_fxlib ~/Desktop/plinky_fxlib/examples/FxChainBenchmark
```

**PlatformIO.** In your project's `platformio.ini`:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
lib_deps = symlink:///Users/you/Desktop/plinky_fxlib
```

Or use the GitHub repository: `lib_deps = https://github.com/ichingxs4all/SparkleFX.git`. `extras/platformio_example` is a ready-made project with environments for ESP32, Teensy 4.1 and Pico 2.

**Any other C++ build** (desktop, ESP-IDF, STM32Cube, JUCE plugin...). The library has no Arduino dependency. Add `src/` to the include path and compile `src/sparkle/*.cpp`. It needs C++11.

## The first sketch

```cpp
#include <SparkleFX.h>

sparkle::FxChain fx;
int16_t block[64 * 2];            // 64 stereo frames, interleaved L R L R ...

void setup() {
  Serial.begin(115200);
  if (!fx.begin(32000)) {         // sample rate; allocates about 96 KB
    Serial.println("not enough RAM");
  }
  fx.setReverbSend(0.5f);
  fx.setReverbShimmer(0.4f);
  fx.setDelaySend(0.3f);
  fx.setDelayTime(-0.5f);         // tempo synced
  fx.setTempo(120);
}

void loop() {
  makeSomeSound(block, 64);       // your synth, sampler, ADC...
  fx.process(block, 64);          // processes in place
  sendToDac(block, 64);           // your I2S / DAC output
}
```

`process()` works in place on interleaved `int16_t` stereo. For float audio there is `processFloat(inL, inR, outL, outR, frames)`.

## Audio format and block size

- Interleaved stereo `int16_t`, which is what most I2S drivers want for 16 bit stereo.
- Any block size works. `FxChain` cuts what you give it into blocks of up to 64 frames, which is the block size the Plinky firmware uses, and updates the delay's time and wobble once per 64 frames.
- **Use an even number of frames.** The delay and reverb run at half rate, so `FxChain` works on pairs of frames. An odd trailing frame is left untouched.
- For mono sources, write the same sample to L and R.

## Choosing a sample rate

Plinky runs at 32 kHz, and that is where the library is identical to the original. Other rates work and are rescaled to sound the same:

| Rate | Delay/reverb run at | Reverb buffer | Longest delay with the default 32768-sample buffer |
|---|---|---|---|
| 32 kHz | 16 kHz | 16384 samples (32 KB) | 2.04 s |
| 44.1 kHz | 22.05 kHz | 32768 samples (64 KB) | 1.48 s |
| 48 kHz | 24 kHz | 32768 samples (64 KB) | 1.36 s |

Things that are rescaled with the rate: reverb loop lengths, reverb LFO speeds, reverb wobble depth, delay wobble depth, tempo-synced delay times and the high-pass cutoff. Things that are not: the one-pole smoothing coefficients (delay feedback ramp, auto level attack/release, damping filters). At 44.1 or 48 kHz these run a little faster than on Plinky, which is hard to hear.

## Memory

`FxChain` itself is about 340 bytes. The buffers are the big part:

| Buffer | Size at 32 kHz | Size at 44.1/48 kHz | Who decides |
|---|---|---|---|
| Delay | 64 KB (32768 samples) | 64 KB | you: any power of two from 1024 to 262144 samples |
| Reverb | 32 KB (16384 samples) | 64 KB (32768 samples) | fixed by the rate: `FxChain::recommendedReverbLength(rate)` |

If you pass `nullptr` (the default), `begin()` allocates them with `malloc`. You can also give it your own memory, which is how you put the buffers in external RAM or a special memory region:

```cpp
// ESP32 with PSRAM
int16_t* dl = (int16_t*)ps_malloc(32768 * 2);
int16_t* rv = (int16_t*)ps_malloc(32768 * 2);
fx.begin(44100, dl, 32768, rv, 32768);

// Teensy 4.x: keep RAM1 free for code and the Audio library
DMAMEM int16_t dl[32768];
DMAMEM int16_t rv[32768];
fx.begin(44100, dl, 32768, rv, 32768);

// Smaller delay to save RAM: 8192 samples is 0.5 s at 32 kHz
fx.begin(32000, nullptr, 8192);
```

`begin()` returns `false` if allocation fails or a buffer is not a power of two or too small.

## Notes for each board

Compiled with arduino-cli on 4 Dec 2026. None of them have been run on real hardware yet. Run **FxChainBenchmark** on your board to see the CPU load.

| Board | Status | Notes |
|---|---|---|
| Teensy 4.0 / 4.1 | builds | Plenty of RAM and a fast FPU. Use `DMAMEM` buffers. See the **Teensy_AudioLibrary** example for an `AudioStream` wrapper (44.1 kHz, 128-sample blocks). |
| ESP32 / ESP32-S3 | builds | Two 64 KB `malloc` blocks are fine. Large *static* arrays are not: the ESP32 cannot place 128 KB of global arrays, so allocate at run time or use PSRAM. See **ESP32_I2S** (needs ESP32 core 3.x for `ESP_I2S.h`). |
| Raspberry Pi Pico 2 (RP2350) | builds | Has an FPU. See **RP2040_I2S** (arduino-pico core). |
| Raspberry Pi Pico (RP2040) | builds | No FPU: the high-pass, auto level and damping filters use software floating point. Overclock or use a lower rate if the benchmark shows more than about 70 % load. |
| STM32F4 (e.g. Black Pill F411) | builds | 128 KB of RAM fits the 96 KB needed at 32 kHz with little room left. F405/F446/F7/H7 are easier. |
| Arduino UNO R4 | builds, but not enough RAM for `FxChain` | 32 KB of RAM. `begin()` will return false. The saturator, `HighPass` and the low-pass gates run fine. |
| 8-bit AVR (UNO, Nano, Mega) | not supported | Not enough RAM, and no 32-bit maths. |

## Calling from an audio interrupt or task

- Call `process()` from one place only: your audio callback, I2S task or main loop.
- Calling setters from another task or the main loop while audio runs is fine on 32-bit MCUs. Most setters write a single 32-bit value. `setHighPass()` and the voice-filter setters update two or three related values, so at worst one sample is computed with a mix of old and new coefficients, which you can't hear. A change is picked up at the next sample, or for the delay time and wobble at the next 64-frame block.
- Do not call `begin()` or `reset()` while `process()` may be running.

## Where next

- [FxChain](fxchain.md) for every parameter of the full bus.
- [Effects](effects.md) to build your own chain from the parts.
