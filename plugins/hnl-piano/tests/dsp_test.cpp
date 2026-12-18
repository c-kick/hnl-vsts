// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Offline measurements of the piano engine. Build and run with tests/run.sh.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <ctime>
#include <string>
#include <vector>

#include "../dsp/Piano.hpp"

using namespace hnl;

static int failures = 0;

static void check(bool ok, const std::string& name, const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
    std::printf("%s  %-42s ", ok ? "PASS" : "FAIL", name.c_str());
    std::printf(fmt, a, b, c, d);
    std::printf("\n");
    if (!ok) ++failures;
}

typedef std::vector<float> Buf;

struct Take {
    Buf l, r;
    double fs;
};

/** Dry, centred settings for measuring. */
static PianoParams plain() {
    PianoParams p;
    p.reverb = 0.0;
    return p;
}

static void run(Piano& m, Take& t, double seconds) {
    const size_t from = t.l.size(), n = static_cast<size_t>(seconds * t.fs);
    t.l.resize(from + n);
    t.r.resize(from + n);
    for (size_t i = 0; i < n; i += 256) m.process(&t.l[from + i], &t.r[from + i], static_cast<int>(std::min<size_t>(256, n - i)));
}

/** One note, held for `hold` seconds and followed for `after` more. */
static Take play(double fs, const PianoParams& p, int note, int velocity, double hold, double after = 0.0) {
    Piano m;
    m.prepare(fs);
    m.setParams(p);
    m.reset();
    Take t;
    t.fs = fs;
    m.noteOn(note, velocity);
    run(m, t, hold);
    m.noteOff(note);
    if (after > 0) run(m, t, after);
    return t;
}

static double rms(const Buf& x, double fs, double from, double to) {
    double sum = 0;
    const size_t a = static_cast<size_t>(from * fs), b = std::min(x.size(), static_cast<size_t>(to * fs));
    for (size_t i = a; i < b; ++i) sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / std::max<size_t>(1, b - a));
}

static void bin(const Buf& x, double fs, size_t a, size_t b, double f, double& re, double& im) {
    re = im = 0;
    for (size_t i = a; i < b; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * (i - a) / (b - a));
        re += w * x[i] * std::cos(2 * kPi * f * i / fs);
        im += w * x[i] * std::sin(2 * kPi * f * i / fs);
    }
}

static double tone(const Buf& x, double fs, double from, double to, double f) {
    double re, im;
    const size_t a = static_cast<size_t>(from * fs), b = std::min(x.size(), static_cast<size_t>(to * fs));
    bin(x, fs, a, b, f, re, im);
    return 2.0 * std::sqrt(re * re + im * im) / (0.5 * (b - a));
}

/** The pitch of the component near f, in cents off, from how its phase moves between two windows. */
static double centsOff(const Buf& x, double fs, double from, double f) {
    const size_t a = static_cast<size_t>(from * fs), n = static_cast<size_t>(0.2 * fs), hop = static_cast<size_t>(0.02 * fs);
    double re0, im0, re1, im1;
    bin(x, fs, a, a + n, f, re0, im0);
    bin(x, fs, a + hop, a + hop + n, f, re1, im1);
    double d = std::atan2(im1, re1) - std::atan2(im0, re0);
    while (d > kPi) d -= 2 * kPi;
    while (d < -kPi) d += 2 * kPi;
    const double df = -d / (2 * kPi * (hop / fs));
    return 1200.0 * std::log2((f + df) / f);
}

static double noteFreq(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }

static void testPitch() {
    double worst = 0;
    int worstNote = 0;
    for (double fs : {44100.0, 48000.0, 96000.0})
        for (int note = 24; note <= 104; note += (fs == 48000.0 ? 1 : 7)) {
            const Take t = play(fs, plain(), note, 100, 0.8);
            // Once the attack has settled. The lowest keys have a weak fundamental next to a much stronger
            // second partial, so there the pitch is read from that one.
            const double off = centsOff(t.l, fs, 0.45, (note < 36 ? 2.0 : 1.0) * noteFreq(note));
            if (std::fabs(off) > std::fabs(worst)) { worst = off; worstNote = note; }
        }
    check(std::fabs(worst) < 4.0, "in tune on every key, three sample rates", "worst %+.2f cents (note %.0f)", worst, worstNote);

    PianoParams p = plain();
    p.tune = 50;
    p.octave = 1;
    Take t = play(48000, p, 57, 100, 0.8);
    check(std::fabs(centsOff(t.l, 48000, 0.45, 440.0 * std::pow(2.0, 50.0 / 1200.0))) < 1.5, "octave +1 and tune +50 cents", "%+.2f cents off",
          centsOff(t.l, 48000, 0.45, 440.0 * std::pow(2.0, 50.0 / 1200.0)));

    Piano m;
    m.prepare(48000);
    m.setParams(plain());
    t = Take{{}, {}, 48000};
    m.noteOn(69, 100);
    m.pitchBend(1.0);
    run(m, t, 0.8);
    check(std::fabs(centsOff(t.l, 48000, 0.45, noteFreq(71))) < 1.5, "pitch bend up: two semitones", "%+.2f cents off", centsOff(t.l, 48000, 0.45, noteFreq(71)));
}

/** How far the pitch of the component near f goes up and down between `from` and `to`, in cents, and how often a second. */
static void waver(const Buf& x, double fs, double from, double to, double f, double& up, double& down, double& rate) {
    const size_t n = static_cast<size_t>(0.02 * fs), hop = static_cast<size_t>(0.004 * fs);
    up = down = 0.0;
    int rises = 0;
    double before = 0.0, last = 0.0;
    bool have = false;
    for (size_t a = static_cast<size_t>(from * fs); a + hop + n < static_cast<size_t>(to * fs); a += hop) {
        double re, im;
        bin(x, fs, a, a + n, f, re, im);
        const double phase = std::atan2(im, re);
        if (have) {
            double d = phase - before;
            while (d > kPi) d -= 2 * kPi;
            while (d < -kPi) d += 2 * kPi;
            const double cents = 1200.0 * std::log2((f - d / (2 * kPi * (hop / fs))) / f);
            up = std::max(up, cents);
            down = std::min(down, cents);
            if (last <= 0.0 && cents > 0.0) ++rises;
            last = cents;
        }
        before = phase;
        have = true;
    }
    rate = rises / (to - from);
}

