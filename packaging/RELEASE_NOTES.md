# Donald SH1010 0.5.3

A virtual-analogue synthesizer in the spirit of an early-80s monosynth and
extended beyond it, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux).

## Changed in 0.5.3
- **macOS, signed and notarized:** the plugins and the standalone app are now
  signed with a Developer ID and notarized by Apple. macOS opens them without a
  warning, and nothing has to be allowed under System Settings > Privacy &
  Security any more.
- Nothing else changed: the sound, the patches and the sessions are those of 0.5.2.

## Fixed in 0.5.2
- **macOS, "damaged" VST3:** macOS could refuse the downloaded VST3 as a
  damaged file. Its signature was made before the last file was added to the
  bundle, and so was not valid. All macOS bundles are now signed when they are
  complete, and every build checks the signatures. They are signed ad hoc, not
  notarized by Apple: macOS may still ask you to allow them once under System
  Settings > Privacy & Security.
- Nothing else changed: the sound, the patches and the sessions are those of 0.5.1.

## Fixed in 0.5.1
- **A/B after loading a session:** a version kept in A or B before a
  session or preset was loaded could be called back over the loaded sound.
  Loading now starts A/B afresh, as choosing a patch does.
- **Silence from a host's modulation:** a CLAP modulation value that is not
  a number could stop the instrument sounding until it was loaded again.
  Such a value is now taken as no modulation, and a voice's filter that
  receives one starts afresh.
- **MTS SysEx:** after a scale file was loaded or the tuning set to equal,
  any SysEx message (an identity request, for one) could bring back an
  earlier MTS SysEx tuning. Only a tuning message does so now.
- **CLAP notes:** a note struck at the least velocity sounds; a modulation
  of a note that has ended no longer stays with the next note on its key;
  and the notes no longer make the plug-in ask for memory while it plays.
- Nothing else changed: the sound, the patches and the sessions are those
  of 0.5.0.

## New in 0.5.0

### Sound
- **DRIFT** (VOICE layer): each voice gets its own small offsets of tuning,
  cutoff, envelope times and pulse width, and its pitch wanders slowly, as
  the voices of an analogue polysynth do. At nothing they are alike, as
  before.
- **SATURATE** (FILTER layer): the four stages of the filter bend at a hot
  input, as the instrument's transconductance amplifiers do. The filter
  growls with a loud mixer and high resonance; it still oscillates, within
  ten cents of its pitch.
- **FM** and **FM ENV** (VCO 2 / WAVE layer): the second oscillator moves
  the first one's frequency (linear FM), by its knob and by the envelope,
  for bells, metal and struck sounds.
- **Delay:** TAPE wavers its time (wow and flutter) and saturates and
  narrows the repeats as an echo machine does; PING PONG sends each repeat
  to the other side.
- **Reverb:** the lengths of its lines waver a little, so that the tail no
  longer rings on fixed tones; PRE-DELAY holds it back up to 200 ms.
- **QUALITY / OVERSAMPLING:** HQ runs the voices at four times the rate at
  44.1 and 48 kHz, so that what the saturating filter, the drive, hard sync
  and filter FM make above the audible band folds back far less. HQ
  OFFLINE, the default, uses it while the host renders a mixdown only.

