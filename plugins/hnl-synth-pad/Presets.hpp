// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Factory presets: see common/Presets.hpp for how they work.
#pragma once

#include "../../common/Presets.hpp"
#include "../../common/UserPresets.hpp"
#include "Params.hpp"

namespace presets {

using hnl::Preset;
using hnl::PresetValue;

// "Default" is the warm, wide pad the instrument was first fitted to: every parameter at its default.

static const PresetValue kDarkAndStill[] = {
    {kCutoff, 450}, {kMotion, 0}, {kSweep, 0}, {kAttack, 900}, {kRelease, 4000}, {kReverb, 35},
};
static const PresetValue kBrightStrings[] = {
    {kCutoff, 4500}, {kMotion, 15}, {kSweep, 15}, {kDetune, 14}, {kAttack, 220}, {kRelease, 1400},
    {kEnsemble, 90}, {kWidth, 65}, {kLowCut, 120}, {kVelocity, 45},
};
static const PresetValue kSlowSwell[] = {
    {kCutoff, 2400}, {kSweep, 85}, {kMotion, 25}, {kAttack, 3500}, {kRelease, 6000}, {kReverb, 45},
};
static const PresetValue kHollow[] = {
    {kShape, 100}, {kSlope, 1}, {kCutoff, 1100}, {kResonance, 40}, {kMotion, 35}, {kRate, 0.1f},
    {kDetune, 9}, {kReverb, 35},
};
static const PresetValue kGlass[] = {
    {kShape, 60}, {kCutoff, 3200}, {kResonance, 30}, {kSweep, -40}, {kMotion, 20}, {kAttack, 60},
    {kRelease, 2500}, {kOctave, 3}, {kLowCut, 250}, {kReverb, 40},
};
static const PresetValue kSubBed[] = {
    {kSub, 70}, {kLowCut, 30}, {kSlope, 1}, {kCutoff, 420}, {kMotion, 30}, {kWidth, 60}, {kOctave, 1},
    {kDetune, 8}, {kAttack, 800},
};
static const PresetValue kSweeper[] = {
    {kSlope, 1}, {kCutoff, 900}, {kResonance, 60}, {kMotion, 100}, {kRate, 0.12f}, {kSweep, 0},
};
static const PresetValue kShimmer[] = {
    {kCutoff, 2000}, {kResonance, 25}, {kMotion, 30}, {kRate, 4.5f}, {kDetune, 16}, {kEnsemble, 80},
};
static const PresetValue kChordStabs[] = {
    {kAttack, 15}, {kRelease, 450}, {kSweep, -50}, {kCutoff, 1800}, {kMotion, 0}, {kReverb, 15},
    {kVelocity, 60}, {kSlope, 1},
};
static const PresetValue kWideEnsemble[] = {
    {kEnsemble, 100}, {kWidth, 100}, {kDetune, 18}, {kCutoff, 1600}, {kMotion, 35},
};
static const PresetValue kMonoAndDry[] = {
    {kWidth, 0}, {kEnsemble, 0}, {kReverb, 0}, {kMotion, 0}, {kCutoff, 1400},
};

static const Preset kAll[] = {
    {"Default", nullptr, 0},
    HNL_PRESET("Dark and Still", kDarkAndStill),
    HNL_PRESET("Bright Strings", kBrightStrings),
    HNL_PRESET("Slow Swell", kSlowSwell),
    HNL_PRESET("Hollow", kHollow),
    HNL_PRESET("Glass", kGlass),
    HNL_PRESET("Sub Bed", kSubBed),
    HNL_PRESET("Sweeper", kSweeper),
    HNL_PRESET("Shimmer", kShimmer),
    HNL_PRESET("Chord Stabs", kChordStabs),
    HNL_PRESET("Wide Ensemble", kWideEnsemble),
    HNL_PRESET("Mono and Dry", kMonoAndDry),
};

static const int kCount = static_cast<int>(sizeof(kAll) / sizeof(kAll[0]));

/** Volume and tuning belong to the song, not to the sound, and the wheels to the playing: presets leave them alone. */
inline bool inPreset(uint32_t id) { return id != kVolume && id != kTune && id != kBend && id != kWheel; }

/** The value a preset gives to an input parameter. */
inline float value(int preset, uint32_t id) { return hnl::presetValue(kAll[preset], id, kParams[id].def); }

/** The factory presets followed by the ones the user saved (common/UserPresets.hpp). */
inline hnl::PresetList list() {
    return hnl::PresetList("HNL Synth Pad", kAll, kCount, kInputParamCount, [](uint32_t id) {
        const ParamInfo& p = kParams[id];
        return hnl::PresetParam{p.symbol, p.min, p.max, p.def};
    }, inPreset);
}

} // namespace presets