/** The modulation wheel: vibrato on every voice, none at all with the wheel down. */
static void testVibrato() {
    for (int voice : {static_cast<int>(kWorkstation), static_cast<int>(kFmElectric)}) {
        const std::string name = voice == kFmElectric ? "FM" : "Workstation";
        PianoParams p = plain();
        p.voice = voice;
        double up[3], down[3], rate[3];
        const int wheel[3] = {0, 64, 127};
        for (int i = 0; i < 3; ++i) {
            Piano m;
            m.prepare(48000);
            m.setParams(p);
            m.controller(1, wheel[i]);
            Take t{{}, {}, 48000};
            m.noteOn(69, 100);
            run(m, t, 1.4);
            waver(t.l, 48000, 0.3, 1.3, 440.0, up[i], down[i], rate[i]);
        }
        check(up[0] < 2.0 && down[0] > -2.0, name + ": wheel down, the pitch stands still", "%+.1f to %+.1f cents", down[0], up[0]);
        check(up[2] > 25.0 && up[2] < 34.0 && down[2] < -25.0 && down[2] > -34.0, name + ": wheel up, 30 cents either way", "%+.1f to %+.1f cents", down[2], up[2]);
        check(up[1] > 12.0 && up[1] < 18.0 && down[1] < -12.0 && down[1] > -18.0, name + ": wheel halfway, half as far", "%+.1f to %+.1f cents", down[1], up[1]);
        check(rate[2] >= 5.0 && rate[2] <= 6.0, name + ": five or six times a second", "%.1f", rate[2]);
    }

    // Positions that are no positions.
    Piano m;
    m.prepare(48000);
    m.setParams(plain());
    m.modWheel(7.0);
    const double high = m.wheelPosition();
    m.modWheel(-3.0);
    const double low = m.wheelPosition();
    m.modWheel(std::nan(""));
    m.pitchBend(std::nan(""));
    check(high == 1.0 && low == 0.0 && m.wheelPosition() == 0.0 && m.bendPosition() == 0.0, "wheels far out of range stay within it", "%.1f, %.1f", high, low);
}

static void testLevels() {
    // Neighbouring keys sound alike, also where one wave hands over to the next.
    double worstStep = 0;
    double last = 0;
    for (int note = 30; note <= 96; ++note) {
        const Take t = play(48000, plain(), note, 100, 0.4);
        const double db = linToDb(std::hypot(rms(t.l, 48000, 0.0, 0.3), rms(t.r, 48000, 0.0, 0.3)));
        if (note > 30) worstStep = std::max(worstStep, std::fabs(db - last));
        last = db;
    }
    check(worstStep < 2.5, "even level from key to key", "largest step %.2f dB", worstStep);

    const Take loud = play(48000, plain(), 60, 127, 0.5), soft = play(48000, plain(), 60, 40, 0.5);
    const double level = linToDb(rms(loud.l, 48000, 0, 0.3) / rms(soft.l, 48000, 0, 0.3));
    const auto bright = [](const Take& t) { // upper partials against the fundamental
        double hi = 0;
        for (int k = 6; k <= 14; ++k) hi += tone(t.l, 48000, 0.02, 0.3, k * noteFreq(60) * std::sqrt(1 + 3.5e-4 * k * k));
        return linToDb(hi / tone(t.l, 48000, 0.02, 0.3, noteFreq(60)));
    };
    check(level > 8 && level < 30, "velocity 127 against 40: louder", "%.1f dB", level);
    check(bright(loud) > bright(soft) + 1.5, "and brighter", "%.1f dB against %.1f dB", bright(loud), bright(soft));

    PianoParams p = plain();
    p.velocity = 0;
    const Take a = play(48000, p, 60, 127, 0.3), b = play(48000, p, 60, 20, 0.3);
    check(std::fabs(linToDb(rms(a.l, 48000, 0, 0.3) / rms(b.l, 48000, 0, 0.3))) < 0.1, "velocity 0%: every key press the same", "%.2f dB apart",
          linToDb(rms(a.l, 48000, 0, 0.3) / rms(b.l, 48000, 0, 0.3)));

    p = plain();
    p.tone = -100;
    const Take dark = play(48000, p, 60, 127, 0.5);
    check(bright(dark) < bright(loud) - 8, "tone -100: dark", "%.1f dB against %.1f dB", bright(dark), bright(loud));

    // A full chord, as hard as it goes, stays under full scale at the default volume.
    Piano m;
    m.prepare(48000);
    m.setParams(PianoParams());
    Take t{{}, {}, 48000};
    for (int note : {36, 48, 55, 60, 64, 67, 72, 76}) m.noteOn(note, 127);
    run(m, t, 1.0);
    double peak = 0;
    for (size_t i = 0; i < t.l.size(); ++i) peak = std::max(peak, static_cast<double>(std::max(std::fabs(t.l[i]), std::fabs(t.r[i]))));
    check(peak > 0.25 && peak < 1.0, "eight-note chord at velocity 127", "peak %.1f dBFS", linToDb(peak));
}

