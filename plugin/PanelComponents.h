// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The controls of the front panel: slider, knob, slide switch, and the
// function button with its lamp.
#pragma once

#include "Skin.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>

namespace sh1010plug {

namespace colour {
inline const juce::Colour panel{0xffc9cbcd};
inline const juce::Colour panelDark{0xffb4b7ba};
inline const juce::Colour header{0xff2a2c2f};
inline const juce::Colour ink{0xff1b1c1e};
inline const juce::Colour legend{0xfff2f2f0};
inline const juce::Colour slot{0xff17181a};
inline const juce::Colour cap{0xff303236};
inline const juce::Colour capLine{0xfff4f4f2};
inline const juce::Colour lampOn{0xffff3b2f};
inline const juce::Colour lampOff{0xff5a1a16};
inline const juce::Colour accent{0xffd8402f};
} // namespace colour

juce::Font panelFont(float height, bool bold = false);

// A section of the panel: its surface and the strip its title stands on.
void drawSection(juce::Graphics& g, juce::Rectangle<int> bounds, int headerHeight, const juce::String& title);

// A slot in the panel, for a fader or a slide switch to run in.
void drawSlot(juce::Graphics& g, juce::Rectangle<float> slot, float cornerSize);

// The keyboard, its keys drawn with their pictures.
class PanelKeyboard final : public juce::MidiKeyboardComponent {
  public:
    using juce::MidiKeyboardComponent::MidiKeyboardComponent;

  protected:
    void drawWhiteNote(int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour lineColour,
                       juce::Colour textColour) override;
    void drawBlackNote(int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour noteFillColour) override;
};

// A wheel beside the keyboard, seen edge-on in its slot. The pitch wheel runs
// from -1 to 1 and springs back to its middle, the modulation wheel from 0 to
// 1 and stays where it is left.
class Wheel final : public juce::Component {
  public:
    Wheel(std::atomic<float>& target, bool springsBack, const juce::String& caption);
    ~Wheel() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override { set(0.0f); }

  private:
    juce::Rectangle<float> slot() const;
    void set(float value);

    std::atomic<float>& target_;
    bool springsBack_;
    juce::String caption_;
    float value_ = 0.0f, grabValue_ = 0.0f;
};

// A lamp of the panel, centred in the area.
void drawLamp(juce::Graphics& g, juce::Rectangle<float> area, bool on);

// Draws the sliders and knobs.
class PanelLook final : public juce::LookAndFeel_V4 {
  public:
    PanelLook();
    ~PanelLook() override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override;
    // Half a fader cap: the room the track leaves at either end, so that the cap is not cut off there.
    int getSliderThumbRadius(juce::Slider&) override { return 21; }
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox(juce::Graphics&, int width, int height, bool down, int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    void drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    juce::Font getLabelFont(juce::Label&) override; // the figures of a number box
    juce::Font getComboBoxFont(juce::ComboBox&) override { return panelFont(14.0f); }
    juce::Font getPopupMenuFont() override { return panelFont(15.0f); }

  private:
    skin::Hold pictures_; // the pictures stay while a panel is open
};

// A slider that leaves a right click alone: the panel asks for the MIDI learn menu then.
class ContextSlider final : public juce::Slider {
  public:
    using juce::Slider::Slider;
    void mouseDown(const juce::MouseEvent& event) override {
        context_ = event.mods.isPopupMenu();
        if (!context_) Slider::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if (!context_) Slider::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override {
        if (!context_) Slider::mouseUp(event);
    }

  private:
    bool context_ = false;
};

// The same for a menu: a right click does not open its list.
class ContextBox final : public juce::ComboBox {
  public:
    void mouseDown(const juce::MouseEvent& event) override {
        context_ = event.mods.isPopupMenu();
        if (!context_) ComboBox::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if (!context_) ComboBox::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override {
        if (!context_) ComboBox::mouseUp(event);
    }

  private:
    bool context_ = false;
};

// An area that is clicked like a button and draws nothing: over the name on the panel.
class ClickArea final : public juce::Button {
  public:
    ClickArea() : Button({}) {}
    void paintButton(juce::Graphics&, bool, bool) override {}
};

// A slider or a knob with its caption underneath.
class PanelSlider final : public juce::Component {
  public:
    enum class Kind { Fader, Knob };
    // showValue: the parameter's value in words under the caption (for stepped knobs).
    PanelSlider(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, Kind kind = Kind::Fader,
                bool showValue = false);
    void resized() override;
    void paint(juce::Graphics&) override;

  private:
    // The track's ends depend on the look, which arrives only with the parent: lay the slider out again then.
    void parentHierarchyChanged() override { slider_.resized(); }
    void lookAndFeelChanged() override { slider_.resized(); }

    ContextSlider slider_;
    juce::String caption_;
    bool showValue_;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment_;
};

// A number with buttons to step it, and its caption underneath.
class NumberBox final : public juce::Component {
  public:
    NumberBox(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption);
    void resized() override;
    void paint(juce::Graphics&) override;

  private:
    juce::Slider slider_;
    juce::String caption_;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment_;
};

// Menus one above the other, each for a parameter with many choices and with its caption over it.
class ChoiceStack final : public juce::Component {
  public:
    struct Entry {
        const char* paramId;
        juce::String caption;
    };
    ChoiceStack(juce::AudioProcessorValueTreeState& state, std::initializer_list<Entry> entries);
    void resized() override;
    void paint(juce::Graphics&) override;

  private:
    struct Item {
        ContextBox box;
        juce::String caption;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };
    juce::Rectangle<int> slot(size_t index) const; // caption and menu of that item
    std::vector<std::unique_ptr<Item>> items_;
};

// A slide switch with two to four positions, the first at the top.
class SlideSwitch final : public juce::Component {
  public:
    SlideSwitch(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, const juce::StringArray& positions);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

  private:
    juce::Rectangle<float> track() const;
    float positionY(int index) const;
    void pick(float y);

    juce::String caption_;
    juce::StringArray positions_;
    int value_ = 0;
    juce::ParameterAttachment attachment_;
};

// A function button with the lamp above it.
class LampButton final : public juce::Component {
  public:
    enum class Kind {
        Choice,    // sets a choice parameter to its index; pressed again, back to 0
        Toggle,    // a bool parameter, on and off
        Momentary, // a bool parameter, on while held down
    };
    LampButton(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, Kind kind, int index = 1,
               const juce::String& secondCaption = {});
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    // When set, the lamp shows this instead of the parameter.
    std::function<bool()> lamp;
    // Asked on a press before the parameter is touched: true means the press has been dealt with.
    std::function<bool()> onPress;

  private:
    bool lit() const;

    juce::String caption_, secondCaption_;
    Kind kind_;
    int index_;
    float value_ = 0.0f;
    bool down_ = false;
    juce::ParameterAttachment attachment_;
};

} // namespace sh1010plug
