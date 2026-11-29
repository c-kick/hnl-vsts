// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Offline measurements of the pad engine. Build and run with tests/run.sh.
#include <chrono>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../dsp/Pad.hpp"

using namespace hnl;

static int failures = 0;

static void check(bool ok, const std::string& name, const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
    std::printf("%s  %-46s ", ok ? "PASS" : "FAIL", name.c_str());
    std::printf(fmt, a, b, c, d);
    std::printf("\n");
    if (!ok) ++failures;
}

typedef std::vector<float> Buf;

struct Take {
    Buf l, r;
    double fs = 48000.0;
};

/** One still, dry voice in the middle: for measuring what a single control does. */
static PadParams plain() {
    PadParams p;
    p.detune = 0.0;
    p.motion = 0.0;
    p.sweep = 0.0;
    p.ensemble = 0.0;
    p.reverb = 0.0;
    p.width = 0.0;
    p.velocity = 0.0;
    p.lowCut = 20.0;
    p.cutoff = 16000.0;
    p.resonance = 0.0;
    p.attack = 5.0;
    p.release = 200.0;
    return p;
}

static bool isNumber(float v) {
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

/** Runs the engine on, in blocks of uneven length, and adds the output to a take. */
static void run(Pad& pad, Take& t, double seconds) {
    size_t left = static_cast<size_t>(seconds * t.fs);
    int block = 37;
    while (left > 0) {
        const int n = static_cast<int>(std::min<size_t>(left, static_cast<size_t>(block)));
        const size_t at = t.l.size();
        t.l.resize(at + n);
        t.r.resize(at + n);
        pad.process(&t.l[at], &t.r[at], n);
        left -= n;
        block = block == 37 ? 256 : (block == 256 ? 1 : 37);
    }
}

static double rms(const Buf& b, double fs, double from, double to) {
    const size_t a = static_cast<size_t>(from * fs), e = std::min(b.size(), static_cast<size_t>(to * fs));
    double sum = 0.0;
    for (size_t i = a; i < e; ++i) sum += static_cast<double>(b[i]) * b[i];
    return std::sqrt(sum / std::max<size_t>(1, e - a));
}
static double db(double v) { return 20.0 * std::log10(std::max(v, 1e-12)); }

static double peak(const Take& t) {
    double p = 0.0;
    for (size_t i = 0; i < t.l.size(); ++i) p = std::max(p, static_cast<double>(std::max(std::fabs(t.l[i]), std::fabs(t.r[i]))));
    return p;
}

static bool numbers(const Take& t) {
    for (size_t i = 0; i < t.l.size(); ++i)
        if (!isNumber(t.l[i]) || !isNumber(t.r[i])) return false;
    return true;
}

/** Level of one frequency in a stretch of a buffer (Hann window), in dB. */
static double tone(const Buf& b, double fs, double hz, double from, double to) {
    const size_t a = static_cast<size_t>(from * fs), e = std::min(b.size(), static_cast<size_t>(to * fs));
    std::complex<double> sum = 0.0;
    double weight = 0.0;
    for (size_t i = a; i < e; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * (i - a) / (e - a));
        sum += w * b[i] * std::polar(1.0, -2.0 * kPi * hz * i / fs);
        weight += w;
    }
    return db(2.0 * std::abs(sum) / weight);
}

static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<double> wl = std::polar(1.0, -2.0 * kPi / len);
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w = 1.0;
            for (size_t j = 0; j < len / 2; ++j) {
                const std::complex<double> u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

/** Energy of both channels between two frequencies, in dB, from 65536 samples starting at `from` seconds. */
static double band(const Take& t, double from, double lo, double hi) {
    const size_t n = 65536, a = static_cast<size_t>(from * t.fs);
    double sum = 0.0;
    for (const Buf* b : {&t.l, &t.r}) {
        std::vector<std::complex<double>> x(n);
        for (size_t i = 0; i < n && a + i < b->size(); ++i) x[i] = (*b)[a + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * i / n));
        fft(x);
        for (size_t k = static_cast<size_t>(lo * n / t.fs); k < static_cast<size_t>(hi * n / t.fs); ++k) sum += std::norm(x[k]);
    }
    return 10.0 * std::log10(sum / (static_cast<double>(n) * n) + 1e-20);
}

