// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// HNL Synth Pad: the engine. A polyphonic pad synthesizer: every note is seven detuned oscillators
// that drift a little, spread over left and right, through a 24 dB low-pass filter per side. The
// notes together pass a low cut, an ensemble chorus, a reverb and a width stage.
// Header-only, no dependencies beyond common/dsp.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../../../common/dsp/Filters.hpp"
#include "../../../common/dsp/Reverb.hpp"

namespace hnl {

struct PadParams {
    double volume = 0.0;     // dB
    double shape = 0.0;      // percent: 0 sawtooth, 100 square
    double detune = 12.0;    // cents between the middle oscillator and the outer two
    double sub = 0.0;        // percent: a sine an octave below
    double cutoff = 1000.0;  // Hz, for middle C; other keys follow by a third of their distance
    double resonance = 15.0; // percent
    double sweep = 30.0;     // percent: the filter opens (above 0) or closes (below 0) as a note comes up, by up to three octaves
    double motion = 60.0;    // percent: how far the filter wanders by itself, two octaves each way at 100
    double rate = 0.04;      // Hz: how fast it wanders
    double attack = 500.0;   // ms until a note is at full level
    double release = 3000.0; // ms to fall 60 dB after the key is let go
    double velocity = 30.0;  // percent: how much playing harder adds level and brightness
    double ensemble = 60.0;  // percent
    double width = 80.0;     // percent: 0 mono, 50 as the oscillators lie, 100 the sides twice as loud
    double reverb = 25.0;    // percent
    double tune = 0.0;       // cents
    int octave = 0;          // -2 .. +2
    double lowCut = 150.0;   // Hz: below this the sound thins out, 12 dB per octave
    int slope = 0;           // of the filter: 0 is 12 dB per octave, 1 is 24
};

/** Written by the audio thread, read by the UI thread. */
struct PadMeters {
    std::atomic<float> outPeak[2] = {}; // linear, held until taken
    std::atomic<float> voices{0.0f};
};

/** A sine and its cosine, turned a fixed angle every sample. */
struct Rotor {
    double s = 0.0, c = 1.0, sinW = 0.0, cosW = 1.0;
    void set(double hz, double fs) {
        const double w = 2.0 * kPi * hz / fs;
        sinW = std::sin(w);
        cosW = std::cos(w);
    }
    void reset(double turns = 0.0) {
        s = std::sin(2.0 * kPi * turns);
        c = std::cos(2.0 * kPi * turns);
    }
    inline void step() {
        const double s2 = s * cosW + c * sinW, c2 = c * cosW - s * sinW;
        const double keep = 1.5 - 0.5 * (s2 * s2 + c2 * c2); // holds the length at one
        s = s2 * keep;
        c = c2 * keep;
    }
};

/**
 * The chorus of a string machine: three delays per side, each moved by a slow and a fast sine, a
 * third of a turn apart, and the right side a sixth of a turn from the left.
 */
class Ensemble {
public:
    void prepare(double fs) {
        fs_ = fs;
        size_t size = 64;
        while (size < static_cast<size_t>(0.016 * fs) + 8) size <<= 1;
        for (auto& b : buf_) b.assign(size, 0.0);
        mask_ = size - 1;
        slow_.set(0.43, fs);
        fast_.set(5.7, fs);
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 3; ++k) {
                const double turn = 2.0 * kPi * (k / 3.0 + c / 6.0);
                tapCos_[c][k] = std::cos(turn);
                tapSin_[c][k] = std::sin(turn);
            }
        reset();
    }
    void reset() {
        for (auto& b : buf_) std::fill(b.begin(), b.end(), 0.0);
        pos_ = 0;
        slow_.reset();
        fast_.reset(0.3);
    }
    /** Returns the moved copies only; the caller mixes them with the signal itself. */
    inline void process(double l, double r, double& wetL, double& wetR) {
        buf_[0][pos_] = l;
        buf_[1][pos_] = r;
        slow_.step();
        fast_.step();
        double wet[2];
        for (int c = 0; c < 2; ++c) {
            double sum = 0.0;
            for (int k = 0; k < 3; ++k) {
                const double seconds = kBase + kSlowDepth * (slow_.s * tapCos_[c][k] + slow_.c * tapSin_[c][k])
                                     + kFastDepth * (fast_.s * tapCos_[c][k] + fast_.c * tapSin_[c][k]);
                const double back = seconds * fs_;
                const size_t whole = static_cast<size_t>(back);
                const double frac = back - static_cast<double>(whole);
                const double a = buf_[c][(pos_ - whole) & mask_], b = buf_[c][(pos_ - whole - 1) & mask_];
                sum += a + frac * (b - a);
            }
            wet[c] = sum * 0.5773502691896258;
        }
        pos_ = (pos_ + 1) & mask_;
        wetL = wet[0];
        wetR = wet[1];
    }

private:
    // The slow sine bends the pitch by 10 cents at most, the fast one by 7.
    static constexpr double kBase = 0.0095, kSlowDepth = 0.0022, kFastDepth = 0.00012;
    double fs_ = 48000.0;
    std::vector<double> buf_[2];
    size_t mask_ = 0, pos_ = 0;
    Rotor slow_, fast_;
    double tapCos_[2][3] = {}, tapSin_[2][3] = {};
};

