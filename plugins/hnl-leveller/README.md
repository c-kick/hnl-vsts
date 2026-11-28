# HNL Leveller

A levelling compressor for single sources such as a vocal or a bass. It has two characters: a slow, smooth Opto
and a fast, firm FET.

![HNL Leveller](docs/preview.png)

| FET type | Help tips | Presets | Saving a preset |
| --- | --- | --- | --- |
| ![FET type](docs/fet.png) | ![Help tip on Release](docs/help.png) | ![Preset menu](docs/menu.png) | ![Name box after Save as...](docs/save.png) |

| Meter design: Arc | Meter design: LEDs |
| --- | --- |
| ![Arc meter](docs/arc.png) | ![LED meter](docs/leds.png) |

*These pictures are rendered from the plugin's drawing code, not taken from a DAW.*

## The two types

| | Opto | FET |
| --- | --- | --- |
| Use | Rides the level without being heard | Catches every peak, brings a sound forward |
| Knee | Wide: 16 dB at 3:1 down to 8 dB at 20:1 | Tight: 6 dB at 3:1 down to 3 dB at 20:1 |
| Attack | 2.5 to 40 ms (10 ms in the middle) | 0.02 to 0.8 ms |
| Release | In two stages: about half goes in 20 to 180 ms, the rest fades over 0.5 to 4.5 s | One time, 50 ms to 1.1 s |
| Colour | Mostly second harmonic (warm) | Mostly third harmonic (more edge) |

The Opto's slow stage builds up while it compresses. A single short peak is let go at once. After a long loud
passage the gain comes back slowly, so the level does not jump up in the gaps between phrases.

## Quick start

1. Put HNL Leveller on a single track, such as a vocal or a bass.
2. Choose **Type**: Opto to ride the level unnoticed, FET to catch every peak.
3. Lower **Threshold** until the needle shows the reduction you want. 3 to 6 dB evens out a vocal.
4. Bring the level back with **Make-up**.

## Controls

| Control | What it changes |
| --- | --- |
| Type | Opto or FET. |
| Ratio | 3:1, 4:1, 8:1 or 20:1. |
| Threshold | The level above which the signal is turned down, from -50 to 0 dBFS. 3 to 6 dB of reduction evens out a vocal; 10 or more is a sound of its own. |
| Attack, Release | Fast to slow within the type's range; the time is shown under the knob. |
| Make-up | 0 to 24 dB of gain on the compressed signal. |
| Colour | Harmonics that grow with the level: at 100% about 2% second harmonic (Opto) or 0.8% third (FET) for a signal at -12 dBFS, four times as much third at -6 dBFS. At 0 the compressor is clean. |
| Sidechain HP | Off, or up to 300 Hz (12 dB per octave), on the detector only. It keeps plosives or the lowest bass notes from pulling the level down. |
| Mix | 0% is the untouched signal, 100% only the compressed one. |

The meter shows the gain reduction in dB. The bars show the peak level going in and coming out. Both channels
always get the same reduction.

Drag a knob up or down. Hold Shift for fine steps, or use the mouse wheel. A double-click or Ctrl-click returns a
knob to its default.

## Presets and help

The menu at the top right holds eleven presets. They assume a track that peaks around -6 dBFS, so set the
threshold to your own level. *Save as...* at the end of the list keeps your current settings under a name of
your own, for use in every song.

The **?** button switches help tips on. Rest the mouse on any control to read what it does.

## The window

The two arrows under the meter step through three meter designs: a needle over a printed card (Classic), an arc
that fills, with the reading as a figure (Arc), and a row of lights (LEDs). The choice is saved with the song and
does not change the sound. A new instance starts on Classic.

The cog at the top right lists the looks (Classic, Hi-Fi Black and Hi-Fi Silver) and the window sizes (75 to
200 %). Where the DAW allows it you can also drag the window by its edge. A look applies to every HNL plugin at
once, and the size is remembered for this plugin. Neither is saved with the song.

## How it works

The plugin behaves the way classic optical and FET levelling amplifiers do. It is not a copy of any of them and
is not affiliated with them.

