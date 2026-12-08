// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The host parameters: one per control of the front panel, plus the clock
// source that stands in for the EXT CLK IN jack.
//
// The IDs are part of saved projects: never rename one, and add new
// parameters at the end of the layout.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <sh1010/synth.h>

namespace sh1010plug {

namespace id {
// MODULATOR
inline constexpr const char* lfoRate = "lfoRate";
inline constexpr const char* lfoWave = "lfoWave";
// VCO
inline constexpr const char* vcoMod = "vcoMod";
inline constexpr const char* vcoRange = "vcoRange";
inline constexpr const char* pulseWidth = "pulseWidth";
inline constexpr const char* pwmMode = "pwmMode";
// SOURCE MIXER
inline constexpr const char* mixPulse = "mixPulse";
inline constexpr const char* mixSaw = "mixSaw";
inline constexpr const char* mixSub = "mixSub";
inline constexpr const char* subMode = "subMode";
inline constexpr const char* mixNoise = "mixNoise";
// VCF
inline constexpr const char* vcfFreq = "vcfFreq";
inline constexpr const char* vcfRes = "vcfRes";
inline constexpr const char* vcfEnv = "vcfEnv";
inline constexpr const char* vcfMod = "vcfMod";
inline constexpr const char* vcfKybd = "vcfKybd";
// VCA
inline constexpr const char* vcaMode = "vcaMode";
// ENV
inline constexpr const char* gateTrig = "gateTrig";
inline constexpr const char* envA = "envA";
inline constexpr const char* envD = "envD";
inline constexpr const char* envS = "envS";
inline constexpr const char* envR = "envR";
// Controllers
inline constexpr const char* volume = "volume";
inline constexpr const char* portaTime = "portaTime";
inline constexpr const char* portaMode = "portaMode";
inline constexpr const char* transpose = "transpose";
inline constexpr const char* bendVco = "bendVco";
inline constexpr const char* bendVcf = "bendVcf";
inline constexpr const char* lfoMod = "lfoMod";
inline constexpr const char* tune = "tune";
// Function buttons
inline constexpr const char* hold = "hold";
inline constexpr const char* keyTranspose = "keyTranspose";
inline constexpr const char* arpMode = "arpMode";
inline constexpr const char* seqMode = "seqMode";
// EXT CLK IN
inline constexpr const char* clockSource = "clockSource";
inline constexpr const char* clockDivision = "clockDivision";
} // namespace id

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Steps per quarter note for an index of the clock division parameter.
double stepsPerBeat(int divisionIndex) noexcept;

// Raw-value pointers resolved once; read() fills the panel on the audio
// thread without allocating.
class PanelReader {
  public:
    explicit PanelReader(juce::AudioProcessorValueTreeState& state);
    void read(sh1010::Panel& panel) const noexcept;
    bool hostClock() const noexcept { return clockSource_->load() > 0.5f; }
    int clockDivision() const noexcept { return static_cast<int>(clockDivision_->load() + 0.5f); }

  private:
    std::atomic<float>* lfoRate_;
    std::atomic<float>* lfoWave_;
    std::atomic<float>* vcoMod_;
    std::atomic<float>* vcoRange_;
    std::atomic<float>* pulseWidth_;
    std::atomic<float>* pwmMode_;
    std::atomic<float>* mixPulse_;
    std::atomic<float>* mixSaw_;
    std::atomic<float>* mixSub_;
    std::atomic<float>* subMode_;
    std::atomic<float>* mixNoise_;
    std::atomic<float>* vcfFreq_;
    std::atomic<float>* vcfRes_;
    std::atomic<float>* vcfEnv_;
    std::atomic<float>* vcfMod_;
    std::atomic<float>* vcfKybd_;
    std::atomic<float>* vcaMode_;
    std::atomic<float>* gateTrig_;
    std::atomic<float>* envA_;
    std::atomic<float>* envD_;
    std::atomic<float>* envS_;
    std::atomic<float>* envR_;
    std::atomic<float>* volume_;
    std::atomic<float>* portaTime_;
    std::atomic<float>* portaMode_;
    std::atomic<float>* transpose_;
    std::atomic<float>* bendVco_;
    std::atomic<float>* bendVcf_;
    std::atomic<float>* lfoMod_;
    std::atomic<float>* tune_;
    std::atomic<float>* hold_;
    std::atomic<float>* keyTranspose_;
    std::atomic<float>* arpMode_;
    std::atomic<float>* seqMode_;
    std::atomic<float>* clockSource_;
    std::atomic<float>* clockDivision_;
};

} // namespace sh1010plug