class Pad {
public:
    static constexpr int kVoices = 16, kUnison = 7;

    Pad() = default;
    Pad(const Pad&) = delete;
    Pad& operator=(const Pad&) = delete;

    void prepare(double sampleRate) {
        fs_ = sampleRate > 0.0 ? sampleRate : 48000.0;
        ensemble_.prepare(fs_);
        reverb_.prepare(fs_);
        reverb_.setDecay(3.2);
        reverb_.setDamping(3500.0);
        gainCoef_ = onePoleCoef(20.0, fs_);
        slowCoef_ = onePoleCoef(40.0, fs_ / kChunk);
        // Each oscillator's own drift: noise through a low-pass at about 0.7 Hz, brought to a spread of one.
        driftKeep_ = std::exp(-2.0 * kPi * 0.7 * kChunk / fs_);
        driftGain_ = std::sqrt(1.0 - driftKeep_ * driftKeep_) * 1.7320508;
        configure();
        reset();
    }

    void reset() {
        for (Voice& v : voices_) v.active = false;
        for (Biquad& f : lowCut_) f.reset();
        ensemble_.reset();
        reverb_.reset();
        volume_ = volumeT_; rev_ = revT_; ens_ = ensT_; side_ = sideT_;
        cut_ = p_.cutoff;
        wheel_ = wheelT_ = 0.0;
        pedal_ = false;
        bend_ = 1.0;
        bendAt_ = 0.0;
        tail_ = 0;
        motionA_ = 0.0; motionB_ = 0.31; motionC_ = 0.62;
        untilSteer_ = 0;
        aim();
    }

    void setParams(const PadParams& p) {
        p_ = p;
        p_.octave = std::clamp(p.octave, -2, 2);
        p_.volume = std::clamp(p.volume, -120.0, 24.0);
        p_.shape = std::clamp(p.shape, 0.0, 100.0);
        p_.detune = std::clamp(p.detune, 0.0, 100.0);
        p_.sub = std::clamp(p.sub, 0.0, 100.0);
        p_.cutoff = std::clamp(p.cutoff, 20.0, 20000.0);
        p_.resonance = std::clamp(p.resonance, 0.0, 100.0);
        p_.sweep = std::clamp(p.sweep, -100.0, 100.0);
        p_.motion = std::clamp(p.motion, 0.0, 100.0);
        p_.rate = std::clamp(p.rate, 0.001, 20.0);
        p_.attack = std::clamp(p.attack, 0.5, 20000.0);
        p_.release = std::clamp(p.release, 5.0, 30000.0);
        p_.velocity = std::clamp(p.velocity, 0.0, 100.0);
        p_.ensemble = std::clamp(p.ensemble, 0.0, 100.0);
        p_.width = std::clamp(p.width, 0.0, 100.0);
        p_.reverb = std::clamp(p.reverb, 0.0, 100.0);
        p_.tune = std::clamp(p.tune, -1200.0, 1200.0);
        p_.lowCut = std::clamp(p.lowCut, 10.0, 2000.0);
        p_.slope = std::clamp(p.slope, 0, 1);
        configure();
        for (Voice& v : voices_) if (v.active) shape(v);
    }

    const PadParams& params() const { return p_; }

    PadMeters meters;

    // ---------------------------------------------------------------- MIDI

