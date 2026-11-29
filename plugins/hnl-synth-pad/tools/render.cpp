// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Plays a few slow chords through the pad engine and writes them as a WAV file (48 kHz, 16 bit, stereo), to hear a
// sound without a DAW:
//   g++ -std=c++17 -O3 -ffast-math -I. -o ../../build/pad_render tools/render.cpp
//   ../../build/pad_render out.wav [preset name] [symbol=value ...]
// The preset is one of the factory presets ("Default" when none is named); symbol=value sets a parameter on top
// of it, by the symbol it has in Params.hpp (cutoff=400, motion=0).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../dsp/Pad.hpp"
#include "../Presets.hpp"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s out.wav [preset name] [symbol=value ...]\n", argv[0]);
        return 1;
    }
    float v[kInputParamCount];
    for (uint32_t id = 0; id < kInputParamCount; ++id) v[id] = kParams[id].def;
    for (int a = 2; a < argc; ++a) {
        const std::string arg = argv[a];
        const size_t eq = arg.find('=');
        bool known = false;
        if (eq == std::string::npos) {
            for (int i = 0; i < presets::kCount; ++i)
                if (arg == presets::kAll[i].name) {
                    for (uint32_t id = 0; id < kInputParamCount; ++id) v[id] = presets::value(i, id);
                    known = true;
                }
        } else {
            for (uint32_t id = 0; id < kInputParamCount; ++id)
                if (arg.substr(0, eq) == kParams[id].symbol) {
                    v[id] = std::clamp(static_cast<float>(std::atof(arg.c_str() + eq + 1)), kParams[id].min, kParams[id].max);
                    known = true;
                }
        }
        if (!known) {
            std::fprintf(stderr, "neither a preset nor a parameter: %s\n", argv[a]);
            return 1;
        }
    }
    hnl::PadParams p;
    p.volume = v[kVolume]; p.shape = v[kShape]; p.detune = v[kDetune]; p.sub = v[kSub]; p.cutoff = v[kCutoff];
    p.resonance = v[kResonance]; p.sweep = v[kSweep]; p.motion = v[kMotion]; p.rate = v[kRate]; p.lowCut = v[kLowCut];
    p.attack = v[kAttack]; p.release = v[kRelease]; p.velocity = v[kVelocity]; p.ensemble = v[kEnsemble];
    p.width = v[kWidth]; p.reverb = v[kReverb]; p.tune = v[kTune];
    p.octave = static_cast<int>(v[kOctave]) - 2;
    p.slope = static_cast<int>(v[kSlope]);

    // The chords of the recording the first sound was fitted to, eight seconds each, then the tail.
    static const std::vector<std::vector<int>> kChords = {
        {45, 52, 55, 57, 61, 64}, {45, 55, 59, 64, 66}, {45, 55, 59, 65, 67}, {45, 57, 60, 64, 67},
        {50, 57, 62, 65, 69}, {45, 52, 57, 61, 64, 69},
    };
    const double fs = 48000.0, each = 8.0, tail = 10.0;
    hnl::Pad pad;
    pad.prepare(fs);
    pad.setParams(p);
    pad.reset();
    const size_t total = static_cast<size_t>((kChords.size() * each + tail) * fs), perChord = static_cast<size_t>(each * fs);
    std::vector<float> l(total), r(total);
    for (size_t at = 0; at < total; at += 64) {
        const size_t chord = at / perChord;
        if (at % perChord < 64 && chord <= kChords.size()) {
            if (chord > 0) for (int key : kChords[chord - 1]) pad.noteOff(key);
            if (chord < kChords.size()) for (int key : kChords[chord]) pad.noteOn(key, 90);
        }
        pad.process(&l[at], &r[at], static_cast<int>(std::min<size_t>(64, total - at)));
    }

    FILE* const f = std::fopen(argv[1], "wb");
    if (f == nullptr) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    const uint32_t bytes = static_cast<uint32_t>(total * 4), riff = 36 + bytes, fmt = 16, rate = 48000, perSecond = 192000;
    const uint16_t pcm = 1, channels = 2, align = 4, bits = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&fmt, 4, 1, f);
    std::fwrite(&pcm, 2, 1, f); std::fwrite(&channels, 2, 1, f); std::fwrite(&rate, 4, 1, f); std::fwrite(&perSecond, 4, 1, f);
    std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f);
    float peak = 0.0f;
    for (size_t i = 0; i < total; ++i) {
        peak = std::max(peak, std::max(std::fabs(l[i]), std::fabs(r[i])));
        const int16_t s[2] = {static_cast<int16_t>(std::lrint(std::clamp(l[i], -1.0f, 1.0f) * 32767.0f)),
                              static_cast<int16_t>(std::lrint(std::clamp(r[i], -1.0f, 1.0f) * 32767.0f))};
        std::fwrite(s, 2, 2, f);
    }
    std::fclose(f);
    std::printf("%s: %.0f seconds, peak %.2f\n", argv[1], total / fs, peak);
    return 0;
}