/** The same over eight seconds: detuned oscillators beat, and one window catches them at one moment. */
static double bandMean(const Take& t, double from, double lo, double hi) {
    double sum = 0.0;
    for (int i = 0; i < 8; ++i) sum += std::pow(10.0, 0.1 * band(t, from + i, lo, hi));
    return 10.0 * std::log10(sum / 8.0);
}

static double correlation(const Take& t, double from, double to) {
    const size_t a = static_cast<size_t>(from * t.fs), e = std::min(t.l.size(), static_cast<size_t>(to * t.fs));
    double ll = 0, rr = 0, lr = 0;
    for (size_t i = a; i < e; ++i) {
        ll += static_cast<double>(t.l[i]) * t.l[i];
        rr += static_cast<double>(t.r[i]) * t.r[i];
        lr += static_cast<double>(t.l[i]) * t.r[i];
    }
    return lr / std::sqrt(ll * rr + 1e-30);
}

/** A note held for `hold` seconds and let go, `after` seconds of what follows. */
static Take note(const PadParams& p, int key, double hold, double after = 0.0, int velocity = 100, double fs = 48000.0) {
    Pad pad;
    pad.prepare(fs);
    pad.setParams(p);
    pad.reset();
    Take t;
    t.fs = fs;
    pad.noteOn(key, velocity);
    run(pad, t, hold);
    pad.noteOff(key);
    if (after > 0.0) run(pad, t, after);
    return t;
}

static Take chord(const PadParams& p, const std::vector<int>& keys, double hold, int velocity = 90) {
    Pad pad;
    pad.prepare(48000.0);
    pad.setParams(p);
    pad.reset();
    Take t;
    for (int k : keys) pad.noteOn(k, velocity);
    run(pad, t, hold);
    return t;
}

