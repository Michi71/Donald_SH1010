// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

#include "PanelComponents.h"
#include "PluginProcessor.h"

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
    juce::ComboBox clockSource_, clockDivision_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> clockSourceAttachment_, clockDivisionAttachment_;
    sh1010plug::LampButton* keyTransposeButton_ = nullptr;
    juce::TextButton loadPatch_{"LOAD PATCH"};
    std::unique_ptr<juce::FileChooser> patchChooser_;

    int rowY_ = 0, rowBody_ = 0, cursorX_ = 0, sectionX_ = 0;
    juce::String sectionTitle_;

    juce::Rectangle<int> clockLampArea_, gateLampArea_, stepsArea_, keyShiftArea_;
    bool clockLamp_ = false, gateLamp_ = false;
    int steps_ = 0, keyShift_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Editor)
};
