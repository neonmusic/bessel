# BESSEL design notes

BESSEL is an eight-operator FM synthesizer, a VST3 / LV2 / Standalone instrument built with JUCE. The FM engine
(`src/engine/`) is plain C++ with no JUCE inside; the plugin and the window live in `src/plugin/` and `src/ui/`.

## The engine

- **Operators**: a 4096-point sine and six waveforms (sine, half, abs, quarter, alternate, camel). Levels follow the
  0.75 dB steps of the classic six-operator synths; at full level a modulator moves the phase by about 4π.
- **Envelopes**: four rates and four levels. Rates double every four steps; attacks speed up near the bottom and
  decays are straight in dB. Rate and level curves, detune and LFO tables follow the measurements published by the
  Dexed / Music Synthesizer for Android projects. A pitch envelope works the same way.
- **Algorithms**: the 32 classic six-operator routings (operators 7 and 8 stay silent at level 0), 16 NEW routings
  for eight operators, and MATRIX, an 8 × 8 grid where any operator modulates any other. Operators run from 8 to 1,
  so backward links arrive one sample later. Feedback averages two samples and is available on every operator.
- **Voices**: up to 16, with a control rate of 16 samples and smoothed gains in between. A global LFO, mod wheel,
  pitch bend, sustain and mono legato. A stolen voice fades out in 64 samples. About 9% of one core with 16 voices.
- **MORPH** (`FmMorph`): two complete sounds A and B. Ratios move on a log scale (with an optional harmonic snap),
  levels and envelopes in a straight line, waveforms crossfade, and the routing travels through the matrix. The
  amount comes from a knob, the mod wheel, velocity, the LFO or time (each note travels from A to B).
- **Effects** (`FmEffects`): ERA (sample-and-hold, floating 12-bit or 8-bit quantisation, output lowpass, soft
  clipping), cartridge rot, DAC grit and key click; a per-voice state-variable filter; a two-mode 80s chorus; a synced
  ping-pong delay; SPACE, an 8-line feedback delay network with Householder mixing and four diffusers (room, plate,
  hall, cosmos).
- **GRAVITY** (`FmGravity`): carriers are suns in a row, modulators orbit the operator they modulate. The radius comes
  from the level; the distance changes the level by −20·log2(distance / radius). Farther planets orbit 2, 4 or 8 times
  slower; orbits follow the song position when synced. CHAOS is a slow random walk, SLINGSHOT throws planets at each
  note, and collisions make sparks (feedback bursts), swaps (two planets trade ratios) or glitches (a gate).
  AUDIO PLANET replaces operator 8 with the plugin's audio input, raw or as its loudness driving a sine.
- **LAB**: nine tunings anchored on a root note (equal, just, Pythagorean, meantone, pelog, slendro, 19-TET, quarter
  tones, harmonics 8–15), DRIFT (a ±15 cent random walk per voice), STRETCH (ratio^(1 + 0.12·stretch)), SHIFT (Hz
  added to ratio operators), FOLD (a sine wavefolder on the output), and STEPS, a 16-step sequencer on modulation,
  ratio, pitch or gate.
- **GENERATE / MUTATE** (`FmGenerate`): ten styles (e-piano, keys, bell, pluck, bass, brass, lead, pad, metal, lab),
  each with its own algorithms, ratios and envelopes, then loudness-normalised. MUTATE changes a sound a little, more
  or wildly. 90 of the 100 factory sounds were generated this way and frozen by `tools/FreezeSounds`.
- **.syx** (`SyxBank`): 32-voice bulk dumps, single voices and raw 4096-byte banks are read; banks are written for
  six-operator synths, and BESSEL tells you what does not fit (operators 7–8, new algorithms, the FX page...).

## The plugin

- All parameters are described once (`BesselParams::visit`) and used to read, write and save the sound: about 360
  automatable parameters.
- Signal path: engine → DC blocker → effects (stereo) → volume → Safe Output (a limiter).
- The window is a 1360 × 860 page that scales as a whole. Six pages: SIMPLE, CLASSIC, FX, LAB, GRAVITY, LIBRARY.
  Every command is also in a right-click menu.
- Sounds and imported banks are kept in the user's application data folder (`BESSEL/Sounds`, `BESSEL/Banks`).

## Tools

- `BesselTests`: tables, envelopes, algorithms, engine, effects, gravity, LAB tunings measured in Hz, .syx round trips.
- `HostCheck <plugin>`: loads the VST3 or LV2 like a DAW, plays, saves and restores the state.
- `EditorSnapshot out.png 1360 860 [page]`: draws the window to an image.