### Playing and the host
- **CLAP:** thirteen parameters can be modulated by the host for each note
  alone (Bitwig Studio's modulators, for one), as a whole or per note; the
  plug-in tells the host when a note has rung out.
- **MTS-ESP:** an MTS-ESP master in the host tunes the instrument, before
  the scale file; without one, MIDI Tuning Standard SysEx does.
- **UNDO** and **REDO** in the title bar (and Cmd/Ctrl+Z,
  Cmd/Ctrl+Shift+Z) go through the changes of the sound; **A** and **B**
  compare two versions of a patch.
- **Categories:** each patch may be Bass, Lead, Pad, Keys, Pluck, Brass,
  Bells, Sequence or Effect; the factory patches have theirs, and MENU lists
  the patches by category.

### Under the hood
- The voices' filters run side by side as vector code: eight voices take
  about 30 % less of the processor than in 0.4.3.
- Every factory patch is rendered in the tests and compared with a kept
  spectrum, so that no change of the sound slips through unnoticed.

### Compatibility
- Sessions and patch files of earlier versions open as they were, and the
  new controls start where they leave the sound unchanged, but for two
  things: a reverb's tail sounds a little different with its wavering
  lines, and a mixdown the host renders uses HQ (QUALITY: HQ OFFLINE).
  Patch files now keep the category, and older ones get it from a factory
  patch's name.
- Cathedral and Notch Phase Pad are mixed a little lower, so that a hard
  chord of four still needs no limiter. Patches already in a project keep
  their values until the factory patches are restored.
- The EFFECTS layer has DRIVE and DOUBLING in one section, and its knobs are
  a little narrower; the TUNING button is narrower to make room for UNDO,
  REDO, A and B.

## Fixed in 0.4.3
- **Distortion in poly mode:** the voices of poly and chord mode were simply
  added, so a chord of four to six keys struck hard went up to 10 dB over
  full scale and clipped. The sum is now taken down by the root of the
  number of voices that may sound together; one or two voices keep their
  level, mono and unison are unchanged.
- A limiter at the output, after the reverb, keeps the level below full
  scale. Below it the sound passes untouched.
- Notch Phase Pad, High Pass Strings and Phaser Clav are mixed a little
  lower, so that every factory patch plays a hard chord of four without the
  limiter. Patches already in a project keep their values until the factory
  patches are restored.
- Single notes of the poly patches are a little quieter than in 0.4.2; the
  sessions are those of 0.4.2.

## Fixed in 0.4.2
- **Choosing a patch:** a click on a patch in the PATCH list sometimes did
  not load it. The list of 64 patches was one column taller than the screen
  and scrolled; near its ends a click scrolled it instead, and a click right
  after it scrolled could choose the patch that was highlighted before. The
  list now shows two banks to a column and never scrolls, and the PATTERN
  list one bank to a column.
- Nothing else changed: the sound, the patches and the sessions are those of 0.4.1.

## Fixed in 0.4.1
- **macOS 10.15 Catalina:** the plugins are now built for macOS 10.15 and
  later. Until now they required macOS 11 Big Sur, and on Catalina they did
  not load reliably ([issue #1 of Donald SH1010](https://github.com/Michi71/Donald_SH1010/issues/1)).
- Nothing else changed: the sound, the patches and the sessions are those of 0.4.0.

## New in 0.4.0
- The window can be resized: drag its lower right corner, or right click
  the bare panel for 50 to 200 %. The panel is scaled as a whole, and the
  size is kept for every window to come.
- REC: while the sequence plays, the keys are written into its steps. A key
  takes the place of the step that plays, or of the next when it comes late
  in it; a key that is held is tied into the steps that follow, and keys
  that are down together are a chord in poly mode. An empty sequencer gets
  16 rests to record into. REC can be MIDI learned.
- The sequence as a MIDI file: drag the step editor's MIDI button into a
  track of the host, or click it to save the file. It holds one pass as it
  sounds, with gate lengths, shuffle, repeats, the key transposition and,
  in poly mode, the chords.
- A MIDI file onto the steps: drop it on the step editor or pick it with
  LOAD FILE. Its first track with notes is laid on the grid of the clock's
  STEP, up to 100 steps, with chords, rests, ties, slides, repeats and gate
  lengths.
- MIDI OUT (SEQUENCER layer): the notes the sequencer and the arpeggio play
  go to the host on channel 1. The plug-in has a MIDI output for this from
  here on; an Audio Unit host may not take MIDI from an instrument.
- Two new parameters, Sequencer Record and MIDI Out. The sound, the patches
  and the sessions are those of 0.3.1.

## New in 0.3.1
- Four factory patches for the sequencer in poly mode, each with a factory
  pattern of chords in the pattern slot of the same number: 8-1 Chord
  Stream, 8-2 Broken Glass, 8-3 Slide Brass and 8-4 Stab Machine. Select
  patch and pattern, then press PLAY.
- A project saved with an earlier version gets them in the slots it never
  wrote to; its own patches and patterns stay.

## New in 0.3.0
- The sequencer and the arpeggio play in poly mode: every step and every note
  of the arpeggio takes a voice of its own and rings out under the next.
- Over a playing sequence the keys play along on the voices that are left.
- A step may hold a chord of up to four notes. While loading in poly mode,
  keys held together are one step; in the step editor a right click on a
  step's note adds, removes or clears the notes of its chord. The other
  assign modes play a step's first note.
- A pattern file of the SH-01A with several notes to a step is read as
  chords.
- KEY TRANSPOSE works in poly mode too.
- Fixed: after unison mode the voices of poly mode could keep the unison's
  detune.
- A sequence with chords is saved in a new format that 0.2.0 does not read;
  one without them is saved as before.

## New in 0.2.0
- MIDI learn: right click a fader, knob, slide switch, lamp button or one of
  the matrix's menus, choose "MIDI learn" and move a controller. The name
  plate says which parameter waits. The same menu removes a controller or all
  of them; the assignments are kept with the session.
- An about box: a click on the name on the panel shows the version, the
  licence and the credits.
- Nothing else changed: the sound, the patches and the sessions are those of
  0.1.0.

## New in 0.1.0
The first release.

- The core: one VCO (sawtooth, pulse with width modulation, sub oscillator,
  noise), a four-pole low-pass filter that oscillates, one envelope, an LFO
  that doubles as the clock, an arpeggio and a 100-step sequencer with a step
  editor (rest, tie, slide, gate length, velocity, ratchet and chance per
  step). With the additions switched off the sound is that of the core.
- Voices: mono, unison (2 to 8 voices, detune and width), poly (up to 8) and
  chord memory; MPE.
- A second oscillator (sawtooth, square or sine, hard sync, ring modulator)
  and a wave oscillator with four sets of sixteen computed waveforms.
- Filter: 24 or 12 dB low pass, band pass, high pass and notch, filter FM, a
  high pass in front, an envelope of its own if wanted.
- Modulation: a second LFO, a third envelope and a matrix of four rows.
- Effects: drive, doubling, phaser or flanger, chorus and ensemble, delay,
  reverb.
- 64 patch and pattern slots; 56 factory patches in seven banks. Patches
  are saved and loaded as files.
- Scala tunings, master tune, host or own tempo with shuffle.

The macOS binaries are signed with a Developer ID and notarized by Apple; the
Windows binaries are not code-signed. Windows gets VST3 and CLAP only.
