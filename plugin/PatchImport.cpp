// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PatchImport.h"

#include <map>

#include "Parameters.h"

namespace sh1010plug {

namespace {

// "Name<tab>= value" per line.
std::map<juce::String, int> readLines(const juce::String& text) {
    std::map<juce::String, int> values;
    for (const auto& line : juce::StringArray::fromLines(text)) {
        const int equals = line.indexOfChar('=');
        if (equals <= 0) continue;
        const auto value = line.substring(equals + 1).trim();
        if (value.isEmpty() || !value.containsOnly("0123456789")) continue; // e.g. "AsgnChord 2 = SW=0,SHIFT=0"
        values[line.substring(0, equals).trim()] = value.getIntValue();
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

    // Roland does not document how the switches are stored. The orders
    // below are those of the manual's lists; that the three-way switches
    // count from their bottom position, and which waveform is which number,
    // is concluded from a set of patches and may need correcting.

    // LFO WAVE FORM: sawtooth, reverse sawtooth, triangle, square, random,
    // noise as 0..5. The SH-101 has no sawtooth.
    switch (get("LfoWaveform", 2)) {
    case 0:
    case 1:
        choice(id::lfoWave, 0);
        patch.notes.add("LFO waveform sawtooth: set to triangle.");
        break;
    case 3: choice(id::lfoWave, 1); break;
    case 4: choice(id::lfoWave, 2); break;
    case 5: choice(id::lfoWave, 3); break;
    default: choice(id::lfoWave, 0); break;
    }

    // RANGE: 64', 32', 16', 8', 4', 2' as 0..5. The two lowest are reached
    // with the transpose switch as far as it goes.
    const int range = juce::jlimit(0, 5, get("VcoRange", 3));
    choice(id::vcoRange, juce::jmax(0, range - 2));
    choice(id::transpose, range < 2 ? 0 : 1);
    if (range == 0) patch.notes.add("VCO range 64': set to 16' with the transpose switch at L (32').");

    choice(id::pwmMode, juce::jlimit(0, 2, get("VcoPwmSource", 1)));    // ENV, MAN, LFO
    choice(id::subMode, 2 - juce::jlimit(0, 2, get("MixSubType", 2)));  // 2 is "1 OCT DOWN"
    choice(id::vcaMode, 1 - juce::jlimit(0, 1, get("VcaEnvMode", 1)));  // 1 is ENV
    choice(id::gateTrig, 2 - juce::jlimit(0, 2, get("EnvTrgMode", 2))); // 2 is GATE+TRIG

    // PORTAMENTO: off, auto, on.
    static constexpr int portamento[] = {1, 2, 0};
    choice(id::portaMode, portamento[juce::jlimit(0, 2, get("PortamentoMode", 0))]);

    if (get("AsgnMode", 0) != 0) patch.notes.add("The patch uses unison, polyphony or a chord on the SH-01A: it plays monophonic here.");
    if (get("NoiseMode", 0) != 0) patch.notes.add("The patch uses the SH-01A's noise variation: the SH-101 has one noise.");
    if (get("LfoMode", 0) != 0) patch.notes.add("The patch uses the SH-01A's advanced (faster) LFO: the rate here ends at 30 Hz.");
    return patch;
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
