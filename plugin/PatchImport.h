// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Reads a patch of the Roland SH-01A (the SH01A_PATCHx_yy.PRM files of its
// backup folder) into the panel. The SH-01A stores one value per control of
// the SH-101's panel, so the patch maps onto the parameters directly; what it
// has beyond the SH-101 (polyphony, extra LFO waveforms, two lower octaves)
// is brought to the nearest setting and named in the notes.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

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

// Sets the parameters as a turn of the controls would, so the host records it.
void applyPatch(const ImportedPatch& patch, juce::AudioProcessorValueTreeState& state);

} // namespace sh1010plug
