// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 hnldesign/c_kick/Klaas Leussink

// Help texts, shown as tips when help is switched on in the UI.
#pragma once

#include "Params.hpp"

namespace help {

inline const char* forParam(uint32_t id) {
    switch (id) {
    case kVolume: return "Output level. A hard eight-note chord stays under full scale at 0 dB. Presets leave it alone.";
    case kShape: return "The wave of the oscillators. Left is a sawtooth: full and bright, the wave of string pads. Right is a square: hollow, like a clarinet or an organ pipe. In between is a mix of the two.";
    case kDetune: return "Every note is seven oscillators. This is how far the outer two are tuned away from the middle one, with the others in between; each also drifts a little by itself. At 0 they are all in tune and the note stands still.";
    case kSub: return "Adds a plain tone an octave below every note. To hear it, turn Low Cut down as well.";
    case kCutoff: return "Where the filter closes: everything above this is turned down. Low is dark and soft, high is bright. Higher keys have it a little further open. The modulation wheel opens it further, by up to two and a half octaves.";
    case kResonance: return "A peak in the filter just where it closes. A little gives the sound an edge; a lot makes it whistle when Cutoff, Sweep or Motion moves it.";
    case kSweep: return "Moves the filter while a note comes up. To the right a note starts darker and opens to where Cutoff is, to the left it starts brighter and closes; up to three octaves. It takes three times the Attack time, so a note keeps changing after it has reached its level.";
    case kMotion: return "Lets the filter wander up and down by itself, slowly and never quite the same way twice, a little differently left and right. At 100% it goes two octaves either way. At 0% it stands still.";
    case kRate: return "How fast Motion wanders. To the left a whole wave takes more than a minute; at the far right it is a tremble.";
    case kLowCut: return "Thins out the sound below this frequency, so that a pad leaves room for the bass. Turn it down for a full low end, or when Sub is in use.";
    case kAttack: return "How long a note takes to come up to its full level. Short starts at once; long lets chords swell in.";
    case kRelease: return "How long a note rings on after the key is let go (the time to fall 60 dB). Long lets chords melt into each other.";
    case kVelocity: return "How much playing harder changes the sound: louder and brighter. At 0% every note comes out the same.";
    case kEnsemble: return "The chorus of a string machine: three copies of the sound on each side, each moved slowly and a little quickly in pitch. It thickens and widens. At 0% it is off.";
    case kWidth: return "How wide the sound is. 0% is mono. At 50% the oscillators lie as they are: three left, three right, one in the middle. Above that the sides get louder than the middle, which sounds wider than the speakers. Know that a mono speaker then plays the sound more softly.";
    case kReverb: return "A long, dark room around the pad.";
    case kTune: return "Fine tuning, up to a semitone either way. Presets leave it alone.";
    case kOctave: return "Moves the whole keyboard up or down by octaves.";
    case kSlope: return "How steeply the filter closes above Cutoff. 12 dB is gentle: some brightness always gets through, which is soft and airy. 24 dB is steep: darker and rounder, and Resonance sounds stronger.";
    default: return "";
    }
}

const char* const kPresets = "Starting points. The arrows step through them. A * after the name means a control was changed since the preset was chosen. Save as... at the end of the list keeps the settings of this moment under a name of your own, for use in every song; the x behind such a preset deletes it.";
const char* const kKeyboard = "Click a key to hear it. Lower on the key is harder; drag to slide over the keys. Notes from the DAW do not light up here.";
const char* const kPitchWheel = "Bends all notes, up to two semitones up or down. Drag it; it springs back when let go. It follows the pitch wheel of your keyboard, and the DAW can automate it as Pitch Bend.";
const char* const kModWheel = "Opens the filter further, by up to two and a half octaves on top of Cutoff. Drag it or use the mouse wheel; it stays where it is left, and a double-click puts it back down. It follows the modulation wheel of your keyboard, and the DAW can automate it as Mod Wheel. Presets leave it alone.";
const char* const kOutput = "Peak level leaving the plugin, in dBFS, and the number of notes sounding. There is room for 16; when they run out, the quietest note that was let go makes way.";
const char* const kHelp = "Help is on: rest the mouse on a control to read what it does. Click here again to switch it off.";

} // namespace help
