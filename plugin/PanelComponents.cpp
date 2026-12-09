// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PanelComponents.h"

#include "FontData.h"
#include "Skin.h"

namespace sh1010plug {

namespace {

constexpr float kCaptionHeight = 16.0f;

juce::Typeface::Ptr face(bool bold) {
    static const juce::Typeface::Ptr regular =
        juce::Typeface::createSystemTypefaceFor(FontData::RobotoCondensedRegular_ttf, static_cast<size_t>(FontData::RobotoCondensedRegular_ttfSize));
    static const juce::Typeface::Ptr heavy =
        juce::Typeface::createSystemTypefaceFor(FontData::RobotoCondensedBold_ttf, static_cast<size_t>(FontData::RobotoCondensedBold_ttfSize));
    return bold ? heavy : regular;
}

void drawCaption(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area) {
    g.setColour(colour::ink);
    g.setFont(panelFont(11.5f, true));
    g.drawFittedText(text, area, juce::Justification::centred, 2, 0.8f);
}

} // namespace

void drawLamp(juce::Graphics& g, juce::Rectangle<float> area, bool on) {
    if (skin::draw(g, on ? "lamp_on" : "lamp_off", area.withSizeKeepingCentre(22.0f, 22.0f))) return;
    if (on) {
        g.setColour(colour::lampOn.withAlpha(0.35f));
        g.fillEllipse(area.expanded(3.0f));
    }
    g.setColour(on ? colour::lampOn : colour::lampOff);
    g.fillEllipse(area);
}

juce::Font panelFont(float height, bool bold) { return juce::Font(juce::FontOptions(face(bold)).withHeight(height * 1.12f)); }

// ---- PanelLook ----------------------------------------------------------------

PanelLook::PanelLook() {
    setColour(juce::ComboBox::backgroundColourId, colour::header);
    setColour(juce::ComboBox::textColourId, colour::legend);
    setColour(juce::ComboBox::outlineColourId, colour::ink);
    setColour(juce::ComboBox::arrowColourId, colour::legend);
    setColour(juce::PopupMenu::backgroundColourId, colour::header);
    setColour(juce::PopupMenu::textColourId, colour::legend);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::accent);
}

void PanelLook::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float, float,
                                 juce::Slider::SliderStyle, juce::Slider& slider) {
    const auto area = juce::Rectangle<int>(x, y, width, height).toFloat();
    if (slider.isBar()) { // the small amounts of the strip: a bar that fills from the left
        g.setColour(colour::header);
        g.fillRect(area);
        g.setColour(colour::accent.withAlpha(0.85f));
        g.fillRect(area.withRight(juce::jlimit(area.getX(), area.getRight(), sliderPos)));
        g.setColour(colour::ink);
        g.drawRect(area, 1.0f);
        return;
    }
    const float centre = area.getCentreX();

    // the scale: eleven lines, 0 to 10
    g.setColour(colour::ink.withAlpha(0.75f));
    for (int i = 0; i <= 10; ++i) {
        const float lineY = area.getBottom() - area.getHeight() * static_cast<float>(i) / 10.0f;
        const float half = i % 5 == 0 ? 13.0f : 9.0f;
        g.fillRect(juce::Rectangle<float>(centre - half, lineY - 0.5f, 2.0f * half, 1.0f));
    }
    g.setColour(colour::slot);
    g.fillRoundedRectangle(juce::Rectangle<float>(centre - 2.5f, area.getY() - 6.0f, 5.0f, area.getHeight() + 12.0f), 2.0f);

    if (skin::draw(g, "fader_cap", juce::Rectangle<float>(34.0f, 40.0f).withCentre({centre, sliderPos}))) return;
    const juce::Rectangle<float> cap(centre - 9.0f, sliderPos - 13.0f, 18.0f, 26.0f);
    g.setColour(juce::Colours::black.withAlpha(0.3f));
    g.fillRoundedRectangle(cap.translated(1.0f, 2.0f), 2.5f);
    g.setColour(colour::cap);
    g.fillRoundedRectangle(cap, 2.5f);
    g.setColour(colour::capLine);
    g.fillRect(juce::Rectangle<float>(cap.getX() + 2.0f, sliderPos - 1.0f, cap.getWidth() - 4.0f, 2.0f));
}

