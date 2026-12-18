// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Works out plugins/hnl-piano/dsp/ConcertTrim.hpp from the recordings of the Concert Grand: what evens
// out the keys, and where each recording goes round so that a long note does not stop where the recording does.
// Starts from the recordings as they are, whatever the table holds now. See fit.sh.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "../../plugins/hnl-piano/dsp/Piano.hpp"

using namespace hnl;
using concert::kKeys;
using concert::kLayers;

static constexpr double kRate = concert::kStoredRate;
static constexpr double kFadeOut = 0.6; // every recording is faded over its last 0.6 s

static double db(double power) { return 10.0 * std::log10(power + 1e-20); }
static double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
}

struct Sound {
    std::vector<float> side[2];
    int clean = 0; // samples before the fade
};

/** Power as heard over the first `seconds`: the K weighting of ITU-R BS.1770 (a shelf up from 1.5 kHz, less below 60 Hz). */
static double heard(const std::vector<float>& x, double seconds) {
    const auto biquad = [](double b0, double b1, double b2, double a0, double a1, double a2) { return BiquadCoeffs{b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0}; };
    Biquad shelf, low;
    {
        const double k = std::tan(kPi * 1681.97 / kRate), vh = std::pow(10.0, 4.0 / 20.0), vb = std::pow(vh, 0.4997), q = 0.7072;
        shelf.set(biquad(vh + vb * k / q + k * k, 2.0 * (k * k - vh), vh - vb * k / q + k * k, 1.0 + k / q + k * k, 2.0 * (k * k - 1.0), 1.0 - k / q + k * k));
    }
    {
        const double k = std::tan(kPi * 38.135 / kRate), q = 0.5003, a0 = 1.0 + k / q + k * k;
        low.set(BiquadCoeffs{1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0});
    }
    double sum = 0.0;
    const int n = std::min<int>(static_cast<int>(x.size()), static_cast<int>(seconds * kRate));
    for (int i = 0; i < n; ++i) {
        const double y = low.process(shelf.process(x[i]));
        sum += y * y;
    }
    return sum / n;
}

static double power(const Sound& s, int from, int to) {
    double sum = 0.0;
    for (const auto& x : s.side) for (int i = std::max(0, from); i < to; ++i) sum += static_cast<double>(x[i]) * x[i];
    return sum / std::max(1, to - from);
}

/** How fast the late part falls, in dB per second: a line through its level. */
static double fall(const Sound& s) {
    const int step = static_cast<int>(0.1 * kRate);
    double n = 0, sx = 0, sy = 0, xx = 0, xy = 0;
    for (int at = static_cast<int>(0.5 * s.clean); at + step <= s.clean; at += step / 2) {
        const double x = at / kRate, y = db(power(s, at, at + step));
        n += 1; sx += x; sy += y; xx += x * x; xy += x * y;
    }
    return -(n * xy - sx * sy) / (n * xx - sx * sx);
}

/** How alike the stretches of n samples before `a` and `b` are (1: the same but for their level). */
static double alike(const Sound& s, int a, int b, int n, int step) {
    double ab = 0, aa = 1e-20, bb = 1e-20;
    for (const auto& side : s.side)
        for (int i = -n; i < 0; i += step) {
            const double x = side[a + i], y = side[b + i];
            ab += x * y; aa += x * x; bb += y * y;
        }
    return ab / std::sqrt(aa * bb);
}