static void testEnvelope() {
    const double fs = 48000;
    // Held: the level falls by itself, slower in the bass.
    const auto lasts = [&](int note, double decay) { // seconds until the note is 40 dB under its start
        PianoParams p = plain();
        p.decay = decay;
        const Take t = play(fs, p, note, 100, 10.0);
        const double start = rms(t.l, fs, 0.0, 0.1);
        for (double at = 0.1; at < 9.9; at += 0.05)
            if (rms(t.l, fs, at, at + 0.1) < 0.01 * start) return at;
        return 10.0;
    };
    const double low = lasts(36, 100), mid = lasts(60, 100), high = lasts(84, 100);
    check(low > mid - 0.5 && mid > high && mid > 2.5 && high > 0.5, "held note fades: treble goes first", "%.1f / %.1f / %.1f s to -40 dB", low, mid, high);
    check(lasts(60, 50) < 0.75 * mid && lasts(60, 50) > 0.3 * mid, "decay 50%: gone sooner", "%.1f s", lasts(60, 50));

    // Let go: gone after the release time.
    PianoParams p = plain();
    p.release = 150;
    Take t = play(fs, p, 60, 100, 0.5, 0.5);
    p.release = 600;
    const Take slow = play(fs, p, 60, 100, 0.5, 0.5);
    check(std::fabs(linToDb(rms(slow.l, fs, 0.79, 0.81) / rms(slow.l, fs, 0.49, 0.5)) + 30) < 5, "default release: 30 dB down after 300 ms", "%.1f dB",
          linToDb(rms(slow.l, fs, 0.79, 0.81) / rms(slow.l, fs, 0.49, 0.5)));
    const double before = rms(t.l, fs, 0.45, 0.5), at = rms(t.l, fs, 0.5 + 0.15, 0.5 + 0.16), later = rms(t.l, fs, 0.9, 1.0);
    check(std::fabs(linToDb(at / before) + 60) < 8 && later == 0.0, "release 150 ms: 60 dB down, then silent", "%.1f dB, later %.1e", linToDb(at / before), later);

    // The pedal holds the note; lifting it lets go.
    Piano m;
    m.prepare(fs);
    m.setParams(plain());
    t = Take{{}, {}, fs};
    m.controller(64, 127);
    m.noteOn(60, 100);
    run(m, t, 0.3);
    m.noteOff(60);
    run(m, t, 0.7);
    const double held = rms(t.l, fs, 0.8, 1.0);
    m.controller(64, 0);
    run(m, t, 2.0);
    check(held > 0.003 && rms(t.l, fs, 2.8, 3.0) == 0.0 && m.activeVoices() == 0, "sustain pedal holds, then lets go", "held %.1f dB", linToDb(held));

    // A note held until it has run its course ends without a click, and frees its voice.
    double worst = 0;
    bool freed = true;
    for (int note : {24, 41, 60, 77, 96, 108}) {
        Piano held;
        held.prepare(fs);
        held.setParams(plain());
        held.reset();
        t = Take{{}, {}, fs};
        held.noteOn(note, 127);
        run(held, t, 12.0);
        freed = freed && held.activeVoices() == 0;
        double top = 0, step = 0;
        for (size_t i = 1; i < t.l.size(); ++i) top = std::max(top, static_cast<double>(std::fabs(t.l[i])));
        for (size_t i = static_cast<size_t>(0.3 * fs); i < t.l.size(); ++i) step = std::max(step, static_cast<double>(std::fabs(t.l[i] - t.l[i - 1])));
        worst = std::max(worst, step / top);
    }
    check(freed && worst < 0.5, "a held note dies away by itself, no click", "largest late step %.3f of the peak", worst);
}

