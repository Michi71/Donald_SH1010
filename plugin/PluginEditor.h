// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <memory>
#include <vector>

#include "PanelComponents.h"
#include "PluginProcessor.h"
#include "StepEditor.h"

// The front panel: the sections of the SH-101 from left to right, the
// controllers and function buttons underneath, and below them one of several
// layers: the keyboard, the step sequencer, or what goes beyond the SH-101.
// It has one size; the editor below draws it as large as the window.
class DonaldSH1010Panel final : public juce::Component, private juce::Timer {
  public:
    explicit DonaldSH1010Panel(DonaldSH1010Processor&);
    ~DonaldSH1010Panel() override;

    void paint(juce::Graphics&) override;
    void resized() override {}
    void mouseDown(const juce::MouseEvent&) override; // of every control: a right click asks for the MIDI learn menu

    // The about box (a click on the name): version, licence, credits.
    void showAbout();
    bool aboutShowing() const noexcept { return aboutBox_ != nullptr; }
    // The MIDI learn menu of a parameter, at one of its controls.
    void showMidiMenu(const juce::String& paramId, juce::Component& target);

    static constexpr int kLayers = 9;
    void showLayer(int index);

    std::function<void()> onSizeMenu; // a right click on the bare panel

  private:
    struct Section {
        juce::String title;
        juce::Rectangle<int> bounds;
    };
    // A layer of the lower zone: its sections are drawn like the panel's.
    struct Layer final : juce::Component {
        std::vector<Section> sections;
        void paint(juce::Graphics&) override;
    };

    void timerCallback() override;
    // Asks for a patch file of the SH-01A and sets the panel from it.
    void loadPatch();
    void chooseTuning();
    // Rename the selected patch, bring back the factory's, or save and load it as a file.
    void showPatchMenu();
    void buildTitle();
    void buildLayers();

    // Lays the controls out in a row: a section, then its controls by width.
    // The row lies in the editor itself or in a layer.
    void beginRow(juce::Component& parent, std::vector<Section>& sections, int y, int bodyHeight);
    void beginSection(const juce::String& title);
    void endSection(int extraWidth = 0);
    template <typename Control>
    Control* place(std::unique_ptr<Control> control, int width);
    int rest() const; // the width left in the row for the open section

    DonaldSH1010Processor& processor_;
    sh1010plug::PanelLook look_;
    std::vector<std::unique_ptr<juce::Component>> controls_;
    std::vector<Section> sections_;
    std::array<Layer, kLayers> layers_;
    std::array<juce::TextButton, kLayers> layerButtons_;
    sh1010plug::PanelKeyboard keyboard_;
    sh1010plug::Wheel bendWheel_, modWheel_;
    sh1010plug::ClickArea about_; // over the name
    juce::Component::SafePointer<juce::CallOutBox> aboutBox_;
    juce::String learning_; // the parameter that waits for a controller, as the name plate shows it
    juce::Rectangle<int> wheelArea_, cheekArea_; // beside the keyboard
    sh1010plug::StepEditor stepEditor_;
    sh1010plug::LampButton* keyTransposeButton_ = nullptr;

    // The title bar: the memory, the tuning and the file import.
    juce::ComboBox patchSlot_, patternSlot_;
    juce::TextButton writePatch_{"WRITE"}, patchMenu_{"MENU"}, writePattern_{"WRITE"}, loadPatch_{"LOAD FILE"}, loadTuning_{"TUNING"};
    juce::TextButton undo_{"UNDO"}, redo_{"REDO"}, sideA_{"A"}, sideB_{"B"};
    std::unique_ptr<juce::FileChooser> patchChooser_;
    juce::String tuningShown_;
    int memoryRevision_ = -1;
    void fillPatchList();
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> titleLabels_;

    juce::Component* rowParent_ = nullptr;
    std::vector<Section>* rowSections_ = nullptr;
    int rowY_ = 0, rowBody_ = 0, cursorX_ = 0, sectionX_ = 0;
    juce::String sectionTitle_;

    juce::Rectangle<int> clockLampArea_, gateLampArea_, stepsArea_, keyShiftArea_;
    bool clockLamp_ = false, gateLamp_ = false;
    int steps_ = 0, keyShift_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Panel)
};

// The window: the panel, scaled as a whole. The corner drags it larger or
// smaller, a right click on the bare panel offers fixed sizes, and the size
// is kept for every instance to come.
class DonaldSH1010Editor final : public juce::AudioProcessorEditor {
  public:
    explicit DonaldSH1010Editor(DonaldSH1010Processor&);

    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override; // undo and redo

    float scale() const noexcept;
    void setScale(float scale); // within the limits of the window
    void showSizeMenu();

    DonaldSH1010Panel& panel() noexcept { return panel_; }
    void showAbout() { panel_.showAbout(); }
    bool aboutShowing() const noexcept { return panel_.aboutShowing(); }
    static constexpr int kLayers = DonaldSH1010Panel::kLayers;
    void showLayer(int index) { panel_.showLayer(index); }

  private:
    DonaldSH1010Processor& processor_;
    DonaldSH1010Panel panel_;
    juce::PropertiesFile settings_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Editor)
};