void PanelLook::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float proportion, float startAngle, float endAngle,
                                 juce::Slider&) {
    const auto area = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
    const auto centre = area.getCentre();

    g.setColour(colour::ink.withAlpha(0.75f));
    for (int i = 0; i <= 10; ++i) {
        const float angle = startAngle + (endAngle - startAngle) * static_cast<float>(i) / 10.0f;
        const auto inner = centre.getPointOnCircumference(radius + 2.0f, angle);
        const auto outer = centre.getPointOnCircumference(radius + 6.0f, angle);
        g.drawLine(juce::Line<float>(inner, outer), 1.0f);
    }
    const float angle = startAngle + (endAngle - startAngle) * proportion;
    if (const auto& knob = skin::image("knob"); knob.isValid()) {
        // The picture is the knob from above with its pointer at twelve; it is turned about its middle.
        const float scale = 2.0f * radius / static_cast<float>(juce::jmax(knob.getWidth(), knob.getHeight()));
        // its shadow on the panel stays where it is while the knob turns
        for (int i = 0; i < 4; ++i) {
            g.setColour(juce::Colours::black.withAlpha(0.09f));
            g.fillEllipse(juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre.translated(1.0f, 3.0f)).expanded(static_cast<float>(i)));
        }
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.setOpacity(1.0f); // a picture is drawn with the opacity of the colour set last
        g.drawImageTransformed(knob, juce::AffineTransform::translation(-0.5f * static_cast<float>(knob.getWidth()), -0.5f * static_cast<float>(knob.getHeight()))
                                         .scaled(scale)
                                         .rotated(angle)
                                         .translated(centre));
        skin::draw(g, "knob_light", juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre));
        return;
    }
    g.setColour(juce::Colours::black.withAlpha(0.3f));
    g.fillEllipse(juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre.translated(1.0f, 2.0f)));
    g.setColour(colour::cap);
    g.fillEllipse(juce::Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre));
    g.setColour(colour::capLine);
    g.drawLine(juce::Line<float>(centre.getPointOnCircumference(radius * 0.35f, angle), centre.getPointOnCircumference(radius - 1.5f, angle)), 2.2f);
}

// ---- PanelSlider --------------------------------------------------------------

PanelSlider::PanelSlider(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, Kind kind, bool showValue)
    : slider_(kind == Kind::Fader ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
      caption_(caption), showValue_(showValue), attachment_(state, paramId, slider_) {
    slider_.setPopupDisplayEnabled(true, false, nullptr);
    if (showValue_) slider_.onValueChange = [this] { repaint(); };
    if (const auto* parameter = state.getParameter(paramId)) slider_.setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
    addAndMakeVisible(slider_);
}

void PanelSlider::resized() {
    auto area = getLocalBounds();
    area.removeFromBottom(static_cast<int>(kCaptionHeight) + 12);
    slider_.setBounds(slider_.isRotary() ? area : area.reduced(0, 1)); // the track's ends lie 22 inside, as before
}

void PanelSlider::paint(juce::Graphics& g) {
    const juce::String text = showValue_ ? caption_ + "\n" + slider_.getTextFromValue(slider_.getValue()).toUpperCase() : caption_;
    drawCaption(g, text, getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 12));
}

// ---- NumberBox ----------------------------------------------------------------

NumberBox::NumberBox(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption)
    : slider_(juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft), caption_(caption), attachment_(state, paramId, slider_) {
    slider_.setColour(juce::Slider::textBoxTextColourId, colour::legend);
    slider_.setColour(juce::Slider::textBoxBackgroundColourId, colour::header);
    slider_.setColour(juce::Slider::textBoxOutlineColourId, colour::ink);
    addAndMakeVisible(slider_);
}

void NumberBox::resized() {
    auto area = getLocalBounds();
    area.removeFromBottom(static_cast<int>(kCaptionHeight) + 12);
    slider_.setTextBoxStyle(juce::Slider::TextBoxLeft, false, getWidth() - 30, 26);
    slider_.setBounds(area.withSizeKeepingCentre(getWidth(), 26));
}

void NumberBox::paint(juce::Graphics& g) { drawCaption(g, caption_, getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 12)); }

// ---- SlideSwitch --------------------------------------------------------------

SlideSwitch::SlideSwitch(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption,
                         const juce::StringArray& positions)
    : caption_(caption), positions_(positions),
      attachment_(*state.getParameter(paramId), [this](float value) {
          value_ = juce::roundToInt(value);
          repaint();
      }) {
    attachment_.sendInitialUpdate();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> SlideSwitch::track() const {
    const auto area = getLocalBounds().toFloat().withTrimmedBottom(kCaptionHeight + 12.0f).reduced(0.0f, 16.0f);
    const float height = juce::jmin(area.getHeight(), 26.0f * static_cast<float>(positions_.size()));
    return juce::Rectangle<float>(18.0f, height).withCentre({12.0f, area.getCentreY()});
}

float SlideSwitch::positionY(int index) const {
    const auto slot = track().reduced(0.0f, 9.0f);
    if (positions_.size() < 2) return slot.getCentreY();
    return slot.getY() + slot.getHeight() * static_cast<float>(index) / static_cast<float>(positions_.size() - 1);
}

void SlideSwitch::paint(juce::Graphics& g) {
    const auto slot = track();
    g.setColour(colour::slot);
    g.fillRoundedRectangle(slot, 3.0f);
    if (!skin::draw(g, "switch_cap", juce::Rectangle<float>(22.0f, 22.0f).withCentre({slot.getCentreX(), positionY(value_)}))) {
        g.setColour(colour::cap.brighter(0.5f));
        g.fillRoundedRectangle(juce::Rectangle<float>(14.0f, 14.0f).withCentre({slot.getCentreX(), positionY(value_)}), 2.0f);
        g.setColour(colour::capLine);
        g.fillRect(juce::Rectangle<float>(10.0f, 2.0f).withCentre({slot.getCentreX(), positionY(value_)}));
    }

    g.setFont(panelFont(11.0f, true));
    for (int i = 0; i < positions_.size(); ++i) {
        g.setColour(i == value_ ? colour::ink : colour::ink.withAlpha(0.6f));
        const float y = positionY(i);
        g.drawText(positions_[i], juce::Rectangle<float>(slot.getRight() + 5.0f, y - 8.0f, static_cast<float>(getWidth()) - slot.getRight() - 5.0f, 16.0f),
                   juce::Justification::centredLeft, false);
    }
    drawCaption(g, caption_, getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 12));
}

