// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// HNL Piano: plugin side. Wraps hnl::Piano for DPF and feeds it MIDI.
#include <atomic>
#include <cstring>

#include "DistrhoPlugin.hpp"

#include "dsp/Piano.hpp"
#include "Params.hpp"

START_NAMESPACE_DISTRHO

class PianoPlugin : public Plugin {
public:
    PianoPlugin() : Plugin(kParamCount, 0, 1) {
        for (uint32_t i = 0; i < kInputParamCount; ++i) values_[i].store(kParams[i].def);
        for (uint32_t i = kInputParamCount; i < kParamCount; ++i) meters_[i - kInputParamCount] = kParams[i].def;
        prepare(getSampleRate());
    }

protected:
    const char* getLabel() const override { return "HNLPiano"; }
    const char* getDescription() const override {
        return "Pianos in stereo: workstation, FM electric, 1980s stage, 1990s dance, a concert grand, and a recorded concert grand in its hall.";
    }
    const char* getMaker() const override { return "HNL Design"; }
    const char* getHomePage() const override { return "https://hnldesign.nl"; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version(HNL_VERSION_MAJOR, HNL_VERSION_MINOR, HNL_VERSION_PATCH); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override {
        port.groupId = kPortGroupStereo;
        Plugin::initAudioPort(input, index, port);
    }

    void initParameter(uint32_t index, Parameter& parameter) override {
        const ParamInfo& p = kParams[index];
        parameter.name = p.name;
        parameter.symbol = p.symbol;
        parameter.unit = p.unit;
        parameter.ranges.min = p.min;
        parameter.ranges.max = p.max;
        parameter.ranges.def = p.def;
        switch (p.kind) {
        case kLinear: parameter.hints = kParameterIsAutomatable; break;
        case kLog: parameter.hints = kParameterIsAutomatable | kParameterIsLogarithmic; break;
        case kToggle: parameter.hints = kParameterIsAutomatable | kParameterIsBoolean | kParameterIsInteger; break;
        case kChoice: {
            const int count = static_cast<int>(p.max) + 1;
            parameter.hints = kParameterIsAutomatable | kParameterIsInteger;
            ParameterEnumerationValue* const values = new ParameterEnumerationValue[count];
            for (int i = 0; i < count; ++i) {
                values[i].value = static_cast<float>(i);
                values[i].label = p.choices[i];
            }
            parameter.enumValues.count = static_cast<uint8_t>(count);
            parameter.enumValues.restrictedMode = true;
            parameter.enumValues.values = values;
            break;
        }
        case kMeter: parameter.hints = kParameterIsOutput; break;
        }
    }

    /** The name of the preset last chosen in the UI, saved with the song. */
    void initState(uint32_t, State& state) override {
        state.key = "preset";
        state.label = "Preset";
        state.defaultValue = "Default";
    }
    void setState(const char*, const char*) override {} // only stored by the host

    float getParameterValue(uint32_t index) const override {
        if (index >= kInputParamCount) return meters_[index - kInputParamCount];
        return values_[index].load(std::memory_order_relaxed);
    }

    void setParameterValue(uint32_t index, float value) override {
        if (index >= kInputParamCount) return;
        // Within the parameter's range, whatever the host sends; the default when it is not a number.
        const ParamInfo& p = kParams[index];
        values_[index].store(hnl::cleanParam(value, p.min, p.max, p.def), std::memory_order_relaxed);
        // A wheel is moved from two sides, the window (or the DAW's automation) and MIDI: whoever moved it last has it.
        // So these two go to the engine when they are set, and not again with every other parameter.
        if (index == kBend) bendSet_.store(true, std::memory_order_release);
        else if (index == kWheel) wheelSet_.store(true, std::memory_order_release);
        else dirty_.store(true, std::memory_order_release);
    }

    void sampleRateChanged(double newSampleRate) override { prepare(newSampleRate); }

    void activate() override {
        pushParams(false);
        piano_.reset();
        pushWheels(true);
    }

    void run(const float**, float** outputs, uint32_t frames, const MidiEvent* events, uint32_t eventCount) override {
        if (dirty_.exchange(false, std::memory_order_acquire)) pushParams(true);
        pushWheels(false);

        // Render up to each event, then apply it, so notes start on their exact sample.
        uint32_t done = 0;
        for (uint32_t e = 0; e < eventCount; ++e) {
            const MidiEvent& ev = events[e];
            const uint32_t at = ev.frame < frames ? ev.frame : frames;
            if (at > done) {
                piano_.process(outputs[0] + done, outputs[1] + done, static_cast<int>(at - done));
                done = at;
            }
            if (ev.size >= 1 && ev.size <= MidiEvent::kDataSize) handle(ev.data, ev.size);
        }
        if (frames > done) piano_.process(outputs[0] + done, outputs[1] + done, static_cast<int>(frames - done));
        // Should the engine still have produced something that is not a number, this block is
        // silent and the engine starts again clean, instead of staying broken.
        if (!hnl::isClean(outputs[0], frames) || !hnl::isClean(outputs[1], frames)) {
            std::memset(outputs[0], 0, sizeof(float) * frames);
            std::memset(outputs[1], 0, sizeof(float) * frames);
            hnl::guardTrips().fetch_add(1u, std::memory_order_relaxed);
            piano_.reset();
            pushWheels(true);
        }

        // Output peak meters fall 20 dB/s.
        const float fall = static_cast<float>(20.0 * frames / sampleRate_);
        for (int c = 0; c < 2; ++c) {
            const float lin = piano_.meters.outPeak[c].exchange(0.0f, std::memory_order_relaxed);
            const float db = lin > 1e-5f ? 20.0f * std::log10(lin) : -100.0f;
            float& held = meters_[kMeterOutL - kInputParamCount + c];
            held = std::max(db, std::max(held - fall, -100.0f));
        }
        meters_[kMeterVoices - kInputParamCount] = piano_.meters.voices.load(std::memory_order_relaxed);
        meters_[kMeterBend - kInputParamCount] = static_cast<float>(100.0 * piano_.bendPosition());
        meters_[kMeterWheel - kInputParamCount] = static_cast<float>(100.0 * piano_.wheelPosition());
    }

private:
    void handle(const uint8_t* data, uint32_t size) {
        const uint8_t status = data[0] & 0xf0;
        if (status == 0x90 && size >= 3) piano_.noteOn(data[1] & 127, data[2] & 127);
        else if (status == 0x80 && size >= 3) piano_.noteOff(data[1] & 127);
        else if (status == 0xb0 && size >= 3) piano_.controller(data[1] & 127, data[2] & 127);
        else if (status == 0xe0 && size >= 3) piano_.pitchBend((((data[2] & 127) << 7 | (data[1] & 127)) - 8192) / 8192.0);
    }

    void prepare(double sampleRate) {
        sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
        piano_.prepare(sampleRate_);
        pushParams(false);
        piano_.reset();
        pushWheels(true);
    }

    /** The wheels as the parameters have them: those just set, or both after the engine started anew. */
    void pushWheels(bool both) {
        if (bendSet_.exchange(false, std::memory_order_acquire) || both) piano_.pitchBend(values_[kBend].load(std::memory_order_relaxed) / 100.0);
        if (wheelSet_.exchange(false, std::memory_order_acquire) || both) piano_.modWheel(values_[kWheel].load(std::memory_order_relaxed) / 100.0);
    }

    /** realtime: called from run(), where a voice's waves must not be computed (see hnl::Piano). */
    void pushParams(bool realtime) {
        float v[kInputParamCount];
        for (uint32_t i = 0; i < kInputParamCount; ++i) v[i] = values_[i].load(std::memory_order_relaxed);
        hnl::PianoParams p;
        p.volume = v[kVolume];
        p.tone = v[kTone];
        p.velocity = v[kVelocity];
        p.decay = v[kDecay];
        p.release = v[kRelease];
        p.detune = v[kDetune];
        p.width = v[kWidth];
        p.reverb = v[kReverb];
        p.tune = v[kTune];
        p.octave = static_cast<int>(std::lround(v[kOctave])) - 2;
        p.voice = static_cast<int>(std::lround(v[kVoice]));
        if (realtime) piano_.setParamsRealtime(p);
        else piano_.setParams(p);
    }

    hnl::Piano piano_;
    double sampleRate_ = 48000.0;
    std::atomic<float> values_[kInputParamCount];
    std::atomic<bool> dirty_{true}, bendSet_{false}, wheelSet_{false};
    float meters_[kParamCount - kInputParamCount] = {};

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PianoPlugin)
};

Plugin* createPlugin() { return new PianoPlugin(); }

END_NAMESPACE_DISTRHO
