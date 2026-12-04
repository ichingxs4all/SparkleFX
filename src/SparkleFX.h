// SparkleFX - audio effects ported from the Plinky synth firmware.
// https://github.com/plinkysynth/plinky_public (original, MIT License)
//
// Include this header to get everything:
//   sparkle::FxChain             the whole Plinky effects bus
//   sparkle::TapeDelay           wobbly stereo delay with a second tap
//   sparkle::ShimmerReverb       plate reverb with octave-up shimmer
//   sparkle::HighPass            stereo 12 dB/oct high-pass
//   sparkle::saturate()          tanh-style soft saturator
//   sparkle::AutoLevel           peak-tracking level control
//   sparkle::widthToMidSide()    stereo width
//   sparkle::ResonantLowPassGate voice filter with drive and noise
//   sparkle::LowPassGate         1-pole low-pass gate
#pragma once

#include "sparkle/Common.h"
#include "sparkle/Saturator.h"
#include "sparkle/HighPass.h"
#include "sparkle/Mixer.h"
#include "sparkle/TapeDelay.h"
#include "sparkle/ShimmerReverb.h"
#include "sparkle/VoiceFilter.h"
#include "sparkle/FxChain.h"