int main() {
    { // Nothing played: nothing heard.
        Pad pad;
        pad.prepare(48000.0);
        Take t;
        run(pad, t, 0.5);
        check(peak(t) == 0.0, "no notes: silence", "peak %g", peak(t));
    }

    { // Pitch: the key, the octave switch, fine tuning and the pitch wheel.
        const Take a = note(plain(), 69, 1.0);
        const double at = tone(a.l, a.fs, 440.0, 0.3, 1.0), beside = std::max(tone(a.l, a.fs, 415.3, 0.3, 1.0), tone(a.l, a.fs, 466.16, 0.3, 1.0));
        check(at > beside + 40.0, "A4 sounds at 440 Hz", "440: %.1f dB, a semitone off: %.1f dB", at, beside);

        PadParams p = plain();
        p.octave = 1;
        const Take up = note(p, 69, 1.0);
        check(tone(up.l, up.fs, 880.0, 0.3, 1.0) > tone(up.l, up.fs, 440.0, 0.3, 1.0) + 40.0, "Octave +1: an octave up", "880: %.1f dB, 440: %.1f dB",
              tone(up.l, up.fs, 880.0, 0.3, 1.0), tone(up.l, up.fs, 440.0, 0.3, 1.0));

        p = plain();
        p.tune = 100.0;
        const Take sharp = note(p, 69, 1.0);
        check(tone(sharp.l, sharp.fs, 466.16, 0.3, 1.0) > tone(sharp.l, sharp.fs, 440.0, 0.3, 1.0) + 40.0, "Tune +100: a semitone up", "466: %.1f dB",
              tone(sharp.l, sharp.fs, 466.16, 0.3, 1.0));

        Pad pad;
        pad.prepare(48000.0);
        pad.setParams(plain());
        pad.reset();
        pad.noteOn(69, 100);
        pad.pitchBend(1.0);
        Take bent;
        run(pad, bent, 1.0);
        check(tone(bent.l, bent.fs, 493.88, 0.3, 1.0) > tone(bent.l, bent.fs, 440.0, 0.3, 1.0) + 40.0, "pitch wheel up: two semitones", "494: %.1f dB",
              tone(bent.l, bent.fs, 493.88, 0.3, 1.0));
    }

    { // Shape: a sawtooth has every overtone, a square only the odd ones.
        PadParams p = plain();
        const Take saw = note(p, 45, 1.0);
        const double saw2 = tone(saw.l, saw.fs, 220.0, 0.3, 1.0) - tone(saw.l, saw.fs, 110.0, 0.3, 1.0);
        check(saw2 > -7.5 && saw2 < -4.5, "sawtooth: second overtone 6 dB down", "%.1f dB", saw2);
        p.shape = 100.0;
        const Take sq = note(p, 45, 1.0);
        const double sq2 = tone(sq.l, sq.fs, 220.0, 0.3, 1.0) - tone(sq.l, sq.fs, 110.0, 0.3, 1.0);
        const double sq3 = tone(sq.l, sq.fs, 330.0, 0.3, 1.0) - tone(sq.l, sq.fs, 110.0, 0.3, 1.0);
        check(sq2 < -40.0 && sq3 > -11.0 && sq3 < -8.0, "square: no second overtone, third 9.5 dB down", "second %.1f dB, third %.1f dB", sq2, sq3);

        // Nothing folds back: between the overtones of a high note there is next to nothing.
        p = plain();
        const Take high = note(p, 96, 1.0); // C7, 2093 Hz
        const double fund = tone(high.l, high.fs, 2093.0, 0.3, 1.0), between = tone(high.l, high.fs, 3000.0, 0.3, 1.0);
        check(between < fund - 55.0, "high note: little between the overtones", "%.1f dB below the note", fund - between);
    }

    { // The filter.
        PadParams p = plain();
        p.cutoff = 500.0;
        const Take dark = chord(p, {45}, 1.5);
        p.cutoff = 4000.0;
        const Take bright = chord(p, {45}, 1.5);
        const double dDark = band(dark, 0.1, 2000, 8000), dBright = band(bright, 0.1, 2000, 8000);
        check(dBright > dDark + 20.0, "Cutoff: lower is darker", "2-8 kHz: %.1f dB at 500 Hz, %.1f dB at 4 kHz", dDark, dBright);

        // Two octaves above the cutoff: 24 dB down with the gentle slope, 48 dB with the steep one.
        p.cutoff = 500.0;
        const double key = (45 - 60) / 36.0; // the filter follows the keys by a third
        const double fc = 500.0 * std::pow(2.0, key);
        const double probe = 110.0 * std::round(4.0 * fc / 110.0);
        PadParams open = plain();
        open.cutoff = 16000.0;
        const Take ref = chord(open, {45}, 1.5);
        p.slope = 0;
        const Take gentle = chord(p, {45}, 1.5);
        p.slope = 1;
        const Take steep = chord(p, {45}, 1.5);
        const double r = tone(ref.l, ref.fs, probe, 0.3, 1.5);
        const double g = tone(gentle.l, gentle.fs, probe, 0.3, 1.5) - r, s = tone(steep.l, steep.fs, probe, 0.3, 1.5) - r;
        const double octaves = std::log2(probe / fc);
        check(std::fabs(g + 12.0 * octaves) < 3.0 && std::fabs(s + 24.0 * octaves) < 4.0, "Slope: 12 and 24 dB per octave",
              "%.1f and %.1f dB at %.2f octaves above", g, s, octaves);

        p = plain();
        p.cutoff = 880.0 / std::pow(2.0, (57 - 60) / 36.0); // on the fourth overtone of A3
        p.slope = 1;
        const Take flat = chord(p, {57}, 1.5);
        p.resonance = 80.0;
        const Take peaked = chord(p, {57}, 1.5);
        const double lift = (tone(peaked.l, 48000, 880.0, 0.3, 1.5) - tone(peaked.l, 48000, 220.0, 0.3, 1.5)) -
                            (tone(flat.l, 48000, 880.0, 0.3, 1.5) - tone(flat.l, 48000, 220.0, 0.3, 1.5));
        check(lift > 8.0, "Resonance: a peak at the cutoff", "%.1f dB", lift);

        // The modulation wheel opens it.
        Pad pad;
        pad.prepare(48000.0);
        p = plain();
        p.cutoff = 400.0;
        pad.setParams(p);
        pad.reset();
        pad.noteOn(45, 100);
        Take t;
        run(pad, t, 1.5);
        pad.controller(1, 127);
        run(pad, t, 1.5);
        check(band(t, 1.6, 2000, 8000) > band(t, 0.1, 2000, 8000) + 15.0, "modulation wheel opens the filter", "2-8 kHz: %.1f dB, then %.1f dB",
              band(t, 0.1, 2000, 8000), band(t, 1.6, 2000, 8000));
    }

    { // Sweep: a note that opens, and one that closes.
        PadParams p = plain();
        p.cutoff = 3000.0;
        p.attack = 300.0;
        p.sweep = 100.0;
        const Take opening = chord(p, {45}, 6.0);
        p.sweep = -100.0;
        p.cutoff = 500.0;
        const Take closing = chord(p, {45}, 6.0);
        const double o1 = band(opening, 0.1, 2000, 8000), o2 = band(opening, 4.5, 2000, 8000);
        const double c1 = band(closing, 0.1, 2000, 8000), c2 = band(closing, 4.5, 2000, 8000);
        check(o2 > o1 + 10.0 && c2 < c1 - 10.0, "Sweep: opens to the right, closes to the left", "opening %.1f to %.1f dB, closing %.1f to %.1f dB", o1, o2, c1, c2);
    }

    { // Motion: the filter wanders by itself.
        PadParams p = plain();
        p.cutoff = 1000.0;
        p.rate = 0.25;
        p.motion = 60.0;
        const Take moving = chord(p, {45}, 10.0);
        p.motion = 0.0;
        const Take still = chord(p, {45}, 10.0);
        double lo = 1e9, hi = -1e9, sLo = 1e9, sHi = -1e9;
        for (double at = 0.5; at < 8.5; at += 0.5) {
            const double m = band(moving, at, 1500, 8000), s = band(still, at, 1500, 8000);
            lo = std::min(lo, m); hi = std::max(hi, m);
            sLo = std::min(sLo, s); sHi = std::max(sHi, s);
        }
        check(hi - lo > 12.0 && sHi - sLo < 1.0, "Motion: brightness comes and goes", "moves %.1f dB; stands still within %.2f dB at 0%%", hi - lo, sHi - sLo);
    }

    { // The envelope.
        PadParams p = plain();
        p.attack = 1000.0;
        p.release = 1000.0;
        const Take t = note(p, 57, 3.0, 2.0);
        const double full = rms(t.l, t.fs, 2.5, 3.0), early = rms(t.l, t.fs, 0.1, 0.2), arrived = rms(t.l, t.fs, 1.0, 1.2);
        check(early < 0.4 * full && arrived > 0.95 * full, "Attack: full level after the attack time", "%.2f of it after 0.15 s, %.2f after 1.1 s", early / full, arrived / full);
        const double after = db(rms(t.l, t.fs, 3.95, 4.05) / full);
        check(after < -54.0 && after > -66.0, "Release: 60 dB down in the release time", "%.1f dB after 1 s", after);
        check(std::fabs(t.l[0]) < 0.01 && std::fabs(t.l[1]) < 0.01, "a note starts without a click", "first sample %.5f", t.l[0]);

        p = plain();
        const Take gone = note(p, 57, 0.5, 14.0);
        check(rms(gone.l, gone.fs, 14.0, 14.5) == 0.0, "after the last note: silence, to the last bit", "%g", rms(gone.l, gone.fs, 14.0, 14.5));
    }

    { // Velocity.
        PadParams p = plain();
        p.velocity = 100.0;
        const double soft = rms(note(p, 57, 1.0, 0, 30).l, 48000, 0.5, 1.0), hard = rms(note(p, 57, 1.0, 0, 127).l, 48000, 0.5, 1.0);
        p.velocity = 0.0;
        const double same = rms(note(p, 57, 1.0, 0, 30).l, 48000, 0.5, 1.0) / rms(note(p, 57, 1.0, 0, 127).l, 48000, 0.5, 1.0);
        check(db(soft / hard) < -15.0 && std::fabs(db(same)) < 0.5, "Velocity: softer is quieter, not at 0%", "%.1f dB at 100%%, %.2f dB at 0%%", db(soft / hard), db(same));
    }

    { // Low cut and sub.
        PadParams p = plain();
        const Take full = note(p, 33, 1.5); // A1, 55 Hz
        p.lowCut = 400.0;
        const Take thin = note(p, 33, 1.5);
        const double drop = tone(thin.l, 48000, 55.0, 0.5, 1.5) - tone(full.l, 48000, 55.0, 0.5, 1.5);
        check(drop < -28.0 && drop > -40.0, "Low Cut: 12 dB per octave below it", "%.1f dB at 55 Hz with 400 Hz", drop);
        p = plain();
        p.sub = 100.0;
        const Take sub = note(p, 57, 1.5);
        const Take none = note(plain(), 57, 1.5);
        check(tone(sub.l, 48000, 110.0, 0.5, 1.5) > tone(none.l, 48000, 110.0, 0.5, 1.5) + 40.0, "Sub: a tone an octave below", "%.1f dB against %.1f dB",
              tone(sub.l, 48000, 110.0, 0.5, 1.5), tone(none.l, 48000, 110.0, 0.5, 1.5));
    }

    { // Detune and the ensemble: a still note against one that lives.
        auto wobble = [](const Take& t) {
            double lo = 1e9, hi = -1e9;
            for (double at = 1.0; at < 5.9; at += 0.05) {
                const double v = db(rms(t.l, t.fs, at, at + 0.05));
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
            return hi - lo;
        };
        PadParams p = plain();
        const double still = wobble(chord(p, {57}, 6.0));
        p.detune = 12.0;
        const double beating = wobble(chord(p, {57}, 6.0));
        check(still < 0.3 && beating > 3.0, "Detune: at 0 a note stands still", "level moves %.2f dB at 0, %.1f dB at 12 cents", still, beating);

        p = plain();
        p.ensemble = 100.0;
        p.width = 50.0;
        const Take wide = chord(p, {57}, 4.0);
        const double c = correlation(wide, 1.0, 4.0);
        check(c < 0.9, "Ensemble: left and right differ", "correlation %.2f", c);
    }

    { // Width.
        PadParams p; // as it comes, reverb and ensemble on
        p.width = 0.0;
        const Take mono = chord(p, {45, 52, 57, 61, 64}, 4.0);
        double apart = 0.0;
        for (size_t i = 0; i < mono.l.size(); ++i) apart = std::max(apart, static_cast<double>(std::fabs(mono.l[i] - mono.r[i])));
        check(apart < 1e-6, "Width 0%: mono", "largest difference %g", apart);
        p.width = 50.0;
        const double natural = correlation(chord(p, {45, 52, 57, 61, 64}, 10.0), 2.0, 10.0);
        p.width = 100.0;
        const double widest = correlation(chord(p, {45, 52, 57, 61, 64}, 10.0), 2.0, 10.0);
        check(natural > -0.25 && natural < 0.35 && widest < natural - 0.3, "Width: wider towards 100%", "correlation %.2f at 50%%, %.2f at 100%%", natural, widest);
    }

    { // The sound it was fitted to: a recorded pad, dark and wide, whose filter was moved by hand between about
      // 400 Hz and 2.5 kHz. The figures are band levels of that recording, against its 150-600 Hz band: below 150 Hz
      // (there it lies between -7 and -12 dB), 600 Hz to 2.4 kHz, and 2.4 to 10 kHz.
        PadParams p;
        p.motion = 0.0;
        p.sweep = 0.0;
        p.cutoff = 400.0;
        const Take dark = chord(p, {45, 52, 57, 61, 64}, 14.0);
        const double dBody = bandMean(dark, 4.0, 150, 600);
        const double dLow = bandMean(dark, 4.0, 20, 150) - dBody, dMid = bandMean(dark, 4.0, 600, 2400) - dBody, dHigh = bandMean(dark, 4.0, 2400, 10000) - dBody;
        check(dLow > -14.0 && dLow < -5.0 && std::fabs(dMid + 18.0) < 4.0 && dHigh < -36.0, "the reference, dark (-7, -18, -42 dB)", "%.1f, %.1f, %.1f dB", dLow, dMid, dHigh);
        p.cutoff = 2500.0;
        const Take bright = chord(p, {45, 57, 61, 64, 69}, 14.0);
        const double bBody = bandMean(bright, 4.0, 150, 600);
        const double bLow = bandMean(bright, 4.0, 20, 150) - bBody, bMid = bandMean(bright, 4.0, 600, 2400) - bBody, bHigh = bandMean(bright, 4.0, 2400, 10000) - bBody;
        check(bLow > -14.0 && bLow < -5.0 && std::fabs(bMid + 5.0) < 3.0 && std::fabs(bHigh + 17.0) < 4.0, "the reference, bright (-12, -5, -17 dB)", "%.1f, %.1f, %.1f dB", bLow, bMid, bHigh);
        const double c = correlation(chord(PadParams(), {45, 52, 57, 61, 64}, 14.0), 4.0, 14.0);
        check(c < -0.2 && c > -0.6, "the reference: sides louder than the middle (-0.4)", "correlation %.2f", c);
    }

    { // Voices.
        Pad pad;
        pad.prepare(48000.0);
        pad.setParams(plain());
        pad.reset();
        Take t;
        for (int k = 40; k < 60; ++k) pad.noteOn(k, 100);
        run(pad, t, 0.1);
        check(pad.activeVoices() == Pad::kVoices, "twenty keys: sixteen notes", "%.0f", pad.activeVoices());
        pad.controller(123, 0);
        run(pad, t, 2.0);
        check(pad.activeVoices() == 0, "all notes off", "%.0f", pad.activeVoices());

        // A key that was let go makes way before one that is held.
        for (int k = 40; k < 56; ++k) pad.noteOn(k, 100);
        run(pad, t, 0.5);
        pad.noteOff(47);
        run(pad, t, 0.01);
        pad.noteOn(80, 100);
        run(pad, t, 0.01);
        pad.controller(123, 0);
        pad.noteOn(47, 100); // would let go of a 47 still sounding, were there one
        run(pad, t, 0.01);
        check(pad.activeVoices() == 16, "the note let go makes way for a new one", "%.0f", pad.activeVoices());
        pad.controller(120, 0);
        check(pad.activeVoices() == 0, "all sound off", "%.0f", pad.activeVoices());

        // The pedal holds what the fingers let go.
        pad.noteOn(60, 100);
        pad.controller(64, 127);
        pad.noteOff(60);
        run(pad, t, 2.0);
        const int held = pad.activeVoices();
        pad.controller(64, 0);
        run(pad, t, 2.0);
        check(held == 1 && pad.activeVoices() == 0, "sustain pedal holds a note", "%.0f, then %.0f", held, pad.activeVoices());

        // The same key twice: the first one fades, it is not cut.
        pad.noteOn(60, 100);
        run(pad, t, 0.3);
        pad.noteOn(60, 100);
        run(pad, t, 0.01);
        check(pad.activeVoices() == 2, "the same key again: the old note rings out", "%.0f", pad.activeVoices());
    }

    { // Level: a hard chord of eight notes, for long enough that the filter has been everywhere.
        double top = 0.0;
        PadParams p;
        p.rate = 0.5;
        Pad pad;
        pad.prepare(48000.0);
        pad.setParams(p);
        pad.reset();
        for (int k : {36, 43, 48, 52, 55, 60, 64, 67}) pad.noteOn(k, 127);
        Take t;
        run(pad, t, 20.0);
        top = peak(t);
        check(top < 1.0 && top > 0.25, "a hard eight-note chord stays under full scale", "peak %.3f", top);
    }

    { // The same notes twice give the same sound: nothing depends on what the instrument did before.
        const Take a = chord(PadParams(), {45, 57, 64}, 1.0), b = chord(PadParams(), {45, 57, 64}, 1.0);
        check(a.l == b.l && a.r == b.r, "two instruments play the same", "%.0f", a.l == b.l);
    }

    { // Sample rates, and a note none of them can carry.
        bool ok = true;
        double least = 1e9, most = 0.0;
        for (double fs : {8000.0, 22050.0, 44100.0, 48000.0, 96000.0, 192000.0, 384000.0}) {
            const Take t = note(PadParams(), 57, 2.0, 0.5, 100, fs);
            const double level = rms(t.l, fs, 1.0, 2.0);
            ok = ok && numbers(t);
            least = std::min(least, level);
            most = std::max(most, level);
        }
        check(ok && db(most / least) < 4.0, "8 to 384 kHz: the same level", "within %.1f dB", db(most / least));
        const Take t = note(plain(), 127, 0.5, 0.1, 127, 8000.0);
        check(numbers(t) && peak(t) == 0.0, "a note above what the rate carries: silence", "peak %g", peak(t));
        PadParams p = plain();
        p.octave = 2;
        const Take top = note(p, 120, 0.5, 0.1, 127, 48000.0); // beyond the last MIDI note: not played
        check(numbers(top) && peak(top) == 0.0, "a key the octave switch moves off the keyboard: silence", "peak %g", peak(top));
    }

    { // Whatever the controls say.
        bool ok = true;
        double most = 0.0;
        for (int corner = 0; corner < 64; ++corner) {
            PadParams p;
            p.shape = corner & 1 ? 100.0 : 0.0;
            p.detune = corner & 2 ? 50.0 : 0.0;
            p.cutoff = corner & 4 ? 16000.0 : 60.0;
            p.resonance = corner & 8 ? 100.0 : 0.0;
            p.slope = corner & 16 ? 1 : 0;
            p.motion = corner & 32 ? 100.0 : 0.0;
            p.rate = corner & 1 ? 10.0 : 0.01;
            p.sweep = corner & 2 ? 100.0 : -100.0;
            p.sub = corner & 4 ? 100.0 : 0.0;
            p.lowCut = corner & 8 ? 20.0 : 1000.0;
            p.attack = corner & 16 ? 5.0 : 2000.0;
            p.ensemble = corner & 32 ? 100.0 : 0.0;
            p.width = corner & 1 ? 100.0 : 0.0;
            p.reverb = corner & 2 ? 100.0 : 0.0;
            p.volume = 0.0;
            const Take t = chord(p, {36, 48, 60, 72, 84}, 3.0, 127);
            ok = ok && numbers(t);
            most = std::max(most, peak(t));
        }
        check(ok && most < 4.0, "every corner of the controls: numbers, and no blast", "highest peak %.2f", most);

        // Values no control can give.
        PadParams wild;
        wild.cutoff = -5.0; wild.rate = 0.0; wild.attack = 0.0; wild.release = 0.0; wild.lowCut = 0.0; wild.detune = 1e9;
        wild.resonance = 1e9; wild.octave = 99; wild.slope = -3; wild.volume = 1e9; wild.width = -1e9;
        const Take t = chord(wild, {48, 60}, 1.0, 127);
        check(numbers(t), "values far outside the ranges: still numbers", "peak %.2f", peak(t));
    }

    { // Settings changed while notes sound.
        Pad pad;
        pad.prepare(48000.0);
        pad.setParams(PadParams());
        pad.reset();
        for (int k : {45, 52, 57, 61, 64}) pad.noteOn(k, 100);
        Take t;
        for (int i = 0; i < 400; ++i) {
            PadParams p;
            p.cutoff = i % 2 ? 60.0 : 16000.0;
            p.slope = i % 3 == 0;
            p.resonance = i % 5 ? 100.0 : 0.0;
            p.width = i % 7 ? 100.0 : 0.0;
            p.shape = i % 4 ? 100.0 : 0.0;
            pad.setParams(p);
            run(pad, t, 0.01);
        }
        check(numbers(t) && peak(t) < 4.0, "controls thrown about while notes sound", "peak %.2f", peak(t));
    }

    { // Cost: all sixteen notes at once.
        Pad pad;
        pad.prepare(48000.0);
        PadParams p;
        p.shape = 50.0;
        p.sub = 50.0;
        p.slope = 1;
        pad.setParams(p);
        pad.reset();
        for (int k = 40; k < 56; ++k) pad.noteOn(k, 100);
        Buf l(512), r(512);
        const auto t0 = std::chrono::steady_clock::now();
        for (int block = 0; block < 938; ++block) pad.process(l.data(), r.data(), 512); // ten seconds
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        check(ms < 5000.0, "sixteen notes: faster than they sound", "%.0f ms for 10 s (%.1f %% of one core)", ms, ms / 100.0);
    }

    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
}
