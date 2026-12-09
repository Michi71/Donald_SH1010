# Donald SH-1010

A monophonic bass and lead synthesizer as a plugin and standalone app,
modelled on a well-known 32-key analogue monosynth of 1982: one VCO with a sub
oscillator and noise, a four-pole low-pass filter, one envelope, one LFO that
doubles as the clock, an arpeggio and a 100-step sequencer. Built with JUCE on
the Pamplejuce layout; VST3, AU (macOS), CLAP and Standalone.

Donald SH-1010 is an independent project. It is not affiliated with or
endorsed by Roland Corporation; "SH-101" is mentioned only to describe the
inspiration. "Donald SH-1010" is a working title.

## Repository layout

| Folder | Contents |
|---|---|
| `engine/` | The synthesizer (`namespace sh1010`), plain C++20, header-only, no JUCE |
| `plugin/` | JUCE processor, parameters and the front panel |
| `tests/` | Catch2 tests: processor model, voice, plugin |
| `JUCE/`, `cmake/`, `modules/clap-juce-extensions/` | submodules: JUCE, the Pamplejuce cmake helpers, the CLAP wrapper |

## Building

```bash
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

Requires CMake 3.25 or newer, Ninja and a C++20 compiler. The plugins land in
`Builds/DonaldSH1010_artefacts/Release/`. `-DSH1010_LTO=OFF` turns off
link-time optimisation for faster development builds. A picture of the panel:
`SH1010_SNAPSHOT=/path/ui.png ./Builds/Tests "[.snapshot]"`.

## What is modelled

The engine follows the block diagram of the service notes. Its two halves:

- **`cpu.h` -- the processor.** Key assignment (last-note priority in
  GATE+TRIG, lowest-note priority in GATE and LFO), HOLD, KEY TRANSPOSE, the
  L/M/H transpose switch, the portamento modes ON / OFF / AUTO, the arpeggio
  (UP, U&D, DOWN, by key number, with HOLD), the sequencer (LOAD with REST and
  LEGATO, PLAY in a loop, editing from a playing sequence, 100 steps), the
  clock reset on a key press and the six-bit random data for the RANDOM
  waveform.
- **`synth.h` and the voice.** VCO with sawtooth and pulse (manual width, or
  modulated by the LFO or the envelope), a phase-locked sub oscillator (one
  octave down, two octaves down, two octaves down as a 25% pulse), noise, the
  source mixer, a zero-delay-feedback four-pole filter that self-oscillates
  and tracks the keyboard, the VCA (envelope or gate), the ADSR, the LFO
  (triangle, square, random, noise) and the bender with its three depths.

The panel has one control per control of the instrument. On top of that:

- **Clock:** *Host tempo* stands in for a plug in EXT CLK IN -- arpeggio,
  sequencer and random voltage then step in time with the host, and the
  LFO/CLK RATE slider only sets the LFO.
- **MIDI:** pitch wheel = bender lever, modulation wheel = lever pushed away
  (LFO MOD), sustain pedal = the HOLD jack. Notes outside the 32 keys play
  too.
- The sequence and the key transposition are saved with the project, as the
  battery keeps them in the instrument.

## Loading patches of the SH-01A

**LOAD PATCH** in the title bar reads a patch file of Roland's SH-01A (the
`SH01A_PATCHx_yy.PRM` files of its backup folder) and sets the panel from
it. The SH-01A stores one value per control of the SH-101, so a patch maps
onto the panel directly; what it has beyond the SH-101 (polyphony, a
sawtooth LFO, the 64' range) is set to the nearest and reported. Roland does
not document how the switch positions are stored: their mapping in
`plugin/PatchImport.cpp` is concluded from a handful of patches and may need
correcting.

## Sources and open points

Every number that ties the model to the instrument is in
[`engine/include/sh1010/calibration.h`](engine/include/sh1010/calibration.h),
split into what the documents specify, what follows from the parts of the
circuit and what was chosen. The documents themselves (owner's manual,
service notes, schematic, ROM dump) are not part of the repository.

- **Specified** (service notes, owner's manual): the ranges of the LFO, the
  cutoff, portamento and tune; the bender's 1200 cents; the pitch of the
  keyboard; every behaviour of the processor listed above.
- **From the schematic** (the corrected diagram of the
  [Open Music Labs wiki](https://www.openmusiclabs.com/wiki/Sh101/)): which
  sliders are linear and which have an audio taper (LFO rate, both MOD
  depths, attack, decay, release); the envelope as a 4.7 uF capacitor behind
  1M sliders, which gives its time constants; the level of the pulse against
  the saw in the mixer.
- **Chosen, to be measured on a real unit:** the modulation depths of VCO and
  VCF (the LFO's amplitude), the envelope's sweep of the cutoff, the bender's
  reach into the VCF, the levels of sub oscillator and noise, the output
  level, the taper of the portamento pot, the amount of resonance and the
  saturation of the filter.
- **The ROM dump** of the processor that was available holds only the first
  176 bytes of the 2 KiB program (`0x000`-`0x0AF`); the rest reads back as
  the low byte of the address. The processor is therefore a behavioural model
  written from the manuals, not an emulation of the program.
- Where the manuals leave a behaviour open, the model's choice is noted in
  `cpu.h`: which key sounds when the last one is released (the one pressed
  before, without a new trigger), how keys beyond an octave above the lowest
  C transpose (they fold back into that octave), and that a tied sequencer
  step still restarts the envelope in GATE+TRIG.
- Not modelled yet: the pedal stopping the sequencer, the CV / gate jacks,
  and the test mode.

## Licence

AGPL-3.0-or-later, see [LICENSE](LICENSE). The fonts in `assets/fonts` have
their own licences next to them.
