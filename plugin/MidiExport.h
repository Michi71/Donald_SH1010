// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "PluginProcessor.h"

namespace sh1010plug {

// The sequencer's steps as a MIDI file, for the host's tracks: one pass of
// the sequence as it sounds, with the key transposition, the gate lengths,
// the shuffle, the repeats and, in poly mode, the chords. A step that is tied
// to the one before on the same key is one long note; on another key, or
// slid, the two notes overlap a little, as legato is written in MIDI. A step
// with a chance sounds: the file has one pass, not the draw of each.
struct MidiExportSettings {
    double stepsPerBeat = 4.0; // the clock's STEP
    double gateLength = 0.5;   // the panel's GATE, as a part of the step
    double shuffle = 0.0;      // every second step late, by up to half a step
    bool chords = false;       // poly mode
    double tempo = 0.0;        // written when the sequencer runs at a tempo of its own; 0: none
    juce::String name;         // of the track
};

inline constexpr int kMidiExportTicksPerBeat = 480;

// The settings as the panel stands.
MidiExportSettings midiExportSettings(DonaldSH1010Processor& processor);

// The notes alone, in ticks of kMidiExportTicksPerBeat, on channel 1.
juce::MidiMessageSequence sequenceToMidi(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings);
juce::MidiFile sequenceToMidiFile(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings);
// Writes the file; false when it could not be written or the sequence is empty.
bool writeSequenceMidiFile(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings, const juce::File& file);

} // namespace sh1010plug
