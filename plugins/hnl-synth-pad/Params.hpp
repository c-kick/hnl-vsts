// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Parameter table shared by the plugin and its UI.
#pragma once

#include <cmath>
#include <cstdint>

enum ParamId : uint32_t {
    kVolume, kShape, kDetune, kSub, kCutoff, kResonance, kSweep, kMotion, kRate, kLowCut,
    kAttack, kRelease, kVelocity, kEnsemble, kWidth, kReverb, kTune, kOctave, kSlope,
    kBend, kWheel, // added in 0.2.0: the two wheels beside the keys
    // New parameters go here, at the end of the inputs: hosts store automation by index.
    kInputParamCount,

    // Meters (plugin -> UI/host). The last two: where the wheels stand, moved from the window or by MIDI.
    kMeterOutL = kInputParamCount, kMeterOutR, kMeterVoices, kMeterBend, kMeterWheel,
    kParamCount
};

enum ParamKind { kLinear, kLog, kToggle, kChoice, kMeter };

static const char* const kOctaveNames[] = {"-2", "-1", "0", "+1", "+2"};
static const char* const kSlopeNames[] = {"12 dB", "24 dB"};

struct ParamInfo {
    const char* name;
    const char* symbol;
    const char* unit;
    float min, max, def;
    ParamKind kind;
    const char* const* choices; // for kChoice: max + 1 names
};

static const ParamInfo kParams[kParamCount] = {
    {"Volume", "volume", "dB", -24.f, 12.f, 0.f, kLinear, nullptr},
    {"Shape", "shape", "%", 0.f, 100.f, 0.f, kLinear, nullptr},
    {"Detune", "detune", "cents", 0.f, 50.f, 12.f, kLinear, nullptr},
    {"Sub", "sub", "%", 0.f, 100.f, 0.f, kLinear, nullptr},
    {"Cutoff", "cutoff", "Hz", 60.f, 16000.f, 1000.f, kLog, nullptr},
    {"Resonance", "resonance", "%", 0.f, 100.f, 15.f, kLinear, nullptr},
    {"Sweep", "sweep", "%", -100.f, 100.f, 30.f, kLinear, nullptr},
    {"Motion", "motion", "%", 0.f, 100.f, 60.f, kLinear, nullptr},
    {"Rate", "rate", "Hz", 0.01f, 10.f, 0.04f, kLog, nullptr},
    {"Low Cut", "low_cut", "Hz", 20.f, 1000.f, 150.f, kLog, nullptr},
    {"Attack", "attack", "ms", 5.f, 10000.f, 500.f, kLog, nullptr},
    {"Release", "release", "ms", 50.f, 15000.f, 3000.f, kLog, nullptr},
    {"Velocity", "velocity", "%", 0.f, 100.f, 30.f, kLinear, nullptr},
    {"Ensemble", "ensemble", "%", 0.f, 100.f, 60.f, kLinear, nullptr},
    {"Width", "width", "%", 0.f, 100.f, 80.f, kLinear, nullptr},
    {"Reverb", "reverb", "%", 0.f, 100.f, 25.f, kLinear, nullptr},
    {"Tune", "tune", "cents", -100.f, 100.f, 0.f, kLinear, nullptr},
    {"Octave", "octave", "", 0.f, 4.f, 2.f, kChoice, kOctaveNames},
    {"Slope", "slope", "", 0.f, 1.f, 0.f, kChoice, kSlopeNames},
    {"Pitch Bend", "pitch_bend", "%", -100.f, 100.f, 0.f, kLinear, nullptr},
    {"Mod Wheel", "mod_wheel", "%", 0.f, 100.f, 0.f, kLinear, nullptr},

    {"Output Peak Left", "meter_out_l", "dB", -100.f, 24.f, -100.f, kMeter, nullptr},
    {"Output Peak Right", "meter_out_r", "dB", -100.f, 24.f, -100.f, kMeter, nullptr},
    {"Voices", "meter_voices", "", 0.f, 16.f, 0.f, kMeter, nullptr},
    {"Pitch Wheel Position", "meter_bend", "%", -100.f, 100.f, 0.f, kMeter, nullptr},
    {"Mod Wheel Position", "meter_wheel", "%", 0.f, 100.f, 0.f, kMeter, nullptr},
};

/** Knob position 0..1 for a parameter value. */
inline float paramToNorm(uint32_t id, float value) {
    const ParamInfo& p = kParams[id];
    if (p.kind == kLog) return std::log(value / p.min) / std::log(p.max / p.min);
    return (value - p.min) / (p.max - p.min);
}

/** Parameter value for a knob position 0..1. */
inline float normToParam(uint32_t id, float norm) {
    const ParamInfo& p = kParams[id];
    norm = norm < 0.f ? 0.f : (norm > 1.f ? 1.f : norm);
    if (p.kind == kLog) return p.min * std::pow(p.max / p.min, norm);
    return p.min + norm * (p.max - p.min);
}
