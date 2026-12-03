# HNL Synth Pad

A synthesizer for pads: slow, wide chords that fill the space behind a song. Every note is seven detuned
oscillators through a filter that can wander by itself, and all notes together pass a string-machine chorus, a
reverb and a width control.

![HNL Synth Pad](docs/preview.png)

| Hi-Fi Black | Hi-Fi Silver | Help tips | Presets |
| --- | --- | --- | --- |
| ![Hi-Fi Black](docs/hifi-black-busy.png) | ![Hi-Fi Silver](docs/hifi-silver-busy.png) | ![Help tip on Motion](docs/help.png) | ![Preset menu](docs/menu.png) |

*These pictures are rendered from the plugin's drawing code, not taken from a DAW.*

**This is a first version (alpha).** It passes its automated tests and has not been played in a DAW yet.

## Installing

[Download HNL-Synth-Pad-win64.zip](https://github.com/c-kick/hnl-vsts/releases/download/downloads/HNL-Synth-Pad-win64.zip),
the current build for 64-bit Windows.

The zip holds the plugin as VST3 and as CLAP. Your DAW needs only one of the two.

- **VST3:** copy the `.vst3` folder to `C:\Program Files\Common Files\VST3\`.
- **CLAP:** copy the `.clap` file to `C:\Program Files\Common Files\CLAP\`.

## Quick start

1. Add HNL Synth Pad as an instrument. In Reason you find it under the instruments, not the effects.
2. Hold a chord. The sound you get first is the preset **Default**: warm, dark and very wide, slowly getting
   brighter and darker by itself.
3. Set how bright it is with **Cutoff**, and how much it moves with **Motion**.
4. Set how notes come and go with **Attack** and **Release**.

The **?** button switches on help tips for every control. The keyboard in the window plays notes too, which is
handy for trying a sound without a MIDI keyboard.

## The first sound

The preset **Default** was fitted to a recording of a pad part: four and a half minutes of slow chords. No audio
of that recording is in the plugin or in this repository. What was taken from it are measurements, and the
plugin's tests check the sound against them (`tests/dsp_test.cpp`, "the reference"):

| In the recording | In the plugin |
| --- | --- |
| Every overtone is a cloud about 10 cents wide, with tails to 25 cents. | Seven oscillators per note, the outer two 12 cents from the middle one (**Detune**), each drifting a little by itself, and the **Ensemble** chorus at 60 %. |
| The brightness changes all the time, over half a minute or so: the filter was moved by hand, between about 400 Hz and 2.5 kHz. | **Cutoff** at 1 kHz and **Motion** at 60 %, which lets the filter wander 1.2 octaves either way, one wave in 25 seconds. |
| Above the cutoff the overtones fall off gently, and the low notes are thin. | **Filter slope** 12 dB, **Low Cut** at 150 Hz. With these, the balance between the bands below 150 Hz, from 150 to 600 Hz and from 600 Hz to 2.4 kHz is within 4 dB of the recording, in its dark and in its bright moments. Above 2.4 kHz the bright moments are within 2 dB; the dark ones come out 8 dB lower than in the recording, at a level 50 dB under the rest. |
| Left and right have less than nothing in common: a correlation of about -0.4, the sides louder than the middle. | The oscillators lie three left, three right and one in the middle, and **Width** at 80 % makes the sides louder still. Correlation -0.4. |
| A note comes up in about half a second and keeps getting brighter after that. It takes 3 to 4 seconds to fade. | **Attack** 500 ms, **Sweep** +30 %, **Release** 3 s, **Reverb** 25 %. |

What could not be taken from the recording: it is a played part, with chords that overlap, so no single note is
heard alone. The times of the envelope are estimates, and so is the split between the oscillators' own detuning
and the chorus. The recording also carries a 50 Hz mains hum, which the plugin leaves out.

Because the sides are louder than the middle, **a mono speaker plays this sound more softly** than stereo
speakers do (about 5 dB with Default). Turn **Width** down to 50 % or lower for a sound that has to survive mono.

## Controls

### The sound of a note

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| Shape | saw to square | saw | The wave of the oscillators. A sawtooth is full and bright, the wave of string pads. A square is hollow, like a clarinet or an organ pipe. In between is a mix. |
| Detune | 0 to 50 cents | 12 | How far the outer two of the seven oscillators are tuned from the middle one; the others lie in between, and each drifts a little by itself. At 0 they are in tune and play as one wave, and the note stands still. |
| Sub | 0 to 100 % | off | A plain tone an octave below every note. Turn Low Cut down to hear it. |
| Cutoff | 60 Hz to 16 kHz | 1 kHz | Where the filter closes. The value is for middle C; other keys follow by a third of their distance, so high notes are a little brighter. |
| Resonance | 0 to 100 % | 15 | A peak in the filter where it closes, up to 19 dB. |
| Sweep | -100 to +100 % | +30 | Moves the filter while a note comes up. Above 0 the note starts darker and opens to where Cutoff is. Below 0 it starts brighter and closes. Three octaves at 100 %. It takes three times the Attack time. |
| Motion | 0 to 100 % | 60 | Lets the filter wander by itself: two slow waves that never line up, a little differently left and right. Two octaves either way at 100 %. |
| Rate | 0.01 to 10 Hz | 0.04 | How fast Motion wanders. |
| Low Cut | 20 Hz to 1 kHz | 150 Hz | Thins out the sound below this frequency, 12 dB per octave, so that the pad leaves room for a bass. |
| Filter slope | 12 dB, 24 dB | 12 dB | How steeply the filter closes above Cutoff, per octave. 12 dB is soft and airy. 24 dB is darker and rounder, and Resonance sounds stronger. |

### Playing, and what all notes pass together

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| Attack | 5 ms to 10 s | 500 ms | How long a note takes to come up to its full level. |
| Release | 50 ms to 15 s | 3 s | How long a note rings on after the key is let go: the time to fall 60 dB. |
| Velocity | 0 to 100 % | 30 | How much playing harder adds level and brightness. At 0 % every note comes out the same. |
| Ensemble | 0 to 100 % | 60 | The chorus of a string machine: three copies of the sound per side, each moved in pitch slowly (0.43 Hz, 10 cents) and quickly (5.7 Hz, 7 cents). |
| Width | 0 to 100 % | 80 | 0 % is mono. At 50 % the oscillators lie as they are. Above that the sides get louder than the middle, twice as loud at 100 %. |
| Reverb | 0 to 100 % | 25 | A long, dark room (3.2 seconds). |
| Tune | -100 to +100 cents | 0 | Fine tuning. Presets leave it alone. |
| Volume | -24 to +12 dB | 0 | Output level. A hard eight-note chord stays under full scale at 0 dB. Presets leave it alone. |
| Octave | -2 to +2 | 0 | Moves the whole keyboard by octaves. |

Drag a knob up or down to turn it. Hold Shift for fine steps, or use the mouse wheel. A double-click or
Ctrl-click returns a knob to its default.

**The keyboard** in the window plays notes for trying a sound. Click a key, lower on the key for a harder hit,
and drag to slide over the keys. Notes from the DAW do not light up on it.

**The wheels** left of the keyboard are the two wheels of a synthesizer. Drag one up or down.

- **Pitch** bends all notes, up to two semitones either way, and springs back when you let go.
- **Mod** opens the filter further, by up to two and a half octaves on top of Cutoff. It stays where you leave
  it; the mouse wheel moves it too, and a double-click or Ctrl-click puts it back down.

They also move when you turn the wheels of your own keyboard. The DAW sees them as the parameters Pitch Bend
and Mod Wheel, so both can be automated, and where they stand is saved with the song.

**Presets.** The menu at the top right holds twelve presets, and *Save as...* keeps your own. Presets leave
Volume, Tune and the two wheels alone.

| Preset | What it is |
| --- | --- |
| Default | The first sound: warm, dark, very wide, wandering slowly. |
| Dark and Still | The same pad with the filter low and standing still. |
| Bright Strings | A string machine: open filter, full ensemble, quicker notes. |
| Slow Swell | Notes that take seconds to arrive and open as they do. |
| Hollow | Square waves through the steep filter: an organ-like, breathy pad. |
| Glass | An octave up, starting bright and closing: for high, thin chords. |
| Sub Bed | An octave down with the sub tone and no low cut: a floor under a song. |
| Sweeper | The steep filter with a strong peak, sweeping far and audibly. |
| Shimmer | The filter trembling a few times a second. |
| Chord Stabs | Short notes that start bright: for chords played in rhythm. |
| Wide Ensemble | Everything that widens, at its highest. |
| Mono and Dry | One plain pad without chorus, reverb or width. |

## MIDI

The plugin responds to:

- notes with velocity,
- the modulation wheel (CC 1), which opens the filter by up to two and a half octaves,
- the sustain pedal (CC 64),
- pitch bend, two semitones either way,
- all notes off (CC 123) and all sound off (CC 120),
- reset all controllers (CC 121), which puts pitch bend and the modulation wheel back and lifts the pedal.

A wheel is moved from two sides: by MIDI, and by its parameter (the window, or the DAW's automation). Whichever
moved it last has it.

There are 16 notes at a time. When they run out, the quietest note makes way, and a note whose key was let go
goes before one that is still held. The plugin adds no latency.

## The window

The cog at the top right lists the looks (Classic, Hi-Fi Black and Hi-Fi Silver) and the window sizes (75 to
200 %). Where the DAW allows it you can also drag the window by its edge. The look applies to every HNL plugin
at once, and the size is remembered for this plugin. Neither is saved with the song or changes the sound.

## Limits

- Windows 64-bit only.
- One kind of sound source: seven oscillators with a saw or square wave. No samples, no second layer, no noise.
- The envelope has an attack and a release. A held note stays at full level; there is no decay or sustain level.
- Motion and the ensemble are not tied to the song's tempo.
- 16 notes. With a long Release, fast chord changes can use them up.
- The oscillators of each new note start at a place of their own, so the same song does not come out the same
  to the last bit twice. Motion starts where it was when the plugin was switched on, not at the start of the song.

## What has and has not been tried

- **In a DAW.** Nothing yet: the plugin has only run in its tests, which play it through the same wrapper a DAW
  uses. How it behaves in Reason and others is unknown.
- **Against the recording, by ear.** The fit was made from measurements. Nobody has listened to the two side
  by side.
- **Processor load.** Sixteen notes take about 5 % of one core of the machine it was built on, in the tests.

## For developers

### Tests

`tests/run.sh` runs six test programs:

- `dsp_test` measures the pad engine: pitch, the waves, the filter and its slopes, the envelope, each control,
  the voices, and the figures of the recording the first sound was fitted to. It runs twice: plainly, and with
  the flags the plugin is built with.
- `plugin_test` runs the plugin in DPF's wrapper.
- `abuse_test` does everything a DAW is allowed to do (`common/tests/HostAbuse.hpp`).
- `ui_presets_test`, `ui_skin_test` and `ui_size_test` drive the window itself: saving, loading and deleting a
  preset, the choice of look and the size of the window. These three are shared by all plugins (`common/tests/`).

### Hearing a sound without a DAW

`tools/render.cpp` plays six slow chords through the engine and writes a WAV file. Its first lines say how to
build it. `pad_render out.wav "Slow Swell" cutoff=800` renders a preset with one control changed.

### The engine

`dsp/Pad.hpp`, header-only. A note is a `Voice`: seven sawtooth oscillators made with polyBLEP so that they do
not fold back, summed to left and right, then a state-variable filter of one or two sections per side. The
filters and the oscillators' drift are set every 16 samples, counted on from block to block, so the sound does
not depend on the block length the DAW uses. The voices are summed and pass `Low Cut`, the `Ensemble`, the shared
`hnl::Reverb` and the width stage, which comes last so that Width at 0 % is mono whatever else is on.

## Changelog

### 0.2.0 (2026-12-03)

- New: a pitch wheel and a modulation wheel in the window, left of the keyboard, which is a little narrower to
  make room. They do what pitch bend and the modulation wheel (CC 1) already did over MIDI, and follow the
  wheels of your own keyboard.
- New parameters, Pitch Bend and Mod Wheel, at the end of the list, so both can be automated. The DAW can also
  read where the two wheels stand.

### 0.1.0 (2026-11-29)

- First version: a pad synthesizer with twelve presets, the first of them fitted to a recorded pad.