The attack and release times are time constants, so the reduction covers 63% of the way in that time. The
detector reads peaks. The colour stage adds second and third harmonics only. There is no latency.

## Limits

- The compressor does not limit. With make-up gain the output can go over 0 dBFS.
- The detector does not look ahead.
- The colour stage is not oversampled. On material with a lot of level above 8 kHz, high **Colour** settings can
  add a little aliasing.

## Installing

[Download HNL-Leveller-win64.zip](https://github.com/c-kick/hnl-vsts/releases/download/downloads/HNL-Leveller-win64.zip): the current build, for 64-bit Windows.

The zip holds the plugin as VST3 (copy the `.vst3` folder to `C:\Program Files\Common Files\VST3\`) and as CLAP
(copy the `.clap` file to `C:\Program Files\Common Files\CLAP\`). Your DAW needs only one of the two.

## For developers

From the repository root, `./build.sh hnl-leveller` builds the plugin and `./test.sh hnl-leveller` runs its
tests (see the [main readme](../../README.md)).

- `dsp/Leveller.hpp`: the compressor, both types.
- `LevellerPlugin.cpp`, `LevellerUI.cpp`: the DPF plugin and its window.
- `Params.hpp`, `Presets.hpp`, `Help.hpp`: the parameters, the presets and the help tips.
- `tests/run.sh`: runs `dsp_test` (plainly, and with the flags the plugin is built with), `plugin_test`,
  `abuse_test` (`common/tests/HostAbuse.hpp`) and the window tests shared by all HNL plugins.

## Changelog

### 0.5.2 (2026-11-28)

- Fixed: a line about a failed assertion (`NanoVG.cpp`, line 1016) was written to the log each time the window
  drew a text with nothing in it. Nothing was drawn wrongly. Reported from Reaper on Linux.

### 0.5.1 (2026-11-28)

- Fixed: on Windows, on a display set to another scale than 100 %, clicks could land beside what was drawn, so that
  knobs and buttons did not answer or another one did. The window was made larger for the display's scale without
  the plugin being told, and it read every click that much too far right and down (at 125 %, a quarter). It now goes
  by the size its window really has. Reported for HNL Sampler in Cubase and Studio One; found by reading the code
  that makes the window, and not yet seen fixed in those DAWs themselves.

### 0.5.0 (2026-11-27)

- New: the window can be made larger and smaller. The cog at the top right lists the sizes (75 to 200 %) under the
  looks, and where the host allows it the window can be dragged by its edge, down to three quarters of its design
  size. It keeps its shape, everything in it is drawn anew at the size it has, and it opens next time at the size
  it was left at. The size is kept for this plugin, not in the song, and changes nothing about the sound.

### 0.4.0 (2026-11-22)

- New: three looks. Classic, the look the plugin has always had, stays the default; Hi-Fi Black and Hi-Fi Silver
  dress the same window as a piece of hi-fi equipment. The cog at the top right chooses, for every HNL plugin at
  once. The choice changes nothing about the sound and is not stored in the song.
- To make room for the cog, the preset bar and the help button stand 28 pixels further left.

### 0.3.2 (2026-11-18)

- Fixed: samples and parameter values that are not numbers are caught again in the builds made with clang.

### 0.3.1 (2026-11-17)

- Fixed: a preset's name can be typed in a host that hands over the keys without their text.
- The licence text (GPL-3.0-or-later) comes with the download.

### 0.3.0 (2026-11-17)

- The version is shown behind the title, next to the HNL logo; the preset bar stands at the right.
- The preset menu spreads a long list evenly over its columns.
- The meter comes in three designs (classic, arc, leds).
- A CLAP build next to the VST3.

### 0.2.0 (2026-11-17)

- New: presets of your own, saved, replaced and deleted from the preset menu.

### 0.1.1 (2026-11-17)

- Fixed: switching from Opto to FET made the level jump; the reduction that was held is now handed over.
- Guards against samples and parameter values that are not numbers, and against whatever else a host may send.

### 0.1.0 (2026-11-16)

- First version: a levelling compressor with an opto and a FET type.
