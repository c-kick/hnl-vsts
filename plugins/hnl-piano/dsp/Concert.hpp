// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// The recordings behind the Concert Grand: five layers of 88 keys as MP3 and the response of a
// concert hall, all files under concert/ (see SOURCES.md there), compiled into the plugin by
// ConcertData.cpp. That file hands them over when the plugin is loaded. A program built without it
// has no Concert Grand: the piano then keeps the voice it had.
//
// A layer is decoded key by key, so loading never holds more than one key of each in full.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "ConcertMap.hpp"
#include "ConcertTrim.hpp"

namespace hnl {
namespace concert {

/** Decodes an MP3 from its start, a frame at a time. Implemented in ConcertData.cpp. */
class Mp3 {
public:
    virtual ~Mp3() = default;
    /** Appends the next frame to left and right. False at the end. */
    virtual bool next(std::vector<float>& left, std::vector<float>& right) = 0;
};

struct Files {
    struct File { const unsigned char* data = nullptr; size_t size = 0; };
    File layer[kLayers], hall;
    Mp3* (*open)(const File&) = nullptr;
};

inline Files& files() {
    static Files f;
    return f;
}
inline bool available() { return files().open != nullptr; }

constexpr double kRecordedRate = 48000.0, kStoredRate = 32000.0;

/** The recordings fade out over their last 0.6 s. Before that, a note that still sounds goes back, over this many seconds. */
constexpr double kFadeOut = 0.6, kRoundFade = 0.15;

/** What a side of a recording is multiplied by, so that the keys lie evenly from left to right and the layers join in level. */
inline double trim(int layer, int key, int side) { return std::pow(10.0, kTrim[layer][key][side] / 2000.0); }

/**
 * From 48 to 32 kHz. The engine reads its waves with a cubic curve through four samples, which takes
 * off some of the top (3 dB at about 11 kHz). That loss is made good here, so a key sounds as recorded.
 */
class Resampler {
public:
    static constexpr int kHalf = 24; // recorded samples to either side

    Resampler() {
        constexpr int kSteps = 400;
        constexpr double kTop = 15000.0, pi = 3.14159265358979323846;
        std::vector<double> lift(kSteps + 1);
        for (int j = 0; j <= kSteps; ++j) {
            // The response of the engine's curve at this frequency, from its shape over two samples to either side.
            const double w = 2.0 * pi * kTop * j / kSteps / kStoredRate;
            double sum = 0.5; // half of the middle value, 1
            for (int i = 1; i < 2000; ++i) {
                const double x = i * 0.001;
                sum += (x < 1.0 ? (1.5 * x - 2.5) * x * x + 1.0 : ((-0.5 * x + 2.5) * x - 4.0) * x + 2.0) * std::cos(w * x);
            }
            lift[j] = std::min(2.5, 1.0 / std::max(0.1, 2.0 * 0.001 * sum));
        }
        for (int phase = 0; phase < 2; ++phase)
            for (int i = 0; i < 2 * kHalf; ++i) {
                const double t = (i - (kHalf - 1) - 0.5 * phase); // in recorded samples
                double sum = 0.0;
                for (int j = 0; j <= kSteps; ++j)
                    sum += (j == 0 || j == kSteps ? 0.5 : 1.0) * lift[j] * std::cos(2.0 * pi * kTop * j / kSteps * t / kRecordedRate);
                const double x = t / kHalf, window = x * x < 1.0 ? 0.42 + 0.5 * std::cos(pi * x) + 0.08 * std::cos(2.0 * pi * x) : 0.0;
                taps_[phase][i] = static_cast<float>(2.0 * kTop / kSteps / kRecordedRate * sum * window);
            }
    }

    /** `in` must have kHalf samples before `from`; what lies beyond its end counts as silence. */
    void run(const std::vector<float>& in, size_t from, int count, std::vector<float>& out) const {
        out.assign(static_cast<size_t>(count), 0.0f);
        for (int n = 0; n < count; ++n) {
            const size_t at = from + static_cast<size_t>(n) * 3 / 2 - (kHalf - 1);
            if (at + 2 * kHalf > in.size()) break;
            const float* const x = in.data() + at;
            const float* const h = taps_[n & 1];
            float sum = 0.0f;
            for (int i = 0; i < 2 * kHalf; ++i) sum += x[i] * h[i];
            out[static_cast<size_t>(n)] = sum;
        }
    }

private:
    float taps_[2][2 * kHalf];
};

/** The layer whose touch is nearest to this velocity. */
inline int layerFor(double velocity) {
    int best = 0;
    for (int i = 1; i < kLayers; ++i)
        if (std::fabs(kLayerVelocity[i] - velocity) < std::fabs(kLayerVelocity[best] - velocity)) best = i;
    return best;
}

/** What a layer's recording is multiplied by to sound at the level of `velocity` (1 to 127). */
inline double gainFor(int layer, int key, double velocity) {
    const double v = velocity < 1.0 ? 1.0 : (velocity > 127.0 ? 127.0 : velocity);
    const int at = v >= 127.0 ? 125 : static_cast<int>(v) - 1;
    const double f = v - 1.0 - at;
    const double db = 0.01 * (kLevel[key][at] + f * (kLevel[key][at + 1] - kLevel[key][at]) - kLevel[key][kLayerVelocity[layer] - 1]);
    return kGain[layer][key] * std::pow(10.0, db / 20.0);
}

} // namespace concert
} // namespace hnl
