// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <optional>

#include "PluginProcessor.h"

namespace sh1010plug {

// A MIDI file laid on the sequencer's steps: the first track of it that has
// notes, on the grid of the clock's STEP, up to the sequencer's 100 steps.
//
// - A note belongs to the step it begins nearest to. Notes that begin in
//   one step are its chord: the lowest is the step's note, up to three more
//   sound with it in poly mode.
// - A step in which nothing begins is a rest, or, while a note still sounds
//   in it, a tie.
// - A note that begins while the one before still sounds is slid to.
// - The same key struck two to four times at even distances within a step
//   is a step that repeats.
// - The length of a note sets the gate of the step it ends in, unless it is
//   the panel's GATE anyway.
// - The sequence is as long as the track, with the rests at its end.
//
// What MidiExport writes is read back as it was, but for a tie to another
// key, which comes back as a slide (both are written as legato).
struct MidiImportSettings {
    double stepsPerBeat = 4.0; // the clock's STEP
    double gateLength = 0.5;   // the panel's GATE: a step of this length keeps it
    double shuffle = 0.0;      // the panel's SHUFFLE: every second step is expected late, and its gate counted from there
};

// The settings as the panel stands.
MidiImportSettings midiImportSettings(DonaldSH1010Processor& processor);

// Nothing when the file has no notes or counts its time in frames rather than beats.
std::optional<DonaldSH1010Processor::Sequence> midiToSequence(const juce::MidiFile& file, const MidiImportSettings& settings);
// Nothing as well when the file is no MIDI file, or larger than a megabyte.
std::optional<DonaldSH1010Processor::Sequence> readSequenceMidiFile(const juce::File& file, const MidiImportSettings& settings);

inline bool isMidiFileName(const juce::File& file) { return file.hasFileExtension("mid;midi"); }

} // namespace sh1010plug