    void noteOn(int key, int velocity) {
        if (velocity <= 0) { noteOff(key); return; }
        const int note = key + 12 * p_.octave;
        if (note < 0 || note > 127) return;
        for (Voice& v : voices_) // the same key again: the old note makes way
            if (v.active && v.key == key) v.held = v.sustained = false;
        Voice& v = allocate();
        v.active = true;
        v.key = key;
        v.note = note;
        v.velocity = velocity / 127.0;
        v.held = true;
        v.sustained = false;
        v.env = 0.0;
        v.rising = true;
        v.open = 0.0;
        v.subPhase = 0.0;
        // Detuned oscillators start anywhere in their cycle. In tune they start together and stay
        // together, as one wave: apart, they would give every note another colour.
        for (int k = 0; k < kUnison; ++k) {
            v.phase[k] = apart_ * random();
            v.drift[k] = 0.0;
        }
        for (auto& side : v.filter) for (double& s : side) s = 0.0;
        shape(v);
        steer(v);
    }

    void noteOff(int key) {
        for (Voice& v : voices_)
            if (v.active && v.key == key && v.held) {
                v.held = false;
                v.sustained = pedal_;
            }
    }

    void controller(int number, int value) {
        if (number == 1) {
            modWheel(value / 127.0);
        } else if (number == 64) {
            pedal_ = value >= 64;
            if (!pedal_) for (Voice& v : voices_) v.sustained = false;
        } else if (number == 121) { // reset all controllers
            pedal_ = false;
            for (Voice& v : voices_) v.sustained = false;
            wheelT_ = 0.0;
            pitchBend(0.0);
        } else if (number == 120) {
            for (Voice& v : voices_) v.active = false;
        } else if (number == 123) {
            for (Voice& v : voices_) v.held = v.sustained = false;
        }
    }

    /** value: -1 .. +1, two semitones each way. */
    void pitchBend(double value) {
        bendAt_ = value >= -1.0 && value <= 1.0 ? value : (value > 1.0 ? 1.0 : (value < -1.0 ? -1.0 : 0.0)); // not a number: the middle
        bend_ = std::pow(2.0, 2.0 * bendAt_ / 12.0);
        for (Voice& v : voices_) if (v.active) shape(v);
    }

    /** value: 0 .. 1. The modulation wheel opens the filter, by up to two and a half octaves. */
    void modWheel(double value) { wheelT_ = value >= 0.0 && value <= 1.0 ? value : (value > 1.0 ? 1.0 : 0.0); }

    /** Where the two wheels stand, whoever moved them last: -1 .. +1 and 0 .. 1. */
    double bendPosition() const { return bendAt_; }
    double wheelPosition() const { return wheelT_; }

    int activeVoices() const {
        int n = 0;
        for (const Voice& v : voices_) n += v.active ? 1 : 0;
        return n;
    }

    // --------------------------------------------------------------- audio

