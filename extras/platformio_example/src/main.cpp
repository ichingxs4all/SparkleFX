// FxChainBenchmark - runs the whole effects bus on a synthetic plucked
// melody and prints how much CPU it takes. Works on any 32-bit board with
// about 100 KB of free RAM (ESP32, RP2040/RP2350, Teensy 3.6/4.x, STM32F4,
// SAMD51...). No audio hardware needed.
#include <Arduino.h>
#include <SparkleFX.h>

using namespace sparkle;

const float kSampleRate = 32000.f;  // what Plinky runs at
const int kFrames = 64;

FxChain fx;
ResonantLowPassGate voice;
int16_t block[kFrames * 2];

float phase = 0.f, freq = 220.f, env = 0.f;
uint32_t sampleCount = 0;

void renderVoice() {
  for (int i = 0; i < kFrames; ++i) {
    if ((sampleCount++ % 8000) == 0) {  // a new note 4 times a second
      static const float notes[] = {220.f, 261.63f, 329.63f, 392.f, 440.f};
      freq = notes[random(5)];
      env = 1.f;
    }
    phase += freq / kSampleRate;
    if (phase >= 1.f) phase -= 1.f;
    int16_t saw = (int16_t)((2.f * phase - 1.f) * 32767.f);
    int16_t y = voice.process16(saw, env * 0.6f);
    env *= 0.9997f;
    block[2 * i] = y;
    block[2 * i + 1] = y;
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  if (!fx.begin(kSampleRate)) {
    Serial.println("Not enough RAM for the delay and reverb buffers.");
    while (true) delay(1000);
  }
  fx.setDelaySend(0.5f);
  fx.setDelayTime(-0.5f);  // tempo synced
  fx.setTempo(110.f);
  fx.setReverbSend(0.5f);
  fx.setReverbShimmer(0.5f);
  voice.setDrive(0.4f);
  voice.setResonance(0.3f);
  Serial.println("SparkleFX benchmark");
}

void loop() {
  const int kBlocks = 500;  // 1 second of audio at 32 kHz
  uint32_t busy = 0;
  int32_t peak = 0;
  for (int b = 0; b < kBlocks; ++b) {
    renderVoice();
    uint32_t t0 = micros();
    fx.process(block, kFrames);
    busy += micros() - t0;
    for (int i = 0; i < kFrames * 2; ++i) peak = max(peak, (int32_t)abs(block[i]));
  }
  float audioSeconds = kBlocks * kFrames / kSampleRate;
  Serial.print("FX CPU load: ");
  Serial.print(100.f * busy / (audioSeconds * 1e6f), 1);
  Serial.print(" %   output peak: ");
  Serial.println(peak);
}
