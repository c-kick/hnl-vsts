# HNL Piano

An instrument with six pianos in one plugin: four digital pianos from the 1980s and 1990s, and two concert grands,
one computed and one recorded. Each is a voice of its own and all six are in stereo.

![HNL Piano](docs/preview.png)

| Grand | Help tips | Presets | Saving a preset |
| --- | --- | --- | --- |
| ![Grand voice](docs/grand.png) | ![Help tip on Width](docs/help.png) | ![Preset menu](docs/menu.png) | ![Name box after Save as...](docs/save.png) |

*These pictures are rendered from the plugin's drawing code, not taken from a DAW.*

## Installing

[Download HNL-Piano-win64.zip](https://github.com/c-kick/hnl-vsts/releases/download/downloads/HNL-Piano-win64.zip),
the current build for 64-bit Windows.

The zip holds the plugin as VST3 and as CLAP. Your DAW needs only one of the two.

- **VST3:** copy the `.vst3` folder to `C:\Program Files\Common Files\VST3\`.
- **CLAP:** copy the `.clap` file to `C:\Program Files\Common Files\CLAP\`.

**Coming from HNL Digital Piano?** This is the same plugin under a new name. Remove `HNL-Digital-Piano.vst3` (or
`.clap`) from that folder first: a DAW sees both as one and the same plugin. Presets you saved are copied to the new
name the first time the window opens.

## Quick start

1. Add HNL Piano as an instrument. In Reason you find it under the instruments, not the effects.
2. Choose a piano with **Voice**, or pick one of the presets from the menu at the top right.
3. Play. The keyboard in the window plays notes too, which is handy for trying a sound without a MIDI keyboard.
4. Shape the sound with **Tone**, **Velocity** and **Release**.

The **?** button switches on help tips for every control.

## The voices

| Voice | What it is | Where its sound comes from |
| --- | --- | --- |
| Workstation | The sampled piano of late-1980s workstation keyboards, heard on countless house records. Hard attack, strong fundamental, a tone that mellows within a second. | Fitted to recordings of single notes, one every three keys from C1 to C7, each held for six seconds. After those six seconds the fade continues at the rate it had. The result is within about 1.5 dB of the recordings. The original only gets quieter when you play softer. Here soft notes are also a little darker (see Velocity). The source is mono, and the stereo is made in the plugin, wider than for the other voices. |
| FM Electric | The glassy electric piano of 1980s FM synthesizers. A bell on the attack, a body that barks when played hard, a slow shimmer from side to side. | Computed with FM synthesis. It is a patch written for this plugin in that style, and it has not been compared with a reference. |
| Stage 80s | The rounded, slightly artificial stage piano of the mid 1980s. Its tone changes a lot with touch. | Fitted to single notes at four velocities, one every six keys, rendered with an emulator of the original sound engine. Within about 1.5 dB of them. |
| Dance 90s | The thin, cutting piano of 1990s dance records. | Worked out from three recorded chords around middle C, which was the only reference available. Chords it plays are within about 2.5 dB of those. The rest of the keyboard is extrapolated and the attack is blurred. This is the weakest of the fitted voices. |
| Grand | A concert grand, from soft to loud. | Fitted in stereo to single notes of a real grand played soft, medium and loud, every third key, from the University of Iowa Musical Instrument Samples. |
| Concert Grand | A concert grand in a concert hall. | Recordings of all 88 keys at five strengths, the sound called Lune II in [Open Grand](https://github.com/o-zhu/open_grand), made from The bitKlavier Grand. The only voice that plays recordings. |

A change of voice applies to new notes. Notes that are already sounding keep the voice they started with.

The first time you choose a voice, the plugin has to work out its waves, which takes about a second. The sound
does not stop for that. Until the waves are ready, new notes still play with the voice you had. When a song opens
with a voice already chosen, that voice is there from the first note.

### How a fitted voice is made

**A fitted voice holds no audio of any instrument.** (Concert Grand is not fitted: it does.) It holds measurements
of the reference notes. For each note that is every partial (its frequency, its starting phase, and its level at
29 moments from the first millisecond to ten seconds) and the dull knock of the attack. From those the plugin
adds up sine waves into one wave per measured note and velocity. As on the original machines, each wave serves
the keys around it, played a little faster or slower.

The "within about N dB" figures in the table compare the plugin's output with the reference in third-octave
bands over the first seconds of a note.

### Stereo

The measured pianos are mono, except Grand. The plugin makes their waves in stereo, as if they were recorded
with two microphones: left and right carry the same partials at somewhat different levels and phases. The
fundamental has the same level on both sides, so no note leans to one side by chance and the bass stays in the
middle. With **Width** at 0% the result is mono, and closest to the measured sound.

All voices except Grand and Concert Grand also place low keys a little to the left and high keys a little to the right.

### FM Electric

This voice is made of sine waves whose phase is pushed around by other sine waves, three pairs per note. One
pair has its modulator fourteen times above the note and makes the bell of the attack. The other two make the
body. The second body pair is tuned a fraction of a hertz above the first, and it is added on the left and
subtracted on the right. That gives the slow shimmer from side to side. In mono the shimmer disappears
completely, so nothing cancels there.

### Grand

The grand is fitted to the piano recordings of the
[University of Iowa Musical Instrument Samples](https://theremin.music.uiowa.edu/MIS.html), which are free to
use. They are single notes at three dynamics, and every third key was measured. The three dynamics became three
sets of waves, and a filter covers the steps in between.

- **Room noise.** The recordings were made in a room, with its noise. The fitting follows each partial only
  until it sinks into that noise and lets it fade on from there, so the noise is not part of the sound.
- **Stereo.** The recordings are stereo and both sides were measured, with the start of the note and the place
  of its partials found once for both. The two microphones stood far apart. In the recordings some notes are
  7 dB louder on one side, and for several notes the two sides partly cancel when summed. An instrument should
  not do that, so the measured differences are kept within bounds: the fundamental stays nearly centred, a
  partial leans at most 3 dB to one side, and no partial is more than a quarter turn out of step between the
  sides. What you get is the real piano's own width, with every key near the middle and at most about 3 dB lost
  in mono. The tone lies between the two microphones. Keys are not placed from left to right on top of that, as
  they are for the other voices.
- **The ends of the keyboard.** High up, the soft notes hardly rise above the noise. From about two octaves
  above middle C, soft playing uses the medium notes with a darker filter. The top keys use the loud notes for
  every touch. The lowest three keys borrow from the lowest C, played a little slower.
- **The fade.** A real note fades fast at first (about 20 dB in the first second at middle C) and then lingers
  quietly for a long time. That comes straight from the measurements.
- **Dampers.** These are added on top of the measurements. They are slow on the bass strings, quick in the
  treble and absent on the top keys, which ring on.

An earlier version of this voice was a model written from the physics alone. It did not sound convincing and
was replaced by the fitted one.

### Concert Grand

This voice plays recordings: every key of a concert grand at five strengths, as edited for Open Grand. Who made
them, and under which licence, is in [`concert/SOURCES.md`](concert/SOURCES.md).

- **The hall.** The Reverb knob works differently here. At 0% you hear the piano dry. Up to 38% the sound moves to
  a seat in a measured concert hall, where the preset Concert Grand has it. Above that a later echo of the hall is
  added, which also colours the tone.
- **Touch.** The recording made nearest to your touch plays, at the level of your touch. Velocity below 100% moves
  every touch towards the hardest, in level and in colour. Tone to the right takes the colour of a harder touch at
  the same loudness. Tone to the left closes a filter. In the middle there is no filter at all.
- **Length.** The recordings last 7.4 seconds in the bass and less than 2 at the top. A key held longer rings on: the last
  clean stretch of its recording is repeated, softer each time, at the pace at which the note was dying away.
- **Evened out.** In the recordings some keys lie far to one side, and some jump in level between two strengths. Both
  are corrected per key and strength. The tuning is as recorded, stretched towards the top as on a real piano. A few
  keys still change colour audibly between two strengths.
- **Memory.** The recordings take about 280 MB once the voice is chosen. All pianos in a song share them, and the
  memory is given back when the last piano goes. They make the plugin itself about 38 MB larger.

## Controls

| Control | What it changes |
| --- | --- |
| Volume | Output level. A hard eight-note chord stays just under full scale at 0 dB. |
| Tone | Closes or opens the filter on every note. Turned to the right, the filter also stays open for soft notes. On FM Electric it sets how hard the tone barks, from mellow to bright and bell-like. On Concert Grand, right takes the colour of a harder touch. |
| Velocity | How much playing harder adds level and brightness. At 0% every note is the same, which suits programmed stabs. |
| Decay | How long a held note rings. 100% is the natural length (long in the bass, short in the treble). Lower values fade it sooner. |
| Release | How long a note rings on after you let the key go: the time to fall 60 dB, from 50 ms to 5 s (default 600 ms). On Grand it follows the dampers, so it is longer in the bass and shorter in the treble. Concert Grand does the same with dampers of its own. |
| Detune | Above 0, every note sounds twice, one sharp and one flat, spread left and right. That takes two voices per note. On FM Electric it makes the shimmer faster instead. |
| Width | 100% is the full stereo image, 0% is mono. |
| Reverb | A touch of room. On Concert Grand, a concert hall (see [above](#concert-grand)). |
| Tune | Fine tuning, a semitone either way. |
| Octave | Shifts the keyboard by up to two octaves. |
| Voice | Which piano plays. |

Drag a knob up or down to turn it. Hold Shift for fine steps, or use the mouse wheel. A double-click or
Ctrl-click returns a knob to its default.

**The keyboard** in the window plays notes for trying a sound. Click a key, lower on the key for a harder hit,
and drag to slide over the keys. Notes from the DAW do not light up on it.

**The wheels** left of the keyboard are the two wheels of a keyboard instrument. Drag one up or down.

- **Pitch** bends all notes, up to two semitones either way, and springs back when you let go.
- **Mod** adds vibrato, as on the keyboards these voices come from: all notes waver in pitch together, five and
  a half times a second, by up to 30 cents either way with the wheel all the way up. It stays where you leave
  it; the mouse wheel moves it too, and a double-click or Ctrl-click puts it back down.

They also move when you turn the wheels of your own keyboard. The DAW sees them as the parameters Pitch Bend
and Mod Wheel, so both can be automated, and where they stand is saved with the song.

**Presets.** The menu at the top right holds thirty presets, and *Save as...* keeps your own. Presets
leave Volume, Tune and the two wheels alone.

**Help.** The **?** button switches help on. Rest the mouse on any control to read what it does.

## MIDI

The plugin responds to:

- notes with velocity,
- the modulation wheel (CC 1), which adds vibrato,
- the sustain pedal (CC 64),
- pitch bend, two semitones either way,
- all notes off (CC 123) and all sound off (CC 120),
- reset all controllers (CC 121), which puts pitch bend and the modulation wheel back and lifts the pedal.

A wheel is moved from two sides: by MIDI, and by its parameter (the window, or the DAW's automation). Whichever
moved it last has it.

There are 64 voices. When they run out, the quietest note makes way. The plugin adds no latency.

## The window

The cog at the top right lists the looks (Classic, Hi-Fi Black and Hi-Fi Silver) and the window sizes (75 to
200 %). Where the DAW allows it you can also drag the window by its edge. The look applies to every HNL plugin
at once, and the size is remembered for this plugin. Neither is saved with the song or changes the sound.

## Limits

- Windows 64-bit only.
- Grand and Concert Grand have no strings ringing in sympathy with the pedal down, no pedal or key noise, and no change of
  tone when you strike a note again while it still sounds.
- Dance 90s rests on three chords around middle C. Away from there it is an extrapolation.
- FM Electric is a patch of its own and has not been compared with a reference instrument.
- 64 voices, and Detune uses two per note.

## What has and has not been tried

- **Songs saved under a former name.** The plugin was HNL House Piano up to 0.3.0 and HNL Digital Piano up to
  0.12.0. The IDs a DAW knows it by did not change with the last name, so a song that used HNL Digital Piano should
  open with HNL Piano. This has not been tried yet.
- **0.13.0 in Reason.** HNL Piano was loaded and played in Reason before this release.

## For developers

### Tests

`tests/run.sh` runs six test programs:

- `dsp_test` measures the piano engine. It runs twice: plainly, and with the flags the plugin is built with.
  A third, short run checks the piano built without the recordings.
- `plugin_test` runs the plugin in DPF's wrapper.
- `abuse_test` does everything a DAW is allowed to do (`common/tests/HostAbuse.hpp`).
- `ui_presets_test`, `ui_skin_test` and `ui_size_test` drive the window itself: saving, loading and deleting a
  preset, the choice of look and the size of the window. These three are shared by all plugins (`common/tests/`).

### Code

- `dsp/Piano.hpp`: the engine, with all six voices.
- `dsp/PianoFit.hpp`: what a fitted voice is made of.
- `dsp/Concert.hpp`, `dsp/ConcertMap.hpp`, `ConcertData.cpp`: the recordings of Concert Grand, where each key lies in
  them, and the files themselves (`concert/`) with the decoder.
- `dsp/ConcertTrim.hpp`: what evens out those recordings and where each goes round, made by `tools/concert-fit/fit.sh` at
  the top of the repository.
- `dsp/Hall.hpp`: the concert hall, a convolution without latency.
- `dsp/*Data.hpp`: the measurements of the fitted voices.
- `tools/fit.cpp`, `tools/fit_chords.cpp`: the programs that make those measurements from recordings.
- `PianoPlugin.cpp`, `PianoUI.cpp`: the DPF plugin and its window.
- `Params.hpp`, `Presets.hpp`, `Help.hpp`: the parameters, the presets and the help texts.

The waves of a voice are computed, or loaded, on a thread of their own, away from the audio thread.

The parameters the DAW sees are the eleven controls in the table above and the two wheels, plus five meters it
can read: the output peak left and right, the number of voices sounding, and where the two wheels stand. New parameters are added at the end, because
DAWs store automation by position.

## Changelog

### 0.13.0 (2026-12-18)

- The plugin is now called HNL Piano; it was HNL Digital Piano. Its IDs stay the same, so songs should find it, and the
  presets you saved are copied to the new name. Remove the old plugin file when you install this one.
- New: the voice Concert Grand, recordings of a concert grand in a measured concert hall, taken over from Open Grand
  (see `concert/SOURCES.md`), with three presets. The download grows from 2 to 78 MB.
- Automation of the Voice parameter in an existing song may choose another voice than before, because the list is one
  longer. A voice that was simply set is not affected.

### 0.12.0 (2026-12-03)

- New: a pitch wheel and a modulation wheel in the window, left of the keyboard, which is a little narrower to
  make room. They follow the wheels of your own keyboard.
- New: the modulation wheel (CC 1) adds vibrato, on every voice. Until now the piano ignored it. A song that
  sends CC 1 to the piano therefore sounds different from this version on.
- New parameters, Pitch Bend and Mod Wheel, at the end of the list, so both can be automated. The DAW can also
  read where the two wheels stand.

### 0.11.2 (2026-11-28)

- Fixed: a line about a failed assertion (`NanoVG.cpp`, line 1016) was written to the log each time the window
  drew a text with nothing in it. Nothing was drawn wrongly. Reported from Reaper on Linux.

### 0.11.1 (2026-11-28)

- Fixed: on Windows, on a display set to another scale than 100 %, clicks could land beside what was drawn, so that
  knobs and buttons did not answer or another one did. The window was made larger for the display's scale without
  the plugin being told, and it read every click that much too far right and down (at 125 %, a quarter). It now goes
  by the size its window really has. Reported for HNL Sampler in Cubase and Studio One; found by reading the code
  that makes the window, and not yet seen fixed in those DAWs themselves.

### 0.11.0 (2026-11-27)

- New: the window can be made larger and smaller. The cog at the top right lists the sizes (75 to 200 %) under the
  looks, and where the host allows it the window can be dragged by its edge, down to three quarters of its design
  size. It keeps its shape, everything in it is drawn anew at the size it has, and it opens next time at the size
  it was left at. The size is kept for this plugin, not in the song, and changes nothing about the sound.

### 0.10.0 (2026-11-22)

- New: three looks. Classic, the look the plugin has always had, stays the default; Hi-Fi Black and Hi-Fi Silver
  dress the same window as a piece of hi-fi equipment. The cog at the top right chooses, for every HNL plugin at
  once. The choice changes nothing about the sound and is not stored in the song.
- To make room for the cog, the preset bar and the help button stand 28 pixels further left.

### 0.9.3 (2026-11-18)

- Fixed: samples and parameter values that are not numbers are caught again in the builds made with clang.

### 0.9.2 (2026-11-17)

- Fixed: a preset's name can be typed in a host that hands over the keys without their text.
- The licence text (GPL-3.0-or-later) comes with the download.

### 0.9.1 (2026-11-17)

- The version is shown behind the title, next to the HNL logo; the preset bar stands at the right.
- The preset menu spreads a long list evenly over its columns.
- A CLAP build next to the VST3.

### 0.9.0 (2026-11-17)

- New: presets of your own, saved, replaced and deleted from the preset menu.

### 0.8.2 (2026-11-17)

- The waves of a voice are computed away from the audio thread; the voice in use plays on until they are there.
- Guards against samples and parameter values that are not numbers, and against whatever else a host may send.

### 0.8.1 (2026-11-16)

- The workstation voice is wider in stereo.

### 0.8.0 (2026-11-16)

- The workstation voice is fitted again to a closer reference, with a note measured every three keys.

### 0.7.0 (2026-11-16)

- The grand is measured in stereo; its lowest and highest keys come from nearer notes.

### 0.6.0 (2026-11-16)

- The grand is fitted to recordings of a real grand.

### 0.5.0 (2026-11-16)

- New: stage, dance and grand voices.
- The preset menu is laid out in columns.

### 0.4.0 (2026-11-16)

- Renamed from HNL House Piano.
- New: the FM electric piano voice.

### 0.3.0 (2026-11-16)

- As HNL House Piano: fitted to reference measurements.

### 0.2.0 (2026-11-16)

- As HNL House Piano: longer release and sustain.

### 0.1.0 (2026-11-16)

- First version, as HNL House Piano: a stereo digital piano.