    /** Writes `frames` samples of output. */
    void process(float* left, float* right, int frames) {
        if (frames <= 0) return;
        ScopedNoDenormals guard;
        double pk[2] = {0, 0};
        int sounding = 0;

        // The filters are set every kChunk samples, counted on from the last block: the sound does not
        // depend on the block lengths the DAW happens to use.
        for (int start = 0, n = 0; start < frames; start += n) {
            if (untilSteer_ <= 0) {
                wander();
                for (Voice& v : voices_) if (v.active) steer(v);
                untilSteer_ = kChunk;
            }
            n = std::min(untilSteer_, frames - start);
            untilSteer_ -= n;
            std::fill(mixL_, mixL_ + n, 0.0);
            std::fill(mixR_, mixR_ + n, 0.0);
            sounding = 0;
            for (Voice& v : voices_) {
                if (!v.active) continue;
                render(v, n);
                ++sounding;
            }
            if (sounding > 0) tail_ = static_cast<long>(kTailSeconds * fs_); // let the reverb ring out, then rest
            const bool idle = sounding == 0 && tail_ <= 0;
            for (int i = 0; i < n; ++i) {
                volume_ = volumeT_ + gainCoef_ * (volume_ - volumeT_);
                rev_ = revT_ + gainCoef_ * (rev_ - revT_);
                ens_ = ensT_ + gainCoef_ * (ens_ - ensT_);
                side_ = sideT_ + gainCoef_ * (side_ - sideT_);
                double l = mixL_[i] * volume_, r = mixR_[i] * volume_;
                if (!idle) {
                    l = lowCut_[0].process(l);
                    r = lowCut_[1].process(r);
                    double wl, wr;
                    ensemble_.process(l, r, wl, wr);
                    l = l * (1.0 - 0.65 * ens_) + 0.9 * ens_ * wl;
                    r = r * (1.0 - 0.65 * ens_) + 0.9 * ens_ * wr;
                    reverb_.process(l, r, wl, wr);
                    l += rev_ * wl;
                    r += rev_ * wr;
                    // Width, last of all, so that 0% is mono whatever else is on: the sides louder or softer
                    // than the middle, at about the same loudness.
                    const double even = 1.0 / std::sqrt(0.5 * (1.0 + side_ * side_));
                    const double mid = 0.5 * (l + r) * even, sides = 0.5 * (l - r) * side_ * even;
                    l = mid + sides;
                    r = mid - sides;
                }
                pk[0] = std::max(pk[0], std::fabs(l));
                pk[1] = std::max(pk[1], std::fabs(r));
                left[start + i] = static_cast<float>(l);
                right[start + i] = static_cast<float>(r);
            }
            if (tail_ > 0) {
                tail_ -= n;
                if (tail_ <= 0) {
                    for (Biquad& f : lowCut_) f.reset();
                    ensemble_.reset();
                    reverb_.reset();
                }
            }
        }
        meters.voices.store(static_cast<float>(sounding), std::memory_order_relaxed);
        for (int c = 0; c < 2; ++c)
            if (static_cast<float>(pk[c]) > meters.outPeak[c].load(std::memory_order_relaxed))
                meters.outPeak[c].store(static_cast<float>(pk[c]), std::memory_order_relaxed);
    }

private:
    struct Voice {
        bool active = false, held = false, sustained = false, rising = false;
        int key = 0, note = 60;
        double velocity = 1.0, level = 0.0;
        double env = 0.0;          // level of the note, 0..1
        double open = 0.0;         // how far the filter has come to where it settles, 0..1
        double inc = 0.0;          // cycles per sample of the middle oscillator
        double keyOctaves = 0.0;   // where the filter stands for this key and velocity, in octaves from the Cutoff knob
        double phase[kUnison] = {}, drift[kUnison] = {}, step[kUnison] = {};
        double gain[2][kUnison] = {}; // of each oscillator to the left and to the right
        double subPhase = 0.0;
        double filter[2][4] = {};  // per side: two state-variable sections, two states each
        double coef[2][6] = {};    // per side: what steer() worked out for the two sections
    };

    /** What a naive sawtooth lacks around its jump, so that it does not fold back (polyBLEP). */
    static inline double blep(double t, double dt) {
        if (t < dt) {
            t /= dt;
            return t + t - t * t - 1.0;
        }
        if (t > 1.0 - dt) {
            t = (t - 1.0) / dt;
            return t * t + t + t + 1.0;
        }
        return 0.0;
    }

    /** 0 .. 1 */
    double random() {
        seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5;
        return static_cast<double>(seed_ >> 8) * (1.0 / 16777216.0);
    }

    /** A free voice, or else the quietest one; a key that was let go makes way before one still held. */
    Voice& allocate() {
        Voice* quietest = &voices_[0];
        for (Voice& v : voices_) {
            if (!v.active) return v;
            const double a = (v.env + 0.01) * (v.held ? 100.0 : 1.0), b = (quietest->env + 0.01) * (quietest->held ? 100.0 : 1.0);
            if (a < b) quietest = &v;
        }
        return *quietest;
    }

    /** Everything about the whole instrument that follows from the controls. */
    void configure() {
        volumeT_ = dbToLin(p_.volume);
        const double r = p_.reverb / 100.0;
        revT_ = 1.5 * r * r;
        ensT_ = p_.ensemble / 100.0;
        sideT_ = p_.width / 50.0;

        // Up to full level in the attack time, on a curve that aims a quarter higher and is cut off at the top.
        attackCoef_ = 1.0 - std::exp(-1.6094 / (0.001 * p_.attack * fs_));
        // The filter takes three times as long, so that a note keeps opening after it has arrived.
        openCoef_ = 1.0 - std::exp(-1.0 / (0.001 * (3.0 * p_.attack + 30.0) * fs_));
        releaseCoef_ = std::exp(-6.908 / (0.001 * p_.release * fs_)); // 60 dB down in that time

        // One section falls 12 dB per octave, two fall 24; Resonance sharpens the last one.
        const double flat = p_.slope == 1 ? 1.3066 : 0.7071;
        q_ = flat * std::pow(9.0, p_.resonance / 100.0);
        filterGain_ = std::pow(q_ / flat, -0.35);
        for (Biquad& f : lowCut_) f.set(designHighpass(fs_, p_.lowCut, 0.7071));
        square_ = p_.shape / 100.0;
        // Seven waves apart are as loud as one when each has 1/sqrt(7) of its level; seven together need 1/7.
        apart_ = std::min(1.0, p_.detune / 3.0);
        unisonGain_ = 1.0 / (2.6457513 * (1.0 + 1.6457513 * (1.0 - apart_)));
        subLevel_ = 0.9 * p_.sub / 100.0;
    }

