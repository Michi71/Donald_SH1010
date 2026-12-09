// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Reads a patch of the Roland SH-01A (the SH01A_PATCHx_yy.PRM files of its
// backup folder) into the panel. The SH-01A stores one value per control of
// the SH-101's panel plus its own additions, all of which the plugin has, so
// the patch maps onto the parameters directly. A pattern file of the same
// folder (SH01A_PTNx_yy.PRM) gives the sequencer's steps.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

#include <sh1010/cpu.h>

namespace sh1010plug {

struct ImportedPatch {
    struct Value {
        const char* paramId;
        float value; // sliders: 0..1; switches: the index of the choice
    };
    std::vector<Value> values;
    juce::StringArray notes; // what could not be carried over as it is

    bool valid() const noexcept { return !values.empty(); }
};

// Parses the text of a .PRM file. A text that is no SH-01A patch gives a
// result without values.
ImportedPatch parseSh01aPatch(const juce::String& text);

struct ImportedPattern {
    std::vector<sh1010::Cpu::Step> steps;
    bool valid() const noexcept { return !steps.empty(); }
};

// Parses the text of a pattern file: one note, rest or tie a step. Of a step
// with several notes (the SH-01A can hold chords) the first is taken.
ImportedPattern parseSh01aPattern(const juce::String& text);

// Sets the parameters as a turn of the controls would, so the host records it.
void applyPatch(const ImportedPatch& patch, juce::AudioProcessorValueTreeState& state);

} // namespace sh1010plug
