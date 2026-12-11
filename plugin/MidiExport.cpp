// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "MidiExport.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Parameters.h"

namespace sh1010plug {

namespace {

constexpr int kChannel = 1;

// The keys of a step, lowest first, each once.
std::vector<int> keysOf(const sh1010::Cpu::Step& step, int keyShift, bool chords) {
    std::vector<int> keys{juce::jlimit(0, 127, static_cast<int>(step.note) + keyShift)};
    if (chords)
        for (const auto note : step.chord)
            if (note != 0) keys.push_back(juce::jlimit(0, 127, static_cast<int>(note) + keyShift));
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    return keys;
}

bool holds(const std::vector<int>& keys, int key) { return std::find(keys.begin(), keys.end(), key) != keys.end(); }

} // namespace

MidiExportSettings midiExportSettings(DonaldSH1010Processor& processor) {
    const auto value = [&processor](const char* paramId) { return static_cast<double>(processor.apvts.getRawParameterValue(paramId)->load()); };
    MidiExportSettings settings;
    const int source = juce::roundToInt(value(id::clockSource)); // 0 LFO, 1 host, 2 own tempo
    // By the LFO the steps have no note value: they are written as sixteenths.
    settings.stepsPerBeat = source == 0 ? 4.0 : stepsPerBeat(juce::roundToInt(value(id::clockDivision)));
    settings.gateLength = std::max(0.05, value(id::gateLength));
    settings.shuffle = value(id::shuffle);
    settings.chords = juce::roundToInt(value(id::assignMode)) == 2;
    settings.tempo = source == 2 ? value(id::tempo) : 0.0;
    settings.name = "SH1010 " + processor.slotLabel(processor.currentPattern());
    return settings;
}

juce::MidiMessageSequence sequenceToMidi(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings) {
    juce::MidiMessageSequence midi;
    const int length = juce::jlimit(0, sh1010::Cpu::kMaxSteps, sequence.length);
    if (length == 0) return midi;

    const double stepTicks = kMidiExportTicksPerBeat / std::max(0.25, settings.stepsPerBeat);
    const double total = stepTicks * length;
    const double overlap = std::min(stepTicks / 8.0, 15.0); // of two notes played legato
    const double shuffle = juce::jlimit(0.0, 1.0, settings.shuffle);
    const auto stepAt = [&sequence](int index) -> const sh1010::Cpu::Step& { return sequence.steps[static_cast<size_t>(index)]; };
    const auto tick = [](double time) { return std::round(time); };
    const auto noteOn = [&midi, &tick](int key, int velocity, double time) {
        midi.addEvent(juce::MidiMessage::noteOn(kChannel, key, static_cast<juce::uint8>(juce::jlimit(1, 127, velocity))), tick(time));
    };
    const auto noteOff = [&midi, &tick](int key, double time) { midi.addEvent(juce::MidiMessage::noteOff(kChannel, key), tick(time)); };

    std::vector<int> held; // the keys whose gate stays up into the step to come
    for (int i = 0; i < length; ++i) {
        const auto& step = stepAt(i);
        if (step.rest) continue; // nothing is held into a rest
        const double late = (i % 2 == 1) ? 0.5 * shuffle : 0.0;
        const double start = (i + late) * stepTicks;
        const double span = (1.0 - late) * stepTicks;
        const int repeats = juce::jlimit(1, 4, static_cast<int>(step.ratchet));
        const double part = span / repeats;
        const double gate = std::min(1.0, step.gate > 0 ? step.gate * 0.01 : settings.gateLength);
        const auto keys = keysOf(step, sequence.keyShift, settings.chords);

        // What sounds on from the step before: the same key goes on as one note, another ends just after the new one began.
        for (const int key : held)
            if (!holds(keys, key)) noteOff(key, start + overlap);
        for (const int key : keys)
            if (!holds(held, key)) noteOn(key, step.velocity, start);
        held.clear();

        // The gate stays up at the end of the step when the next is tied or slid to it; the last step's to the end of the pass.
        const auto& next = stepAt((i + 1) % length);
        const bool joined = !next.rest && (next.tie || next.slide);
        for (int repeat = 0; repeat < repeats; ++repeat) {
            const double from = start + repeat * part;
            if (repeat > 0)
                for (const int key : keys) noteOn(key, step.velocity, from);
            const bool last = repeat == repeats - 1;
            if (last && joined && i + 1 < length) {
                held = keys;
                break;
            }
            const double until = last && joined ? total : std::max(from + 1.0, from + gate * part);
            for (const int key : keys) noteOff(key, std::min(until, total));
        }
    }
    midi.updateMatchedPairs();
    return midi;
}

juce::MidiFile sequenceToMidiFile(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings) {
    juce::MidiMessageSequence track;
    if (settings.name.isNotEmpty()) track.addEvent(juce::MidiMessage::textMetaEvent(3, settings.name), 0.0);
    if (settings.tempo > 0.0) track.addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60'000'000.0 / settings.tempo)), 0.0);
    track.addSequence(sequenceToMidi(sequence, settings), 0.0);
    // The pass ends with its last step, not with its last note: the clip is as long as the sequence.
    const double total = kMidiExportTicksPerBeat / std::max(0.25, settings.stepsPerBeat) * juce::jlimit(0, sh1010::Cpu::kMaxSteps, sequence.length);
    track.addEvent(juce::MidiMessage::endOfTrack(), std::round(total));
    track.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote(kMidiExportTicksPerBeat);
    file.addTrack(track);
    return file;
}

bool writeSequenceMidiFile(const DonaldSH1010Processor::Sequence& sequence, const MidiExportSettings& settings, const juce::File& file) {
    if (sequence.length <= 0) return false;
    juce::TemporaryFile temporary(file);
    {
        juce::FileOutputStream stream(temporary.getFile());
        if (!stream.openedOk()) return false;
        if (!sequenceToMidiFile(sequence, settings).writeTo(stream, 0)) return false;
        stream.flush();
        if (stream.getStatus().failed()) return false;
    }
    return temporary.overwriteTargetFileWithTemporary();
}

} // namespace sh1010plug
