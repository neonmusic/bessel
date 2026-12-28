# BESSEL

An eight-operator FM synthesizer with a pinch of madness, made by **Neon** for [Sol DAW](https://github.com/neonmusic/sol-daw)
and any DAW that hosts VST3 or LV2 plugins.

![BESSEL](images/bessel.png)

The name comes from the Bessel functions, the mathematics that decide which harmonics FM creates. Turn a modulator to
an index of 2.405 and the carrier disappears: BESSEL shows it to you while you play.

## Six pages, one sound

- **SIMPLE**: the algorithm drawn live, the FM sidebands, a few big FM knobs (ratios, harmonics, detune, feedback),
  two modulator envelopes, the amp envelope, and **MORPH**: two sounds, A and B, and everything travels between them
  (ratios, levels, envelopes, even the routing) by a knob, the mod wheel, velocity, an LFO or time.
- **CLASSIC**: all eight operators laid out (six waveforms, ratio or fixed frequency, a 4-rate / 4-level envelope,
  velocity, keyboard scaling, feedback), the 32 classic six-operator algorithms, 16 new ones made for eight operators,
  and a free 8 × 8 **MATRIX** where any operator modulates any other. Pitch envelope and LFO included.
- **FX**: the character of old FM hardware (ERA, a 12-bit DAC with grit, cartridge rot, key click), a filter per voice,
  an 80s chorus, a synced delay and a space reverb (room, plate, hall, cosmos).
- **LAB**: microtuning (just, Pythagorean, meantone, gamelan pelog and slendro, 19 notes, quarter tones, the harmonic
  series) with drift, partials that STRETCH, SHIFT and FOLD, and a 16-step sequencer on modulation, ratio, pitch or gate.
- **GRAVITY**: the operators become planets orbiting their carriers; the closer a planet flies, the more it modulates.
  Orbits sync to the song, planets collide (sparks, swaps, glitches), and the **AUDIO PLANET** turns operator 8 into
  the audio of another track: put drums or a voice through FM.
- **LIBRARY**: 100 factory sounds in ten styles, your own sounds, **.syx banks** for six-operator FM synths (import and
  export, 32 voices), **GENERATE** a new sound in a style and **MUTATE** the one you are playing.

Everything on every page is part of the sound, saved with it, automatable, and in a right-click menu.

## Install

**Linux** (Ubuntu 24.04, Linux Mint 22 or newer): download `bessel_<version>_amd64.deb` and open it, or run
`sudo apt install ./bessel_<version>_amd64.deb`. The VST3 and LV2 plugins go to `/usr/lib/vst3` and `/usr/lib/lv2`.

**Windows** (beta, not digitally signed): run `bessel-<version>-windows-beta-setup.exe`. Windows SmartScreen may
warn you: choose *More info* → *Run anyway*. The VST3 plugin goes to `C:\Program Files\Common Files\VST3`.

Then let your DAW rescan its plugins and put BESSEL on a MIDI track. Your sounds and imported banks live in
`~/.config/BESSEL` (Linux) or `%APPDATA%\BESSEL` (Windows).

## Build it yourself

You need CMake 3.22+, a recent C++ compiler (GCC 13, Clang 17 or Visual Studio 2022) and [JUCE 9.0.6](https://github.com/juce-framework/JUCE) in `third_party/JUCE`.

```bash
git clone --depth 1 --branch 9.0.6 https://github.com/juce-framework/JUCE.git third_party/JUCE
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

`build/BesselTests_artefacts/Release/BesselTests` runs the tests (tables, envelopes, algorithms, the engine, the
plugin, .syx round trips).

## How it is made

The design notes are in [`docs/en/design.md`](docs/en/design.md).

## Licence

Free and open source under the GNU AGPL v3 (see `LICENSE`). The FM engine is written from scratch. The envelope rate
and level curves, the detune and LFO tables follow the measurements of the classic six-operator synths published by the
[Dexed](https://github.com/asb2m10/dexed) / Music Synthesizer for Android projects. No factory banks of other
instruments are included: import your own .syx files.
