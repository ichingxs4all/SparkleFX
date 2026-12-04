// Teensy_AudioLibrary - wraps the full effects bus as an AudioStream object
// for the Teensy Audio Library (Teensy 4.x; Teensy 3.6 works with less
// headroom). Patch it like any other effect:
//   source -> AudioEffectSparkle (2 in, 2 out) -> output
//
// The Audio Library runs at 44.1 kHz with 128 sample blocks. The effects
// adapt to that rate; the buffers go in DMAMEM (RAM2) to keep RAM1 free.
#include <Audio.h>
#include <SparkleFX.h>

class AudioEffectSparkle : public AudioStream {
 public:
  AudioEffectSparkle() : AudioStream(2, inputQueue_) {}
  sparkle::FxChain fx;

  bool begin(int16_t* delayBuf, size_t delayLen, int16_t* reverbBuf,
             size_t reverbLen) {
    return fx.begin(AUDIO_SAMPLE_RATE_EXACT, delayBuf, delayLen, reverbBuf,
                    reverbLen);
  }

  void update() override {
    audio_block_t* l = receiveWritable(0);
    audio_block_t* r = receiveWritable(1);
    if (!l || !r) {
      if (l) release(l);
      if (r) release(r);
      return;
    }
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
      io_[2 * i] = l->data[i];
      io_[2 * i + 1] = r->data[i];
    }
    fx.process(io_, AUDIO_BLOCK_SAMPLES);
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
      l->data[i] = io_[2 * i];
      r->data[i] = io_[2 * i + 1];
    }
    transmit(l, 0);
    transmit(r, 1);
    release(l);
    release(r);
  }

 private:
  audio_block_t* inputQueue_[2];
  int16_t io_[AUDIO_BLOCK_SAMPLES * 2];
};

DMAMEM int16_t delayMem[32768];
DMAMEM int16_t reverbMem[32768];

AudioSynthWaveform osc;
AudioEffectEnvelope envL;
AudioEffectSparkle sparkleFx;
AudioOutputI2S out;
AudioControlSGTL5000 codec;
AudioConnection c1(osc, envL);
AudioConnection c2(envL, 0, sparkleFx, 0);
AudioConnection c3(envL, 0, sparkleFx, 1);
AudioConnection c4(sparkleFx, 0, out, 0);
AudioConnection c5(sparkleFx, 1, out, 1);

void setup() {
  AudioMemory(16);
  codec.enable();
  codec.volume(0.5f);
  osc.begin(0.3f, 220.f, WAVEFORM_SAWTOOTH);
  envL.attack(2.f);
  envL.decay(300.f);
  envL.sustain(0.f);
  sparkleFx.begin(delayMem, 32768, reverbMem, 32768);
  sparkleFx.fx.setDelaySend(0.5f);
  sparkleFx.fx.setReverbSend(0.5f);
  sparkleFx.fx.setReverbShimmer(0.5f);
}

void loop() {
  static const float notes[] = {220.f, 261.63f, 329.63f, 392.f};
  osc.frequency(notes[random(4)]);
  envL.noteOn();
  delay(400);
}
