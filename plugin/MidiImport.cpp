// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "MidiImport.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Parameters.h"

namespace sh1010plug {

namespace {

constexpr int kMaxSteps = sh1010::Cpu::kMaxSteps;
constexpr double kHeldAlone = 0.1;    // of a step: a note that sounds this far into a step without a new one is tied
constexpr double kHeldBeside = 0.25;  // beside a new note it has to sound on for longer, or it was only played legato
constexpr double kRepeatSlack = 0.1;  // of a step: how far the repeats of a step may be off their places

struct Note {
    int key = 60, velocity = 127;
    double on = 0.0, off = 0.0; // in steps
    int step = 0;               // where it begins
    int repeats = 1;            // 2..4: the first of the notes of a step that repeats
    double repeatGate = 0.0;    // of those: the length of each as a part of its share of the step
    bool used = true;           // false: one of the later of those
};

// The first track that has notes, its times in steps.
std::vector<Note> notesOf(const juce::MidiFile& file, double ticksPerStep, double& end) {
    for (int t = 0; t < file.getNumTracks(); ++t) {
        juce::MidiMessageSequence track(*file.getTrack(t));
        track.updateMatchedPairs();
        std::vector<Note> notes;
        for (const auto* event : track) {
            if (!event->message.isNoteOn()) continue;
            Note note;
            note.key = event->message.getNoteNumber();
            note.velocity = juce::jlimit(1, 127, static_cast<int>(event->message.getVelocity()));
            note.on = event->message.getTimeStamp() / ticksPerStep;
            // A note that is never released sounds for its step.
            note.off = event->noteOffObject != nullptr ? event->noteOffObject->message.getTimeStamp() / ticksPerStep : note.on + 0.5;
            // The nearest step; halfway between two (a full shuffle) the earlier.
            note.step = std::max(0, static_cast<int>(std::ceil(note.on - 0.5 - 1.0e-6)));
            notes.push_back(note);
        }
        if (notes.empty()) continue;
        end = track.getEndTime() / ticksPerStep;
        std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.on < b.on; });
        return notes;
    }
    return {};
}

// The same key struck again within the time of a step, at even distances from its beginning: the step repeats.
void findRepeats(std::vector<Note>& notes) {
    for (size_t first = 0; first < notes.size(); ++first) {
        auto& head = notes[first];
        if (!head.used || std::abs(head.on - head.step) > kRepeatSlack) continue;
        std::vector<size_t> same{first};
        for (size_t other = first + 1; other < notes.size() && notes[other].on < head.step + 1.0 - kRepeatSlack; ++other)
            if (notes[other].used && notes[other].key == head.key) same.push_back(other);
        const int count = static_cast<int>(same.size());
        if (count < 2 || count > 4) continue;
        bool even = true;
        for (int i = 1; i < count && even; ++i)
            even = std::abs(notes[same[static_cast<size_t>(i)]].on - (head.step + static_cast<double>(i) / count)) <= kRepeatSlack;
        if (!even) continue;
        const double share = 1.0 / count;
        head.repeats = count;
        head.repeatGate = juce::jlimit(0.05, 1.0, (std::min(head.off, head.on + share) - head.on) / share);
        head.off = notes[same.back()].off; // where the last of them ends: it may be tied on
        for (int i = 1; i < count; ++i) notes[same[static_cast<size_t>(i)]].used = false;
    }
}

} // namespace

MidiImportSettings midiImportSettings(DonaldSH1010Processor& processor) {
    const auto value = [&processor](const char* paramId) { return static_cast<double>(processor.apvts.getRawParameterValue(paramId)->load()); };
    MidiImportSettings settings;
    // By the LFO the steps have no note value: they are read as sixteenths, as they are written.
    settings.stepsPerBeat = juce::roundToInt(value(id::clockSource)) == 0 ? 4.0 : stepsPerBeat(juce::roundToInt(value(id::clockDivision)));
    settings.gateLength = std::max(0.05, value(id::gateLength));
    settings.shuffle = value(id::shuffle);
    return settings;
}

