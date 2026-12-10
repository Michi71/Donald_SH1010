// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PatchImport.h"

#include <map>

#include "Parameters.h"

namespace sh1010plug {

namespace {

// The whole number at the head of the text. No more than nine characters are read: a file may hold a row of
// digits as long as it likes, and a number that long would run over.
int number(const juce::String& text) { return text.substring(0, 9).getIntValue(); }

// "Name<tab>= value" per line.
std::map<juce::String, int> readLines(const juce::String& text) {
    std::map<juce::String, int> values;
    for (const auto& line : juce::StringArray::fromLines(text)) {
        const int equals = line.indexOfChar('=');
        if (equals <= 0) continue;
        const auto value = line.substring(equals + 1).trim();
        if (value.isEmpty() || !value.containsOnly("0123456789")) continue; // e.g. "AsgnChord 2 = SW=0,SHIFT=0"
        values[line.substring(0, equals).trim()] = number(value);
    }
    return values;
}

struct SliderMap {
    const char* key;
    const char* paramId;
};

// The sliders and knobs: 0..255 for the travel.
constexpr SliderMap kSliders[] = {
    {"LfoRate", id::lfoRate},         {"VcoModDepth", id::vcoMod},     {"VcoPulseWidth", id::pulseWidth}, {"MixPwmLevel", id::mixPulse},
    {"MixSawLevel", id::mixSaw},      {"MixSubLevel", id::mixSub},     {"MixNoiseLevel", id::mixNoise},   {"VcfCutoff", id::vcfFreq},
    {"VcfResonance", id::vcfRes},     {"VcfEnvDepth", id::vcfEnv},     {"VcfModDepth", id::vcfMod},       {"VcfKeyFollow", id::vcfKybd},
    {"EnvAttack", id::envA},          {"EnvDecay", id::envD},          {"EnvSustain", id::envS},          {"EnvRelease", id::envR},
    {"BendDepthVco", id::bendVco},    {"BendDepthVcf", id::bendVcf},   {"ModDepth", id::lfoMod},          {"PortamentoTime", id::portaTime},
};

} // namespace

ImportedPatch parseSh01aPatch(const juce::String& text) {
    ImportedPatch patch;
    const auto in = readLines(text);
    // "AsgnChord 2 = SW=0,SHIFT=0"
    std::map<juce::String, std::pair<int, int>> chords;
    for (const auto& line : juce::StringArray::fromLines(text)) {
        if (!line.startsWith("AsgnChord")) continue;
        const auto key = line.upToFirstOccurrenceOf("=", false, false).trim();
        const auto rest = line.fromFirstOccurrenceOf("=", false, false);
        chords[key] = {number(rest.fromFirstOccurrenceOf("SW=", false, false)),
                       number(rest.fromFirstOccurrenceOf("SHIFT=", false, false))};
    }
    // Every patch file carries these; without them it is something else.
    if (in.count("VcfCutoff") == 0 || in.count("EnvDecay") == 0 || in.count("VcoRange") == 0) return patch;

    for (const auto& slider : kSliders)
        if (const auto it = in.find(slider.key); it != in.end())
            patch.values.push_back({slider.paramId, static_cast<float>(juce::jlimit(0, 255, it->second)) / 255.0f});

    const auto get = [&in](const char* key, int fallback) {
        const auto it = in.find(key);
        return it != in.end() ? it->second : fallback;
    };
    const auto choice = [&patch](const char* paramId, int index) { patch.values.push_back({paramId, static_cast<float>(index)}); };

    // Roland does not document how the switches are stored. The numbers
    // below were checked with test files against the panel that the
    // Synthesizer Patch Visualizer (spv.repulsor.net) draws for them: the
    // slide switches count from their bottom position, the rotary ones from
    // the left, and portamento is stored as off, on, auto.

    // LFO WAVE FORM: sawtooth, reverse sawtooth, triangle, square, random,
    // noise as 0..5.
    static constexpr int lfoWave[] = {4, 5, 0, 1, 2, 3};
    choice(id::lfoWave, lfoWave[juce::jlimit(0, 5, get("LfoWaveform", 2))]);

    // RANGE: 64', 32', 16', 8', 4', 2' as 0..5.
    choice(id::vcoRange, juce::jlimit(0, 5, get("VcoRange", 3)));
    choice(id::transpose, 1);

    static constexpr int pwmSource[] = {1, 0, 2};                       // stored: MAN, ENV, LFO
    choice(id::pwmMode, pwmSource[juce::jlimit(0, 2, get("VcoPwmSource", 0))]);
    choice(id::subMode, 2 - juce::jlimit(0, 2, get("MixSubType", 2)));  // 2 is "1 OCT DOWN"
    choice(id::vcaMode, 1 - juce::jlimit(0, 1, get("VcaEnvMode", 1)));  // 1 is ENV
    choice(id::gateTrig, 2 - juce::jlimit(0, 2, get("EnvTrgMode", 2))); // 2 is GATE+TRIG

    // PORTAMENTO, stored: off, on, auto.
    static constexpr int portamento[] = {1, 0, 2};
    choice(id::portaMode, portamento[juce::jlimit(0, 2, get("PortamentoMode", 0))]);

    // ASSIGN: mono, unison, poly, chord; the chord's voices 2 to 4 with
    // their switch and shift.
    choice(id::assignMode, juce::jlimit(0, 3, get("AsgnMode", 0)));
    choice(id::lfoAdvanced, get("LfoMode", 0) != 0 ? 1 : 0);
    choice(id::noiseVariation, get("NoiseMode", 0) != 0 ? 1 : 0);
    static constexpr const char* chordOn[] = {id::chord2, id::chord3, id::chord4};
    static constexpr const char* chordShift[] = {id::chordShift2, id::chordShift3, id::chordShift4};
    for (int voice = 0; voice < 3; ++voice) {
        const auto it = chords.find("AsgnChord " + juce::String(voice + 2));
        if (it == chords.end()) continue;
        choice(chordOn[voice], it->second.first != 0 ? 1 : 0);
        choice(chordShift[voice], juce::jlimit(-12, 12, it->second.second));
    }
    return patch;
}

ImportedPattern parseSh01aPattern(const juce::String& text) {
    ImportedPattern pattern;
    int last = -1; // END_STEP counts from 0
    std::map<int, sh1010::Cpu::Step> steps;
    for (const auto& line : juce::StringArray::fromLines(text)) {
        const auto key = line.upToFirstOccurrenceOf("=", false, false).trim();
        const auto value = line.fromFirstOccurrenceOf("=", false, false).trim();
        if (key == "END_STEP") {
            last = number(value);
        } else if (key.startsWith("STEP ")) {
            sh1010::Cpu::Step step;
            step.rest = number(value.fromFirstOccurrenceOf("REST=", false, false)) != 0;
            step.tie = number(value.fromFirstOccurrenceOf("TIE=", false, false)) != 0;
            // The first note is the step's, up to three more are its chord (poly mode plays them).
            int notes = 0;
            for (auto rest = value; rest.contains("NOTE=") && notes < sh1010::Cpu::kStepNotes;) {
                rest = rest.fromFirstOccurrenceOf("NOTE=", false, false);
                const auto note = static_cast<uint8_t>(juce::jlimit(0, 127, number(rest)));
                if (notes == 0)
                    step.note = note;
                else if (note != 0 && note != step.note)
                    step.chord[static_cast<size_t>(notes - 1)] = note;
                ++notes;
            }
            steps[number(key.substring(5))] = step;
        }
    }
    if (last < 0 || steps.empty()) return pattern;
    const int count = juce::jmin(last + 1, sh1010::Cpu::kMaxSteps);
    for (int i = 1; i <= count; ++i) {
        const auto it = steps.find(i);
        pattern.steps.push_back(it != steps.end() ? it->second : sh1010::Cpu::Step{60, true, false});
    }
    return pattern;
}

void applyPatch(const ImportedPatch& patch, juce::AudioProcessorValueTreeState& state) {
    for (const auto& value : patch.values) {
        auto* parameter = state.getParameter(value.paramId);
        if (parameter == nullptr) continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value.value));
        parameter->endChangeGesture();
    }
}

} // namespace sh1010plug