    /** Everything about a voice that follows from the controls. */
    void shape(Voice& v) {
        const double sens = p_.velocity / 100.0;
        const double freq = 440.0 * std::pow(2.0, (v.note - 69) / 12.0 + p_.tune / 1200.0) * bend_;
        // A note the sample rate cannot carry stays silent.
        const bool fits = freq < 0.4 * fs_;
        v.inc = fits ? freq / fs_ : 0.0;
        v.level = fits ? kVoiceLevel * std::pow(v.velocity, 2.0 * sens) : 0.0;
        // Higher keys have the filter further open, by a third of their distance; playing softer closes it, by up to two octaves.
        v.keyOctaves = (v.note - 60) / 36.0 - 2.0 * sens * (1.0 - v.velocity);
    }

    /** The filter's own slow wandering, the same for all notes, a little apart between left and right: one step on. */
    void wander() {
        const double turn = p_.rate * kChunk / fs_;
        motionA_ += turn; motionA_ -= std::floor(motionA_);
        motionB_ += turn * 0.381; motionB_ -= std::floor(motionB_);
        motionC_ += turn * 1.37; motionC_ -= std::floor(motionC_);
        cut_ = p_.cutoff + slowCoef_ * (cut_ - p_.cutoff);
        wheel_ = wheelT_ + slowCoef_ * (wheel_ - wheelT_);
        aim();
    }

    /** Where the filter stands on each side, in octaves, before what a note adds of its own. */
    void aim() {
        const double depth = 2.0 * p_.motion / 100.0;
        const double both = 0.7 * std::sin(2.0 * kPi * motionA_) + 0.3 * std::sin(2.0 * kPi * motionB_);
        const double apart = 0.25 * std::sin(2.0 * kPi * motionC_);
        const double octaves = std::log2(cut_) + depth * both + 2.5 * wheel_;
        cutOctaves_[0] = octaves + depth * apart;
        cutOctaves_[1] = octaves - depth * apart;
    }

    /** Sets a voice for the next kChunk samples: where its oscillators and its filters stand. */
    void steer(Voice& v) {
        // The outer two oscillators a Detune apart from the middle one, each drifting a little by itself.
        static const double kSpread[kUnison] = {-1.0, -0.62, -0.21, 0.0, 0.19, 0.58, 0.97};
        // Three to the left, three to the right, the middle one in the middle: left and right have little in common.
        static const double kPan[kUnison] = {-1.0, 1.0, -1.0, 0.0, 1.0, -1.0, 1.0};
        for (int k = 0; k < kUnison; ++k) {
            v.drift[k] = driftKeep_ * v.drift[k] + driftGain_ * (2.0 * random() - 1.0);
            const double cents = p_.detune * (kSpread[k] + 0.22 * v.drift[k]);
            v.step[k] = std::min(v.inc * (1.0 + cents * 0.00057779), 0.45);
            v.gain[0][k] = std::sqrt(0.5 * (1.0 - kPan[k])) * unisonGain_;
            v.gain[1][k] = std::sqrt(0.5 * (1.0 + kPan[k])) * unisonGain_;
        }
        const double sweepOctaves = -3.0 * p_.sweep / 100.0 * (1.0 - v.open);
        for (int c = 0; c < 2; ++c) {
            const double hz = std::clamp(std::exp2(cutOctaves_[c] + v.keyOctaves + sweepOctaves), 20.0, std::min(20000.0, 0.45 * fs_));
            const double g = std::tan(kPi * hz / fs_), damp2 = 1.0 / q_;
            double* const k = v.coef[c];
            k[0] = 1.0 / (1.0 + g * (g + kDamp1));
            k[1] = g * k[0];
            k[2] = g * k[1];
            k[3] = 1.0 / (1.0 + g * (g + damp2));
            k[4] = g * k[3];
            k[5] = g * k[4];
        }
    }