static void testStereo() {
    const double fs = 48000;
    const auto correlation = [&](const Take& t, double from, double to) {
        double lr = 0, ll = 0, rr = 0;
        for (size_t i = static_cast<size_t>(from * fs); i < static_cast<size_t>(to * fs); ++i) {
            lr += static_cast<double>(t.l[i]) * t.r[i];
            ll += static_cast<double>(t.l[i]) * t.l[i];
            rr += static_cast<double>(t.r[i]) * t.r[i];
        }
        return lr / std::sqrt(ll * rr + 1e-30);
    };
    double least = 1, most = 0, worstBalance = 0;
    for (int note : {28, 40, 52, 60, 64, 72, 84, 96}) {
        PianoParams p = plain();
        const Take t = play(fs, p, note, 100, 1.5);
        const double c = correlation(t, 0.0, 1.5);
        least = std::min(least, c);
        most = std::max(most, c);
        worstBalance = std::max(worstBalance, std::fabs(linToDb(rms(t.l, fs, 0, 1.5) / rms(t.r, fs, 0, 1.5))));
    }
    check(least > 0.25 && most < 0.95, "every note is stereo: left and right differ", "correlation %.2f to %.2f", least, most);
    check(worstBalance < 4.0, "and balanced, low keys a little left, high a little right", "at most %.1f dB to one side", worstBalance);

    const Take bass = play(fs, plain(), 28, 100, 1.0);
    const double f = noteFreq(28) * 2; // the second partial, about 82 Hz
    check(std::fabs(linToDb(tone(bass.l, fs, 0.5, 1.0, f) / tone(bass.r, fs, 0.5, 1.0, f)) + 0.0) < 3.0, "the bass sits in the middle", "%.1f dB",
          linToDb(tone(bass.l, fs, 0.5, 1.0, f) / tone(bass.r, fs, 0.5, 1.0, f)));

    PianoParams p = plain();
    p.width = 0;
    const Take mono = play(fs, p, 60, 100, 0.5);
    double diff = 0;
    for (size_t i = 0; i < mono.l.size(); ++i) diff = std::max(diff, static_cast<double>(std::fabs(mono.l[i] - mono.r[i])));
    check(diff < 1e-6 && rms(mono.l, fs, 0, 0.5) > 0.01, "width 0%: mono", "largest difference %.1e", diff);

    // Summed to mono, the stereo sound keeps its level.
    const Take wide = play(fs, plain(), 60, 100, 0.5);
    Buf sum(wide.l.size());
    for (size_t i = 0; i < sum.size(); ++i) sum[i] = 0.5f * (wide.l[i] + wide.r[i]);
    check(linToDb(rms(sum, fs, 0, 0.5) / rms(wide.l, fs, 0, 0.5)) > -3.0, "mono sum loses little", "%.1f dB", linToDb(rms(sum, fs, 0, 0.5) / rms(wide.l, fs, 0, 0.5)));

    // Doubling: two halves, one up and one down, so the level wavers.
    p = plain();
    p.detune = 10;
    const Take two = play(fs, p, 69, 100, 2.5);
    double lo = 1e9, hi = 0;
    Buf m2(two.l.size());
    for (size_t i = 0; i < m2.size(); ++i) m2[i] = 0.5f * (two.l[i] + two.r[i]);
    for (double t0 = 1.0; t0 < 2.4; t0 += 0.02) {
        const double v = tone(m2, fs, t0, t0 + 0.04, 440.0);
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    check(hi > 3 * lo, "detune 10 cents: the two halves beat", "level moves %.1f dB", linToDb(hi / lo));
}

static void testVoices() {
    Piano m;
    m.prepare(48000);
    PianoParams p;
    p.detune = 5;
    p.reverb = 100;
    m.setParams(p);
    Take t{{}, {}, 48000};
    m.controller(64, 127);
    for (int round = 0; round < 3; ++round)
        for (int note = 21; note <= 108; ++note) {
            m.noteOn(note, 1 + (note * 7) % 127);
            run(m, t, 0.005);
            m.noteOff(note);
        }
    bool finite = true;
    double peak = 0;
    for (float v : t.l) { finite = finite && std::isfinite(v); peak = std::max(peak, static_cast<double>(std::fabs(v))); }
    check(finite && m.activeVoices() <= kMaxVoices && m.activeVoices() > 32, "264 notes with the pedal down", "%.0f voices, peak %.1f dBFS", m.activeVoices(), linToDb(peak));
    m.controller(123, 0);
    m.controller(64, 0);
    run(m, t, 8.0);
    check(m.activeVoices() == 0 && rms(t.l, 48000, t.l.size() / 48000.0 - 0.5, t.l.size() / 48000.0) == 0.0, "all notes off: silent once the reverb is gone", "%.0f voices",
          m.activeVoices());

    // Out-of-range keys and odd input do no harm.
    m.noteOn(127, 127); m.noteOn(0, 127); m.noteOff(55); m.pitchBend(5.0); m.controller(1, 64);
    p.octave = 2;
    m.setParams(p);
    m.noteOn(127, 100);
    run(m, t, 0.2);
    finite = true;
    for (float v : t.l) finite = finite && std::isfinite(v);
    check(finite, "keys at the edges stay finite", "");
}

static void testSpeed() {
    std::clock_t t0 = std::clock();
    Piano m;
    m.prepare(48000);
    const double build = static_cast<double>(std::clock() - t0) / CLOCKS_PER_SEC;
    check(build < 1.5, "computing the waves", "%.0f ms", build * 1000);
    PianoParams p;
    p.detune = 5;
    m.setParams(p);
    m.controller(64, 127);
    for (int note = 36; note < 68; ++note) m.noteOn(note, 100); // 64 voices
    Take t{{}, {}, 48000};
    t0 = std::clock();
    run(m, t, 10.0);
    const double seconds = static_cast<double>(std::clock() - t0) / CLOCKS_PER_SEC;
    check(seconds < 2.5, "speed with all 64 voices", "%.1fx real time", 10.0 / seconds);
}

static void testFm() {
    const double fs = 48000;
    PianoParams p = plain();
    p.voice = kFmElectric;

    double worst = 0;
    for (double rate : {44100.0, 96000.0})
        for (int note = 28; note <= 100; note += 6) {
            const Take t = play(rate, p, note, 100, 0.8);
            Buf mid(t.l.size());
            for (size_t i = 0; i < mid.size(); ++i) mid[i] = 0.5f * (t.l[i] + t.r[i]);
            const double off = centsOff(mid, rate, 0.4, noteFreq(note));
            if (std::fabs(off) > std::fabs(worst)) worst = off;
        }
    check(std::fabs(worst) < 2.0, "FM: in tune", "worst %+.2f cents", worst);

    // As loud as the workstation voice, give or take.
    double apart = 0;
    for (int note : {40, 52, 64, 76, 88}) {
        const Take a = play(fs, plain(), note, 100, 0.4), b = play(fs, p, note, 100, 0.4);
        apart = std::max(apart, std::fabs(linToDb(std::hypot(rms(b.l, fs, 0, 0.3), rms(b.r, fs, 0, 0.3)) / std::hypot(rms(a.l, fs, 0, 0.3), rms(a.r, fs, 0, 0.3)))));
    }
    check(apart < 4.0, "FM: as loud as the workstation voice", "at most %.1f dB apart", apart);

    // The bell: overtones around fourteen times the note, strong at the start and gone later.
    const Take hard = play(fs, p, 60, 120, 3.0), soft = play(fs, p, 60, 45, 3.0);
    const double f = noteFreq(60);
    const auto bell = [&](const Take& t, double at) { return linToDb((tone(t.l, fs, at, at + 0.1, 13 * f) + tone(t.l, fs, at, at + 0.1, 15 * f)) / tone(t.l, fs, at, at + 0.1, f)); };
    check(bell(hard, 0.02) > -20 && bell(hard, 2.5) < bell(hard, 0.02) - 15, "FM: the bell rings at the start, then fades", "%.1f dB, later %.1f dB", bell(hard, 0.02), bell(hard, 2.5));
    const auto bark = [&](const Take& t, double at) { return linToDb(tone(t.l, fs, at, at + 0.1, 3 * f) / tone(t.l, fs, at, at + 0.1, f)); };
    check(bark(hard, 0.02) > bark(soft, 0.02) + 10 && bark(hard, 2.5) < bark(hard, 0.02) - 4, "FM: hard notes bark, and mellow as they ring", "hard %.1f dB, soft %.1f dB, hard later %.1f dB",
          bark(hard, 0.02), bark(soft, 0.02), bark(hard, 2.5));

    // Stereo, and safe in mono: the two halves never cancel.
    double lr = 0, ll = 0, rr = 0, lo = 1e9, hi = 0;
    const Take t = play(fs, p, 72, 100, 4.0);
    for (size_t i = 0; i < t.l.size(); ++i) { lr += static_cast<double>(t.l[i]) * t.r[i]; ll += static_cast<double>(t.l[i]) * t.l[i]; rr += static_cast<double>(t.r[i]) * t.r[i]; }
    Buf mid(t.l.size());
    for (size_t i = 0; i < mid.size(); ++i) mid[i] = 0.5f * (t.l[i] + t.r[i]);
    for (double at = 0.2; at < 3.8; at += 0.1) {
        const double v = rms(mid, fs, at, at + 0.1) / std::hypot(rms(t.l, fs, at, at + 0.1), rms(t.r, fs, at, at + 0.1));
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    check(lr / std::sqrt(ll * rr) < 0.9 && lr / std::sqrt(ll * rr) > 0.3, "FM: stereo", "correlation %.2f", lr / std::sqrt(ll * rr));
    check(linToDb(hi / lo) < 2.0, "FM: summed to mono nothing cancels", "moves %.1f dB", linToDb(hi / lo));
    p.width = 0;
    const Take mono = play(fs, p, 60, 100, 0.5);
    double diff = 0;
    for (size_t i = 0; i < mono.l.size(); ++i) diff = std::max(diff, static_cast<double>(std::fabs(mono.l[i] - mono.r[i])));
    check(diff < 1e-6, "FM: width 0% is mono", "largest difference %.1e", diff);
    p.width = 100;

    // Top of the keyboard: the bell is left out before it could fold back as false tones.
    const Take top = play(44100, p, 100, 127, 0.5);
    const double ft = noteFreq(100), fold = 44100 - 13 * ft; // where the 13th would land if it were made
    check(tone(top.l, 44100, 0.02, 0.3, fold) < 0.003 * tone(top.l, 44100, 0.02, 0.3, ft), "FM: no folded-back bell on high keys", "%.1f dB under the note",
          -linToDb(tone(top.l, 44100, 0.02, 0.3, fold) / tone(top.l, 44100, 0.02, 0.3, ft)));

    // Release, pedal and running out all work as for the other voice.
    Piano m;
    m.prepare(fs);
    m.setParams(p);
    m.reset();
    Take e{{}, {}, fs};
    m.noteOn(60, 100);
    run(m, e, 0.5);
    m.noteOff(60);
    run(m, e, 1.5);
    const bool released = m.activeVoices() == 0;
    m.noteOn(96, 100);
    run(m, e, 20.0);
    check(released && m.activeVoices() == 0, "FM: notes end after release, and by themselves", "%.0f voices left", m.activeVoices());

    m.controller(64, 127);
    for (int note = 36; note < 100; ++note) m.noteOn(note, 100);
    Take s{{}, {}, fs};
    const std::clock_t t0 = std::clock();
    run(m, s, 5.0);
    const double seconds = static_cast<double>(std::clock() - t0) / CLOCKS_PER_SEC;
    bool finite = true;
    for (float v : s.l) finite = finite && std::isfinite(v);
    check(finite && seconds < 1.6, "FM: speed with all 64 voices", "%.1fx real time", 5.0 / seconds);
}

/** What every voice made of computed waves has to do. */
static void testWaves(int voice, const char* name) {
    const double fs = 48000;
    const std::string tag = std::string(name) + ": ";
    const std::clock_t t0 = std::clock();
    { Piano warm; PianoParams q; q.voice = voice; warm.prepare(fs); warm.setParams(q); }
    const double build = static_cast<double>(std::clock() - t0) / CLOCKS_PER_SEC;
    check(build < 3.0, tag + "working out its waves", "%.0f ms", build * 1000);

    PianoParams p = plain();
    p.voice = voice;
    double worst = 0, lastDb = 0, step = 0, least = 1, most = 0;
    for (int note = 28; note <= 100; note += 3) {
        const Take t = play(fs, p, note, 100, 0.8);
        Buf mid(t.l.size());
        for (size_t i = 0; i < mid.size(); ++i) mid[i] = 0.5f * (t.l[i] + t.r[i]);
        const double off = centsOff(mid, fs, 0.45, noteFreq(note));
        if (std::fabs(off) > std::fabs(worst)) worst = off;
        const double db = linToDb(std::hypot(rms(t.l, fs, 0.0, 0.3), rms(t.r, fs, 0.0, 0.3)));
        if (note > 28) step = std::max(step, std::fabs(db - lastDb));
        lastDb = db;
        double lr = 0, ll = 0, rr = 0;
        for (size_t i = 0; i < t.l.size(); ++i) { lr += static_cast<double>(t.l[i]) * t.r[i]; ll += static_cast<double>(t.l[i]) * t.l[i]; rr += static_cast<double>(t.r[i]) * t.r[i]; }
        least = std::min(least, lr / std::sqrt(ll * rr));
        most = std::max(most, lr / std::sqrt(ll * rr));
    }
    check(std::fabs(worst) < 4.0, tag + "in tune", "worst %+.2f cents", worst);
    check(step < 3.5, tag + "even level from key to key", "largest step %.2f dB", step);
    check(least > 0.0 && most < 0.97, tag + "stereo on every key, the sides never against each other", "correlation %.2f to %.2f", least, most);

    const Take a = play(fs, plain(), 60, 100, 0.4), b = play(fs, p, 60, 100, 0.4);
    const double apart = linToDb(std::hypot(rms(b.l, fs, 0, 0.3), rms(b.r, fs, 0, 0.3)) / std::hypot(rms(a.l, fs, 0, 0.3), rms(a.r, fs, 0, 0.3)));
    check(std::fabs(apart) < 4.0, tag + "as loud as the workstation voice", "%+.1f dB", apart);

    const Take loud = play(fs, p, 60, 127, 0.5), soft = play(fs, p, 60, 40, 0.5);
    const auto bright = [&](const Take& t) {
        double hi = 0;
        for (int k = 5; k <= 12; ++k) hi += tone(t.l, fs, 0.02, 0.3, k * noteFreq(60) * (1 + 2.0e-4 * k * k));
        return linToDb(hi / tone(t.l, fs, 0.02, 0.3, noteFreq(60)));
    };
    check(rms(loud.l, fs, 0, 0.3) > 3 * rms(soft.l, fs, 0, 0.3) && bright(loud) > bright(soft) + 1, tag + "harder is louder and brighter", "%.1f dB louder, %.1f dB brighter",
          linToDb(rms(loud.l, fs, 0, 0.3) / rms(soft.l, fs, 0, 0.3)), bright(loud) - bright(soft));

    p.width = 0;
    const Take mono = play(fs, p, 60, 100, 0.3);
    double diff = 0;
    for (size_t i = 0; i < mono.l.size(); ++i) diff = std::max(diff, static_cast<double>(std::fabs(mono.l[i] - mono.r[i])));
    check(diff < 1e-6, tag + "width 0% is mono", "largest difference %.1e", diff);
    p.width = 100;

    // Held until it has run its course: no click, and the voice is freed.
    double click = 0;
    bool freed = true;
    for (int note : {30, 60, 90}) {
        Piano m;
        m.prepare(fs);
        m.setParams(p);
        m.reset();
        Take t{{}, {}, fs};
        m.noteOn(note, 120);
        run(m, t, 12.0);
        freed = freed && m.activeVoices() == 0;
        double top = 0, jump = 0;
        for (size_t i = 1; i < t.l.size(); ++i) top = std::max(top, static_cast<double>(std::fabs(t.l[i])));
        for (size_t i = static_cast<size_t>(0.3 * fs); i < t.l.size(); ++i) jump = std::max(jump, static_cast<double>(std::fabs(t.l[i] - t.l[i - 1])));
        click = std::max(click, jump / top);
    }
    check(freed && click < 0.5, tag + "a held note dies away by itself, no click", "largest late step %.3f of the peak", click);
}

static void testGrand() {
    const double fs = 48000;
    PianoParams p = plain();
    p.voice = kGrand;
    p.velocity = 100;

    // Two stages: a fast fade at first, a slow aftersound later.
    const Take t = play(fs, p, 60, 110, 7.0);
    const double early = linToDb(rms(t.l, fs, 0.1, 0.3) / rms(t.l, fs, 1.1, 1.3)), late = linToDb(rms(t.l, fs, 3.5, 3.7) / rms(t.l, fs, 5.5, 5.7)) / 2.0;
    check(early > 1.6 * late && late > 0.3, "Grand: fades fast at first, then slowly", "%.1f dB/s, later %.1f dB/s", early, late);

    // The hammer: a soft note is nearly all fundamental, a hard one is rich.
    const auto upper = [&](int vel) {
        const Take n = play(fs, p, 48, vel, 0.5);
        double hi = 0;
        for (int k = 8; k <= 20; ++k) hi += tone(n.l, fs, 0.02, 0.3, k * noteFreq(48) * std::sqrt(1 + 9.0e-5 * k * k));
        return linToDb(hi / tone(n.l, fs, 0.02, 0.3, noteFreq(48)));
    };
    check(upper(127) > upper(30) + 10, "Grand: a hard note is much richer than a soft one", "upper partials %.1f dB hard, %.1f dB soft", upper(127), upper(30));

    // Bass rings long, treble short.
    const auto lasts = [&](int note) {
        const Take n = play(fs, p, note, 100, 10.0);
        const double start = rms(n.l, fs, 0.0, 0.1);
        for (double at = 0.1; at < 9.8; at += 0.05)
            if (rms(n.l, fs, at, at + 0.1) < 0.03 * start) return at;
        return 10.0;
    };
    const double low = lasts(33), mid = lasts(60), high = lasts(93);
    check(low >= mid && mid > 2 * high && high > 0.15, "Grand: bass rings long, treble short", "%.1f / %.1f / %.1f s to -30 dB", low, mid, high);

    // Measured in stereo, but kept in hand: no key leans far to one side or thins out in mono.
    double lean = 0, loss = 0;
    for (int note = 21; note <= 108; note += 3)
        for (int vel : {40, 85, 127}) {
            const Take n = play(fs, p, note, vel, 1.0);
            Buf mid(n.l.size());
            for (size_t i = 0; i < mid.size(); ++i) mid[i] = 0.5f * (n.l[i] + n.r[i]);
            lean = std::max(lean, std::fabs(linToDb(rms(n.l, fs, 0, 1) / rms(n.r, fs, 0, 1))));
            loss = std::min(loss, linToDb(rms(mid, fs, 0, 1) / std::hypot(rms(n.l, fs, 0, 1), rms(n.r, fs, 0, 1)) * std::sqrt(2.0)));
        }
    check(lean < 4.5 && loss > -3.5, "Grand: every key near the middle, and whole in mono", "at most %.1f dB to a side, %.1f dB lost in mono", lean, loss);

    // Dampers: a middle key stops when let go, a top key has none and rings on.
    const Take stopped = play(fs, p, 60, 100, 0.2, 0.6), ringing = play(fs, p, 96, 100, 0.2, 0.6);
    const double a = linToDb(rms(stopped.l, fs, 0.6, 0.7) / rms(stopped.l, fs, 0.1, 0.2)), b = linToDb(rms(ringing.l, fs, 0.6, 0.7) / rms(ringing.l, fs, 0.1, 0.2));
    check(a < -40 && b > -25, "Grand: dampers stop a middle key, not a top key", "%.1f dB, top key %.1f dB", a, b);
}

/**
 * On the audio thread a voice's waves are never computed: the piano asks for them and keeps the
 * voice it has until they are there. Must run before anything else has asked for the Dance voice.
 */
static void testRealtimeVoiceChange() {
    using Clock = std::chrono::steady_clock;
    Piano m;
    m.prepare(48000.0);
    PianoParams p = plain();
    p.voice = kDance;
    const Clock::time_point t0 = Clock::now();
    m.setParamsRealtime(p);
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    check(ms < 50.0 && Bank::ready(kDance) == nullptr, "realtime voice change returns at once", "%.2f ms, waves there: %.0f", ms, static_cast<double>(Bank::ready(kDance) != nullptr));
    check(m.soundingVoice() == kWorkstation && m.params().voice == kDance, "the old voice stays until then", "sounding %.0f, asked for %.0f", static_cast<double>(m.soundingVoice()), static_cast<double>(m.params().voice));
    Take t{{}, {}, 48000.0};
    m.noteOn(60, 100);
    run(m, t, 0.05);
    double peak = 0;
    for (float v : t.l) peak = std::max(peak, static_cast<double>(std::fabs(v)));
    check(peak > 0.01 && m.activeVoices() == 1, "and plays", "peak %.3f", peak);
    double waited = 0;
    for (; waited < 20000.0 && m.soundingVoice() != kDance; waited += 5.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        run(m, t, 0.005);
    }
    check(m.soundingVoice() == kDance && Bank::ready(kDance) != nullptr, "the new voice takes over when its waves are there", "after %.0f ms", waited);
    // BH-004: how long the waves take depends on the machine, so nothing may be asked of the note that was
    // sounding meanwhile (on a slow machine it has died away). A new note must get the new voice.
    const int before = m.activeVoices();
    m.noteOn(72, 100);
    run(m, t, 0.05);
    check(m.activeVoices() == before + 1, "BH-004 a note played after the change sounds", "%.0f voices before, %.0f after", static_cast<double>(before), static_cast<double>(m.activeVoices()));
}

/** Settings far outside their range must not take the engine outside its tables, nor silence it. */
static void testWildSettings() {
    bool numbers = true;
    double top = 0, quietest = 1e9;
    for (int voice : {static_cast<int>(kFmElectric), static_cast<int>(kWorkstation), 99, -3}) {
        for (int field = 0; field < 4; ++field) {
            for (double wild : {1e6, -1e6}) {
                Piano m;
                m.prepare(48000.0);
                PianoParams p = plain();
                p.voice = voice;
                if (field == 0) p.tone = wild;
                else if (field == 1) p.detune = wild;
                else if (field == 2) p.volume = wild > 0 ? wild : 0.0;
                else p.octave = static_cast<int>(wild);
                m.setParams(p);
                Take t{{}, {}, 48000.0};
                m.noteOn(60, 127);
                m.noteOn(64, 1);
                run(m, t, 0.2);
                double peak = 0;
                for (size_t i = 0; i < t.l.size(); ++i) {
                    uint32_t a, b;
                    std::memcpy(&a, &t.l[i], 4);
                    std::memcpy(&b, &t.r[i], 4);
                    numbers = numbers && (a & 0x7f800000u) != 0x7f800000u && (b & 0x7f800000u) != 0x7f800000u;
                    peak = std::max(peak, static_cast<double>(std::max(std::fabs(t.l[i]), std::fabs(t.r[i]))));
                }
                top = std::max(top, peak);
                quietest = std::min(quietest, peak);
            }
        }
    }
    check(numbers && top < 8.0 && quietest > 1e-4, "settings far out of range: sound, bounded, no crash", "peaks between %.4f and %.3f", quietest, top);
}

/** "Reset all controllers" puts the pitch bend, the modulation wheel and the pedal back. */
static void testResetControllers() {
    Piano a, b;
    a.prepare(48000.0);
    b.prepare(48000.0);
    a.setParams(plain());
    b.setParams(plain());
    b.pitchBend(1.0);
    b.controller(1, 127);
    b.controller(64, 127);
    b.controller(121, 0);
    Take ta{{}, {}, 48000.0}, tb{{}, {}, 48000.0};
    a.noteOn(60, 100);
    b.noteOn(60, 100);
    run(a, ta, 0.3);
    run(b, tb, 0.3);
    size_t different = 0;
    for (size_t i = 0; i < ta.l.size(); ++i) different += ta.l[i] != tb.l[i] ? 1 : 0;
    check(different == 0, "controller 121 undoes pitch bend and vibrato", "%.0f samples differ from a note played straight", static_cast<double>(different));
    b.noteOff(60);
    run(b, tb, 3.0);
    check(b.activeVoices() == 0, "and lifts the pedal", "%.0f voices still sounding", static_cast<double>(b.activeVoices()));
}

#ifdef NO_CONCERT
/** Built without the recordings: asking for the Concert Grand leaves the voice there was, sounding. */
static void testWithoutConcert() {
    const double fs = 48000;
    Piano m;
    m.prepare(fs);
    PianoParams p = plain();
    p.voice = kConcert;
    m.setParams(p);
    m.noteOn(60, 100);
    Take t{{}, {}, fs};
    run(m, t, 0.3);
    check(Bank::missing(kConcert) && m.soundingVoice() == kWorkstation && rms(t.l, fs, 0, 0.3) > 0.001, "no recordings: the old voice plays on", "voice %.0f", static_cast<double>(m.soundingVoice()));
    Piano n; // the same, asked for on the audio thread
    n.prepare(fs);
    n.setParamsRealtime(p);
    n.noteOn(60, 100);
    Take u{{}, {}, fs};
    run(n, u, 0.3);
    check(n.soundingVoice() == kWorkstation && rms(u.l, fs, 0, 0.3) > 0.001, "and when asked for while playing", "voice %.0f", static_cast<double>(n.soundingVoice()));
}
#else
/** The recorded grand: what holds for recordings, not for waves made to measure. */
static void testConcert() {
    const double fs = 48000;
    Piano keeper; // holds on to the recordings between the pianos made below
    keeper.prepare(fs);
    PianoParams p = plain();
    p.voice = kConcert;
    p.velocity = 100;
    const auto t0 = std::chrono::steady_clock::now();
    keeper.setParams(p);
    const double load = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    check(keeper.soundingVoice() == kConcert && load < 20.0, "Concert: its recordings load", "%.2f s", load);

    // Every key at every layer sounds, near its pitch (a piano is tuned stretched), without a wait, near the middle.
    double cents = 0, lean = 0, late = 0, weakest = 1e9;
    for (int note = 21; note <= 108; ++note)
        for (int vel : {18, 68, 115}) {
            const Take t = play(fs, p, note, vel, 0.6);
            Buf mid(t.l.size());
            double top = 0;
            for (size_t i = 0; i < mid.size(); ++i) { mid[i] = 0.5f * (t.l[i] + t.r[i]); top = std::max(top, static_cast<double>(std::fabs(mid[i]))); }
            weakest = std::min(weakest, linToDb(top));
            if (note >= 40 && note <= 88) cents = std::max(cents, std::fabs(centsOff(mid, fs, 0.35, noteFreq(note))));
            lean = std::max(lean, std::fabs(linToDb(rms(t.l, fs, 0, 0.5) / rms(t.r, fs, 0, 0.5))));
            size_t i = 0;
            while (std::fabs(mid[i]) < 0.1 * top) ++i;
            late = std::max(late, 1000.0 * i / fs);
        }
    // The limits of the next ones are what the recordings themselves do (measured 2026-12-17): a stretched tuning
    // with beating unisons (measured on both sides together, where they partly cancel), and some lean of a key to a side, less of it since ConcertTrim.hpp evens that out.
    check(weakest > -80.0, "Concert: every key sounds", "the weakest peaks at %.1f dBFS", weakest);
    check(cents < 35.0, "Concert: every key at its pitch", "at most %.1f cents from equal temperament", cents);
    check(late < 8.0, "Concert: every key speaks at once", "at most %.1f ms to a tenth of the peak", late);
    check(lean < 6.0, "Concert: no key all on one side", "at most %.1f dB to a side", lean);

    // Harder is louder at every step of velocity, also where one layer takes over from the next.
    double least = 1e9, most = -1e9;
    for (int note : {33, 60, 62, 83, 84, 87}) {
        double last = 0;
        for (int vel = 8; vel <= 127; vel += 7) {
            const Take t = play(fs, p, note, vel, 0.3);
            const double db = linToDb(std::hypot(rms(t.l, fs, 0, 0.3), rms(t.r, fs, 0, 0.3)));
            if (vel > 8) { least = std::min(least, db - last); most = std::max(most, db - last); }
            last = db;
        }
    }
    check(least > -0.5 && most < 6.0, "Concert: velocity without holes or jumps", "steps of 7: %+.2f to %+.2f dB", least, most);

    PianoParams flat = p;
    flat.velocity = 0;
    const Take s = play(fs, flat, 60, 10, 0.3), h = play(fs, flat, 60, 127, 0.3);
    check(s.l == h.l && s.r == h.r, "Concert: velocity 0%, every touch the same", "%.1f dBFS", linToDb(rms(s.l, fs, 0, 0.3)));

    const Take a = play(fs, plain(), 60, 100, 0.4);
    PianoParams d = plain();
    d.voice = kConcert;
    const Take b = play(fs, d, 60, 100, 0.4);
    const double apart = linToDb(std::hypot(rms(b.l, fs, 0, 0.3), rms(b.r, fs, 0, 0.3)) / std::hypot(rms(a.l, fs, 0, 0.3), rms(a.r, fs, 0, 0.3)));
    check(std::fabs(apart) < 4.0, "Concert: as loud as the workstation voice", "%+.1f dB", apart);

    // Dampers: quick in the middle, slower in the bass, none at the top. The pedal holds them off.
    const auto fall = [&](int note) {
        const Take t = play(fs, p, note, 100, 0.3, 0.6);
        return linToDb(rms(t.l, fs, 0.4, 0.5) / rms(t.l, fs, 0.2, 0.3));
    };
    const double low = fall(28), middle = fall(64), top = fall(100);
    check(middle < -15.0 && low > middle + 3.0 && top > -15.0, "Concert: dampers", "after 0.1 s: bass %.1f, middle %.1f, top %.1f dB", low, middle, top);

    // Struck again and again with the pedal down: the old notes make way, also on the top keys.
    {
        Piano m;
        m.prepare(fs);
        m.setParams(p);
        m.reset();
        Take t{{}, {}, fs};
        m.controller(64, 127);
        for (int i = 0; i < 20; ++i) { m.noteOn(60, 90); m.noteOn(100, 90); run(m, t, 0.2); }
        check(m.activeVoices() <= 8, "Concert: repeated keys do not pile up", "%.0f voices", static_cast<double>(m.activeVoices()));
    }

    // Held for longer than its recording lasts, a note rings on and dies away, and ends at last. Its level
    // swings no more than it does in the recording itself, where strings beat against each other.
    {
        double step = -1e9, rise = -1e9, left = 1e9;
        for (int note : {21, 40, 57, 69, 84}) {
            const Take t = play(fs, p, note, 90, 16.0);
            const auto level = [&](double at) { return linToDb(std::hypot(rms(t.l, fs, at, at + 0.25), rms(t.r, fs, at, at + 0.25))); };
            const double ends = concert::kSeconds[note - 21] - concert::kFadeOut;
            const auto swing = [&](double from, double to) {
                double most = 0;
                for (double at = from; at + 0.5 < to && level(at) > -100.0; at += 0.0625) most = std::max(most, std::fabs(level(at + 0.25) - level(at)));
                return most;
            };
            step = std::max(step, swing(ends - 0.4, 15.0) - swing(0.8, ends - concert::kRoundFade));
            rise = std::max(rise, level(ends + 4.0) - level(ends - 0.5));
            left = std::min(left, level(ends + 2.0) - level(ends - 0.5));
        }
        check(step < 2.0 && rise < -2.0 && left > -40.0, "Concert: a long note rings on past its recording", "swings %+.1f dB against the recording, two seconds on %.1f dB", step, left);
        Piano m;
        m.prepare(fs);
        m.setParams(p);
        m.reset();
        Take t{{}, {}, fs};
        for (int note = 21; note <= 108; note += 3) m.noteOn(note, 127);
        run(m, t, 90.0);
        check(m.activeVoices() == 0, "Concert: and ends at last", "%.0f voices left after 90 s", static_cast<double>(m.activeVoices()));
    }

    // The hall, at any sample rate: as loud, ringing for seconds, then exactly silent.
    PianoParams wet = p;
    wet.reverb = 100;
    double base = 0, off = 0;
    bool quiet = true, rings = true;
    for (double rate : {48000.0, 8000.0, 44100.0, 88200.0, 96000.0, 192000.0, 384000.0}) {
        const Take t = play(rate, wet, 60, 100, 0.3, 6.0);
        const double db = linToDb(std::hypot(rms(t.l, rate, 0, 0.3), rms(t.r, rate, 0, 0.3))), tail = linToDb(rms(t.l, rate, 1.0, 1.2)) - db;
        if (rate == 48000.0) base = db;
        off = std::max(off, std::fabs(db - base));
        rings = rings && tail > -60.0 && tail < -15.0;
        quiet = quiet && rms(t.l, rate, 5.5, 6.2) == 0.0 && rms(t.r, rate, 5.5, 6.2) == 0.0;
    }
    check(off < 1.0, "Concert: the hall at 8 to 384 kHz", "levels at most %.2f dB apart", off);
    check(rings && quiet, "Concert: the hall rings on, then falls silent", "%.0f %.0f", rings, quiet);

    // Reverb from dry to full: no dip on the way, where dry and hall are mixed.
    double lowest = 1e9, highest = -1e9;
    for (int reverb = 0; reverb <= 100; reverb += 5) {
        wet.reverb = reverb;
        const Take t = play(fs, wet, 60, 100, 0.3);
        const double db = linToDb(std::hypot(rms(t.l, fs, 0, 0.3), rms(t.r, fs, 0, 0.3)));
        lowest = std::min(lowest, db);
        highest = std::max(highest, db);
    }
    check(highest - lowest < 5.0, "Concert: reverb from dry to the hall", "levels %.1f dB apart", highest - lowest);

    // Speed: all voices at once in the hall.
    {
        Piano m;
        m.prepare(fs);
        wet.reverb = 100;
        m.setParams(wet);
        m.reset();
        m.controller(64, 127);
        for (int note = 30; note < 94; ++note) m.noteOn(note, 100);
        Take t{{}, {}, fs};
        const std::clock_t c0 = std::clock();
        run(m, t, 2.0);
        const double seconds = static_cast<double>(std::clock() - c0) / CLOCKS_PER_SEC;
        check(seconds < 1.0, "Concert: speed, 64 voices and the hall", "%.1fx real time", 2.0 / seconds);
    }
}

/** The recordings go when the last piano goes, and come back. Runs after testConcert. */
static void testConcertLetGo() {
    check(Bank::ready(kConcert) == nullptr, "Concert: the memory is given back", "%.0f", 0.0);
    Piano m; // asked for on the audio thread this time
    m.prepare(48000);
    PianoParams p = plain();
    p.voice = kConcert;
    m.setParamsRealtime(p);
    Take t{{}, {}, 48000};
    double waited = 0;
    for (; waited < 20000.0 && m.soundingVoice() != kConcert; waited += 5.0) {
        run(m, t, 0.005);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(m.soundingVoice() == kConcert, "Concert: and loads again while playing", "after %.0f ms", waited);
}
#endif

int main() {
#ifdef NO_CONCERT
    testWithoutConcert();
    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
#else
    testRealtimeVoiceChange();
    testSpeed();
    testFm();
    testWaves(kStage, "Stage");
    testWaves(kDance, "Dance");
    testWaves(kGrand, "Grand");
    testGrand();
    testConcert();
    testConcertLetGo();
    testPitch();
    testVibrato();
    testLevels();
    testEnvelope();
    testStereo();
    testVoices();
    testWildSettings();
    testResetControllers();
    std::printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures ? 1 : 0;
#endif
}