std::optional<DonaldSH1010Processor::Sequence> midiToSequence(const juce::MidiFile& file, const MidiImportSettings& settings) {
    const int ticksPerBeat = file.getTimeFormat();
    if (ticksPerBeat <= 0) return std::nullopt; // frames and not beats
    const double ticksPerStep = ticksPerBeat / std::max(0.25, settings.stepsPerBeat);
    double end = 0.0;
    auto notes = notesOf(file, ticksPerStep, end);
    if (notes.empty()) return std::nullopt;

    findRepeats(notes);

    DonaldSH1010Processor::Sequence sequence;
    int last = 0;
    for (const auto& note : notes) last = std::max(last, note.step);
    sequence.length = juce::jlimit(1, kMaxSteps, std::max(last + 1, static_cast<int>(std::ceil(end - 0.05))));
    const double panelGate = juce::jlimit(0.05, 1.0, settings.gateLength);

    for (int index = 0; index < sequence.length; ++index) {
        auto& step = sequence.steps[static_cast<size_t>(index)];
        step = {};
        std::vector<size_t> begun, held;
        bool legato = false;
        for (size_t i = 0; i < notes.size(); ++i)
            if (notes[i].used && notes[i].step == index) begun.push_back(i);
        for (size_t i = 0; i < notes.size(); ++i) {
            const auto& note = notes[i];
            if (!note.used || note.step >= index) continue;
            if (note.off > index + (begun.empty() ? kHeldAlone : kHeldBeside))
                held.push_back(i);
            else if (!begun.empty() && note.off > notes[begun.front()].on)
                legato = true; // it gave way to the new note only after that had begun
        }
        if (begun.empty() && held.empty()) {
            step.rest = true;
            continue;
        }

        // The keys of the step, lowest first: the note and its chord.
        std::vector<size_t> sounding = held;
        sounding.insert(sounding.end(), begun.begin(), begun.end());
        std::sort(sounding.begin(), sounding.end(), [&notes](size_t a, size_t b) { return notes[a].key < notes[b].key; });
        sounding.erase(std::unique(sounding.begin(), sounding.end(), [&notes](size_t a, size_t b) { return notes[a].key == notes[b].key; }), sounding.end());
        if (sounding.size() > static_cast<size_t>(sh1010::Cpu::kStepNotes)) sounding.resize(static_cast<size_t>(sh1010::Cpu::kStepNotes));
        const auto& lowest = notes[sounding.front()];
        step.note = static_cast<uint8_t>(lowest.key);
        step.velocity = static_cast<uint8_t>(lowest.velocity);
        for (size_t i = 1; i < sounding.size(); ++i) step.chord[i - 1] = static_cast<uint8_t>(notes[sounding[i]].key);
        step.tie = !held.empty();
        step.slide = held.empty() && legato;

        // Its gate: how far into the step its notes sound, when they end in it.
        double until = 0.0;
        for (const size_t i : sounding) until = std::max(until, notes[i].off);
        if (lowest.repeats > 1 && lowest.step == index) {
            step.ratchet = static_cast<uint8_t>(lowest.repeats);
            const double gate = lowest.repeatGate;
            if (std::abs(gate - panelGate) > 0.02) step.gate = static_cast<uint8_t>(juce::jlimit(5, 100, juce::roundToInt(gate * 100.0)));
        } else if (until <= index + 1.0 + kHeldAlone) { // it is not held into the next step
            const double late = (index % 2 == 1) ? 0.5 * juce::jlimit(0.0, 1.0, settings.shuffle) : 0.0;
            const double gate = juce::jlimit(0.05, 1.0, (until - index - late) / (1.0 - late));
            if (std::abs(gate - panelGate) > 0.02) step.gate = static_cast<uint8_t>(juce::jlimit(5, 100, juce::roundToInt(gate * 100.0)));
        }
    }
    return sequence;
}

std::optional<DonaldSH1010Processor::Sequence> readSequenceMidiFile(const juce::File& file, const MidiImportSettings& settings) {
    if (!file.existsAsFile() || file.getSize() > 1024 * 1024) return std::nullopt;
    juce::FileInputStream stream(file);
    juce::MidiFile midi;
    if (!stream.openedOk() || !midi.readFrom(stream)) return std::nullopt;
    return midiToSequence(midi, settings);
}

} // namespace sh1010plug