void SlideSwitch::pick(float y) {
    int best = 0;
    for (int i = 1; i < positions_.size(); ++i)
        if (std::abs(positionY(i) - y) < std::abs(positionY(best) - y)) best = i;
    if (best != value_) attachment_.setValueAsPartOfGesture(static_cast<float>(best));
}

void SlideSwitch::mouseDown(const juce::MouseEvent& event) {
    attachment_.beginGesture();
    pick(event.position.y);
}

void SlideSwitch::mouseDrag(const juce::MouseEvent& event) { pick(event.position.y); }

void SlideSwitch::mouseUp(const juce::MouseEvent&) { attachment_.endGesture(); }

// ---- LampButton ---------------------------------------------------------------

LampButton::LampButton(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, Kind kind, int index,
                       const juce::String& secondCaption)
    : caption_(caption), secondCaption_(secondCaption), kind_(kind), index_(index),
      attachment_(*state.getParameter(paramId), [this](float value) {
          value_ = value;
          repaint();
      }) {
    attachment_.sendInitialUpdate();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

bool LampButton::lit() const {
    if (lamp) return lamp();
    return kind_ == Kind::Choice ? juce::roundToInt(value_) == index_ : value_ > 0.5f;
}

void LampButton::paint(juce::Graphics& g) {
    auto area = getLocalBounds().toFloat();
    const auto lampArea = juce::Rectangle<float>(9.0f, 9.0f).withCentre({area.getCentreX(), 8.0f});
    drawLamp(g, lampArea, lit());

    const auto key = juce::Rectangle<float>(area.getWidth() - 12.0f, 26.0f).withCentre({area.getCentreX(), 34.0f});
    const bool pressedPicture = down_ && skin::image("button_down").isValid();
    if (const auto& picture = skin::image(pressedPicture ? "button_down" : "button"); picture.isValid()) {
        // stretched to the key's width, which differs from button to button
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.setOpacity(1.0f); // a picture is drawn with the opacity of the colour set last
        g.drawImage(picture, key.expanded(3.0f).translated(0.0f, down_ && !pressedPicture ? 1.5f : 0.0f), juce::RectanglePlacement::stretchToFit);
    } else {
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.fillRoundedRectangle(key.translated(1.0f, down_ ? 1.0f : 2.5f), 3.0f);
        g.setColour(down_ ? colour::legend.darker(0.15f) : colour::legend);
        g.fillRoundedRectangle(key.translated(0.0f, down_ ? 1.5f : 0.0f), 3.0f);
    }

    g.setColour(colour::ink);
    g.setFont(panelFont(11.0f, true));
    g.drawFittedText(caption_, juce::Rectangle<int>(0, 52, getWidth(), 14), juce::Justification::centred, 1, 0.7f);
    if (secondCaption_.isNotEmpty()) {
        g.setColour(colour::accent);
        g.drawFittedText(secondCaption_, juce::Rectangle<int>(0, 66, getWidth(), 14), juce::Justification::centred, 1, 0.7f);
    }
}

void LampButton::mouseDown(const juce::MouseEvent&) {
    down_ = true;
    switch (kind_) {
    case Kind::Choice: attachment_.setValueAsCompleteGesture(juce::roundToInt(value_) == index_ ? 0.0f : static_cast<float>(index_)); break;
    case Kind::Toggle: attachment_.setValueAsCompleteGesture(value_ > 0.5f ? 0.0f : 1.0f); break;
    case Kind::Momentary:
        attachment_.beginGesture();
        attachment_.setValueAsPartOfGesture(1.0f);
        break;
    }
    repaint();
}

void LampButton::mouseUp(const juce::MouseEvent&) {
    down_ = false;
    if (kind_ == Kind::Momentary) {
        attachment_.setValueAsPartOfGesture(0.0f);
        attachment_.endGesture();
    }
    repaint();
}

} // namespace sh1010plug
