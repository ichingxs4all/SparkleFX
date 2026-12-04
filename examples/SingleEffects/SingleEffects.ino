// SingleEffects - uses the delay, the reverb and the saturator on their own,
// at your own sample rate, instead of the whole FxChain.
//
// The firmware runs the delay and reverb at half rate. Here they run at the
// full 44.1 kHz rate, so the reverb needs a 64 KB buffer (32768 samples) and
// the 32768 sample delay holds about 0.74 s.
#include <SparkleFX.h>

using namespace sparkle;

const float kRate = 44100.f;

TapeDelay echo;
ShimmerReverb verb;
HighPass hpf(kRate);

// 64 KB each. Allocated at run time: on an ESP32 a static array this big
// does not fit the statically allocated RAM segment.
int16_t* delayMem = nullptr;
int16_t* reverbMem = nullptr;

void setup() {
  Serial.begin(115200);
  delayMem = (int16_t*)malloc(32768 * sizeof(int16_t));
  reverbMem = (int16_t*)malloc(32768 * sizeof(int16_t));
  if (!delayMem || !reverbMem) {
    Serial.println("Not enough RAM for 128 KB of effect buffers.");
    while (true) delay(1000);
  }
  echo.begin(delayMem, 32768, kRate);
  echo.setSend(0.6f);
  echo.setTimeSeconds(0.375f);
  echo.setFeedback(0.7f);
  echo.setWobble(0.3f);

  size_t need = ShimmerReverb::bufferSizeFor(kRate);
  if (need > 32768 || !verb.begin(reverbMem, 32768, kRate)) {
    Serial.println("reverb buffer too small");
  }
  verb.setSend(0.8f);
  verb.setTime(0.8f);
  verb.setShimmer(0.7f);

  hpf.setCutoffHz(120.f);
}

// Call this from your audio callback, one stereo sample at a time.
void processSample(int16_t& l, int16_t& r) {
  int16_t dl, dr, rl, rr;
  hpf.process(l, r);
  echo.process(l, r, dl, dr);
  verb.process(sat16(l + dl), sat16(r + dr), rl, rr);
  l = saturate(l + dl + rl);  // soft clip the sum (about 6 dB of drive)
  r = saturate(r + dr + rr);
}

void loop() {
  // Demo: push a click through and print the echoes as they come back.
  static uint32_t n = 0;
  int16_t l = (n % 44100 == 0) ? 12000 : 0, r = l;
  processSample(l, r);
  if (abs(l) > 2000 && (n % 64) == 0) {
    Serial.print(n / kRate, 3);
    Serial.print(" s: ");
    Serial.println(l);
  }
  n++;
}
