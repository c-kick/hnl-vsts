# Where the Concert Grand comes from

The voice Concert Grand of HNL Piano plays recordings. They were taken over from
[Open Grand](https://github.com/o-zhu/open_grand) (commit `b3dd81f`, 2026-12-17), where they are the sound called
Lune II. These files keep their own licences. The plugin's code is under the GPL (see `LICENSE` at the top of the
repository).

| File | What it is | Licence |
| --- | --- | --- |
| `keys-18.mp3` to `keys-115.mp3` | All 88 keys of a concert grand at five strengths, named by MIDI velocity. Edited by Open Grand from The bitKlavier Grand | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `hall.wav` | The response of a concert hall, two sources to two ears, 48 kHz. Adapted by Open Grand from measurements at the Detmold University of Music | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `../dsp/ConcertMap.hpp` | Where each key lies in the files and how loud each velocity is, from Open Grand's `layers.json` | MIT, see below |
| `minimp3.h` | MP3 decoder, [lieff/minimp3](https://github.com/lieff/minimp3) (commit `71eb11b`) | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Credits

**The piano.** [The bitKlavier Grand](https://bitklavier.com/the-bitklavier-grand/), September 2021, Taplin
Auditorium, Princeton. Matt Wang played the piano. Andrés Villalta recorded it and Dan Trueman produced the
collection. Jeff Gordon, Katie Chou, Christien Ayers, Matt Wang and Dan Trueman edited and denoised it. The
Department of Music and the Council for the Humanities at Princeton supported the recording.

**The hall.** [Open Database of Spatial Room Impulse Responses at Detmold University of
Music](https://doi.org/10.5281/zenodo.4116247), v0.2, Set C (2020). Sebastia Vicenc Amengual Gari, Banu Sahin, Dusty
Eddy and Malte Kob, Detmold University of Music.

None of them endorses this plugin.

## What was changed

- **By Open Grand**, the piano: choice of keys and velocities, shaping of overtones, decay, stereo processing and
  encoding as MP3. The hall: time alignment, stereo decoding, level, filtering, mixing of several seats and
  resampling. Open Grand's `NOTICE.txt` describes it.
- **By HNL Piano**, when it loads them (the files here are unchanged): the keys are stored at 32 kHz and 16
  bit, and left and right are exchanged, so that the bass is on the left. Each key is moved to its place between left
  and right and, where needed, brought in level with its other strengths. A long note goes on past the end of its
  recording by repeating the last part, softer each time. The silence at the start of the hall's response is cut off.

## Open Grand's licence

    MIT License

    Copyright (c) 2026 Open Grand contributors

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in all
    copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
    SOFTWARE.