    /** Adds `n` samples (at most kChunk) of one voice to the mix. */
    void render(Voice& v, int n) {
        const bool square = square_ > 0.0, sub = subLevel_ > 0.0, steep = p_.slope == 1;
        const double sawPart = 1.0 - square_, subStep = 0.5 * v.inc;
        const bool held = v.held || v.sustained;
        for (int i = 0; i < n; ++i) {
            if (held) {
                if (v.rising) {
                    v.env += attackCoef_ * (1.25 - v.env);
                    if (v.env >= 1.0) {
                        v.env = 1.0;
                        v.rising = false;
                    }
                }
            } else {
                v.env *= releaseCoef_;
            }
            v.open += openCoef_ * (1.0 - v.open);

            double x[2] = {0.0, 0.0};
            for (int k = 0; k < kUnison; ++k) {
                const double dt = v.step[k];
                double p = v.phase[k] + dt;
                if (p >= 1.0) p -= 1.0;
                v.phase[k] = p;
                double s = 2.0 * p - 1.0 - blep(p, dt);
                if (square) { // a sawtooth minus the same one half a cycle on
                    double p2 = p + 0.5;
                    if (p2 >= 1.0) p2 -= 1.0;
                    s = sawPart * s + square_ * (s - (2.0 * p2 - 1.0 - blep(p2, dt)));
                }
                x[0] += s * v.gain[0][k];
                x[1] += s * v.gain[1][k];
            }
            if (sub) {
                v.subPhase += subStep;
                if (v.subPhase >= 1.0) v.subPhase -= 1.0;
                const double s = subLevel_ * std::sin(2.0 * kPi * v.subPhase);
                x[0] += s;
                x[1] += s;
            }

            const double gain = v.env * v.level * filterGain_;
            for (int c = 0; c < 2; ++c) {
                double* const z = v.filter[c];
                const double* const k = v.coef[c];
                double v1, v2 = x[c], v3;
                if (steep) {
                    v3 = v2 - z[1];
                    v1 = k[0] * z[0] + k[1] * v3;
                    v2 = z[1] + k[1] * z[0] + k[2] * v3;
                    z[0] = 2.0 * v1 - z[0];
                    z[1] = 2.0 * v2 - z[1];
                }
                v3 = v2 - z[3];
                v1 = k[3] * z[2] + k[4] * v3;
                v2 = z[3] + k[4] * z[2] + k[5] * v3;
                z[2] = 2.0 * v1 - z[2];
                z[3] = 2.0 * v2 - z[3];
                (c == 0 ? mixL_ : mixR_)[i] += v2 * gain;
            }
        }
        if (!held && v.env < 1e-4) v.active = false;
    }

    static constexpr int kChunk = 16;               // samples between two settings of the filters
    static constexpr double kVoiceLevel = 0.20;     // a hard eight-note chord stays under full scale
    static constexpr double kDamp1 = 1.0 / 0.5412;  // the first filter section, without a peak of its own
    static constexpr double kTailSeconds = 9.0;

    PadParams p_;
    double fs_ = 48000.0, gainCoef_ = 0.0, slowCoef_ = 0.0, driftKeep_ = 0.0, driftGain_ = 0.0;
    double volume_ = 1.0, volumeT_ = 1.0, rev_ = 0.0, revT_ = 0.0, ens_ = 0.0, ensT_ = 0.0, side_ = 1.0, sideT_ = 1.0;
    double attackCoef_ = 1.0, openCoef_ = 1.0, releaseCoef_ = 0.0, q_ = 1.3066, filterGain_ = 1.0, square_ = 0.0, subLevel_ = 0.0, apart_ = 1.0, unisonGain_ = 0.37796;
    double cut_ = 1000.0, cutOctaves_[2] = {10.0, 10.0}, wheel_ = 0.0, wheelT_ = 0.0;
    double motionA_ = 0.0, motionB_ = 0.31, motionC_ = 0.62;
    double bend_ = 1.0, bendAt_ = 0.0;
    bool pedal_ = false;
    long tail_ = 0;
    int untilSteer_ = 0;
    uint32_t seed_ = 0x2f6e2b1u;
    Voice voices_[kVoices];
    Biquad lowCut_[2];
    Ensemble ensemble_;
    Reverb reverb_;
    double mixL_[kChunk] = {}, mixR_[kChunk] = {};
};

} // namespace hnl
