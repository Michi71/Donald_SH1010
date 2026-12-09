// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

#include "PanelComponents.h"
#include "PluginProcessor.h"
#include "StepEditor.h"

// The front panel: the sections of the instrument from left to right, the
// controllers and function buttons underneath, and the 32 keys.
class DonaldSH1010Editor final : public juce::AudioProcessorEditor, private juce::Timer {
  public:
    explicit DonaldSH1010Editor(DonaldSH1010Processor&);
    ~DonaldSH1010Editor() override;

    void paint(juce::Graphics&) override;
    void resized() override {}

  private:
    struct Section {
        juce::String title;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    // Asks for a patch file of the SH-01A and sets the panel from it.
    void loadPatch();

    // Lays the controls out in a row: a section, then its controls by width.
    void beginRow(int y, int bodyHeight);
    void beginSection(const juce::String& title);
    void endSection(int extraWidth = 0);
    template <typename Control>
    Control* place(std::unique_ptr<Control> control, int width);
    void gap(int width) { cursorX_ += width; }

    DonaldSH1010Processor& processor_;
    sh1010plug::PanelLook look_;
    std::vector<std::unique_ptr<juce::Component>> controls_;
    std::vector<Section> sections_;
    juce::MidiKeyboardComponent keyboard_;
    sh1010plug::StepEditor stepEditor_;
    juce::ComboBox clockSource_, clockDivision_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> clockSourceAttachment_, clockDivisionAttachment_;
    sh1010plug::LampButton* keyTransposeButton_ = nullptr;
    juce::TextButton loadPatch_{"LOAD FILE"};
    std::unique_ptr<juce::FileChooser> patchChooser_;

    // The strip under the name plate: the memory and what the SH-01A adds,
    // below it what the Model 82 adds, and in a third row the TAL BassLine 101.
    void buildStrip();
    juce::ComboBox patchSlot_, patternSlot_, assignMode_, velocityCurve_;
    juce::TextButton writePatch_{"WRITE"}, writePattern_{"WRITE"};
    juce::ToggleButton lfoAdvanced_{"LFO ADV"}, noiseVariation_{"NOISE VAR"};
    std::array<juce::ToggleButton, 3> chordOn_;
    std::array<juce::Slider, 3> chordShift_;
    juce::Slider masterTune_;
    juce::ComboBox lfoSync_, triggerMode_;
    std::array<juce::Slider, 6> amounts_; // velocity and aftertouch to VCF and VCA, drive, doubling
    std::array<juce::ToggleButton, 4> fmSource_;
    juce::Slider fmAmount_;
    juce::ToggleButton filter12_{"12 dB"}, lfoInvert_{"LFO INV"}, lfoKeyTrigger_{"LFO KEY TRIG"}, vcoModSnap_{"MOD SNAP"}, envFull_{"ENV FULL"};
    juce::Slider velToEnv_;
    juce::ComboBox polyVoices_, unisonVoices_, arpMode_, arpOctaves_;
    juce::Slider unisonDetune_, shuffle_, gateLength_, tempo_;
    juce::ToggleButton filterEnv_{"FILTER ENV"}, mpe_{"MPE"};
    std::array<juce::Slider, 13> more_; // filter ADSR, high pass, width; LFO 2 rate and depths; delay time, feedback, mix
    juce::ComboBox chorus_, lfo2Wave_, delaySync_;
    juce::TextButton loadTuning_{"TUNING"};
    juce::String tuningShown_;
    void chooseTuning();
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments_;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> stripLabels_;

    int rowY_ = 0, rowBody_ = 0, cursorX_ = 0, sectionX_ = 0;
    juce::String sectionTitle_;

    juce::Rectangle<int> clockLampArea_, gateLampArea_, stepsArea_, keyShiftArea_;
    bool clockLamp_ = false, gateLamp_ = false;
    int steps_ = 0, keyShift_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Editor)
};