int main() {
    auto set = std::make_unique<ConcertSet>();
    if (!set->load()) { std::fprintf(stderr, "the recordings cannot be read\n"); return 1; }
    auto sounds = std::make_unique<Sound[][kKeys]>(kLayers);
    for (int l = 0; l < kLayers; ++l)
        for (int k = 0; k < kKeys; ++k) {
            const Wave& w = set->wave[l][k];
            Sound& s = sounds[l][k];
            for (int c = 0; c < 2; ++c) {
                const double undo = w.scale / concert::trim(l, k, c);
                s.side[c].resize(static_cast<size_t>(w.length));
                for (int i = 0; i < w.length; ++i) s.side[c][i] = static_cast<float>(w.data[c][i] * undo);
            }
            s.clean = w.length - static_cast<int>(kFadeOut * kRate);
        }

    // Balance: every key goes to a straight line from the lowest key to the highest, the one that fits the recordings best.
    static double lean[kLayers][kKeys], level[kLayers][kKeys], trims[kLayers][kKeys][2];
    double n = 0, sx = 0, sy = 0, xx = 0, xy = 0;
    for (int l = 0; l < kLayers; ++l)
        for (int k = 0; k < kKeys; ++k) {
            const double left = heard(sounds[l][k].side[0], 0.8), right = heard(sounds[l][k].side[1], 0.8);
            lean[l][k] = db(left) - db(right);
            level[l][k] = db(heard(sounds[l][k].side[0], 0.4) + heard(sounds[l][k].side[1], 0.4));
            n += 1; sx += k; sy += lean[l][k]; xx += k * k; xy += k * lean[l][k];
        }
    const double slope = (n * xy - sx * sy) / (n * xx - sx * sx), start = (sy - slope * sx) / n;
    std::fprintf(stderr, "balance: from %+.1f dB to the left at the bottom to %+.1f at the top\n", start, start + slope * (kKeys - 1));
    for (int l = 0; l < kLayers; ++l)
        for (int k = 0; k < kKeys; ++k) {
            const double turn = start + slope * k - lean[l][k]; // dB more to the left
            const double was = std::pow(10.0, lean[l][k] / 10.0), will = std::pow(10.0, (lean[l][k] + turn) / 10.0);
            const double keep = db((was + 1.0) / (will + 1.0)); // the two sides together stay as loud
            trims[l][k][0] = keep + turn;
            trims[l][k][1] = keep;
        }

    // Level: where the next layer takes over, a key goes on at the level it had, to within 1 dB (the levels were
    // balanced before: only what stands out is moved). What is moved is the layer out of line.
    for (int k = 0; k < kKeys; ++k) {
        double move[kLayers] = {};
        for (int l = 1; l < kLayers; ++l) {
            const double seam = 0.5 * (concert::kLayerVelocity[l - 1] + concert::kLayerVelocity[l]);
            const auto at = [&](int layer) { return level[layer][k] + 20.0 * std::log10(concert::gainFor(layer, k, seam)); };
            const double jump = at(l) - at(l - 1);
            move[l] = move[l - 1] - (jump - std::clamp(jump, -1.0, 1.0));
        }
        const double middle = median(std::vector<double>(move, move + kLayers));
        for (int l = 0; l < kLayers; ++l) for (int c = 0; c < 2; ++c) trims[l][k][c] += move[l] - middle;
    }

    // Going round: from the end of the clean part back by a stretch after which the sound is most like itself.
    static double rate[kLayers][kKeys];
    static int length[kLayers][kKeys];
    static double gain[kLayers][kKeys], like[kLayers][kKeys];
    for (int l = 0; l < kLayers; ++l) for (int k = 0; k < kKeys; ++k) rate[l][k] = fall(sounds[l][k]);
    // Over the keyboard the fall doubles every so many keys. Where a recording beats slowly, its own measurement says little.
    double doubling = 0.0, lowest = 0.0;
    {
        std::vector<double> slopes, rest;
        std::vector<std::pair<int, double>> points;
        for (int l = 0; l < kLayers; ++l) for (int k = 0; k < kKeys; ++k) points.push_back({k, std::log2(std::max(0.5, rate[l][k]))});
        for (const auto& a : points) for (const auto& b : points) if (b.first >= a.first + 20) slopes.push_back((b.second - a.second) / (b.first - a.first));
        doubling = median(slopes);
        for (const auto& a : points) rest.push_back(a.second - doubling * a.first);
        lowest = median(rest);
    }
    std::fprintf(stderr, "fall: %.1f dB/s at the bottom, twice that every %.0f keys\n", std::exp2(lowest), 1.0 / doubling);
    const int fade = static_cast<int>(concert::kRoundFade * kRate);
    std::vector<double> likes;
    for (int l = 0; l < kLayers; ++l)
        for (int k = 0; k < kKeys; ++k) {
            const Sound& s = sounds[l][k];
            // One recording may happen to swell there, so its neighbours have a say in how fast it falls.
            std::vector<double> around;
            for (int i = std::max(0, l - 1); i <= std::min(kLayers - 1, l + 1); ++i)
                for (int j = std::max(0, k - 2); j <= std::min(kKeys - 1, k + 2); ++j) around.push_back(rate[i][j]);
            const double usual = std::exp2(lowest + doubling * k), falls = std::clamp(median(around), 0.7 * usual, 1.5 * usual);
            const double there = db(power(s, s.clean - fade, s.clean));
            const int least = static_cast<int>(0.2 * s.clean), most = std::min(static_cast<int>(0.55 * s.clean), static_cast<int>(2.5 * kRate));
            const auto score = [&](int back, int step) {
                const double off = db(power(s, s.clean - back - fade, s.clean - back)) - falls * back / kRate - there;
                return alike(s, s.clean - back, s.clean, fade, step) - 0.06 * std::fabs(off);
            };
            // The fundamental decides first; then to the sample.
            const int coarse = std::max(1, static_cast<int>(kRate / set->wave[l][k].freq / 16.0));
            std::vector<std::pair<double, int>> found;
            for (int back = least; back <= most; back += coarse) found.push_back({score(back, 5), back});
            std::sort(found.rbegin(), found.rend());
            double best = -1e9;
            for (size_t i = 0; i < std::min<size_t>(12, found.size()); ++i)
                for (int back = std::max(least, found[i].second - coarse); back <= std::min(most, found[i].second + coarse); ++back) {
                    const double q = score(back, 2);
                    if (q > best) { best = q; length[l][k] = back; }
                }
            gain[l][k] = std::pow(10.0, -falls * length[l][k] / kRate / 20.0);
            like[l][k] = alike(s, s.clean - length[l][k], s.clean, fade, 1);
            likes.push_back(like[l][k]);
        }
    std::sort(likes.begin(), likes.end());
    std::fprintf(stderr, "going round: alike %.3f at worst, %.3f for one in ten, %.3f in the middle\n", likes[0], likes[likes.size() / 10], likes[likes.size() / 2]);
    for (int k = 0; k < kKeys; k += 12) std::fprintf(stderr, "  key %d: falls %.1f dB/s, goes round every %.2f s, alike %.3f\n", 21 + k, rate[2][k], length[2][k] / kRate, like[2][k]);

    std::puts("// SPDX-License-Identifier: GPL-3.0-or-later\n// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink\n\n"
              "// Made by tools/concert-fit from the recordings of concert/: do not edit by hand.\n#pragma once\n\n#include <cstdint>\n\n"
              "namespace hnl {\nnamespace concert {\n\n"
              "/** Per layer and key, left and right: what is added to the recording, in hundredths of a dB. */\n"
              "static const int16_t kTrim[5][88][2] = {");
    for (int l = 0; l < kLayers; ++l) {
        std::printf("    {");
        for (int k = 0; k < kKeys; ++k) std::printf("%s{%ld, %ld}%s", k % 10 ? " " : "\n        ", std::lround(100 * trims[l][k][0]), std::lround(100 * trims[l][k][1]), k + 1 < kKeys ? "," : "");
        std::puts("},");
    }
    std::puts("};\n\n/** How far a recording goes back when it has reached its fade, in samples at 32 kHz, and how much softer it then is, in hundredths of a dB. */\n"
              "struct Round { int32_t back; int16_t softer; };\nstatic const Round kRound[5][88] = {");
    for (int l = 0; l < kLayers; ++l) {
        std::printf("    {");
        for (int k = 0; k < kKeys; ++k) std::printf("%s{%d, %ld}%s", k % 10 ? " " : "\n        ", length[l][k], std::lround(-2000 * std::log10(gain[l][k])), k + 1 < kKeys ? "," : "");
        std::puts("},");
    }
    std::puts("};\n\n} // namespace concert\n} // namespace hnl");
    return 0;
}
