// RP2040_I2S - the full effects bus out of an I2S DAC on a Raspberry Pi
// Pico / Pico 2, using the Earle Philhower arduino-pico core.
//
// The RP2350 (Pico 2) has a hardware FPU and runs this easily. The RP2040
// does floating point in software: overclock it (Tools > CPU Speed, 250 MHz
// or more) or lower the sample rate if you hear dropouts.
//
// Wiring: BCK -> GP20, LRCK -> GP21 (always BCK + 1), DIN -> GP22
#include <I2S.h>
#include <SparkleFX.h>

using namespace sparkle;

const uint32_t kRate = 32000;
const int kFrames = 64;

I2S i2s(OUTPUT);
FxChain fx;
ResonantLowPassGate voice;
int16_t block[kFrames * 2];
float phase = 0.f, freq = 220.f, env = 0.f;
uint32_t t = 0;

void setup() {
  i2s.setBCLK(20);
  i2s.setDATA(22);
  i2s.setBitsPerSample(16);
  i2s.begin(kRate);
  fx.begin(kRate);
  fx.setDelaySend(0.4f);
  fx.setReverbSend(0.5f);
  fx.setReverbShimmer(0.5f);
  voice.setResonance(0.3f);
}

void loop() {
  for (int i = 0; i < kFrames; ++i) {
    if (t++ % 16000 == 0) {
      static const float notes[] = {220.f, 246.94f, 277.18f, 329.63f, 369.99f};
      freq = notes[random(5)];
      env = 1.f;
    }
    phase += freq / kRate;
    if (phase >= 1.f) phase -= 1.f;
    int16_t y = voice.process16((int16_t)((2.f * phase - 1.f) * 32767.f), env * 0.6f);
    env *= 0.9998f;
    block[2 * i] = block[2 * i + 1] = y;
  }
  fx.process(block, kFrames);
  for (int i = 0; i < kFrames; ++i) i2s.write16(block[2 * i], block[2 * i + 1]);
}
