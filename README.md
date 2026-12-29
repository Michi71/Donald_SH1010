# Donald SH1010

<img src="assets/icon/donald_sh1010_icon.png" alt="Donald SH1010 icon" width="128">

![Donald SH1010 panel: the sections of the instrument from LFO to the envelope, the row of layer buttons with the VCO 2 / WAVE layer open, the pitch and mod wheels and the on-screen keyboard](docs/images/donald_sh1010.png)

Donald SH1010 is a virtual-analogue synthesizer, as a plugin and standalone
app, modelled on a well-known 32-key analogue monosynth of 1982 and extended
beyond it. Sister project of Donald D500 and Kong M100: same build, its own
engine.

Donald SH1010 is an independent project. It is not affiliated with or
endorsed by Roland Corporation; "SH-101" is mentioned only to describe the
inspiration. "Donald SH1010" is a working title.

**Version 0.5.3** – the core is the monosynth: one VCO with a sub oscillator
and noise, a four-pole low-pass filter, one envelope, one LFO that doubles
as the clock, an arpeggio and a 100-step sequencer. With everything else
switched off, that is what sounds. Around it: unison, up to eight voices and
chord memory, MPE and CLAP's modulation per note, voices that drift apart as
analogue ones do; a second oscillator with hard sync, a ring modulator and
linear FM; a wave oscillator with four sets of computed waveforms; band
pass, high pass and notch besides the low pass, 12 dB slope, filter FM,
saturating stages; a second LFO, a third envelope and a modulation matrix of
four rows; a step editor with slide, gate length, velocity, ratchet and
chance per step; drive, doubling, phaser or flanger, chorus and ensemble,
delay and reverb; Scala tunings; 64 patch and pattern slots with 60 factory
patches; sequencer and arpeggio in poly mode with chords to a step;
recording into the sequence that plays, the sequence as a MIDI file by drag
and drop and a MIDI file onto the steps, a MIDI output for sequencer and
arpeggio; a window that can be resized; MIDI learn (right click a control)
and an about box (click the name). The sections below say what each part
does.

## Download

