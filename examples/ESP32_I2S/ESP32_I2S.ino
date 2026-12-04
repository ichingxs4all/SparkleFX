// ESP32_I2S - a little plucked synth through the full effects bus, out of an
// I2S DAC such as a PCM5102A or MAX98357A. Needs the ESP32 Arduino core 3.x
// or later (ESP_I2S.h).
//
// Wiring (change the pins below to suit your board):
//   BCK -> GPIO 26, LRCK/WS -> GPIO 25, DIN -> GPIO 22
#include <ESP_I2S.h>
#include <SparkleFX.h>

using namespace sparkle;

const int kBclk = 26, kWs = 25, kDout = 22;
const uint32_t kRate = 32000;
const int kFrames = 64;

I2SClass i2s;
FxChain fx;
ResonantLowPassGate voice;
int16_t block[kFrames * 2];
float phase = 0.f, freq = 220.f, env = 0.f;
uint32_t t = 0;

void setup() {
  Serial.begin(115200);
  i2s.setPins(kBclk, kWs, kDout);
  if (!i2s.begin(I2S_MODE_STD, kRate, I2S_DATA_BIT_WIDTH_16BIT,
                 I2S_SLOT_MODE_STEREO)) {
    Serial.println("I2S init failed");
  }
  if (!fx.begin(kRate)) Serial.println("FX buffers did not fit in RAM");
  fx.setDelaySend(0.4f);
  fx.setDelayTime(-0.6f);
  fx.setTempo(96.f);
  fx.setReverbSend(0.5f);
  fx.setReverbTime(0.7f);
  fx.setReverbShimmer(0.4f);
  voice.setResonance(0.4f);
  voice.setDrive(0.6f);
}

void loop() {
  for (int i = 0; i < kFrames; ++i) {
    if (t++ % 12000 == 0) {
      static const float notes[] = {196.f, 233.08f, 261.63f, 293.66f, 349.23f};
      freq = notes[random(5)];
      env = 1.f;
    }
    phase += freq / kRate;
    if (phase >= 1.f) phase -= 1.f;
    int16_t y = voice.process16((int16_t)((2.f * phase - 1.f) * 32767.f), env * 0.6f);
    env *= 0.99975f;
    block[2 * i] = block[2 * i + 1] = y;
  }
  fx.process(block, kFrames);
  i2s.write((uint8_t*)block, sizeof(block));  // blocks until there is room
}
