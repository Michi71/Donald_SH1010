# Donald SH1010 0.3.1

A virtual-analogue synthesizer in the spirit of an early-80s monosynth and
extended beyond it, as VST3, AU (macOS), CLAP and a standalone app (macOS,
Linux).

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

The binaries are not code-signed. Windows gets VST3 and CLAP only.