[**Donald SH1010 0.5.3**](https://github.com/Michi71/Donald_SH1010/releases/tag/v0.5.3)
– [latest release](https://github.com/Michi71/Donald_SH1010/releases/latest)

| Platform | File | Formats |
|---|---|---|
| macOS (Apple silicon + Intel) | [DonaldSH1010-0.5.3-macOS.zip](https://github.com/Michi71/Donald_SH1010/releases/download/v0.5.3/DonaldSH1010-0.5.3-macOS.zip) | VST3, AU, CLAP, Standalone |
| Windows | [DonaldSH1010-0.5.3-Windows.zip](https://github.com/Michi71/Donald_SH1010/releases/download/v0.5.3/DonaldSH1010-0.5.3-Windows.zip) | VST3, CLAP |
| Linux | [DonaldSH1010-0.5.3-Linux.zip](https://github.com/Michi71/Donald_SH1010/releases/download/v0.5.3/DonaldSH1010-0.5.3-Linux.zip) | VST3, CLAP, Standalone |

On macOS, [Homebrew](https://brew.sh) installs the AU, VST3, CLAP and standalone app with one line:

```bash
brew install --cask michi71/tap/donald-sh1010
```

`brew upgrade` updates them. If you copied the plugin into place by hand before, add `--force`.

On Linux, unpack the zip and run `./install.sh` in it (in releases after 0.5.3). It copies the plugins to
`~/.vst3` and `~/.clap`, without root; run it again with a newer zip to update.

Or copy the plugin into your plug-in folder (macOS: `~/Library/Audio/Plug-Ins/VST3`,
`Components` for AU, `CLAP`; Windows: `C:\Program Files\Common Files\VST3` and `CLAP`;
Linux: `~/.vst3`, `~/.clap`). The macOS plugins are signed and
notarized by Apple ([docs/signing.md](docs/signing.md)). The Windows binaries are not code-signed.
There is no standalone app for Windows: unsigned, such an app is taken for an
unwanted program by Microsoft Defender (seen with Kong M100). The VST3 and
CLAP are not.

Check a download against `SHA256SUMS.txt` from the release, or verify where it
was built:

```bash
gh attestation verify DonaldSH1010-0.5.3-macOS.zip -R Michi71/Donald_SH1010
```

## Building

```bash
git clone --recursive https://github.com/Michi71/Donald_SH1010.git
cd Donald_SH1010
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

Requires CMake 3.25+, Ninja and a C++20 compiler. `-DSH1010_LTO=OFF` for faster
development builds. Plugins land in `Builds/DonaldSH1010_artefacts/Release/`.
A picture of the panel: `SH1010_SNAPSHOT=/path/ui.png ./Builds/Tests "[.snapshot]"`.

How much of real time eight voices take: `./Builds/Tests "[.bench]"`.

The tests include golden renders: every factory patch plays the same short
phrase, and its spectrum, in third-octave bands, must stay within a decibel
of the one kept in `tests/golden/factory_spectra.txt`. A change of the sound
that is meant is taken in by rendering the references anew:
`SH1010_GOLDEN_UPDATE=1 ./Builds/Tests "[golden]"`.

## Layout

| Folder | Contents |
|---|---|
| `engine/` | the engine (`namespace sh1010`), plain C++20, header-only, no JUCE |
| `plugin/` | JUCE processor, parameters, MIDI learn and the front panel |
| `tests/` | Catch2 tests: processor model, voice, plugin |
| `tools/` | the icon's generator (`tools/icon`), CI helpers (`tools/ci`) |
| `packaging/` | release notes and credits shipped with the binaries |
| `assets/fonts/` | the panel's fonts (Roboto Condensed, Roboto Mono) with their licences |
| `assets/skin/` | the panel's pictures |
| `assets/icon/` | the icon (PNG and SVG, drawn by `tools/icon/make_icon.py`) |
| `docs/` | the picture of the panel |
| `JUCE/`, `cmake/`, `modules/clap-juce-extensions/`, `modules/MTS-ESP/` | submodules: JUCE, the Pamplejuce cmake helpers, the CLAP wrapper, ODDSound's MTS-ESP client |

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
  (LFO MOD, a switch as in the instrument), sustain pedal = the HOLD jack. Notes outside the 32 keys play
  too.
- **KEY TRANSPOSE** need not be held, which a mouse could not do while it
  clicks a key: a click leaves it down, the next key sets the transposition
  (its interval to the lowest C) and lets it come up again. Its lamp blinks
  while it waits and is lit while a transposition is set; a click on the
  lit button returns to the key of C. While loading, each click enters one rest.
- The sequence and the key transposition are saved with the project, as the
  battery keeps them in the instrument.

Beside the keyboard sit a pitch wheel, which springs back, and a modulation
wheel; they act as the pitch bend and the modulation wheel of a MIDI
keyboard do, through the BENDER section's sensitivities.

## The panel's pictures

Knobs, fader caps, switch caps, keys, lamps and the panel's surface are
drawn with the pictures in `assets/skin`; they were made with an image
model and cut free by hand. Each is optional: a part without its picture is
drawn in code, as are all legends, scales and slots. `plugin/Skin.h` lists
the pictures; the folder named by the environment variable
`SH1010_SKIN_DIR` is read instead of the built-in ones, to try others
without building.

## Beyond the SH-101

The panel shows the SH-101's sections and controllers. Underneath, a row
of buttons brings up one layer at a time: **KEYBOARD**, **SEQUENCER**
(clock and step editor), **VOICE**, **DYNAMICS**, **MODULATION**,
**FILTER**, **EFFECTS**, **VCO 2 / WAVE** and **MATRIX**. The layers hold everything that goes beyond
the SH-101, with the same faders, knobs, slide switches and lamp buttons
as the panel; the memory, the tuning and the file import sit in the title
bar. The controls named below are spread over the layers by what they act
on, not by where they come from.

The first group is what Roland's SH-01A adds to the
SH-101. With everything there at its default the plugin is the monophonic
instrument described above.

- **Memory:** 8 banks of 8 patches and of 8 patterns. **PATCH** and
  **PATTERN** select a slot, **WRITE** stores the panel or the sequencer's
  steps in it. The memory is saved with the project; the patches are the
  host's 64 programs and answer to MIDI program changes. A patch holds the
  sound, not the performance (volume, tune, hold, arpeggio, sequencer, clock,
  velocity curve, trigger mode).
- **Factory patches:** a new instance has 60 named patches: banks 1 to 7
  (bass, lead, several voices, arpeggio/sequencer and effects; then the
  second oscillator, the wave oscillator, and the filter types, matrix and
  newer effects) and the first half of bank 8; 1-1 is the panel's default
  sound, 8-5 to 8-8 are free. The four of bank 8 are made for the sequencer
  in poly mode and come with a **factory pattern** each in the pattern slot
  of the same number: select patch and pattern 8-1 (Chord Stream), 8-2
  (Broken Glass), 8-3 (Slide Brass) or 8-4 (Stab Machine) and press PLAY. They
  were written for this instrument, none is taken from another one's sound
  bank. WRITE overwrites them like any slot; a patch keeps its name when it
  is stored elsewhere. A project saved before some of them existed gets them
  in those of their slots it never wrote to, and the patterns in the
  pattern slots that are empty. The patches that use the
  velocity (Hollow Keys, Velocity Brass) want KEY VELOCITY off FIXED.
- **Window size:** drag the lower right corner, or right click the bare
  panel for 50 to 200 %. The panel is scaled as a whole, and the size is
  kept for every window to come.
- **MIDI learn:** right click a fader, knob, slide switch, lamp button or
  one of the matrix's menus, choose *MIDI learn* and move a controller; the
  name plate says which parameter waits. One controller moves one parameter,
  and a parameter has one controller. The same menu removes a controller or
  all of them. Bank select, the sustain pedal and the channel mode messages
  cannot be learned; a learned controller keeps its own meaning (the
  modulation wheel stays one). The assignments are kept with the session.
- **About box:** a click on the name on the panel shows the version, the
  licence and the credits.
- **MENU** beside the patch: rename the selected patch (the host can do so
  too), set it or all 64 back to what the instrument came with, save the
  panel as a patch file (`.sh1010`, the parameters by name) and load such a
  file into the selected slot, or copy the panel into the other version of
  A/B.
- **Categories:** each patch may have one of Bass, Lead, Pad, Keys, Pluck,
  Brass, Bells, Sequence and Effect; the factory patches come with theirs.
  MENU sets the selected patch's, and lists all patches by category to
  choose one from. WRITE takes the category along, and the state and the
  patch file keep it.
- **UNDO** and **REDO** (also Cmd/Ctrl+Z and Cmd/Ctrl+Shift+Z) go back and
  forth through the changes of the sound: a turn of a knob becomes one step
  once the panel has rested for 0.4 s, and so does a patch selected. The last 100 steps are kept while the plug-in is open.
- **A** and **B:** two versions of the patch to compare. Choosing the other
  one keeps the panel in the one it leaves; at first it is a copy. Selecting
  a patch begins anew with A.
- **ASSIGN:** mono, unison (four detuned voices on the key), poly (four
  voices; the keys go to the voices directly, HOLD sustains) and chord
  (voices 2 to 4, each with its switch and its distance from the key in
  semitones).
- **REC:** while the sequence plays, the keys are written into its steps.
  A key takes the place of the step that plays, or of the next when it
  comes in the later half of it, with its velocity; a key that is held is
  tied into the steps that follow, and keys that are down together are one
  step with a chord in poly mode. The other steps stay as they are, so a
  sequence is built up pass by pass. An empty sequencer gets 16 rests to
  record into. The button can be MIDI learned, and a project opens with it
  off.
- **MIDI OUT** (SEQUENCER layer): the notes the sequencer and the arpeggio
  play go to the host on channel 1, to be recorded on a track or to play
  another instrument: with the key transposition, the gate lengths, the
  shuffle, the repeats, the draws of chance and, in poly mode, the chords.
  A tie on the same key is one long note; a slide or a tie to another key
  begins the new note before the old one ends (legato). The keys
  themselves, and what comes in by MIDI, are not sent on. Where the notes
  arrive is the host's matter: a VST3 or CLAP host offers the plug-in as a
  MIDI source, an Audio Unit host may not take MIDI from an instrument at
  all.
- **Sequencer and arpeggio in poly mode:** every step and every note of the
  arpeggio takes a voice of its own, so it rings out with its release while
  the next ones sound. The arpeggio takes the keys with it. Over a playing
  sequence the keys play along on the voices that are left; when none is
  free a new note takes the oldest voice of its own kind, so the keys and
  the sequence do not silence each other while each has a voice. A step may
  hold a **chord** of up to four notes: while loading in poly mode, keys
  that are down together are one step (in the other modes every key is a
  step, as in the SH-101), and the step editor sets the chord too. A step
  that is tied or slid moves the voices of the step before. The other modes
  play a step's first note. KEY TRANSPOSE works in poly mode as well.
- **LFO:** sawtooth and reverse sawtooth on the waveform switch; **LFO ADV**
  lets the rate slider reach into the audio range.
- **VCO range** down to 64'. **NOISE VAR** is a darker noise.
- **VELOCITY:** fixed as on the SH-101, or one of three curves for the level.
- **A4:** master tune, 430 to 450 Hz.
- **MIDI:** the controllers of the SH-01A's list move the panel (74 cutoff,
  71 resonance, 73/75/30/72 the envelope, 12 to 31 the switches and depths,
  77 to 87 the additions); they and program changes act within a 50th of a
  second, not sample-exact.

The SH-01A's documents name these functions but give no figures: the
advanced LFO's top rate, the unison's detune, the velocity curves and the
character of the noise variation are chosen (see `calibration.h`).

The second group is what Softube's Model 82 adds; at their
defaults none of it changes the sound.

- **LFO SYNC:** one cycle of the LFO in four bars down to a sixteenth of the
  host's tempo; the rate slider rests. The LFO follows the transport while it
  runs and keeps running when it stops, and a key no longer restarts it.
- **TRIGGER:** how the modulation wheel works. **ORIGINAL** is the switch in
  the SH-101's bender: LFO MOD is on from the middle of the wheel's travel
  and off below. **CONTINUOUS** brings it in by degrees.
- **VEL > VCF / VEL > VCA:** how far the key velocity opens the filter and
  sets the level (at the top the softest touch is silent). These work beside
  the VELOCITY curve. The sequencer keeps the velocity of every step, and
  the arpeggio plays with that of the last key.
- **AT > VCF / AT > VCA:** the same for channel aftertouch.
- **DRIVE:** an overdrive after the VCA and before the volume knob.
- **DOUBLING:** a second voice from a short, slowly swaying delay. Up to 5
  it comes up beside the first in the centre; above, the two move apart to
  the left and right. A mono output gets their sum.

The Model 82's manual gives no figures either: the reach of velocity and
aftertouch into the filter, the drive's curve and the doubling's delay are
chosen (see `calibration.h`).

The third group was taken from the TAL BassLine 101; switched off,
none of it changes the sound.

- **FILTER FM:** the pulse, the saw, the sub oscillator or the noise
  modulate the cutoff at audio rate, whatever their mixer sliders say.
  **AMOUNT** sets the depth by its square, up to two octaves each way.
- **12 dB:** the filter's output is taken after its second stage, 12 dB per
  octave instead of 24. The resonance works as before.
- **LFO INV:** the LFO's waveform upside down.
- **LFO KEY TRIG:** every key restarts the LFO (not with LFO SYNC, and not
  for the steps of a running sequence).
- **MOD SNAP:** the depth of the VCO's MOD slider in whole semitones.
- **ENV FULL:** the ENV slider of the VCF sweeps 12.5 octaves instead of 8.
- **VEL > ENV:** the key velocity deepens the filter's envelope, by up to
  9.5 octaves; it adds to the ENV slider and works with it at zero too.

The fourth group goes beyond all three: the plugin is meant as a continuation
of the SH-101, not only as its copy. At their defaults these, too, leave
everything as it was.

- **POLY VOICES:** one to eight keys at once in poly mode (four as in the
  SH-01A by default).
- **UNISON / DETUNE:** two to eight voices in the unison stack, and how far
  they are spread: 11 cents each way in the middle, 22 at the top.
- **ARP / OCT:** the arpeggio's order, with **RANDOM** and **AS PLAYED**
  beside the SH-101's three, over one to four octaves.
- **SHUFFLE:** every second step of arpeggio and sequencer comes late, by
  up to half a step.
- **TEMPO:** arpeggio and sequencer run at a tempo of their own, 40 to 240
  BPM, with the note value of **STEP** beside it. In the SH-101
  the LFO is their clock, which ties the modulation to the tempo and leaves
  only a small part of the RATE slider for usable tempos; that way is still
  there as **SOURCE: LFO**, and **Host tempo** follows the host. A new
  instance starts with TEMPO.
- **GATE:** how long a sequencer step sounds: half the step at 5 as in
  the SH-101, running into the next at the top.

A fifth group holds more to shape the sound with; again nothing of
it is heard until it is switched in or turned up.

- **FILTER ENV / A D S R:** the VCF follows an envelope of its own; the
  panel's ENV keeps the VCA and the pulse width.
- **HIGH PASS:** a high-pass after the VCA, from 20 Hz to 2.5 kHz.
- **UNI WIDTH:** the unison's voices spread between left and right. The
  overdrive works on the sum of the voices, so the width closes as DRIVE
  comes up.
- **ANALOG / DRIFT:** the voices are no longer alike, as the parts of an
  analogue instrument are not. At the top every voice has its own tuning (up
  to 6 cents either way), cutoff (0.15 octaves), envelope times (12 %) and
  pulse width, and the pitch of every voice wanders slowly, up to 3 cents
  either way. The offsets are drawn once and are the same at every start;
  the first voice, the one of mono mode, keeps none and only wanders. Heard
  most in poly, unison and chord mode.
- **VCO 2:** a second oscillator on a layer of its own: a sawtooth, a
  square or a sine, up to two octaves either way of the first (INTERVAL in
  semitones, FINE a semitone each way), with its level in the source mixer.
  With SYNC it starts its period anew whenever the first one does, so that
  its pitch shapes the sound instead of the note. RING is the product of the
  first oscillator's sawtooth and the second oscillator. **FM** lets the
  second oscillator move the first one's frequency (linear FM): the
  frequency swings by up to three times itself at the top of the knob, which
  works by its square. Below a swing of the frequency itself the pitch stays
  on the key; beyond it the first oscillator stops for part of the period
  (it does not run through zero) and the tone grows harder and rises. **FM
  ENV** adds the envelope's depth, so that the overtones of a struck sound
  can die away with it. A sine at a whole interval (0, 12, 19, 24) keeps the
  spectrum on the key's harmonics; other intervals give bells and metal. At
  no level, no RING and no FM the oscillator rests and the sound is as
  without it.
- **ENVELOPE 3** and the **MATRIX:** four rows, each from a source (the third
  envelope, the envelope, the LFOs, velocity, aftertouch, the modulation
  wheel, the key) to a destination (pitch, VCO 2's pitch, pulse width, VCO
  2's level, cutoff, filter FM, level), with an amount either way. At full
  amount a source at 1 moves the pitch by two octaves and the cutoff by
  five. The third envelope runs only for the matrix.
- **WAVE OSCILLATOR:** a third source in the mixer that reads its waveform
  from tables. SET picks one of four rows of sixteen waveforms (HARMONIC: a
  sawtooth that opens from its fundamental; FORMANT: a hump that wanders up
  through the harmonics; HOLLOW: from odd harmonics to even ones; DIGITAL:
  harmonics with wider and wider gaps), POSITION moves through the row
  without steps, and the matrix can move it too. OCTAVE sets it up to two
  octaves either way of VCO 1. The tables are made from their harmonics when
  the plug-in starts, none is taken from another instrument, and each note
  reads one whose harmonics all lie below half the sample rate. At no level
  the oscillator rests.
- **Filter TYPE:** besides the low pass a band pass, a high pass and a notch,
  each with 12 dB per octave, taken from the same four stages, so that the
  resonance and its oscillation stay what they are.
- **STAGES / SATURATE:** each of the filter's four stages bends as its
  OTA would when driven hard, the stage's input through a tanh. A quiet
  input passes clean; a loud one, or two sources at once, comes out rounded
  and rough, more the louder it is, and the resonance takes on grit instead
  of being only held at the ceiling. The stages bend at the level the input
  had before the resonance raised it, so that the self-oscillation stays on
  its pitch (0.6 % sharp at the top) and loses no more than 7 dB. At zero
  the filter is the measured one.
- **QUALITY / OVERSAMPLING:** the voices run at twice the output's rate
  (at 88.2 and 96 kHz at the output's rate). **HQ** doubles that again: what
  the saturating filter, the drive, hard sync or fast filter FM make above
  the audible band then folds back far less (with the filter saturated at
  C5, from -65 to -92 dB below the tone), at about twice the processor's
  load. **HQ OFFLINE**, the default, uses it only while the host renders a
  mixdown, so that playing costs no more. The switch is not part of a patch.
  Eight voices in poly mode, with everything of the voice in use, take
  about 3 % of one core of an Apple M-series processor at 48 kHz, 5.5 % in
  HQ: the voices' filters run side by side as vector code.
- **Ratchet and chance:** in the step editor each step has two more fields.
  A click on **x1** goes round 1, 2, 3, 4: the step sounds that often within
  its time. A click on **%** goes round 100, 75, 50, 25: in that many of a
  hundred passes the step sounds at all.
- **PHASER / FLANGER:** one of the two, before the chorus. The phaser is
  six all-pass stages swept between 200 Hz and 4 kHz, the flanger a delay
  swept between half a millisecond and seven; RATE runs from 0.05 to 8 Hz,
  and the right channel's sweep runs a quarter turn behind the left one's.
- **CHORUS / ENSEMBLE:** a stereo chorus in three settings, or the
  ensemble of a string machine: three delay lines swept by a quick and a
  slow oscillator, 120 degrees apart, after the author's model of the
  Solina's modulator circuits.
- **LFO 2:** a second LFO (triangle, square, saw or random steps, 0.1 to
  30 Hz) on the pitch, the cutoff and the pulse width.
- **DELAY:** a stereo delay of 20 ms to 1.5 s, or a note value of the tempo
  (the own TEMPO, or the host's). **TAPE** makes it an echo machine's: the
  time wavers slowly and quickly (wow and flutter), and the repeats
  saturate and lose their low end and more of their top each time round.
  At no TAPE the time stays where it is set, to the sample. **PING PONG**
  sends the sum of both channels to the left and lets each repeat cross to
  the other side.
- **REVERB:** behind the delay, the last in the row. Eight delay lines feed
  one another, each of a length that wavers a little at a pace of its own,
  so that the tail does not ring on fixed tones. PRE-DELAY holds the reverb
  back by up to 200 ms; DECAY sets the time in which a low tone dies away
  (0.3 to 12 s), DAMP how much sooner the highs do, MIX the reverb beside
  the dry signal. Like the other effects it leaves the signal untouched
  when off.
- **MPE:** on the MIDI channels above the first, pitch bend (48 semitones),
  pressure and controller 74 belong to the single note. Pressure works
  through AT > VCF and AT > VCA, controller 74 moves the cutoff by three
  octaves each way. In poly mode every key has its own; otherwise the last
  key's channel counts.
- **CLAP modulation:** in a CLAP host (Bitwig Studio, for one) thirteen
  parameters can be modulated without being moved, as a whole or for each
  note alone: VCF FREQ, RES and ENV, PULSE WIDTH, the four levels of the
  source mixer, the levels of VCO 2 and the wave oscillator, the wave
  position, TUNE and SATURATE. In poly mode each note's modulation goes to
  its own voice; in mono, unison and chord mode to the voice while that note
  sounds. The notes the sequencer and the arpeggio play take none of it. The
  plug-in tells the host when a note has rung out, so that its modulators
  can end with it.
- **TUNING** in the title bar loads a scale file of the Scala format
  (`.scl`). Middle C is the scale's first degree and keeps its pitch;
  keyboard mappings (`.kbm`) are not read. The scale is kept with the
  state. **MTS-ESP:** an MTS-ESP master in the host (MTS-ESP Mini, for
  one) tunes the instrument as it tunes every other client, and comes before
  the scale file, which is in use again once the master is gone; keys the
  master leaves out do not sound. Without a master, MIDI Tuning Standard
  SysEx that comes in tunes it, until a scale file is loaded or equal
  temperament chosen. The button shows where the tuning comes from; MASTER
  TUNE still moves it all.

All figures of these additions are chosen (see `calibration.h` and
`effects.h`).

The **step editor** of the SEQUENCER layer shows the sequencer's steps, 24
to a page, and lets them be changed while the sequence plays on; the SH-101's
way of playing the steps in with LOAD works as before and fills the same
steps.

- The note of a step: drag it up or down. A click behind the last step
  makes the sequence that long; **-**, **+** and **CLEAR** set the length.
- **MIDI:** drag the button into a track of the host, or onto the desktop,
  for the sequence as a MIDI file; a click saves the file. It holds one
  pass as it sounds: the key transposition, the gate lengths, the shuffle,
  the repeats and, in poly mode, the chords, on the grid of the clock's
  STEP (sixteenths when the LFO is the clock). A tie on the same key is one
  long note, a slide or a tie to another key overlaps the two (legato), and
  a step with a chance is always written. The tempo goes into the file when
  the sequencer runs at its own.
- **A MIDI file onto the steps:** drop it on the step editor, or pick it
  with **LOAD FILE**. Its first track with notes is laid on the grid of the
  clock's STEP, up to 100 steps: a note goes to the step it begins nearest
  to, notes that begin together are a chord (the lowest is the step's
  note, up to three more sound in poly mode), an empty step is a rest or,
  under a note that still sounds, a tie. A note that begins while the one
  before still sounds is slid to, the same key two to four times within a
  step is a step that repeats, and the length of a note sets the gate of
  its step unless it is the panel's GATE. A file the MIDI button wrote
  comes back as it was, but for a tie to another key, which comes back as
  a slide. The tempo of the file is not taken.
- The chord of a step: a right click on its note adds a note at an interval
  from it (up to three, played in poly mode), removes one or clears the
  chord. The marks under the note count them; dragging the note moves the
  chord with it.
- **R**, **T**, **S**: rest, tie and slide. A step that slides glides from
  the step before without a new trigger, whatever the portamento switch
  says.
- The left bar is the step's gate length in steps of five percent; pale, it
  follows the GATE slider (a double click returns it to that). The right
  bar is the step's velocity.

## Loading files of the SH-01A

**LOAD FILE** in the title bar reads a patch or a pattern file of the SH-01A
(`SH01A_PATCHx_yy.PRM`, `SH01A_PTNx_yy.PRM` of its backup folder) and sets
the panel or the sequencer from it. A pattern step with several notes
becomes a chord of up to four. Roland does not document how the switch positions are
stored; the mapping in `plugin/PatchImport.cpp` was checked with test files
against the panel a public patch visualizer draws for them.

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
  the saw in the mixer; the way the filter's sliders are loaded by the
  resistors they feed.
- **Measured on Softube's Model 82** (version 2.6.48, rendered offline with
  a small host): the modulation depths of VCO and VCF, the sizes of the LFO's
  square wave and random voltage against its triangle, the bender's reach
  into the VCF, the depth and the proportional knob of LFO MOD, the level of
  the noise and the narrowest pulse; the curve of the FREQ slider (3.3 Hz
  at the bottom, 182 Hz in the middle, wider than the specified 10 Hz to
  20 kHz), the sweep of the ENV slider (8.4 octaves at the top), the
  key from which KYBD counts and the taper of the portamento pot. These
  are that model's figures, not measurements of an SH-101; they replace
  guesses and, for the filter, estimates drawn from the diagram.
  Likewise the filter's behaviour under level: the curve of the RES slider
  and where the oscillation sets in (just below 8), the level the pass band
  keeps with the resonance up, the ceiling at the filter's output that
  holds the oscillation and that the mixer overdrives, and the output level.
  The model follows these measurements in what it does, not in how the
  Model 82 does it, which is not known.
- **Measured on the TAL BassLine 101** (version 4.1.2, the same way) as a
  second opinion. It agrees with the specification where the Model 82 does
  not: LFO 0.1 to 30 Hz, decay and release of some ten seconds, a longest
  portamento of four to five seconds. Two figures were set by both models
  together: the sub oscillator at 0.54 of the saw (the diagram had
  suggested 0.68) and the ENV slider of the VCF, which there shows the bend
  of a loaded slider the diagram predicts (3.2 octaves in the middle, 7.8 at
  the top; here 8 at the top). Its filter FM is two octaves each way at the
  top, by the square of the amount. Its 12 dB mode oscillates at twice
  the level, its full-range envelope is 1.6 times the plain one; the reach
  of velocity into the envelope follows it only roughly. Where the two models contradict each
  other (the key from which KYBD counts, the bender's reach into the VCF,
  the noise level, the overdriven mixer, the sizes of the LFO's waveforms),
  the plugin stays with the Model 82; without an SH-101 this cannot be
  settled.
- **Chosen:** how firmly the filter's ceiling sets in and the trace of noise
  that starts its oscillation. Where the Model 82 differs from what the
  diagram and the specification give (level of the pulse, envelope times,
  LFO range, the longest portamento), the plugin keeps the latter.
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

## License

AGPL-3.0-or-later, see [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md).
