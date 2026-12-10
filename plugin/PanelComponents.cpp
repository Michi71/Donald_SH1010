// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PanelComponents.h"

#include "FontData.h"
#include "Skin.h"

namespace sh1010plug {

namespace {

constexpr float kCaptionHeight = 16.0f;

// The panel's typefaces, made when first asked for and let go with the last
// PanelLook: a typeface must not outlive JUCE, as one kept to the unloading
// of the library would. Message thread only.
struct Faces {
    juce::Typeface::Ptr regular, heavy, mono;
};
Faces& faces() {
    static Faces all;
    return all;
}
int looks = 0;

juce::Typeface::Ptr face(bool bold) {
    auto& all = faces();
    if (all.regular == nullptr)
        all.regular = juce::Typeface::createSystemTypefaceFor(FontData::RobotoCondensedRegular_ttf, static_cast<size_t>(FontData::RobotoCondensedRegular_ttfSize));
    if (all.heavy == nullptr)
        all.heavy = juce::Typeface::createSystemTypefaceFor(FontData::RobotoCondensedBold_ttf, static_cast<size_t>(FontData::RobotoCondensedBold_ttfSize));
    return bold ? all.heavy : all.regular;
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

void drawSection(juce::Graphics& g, juce::Rectangle<int> bounds, int headerHeight, const juce::String& title) {
    const auto area = bounds.toFloat();
    const auto header = area.withHeight(static_cast<float>(headerHeight));
    if (skin::fillTiled(g, "panel", area, 3.0f)) {
        g.setColour(juce::Colours::black.withAlpha(0.07f)); // a shade darker than the panel around it
        g.fillRoundedRectangle(area, 3.0f);
        // pressed a little into the panel: a shadow under its upper edge, light on its lower one
        g.setColour(juce::Colours::black.withAlpha(0.22f));
        g.drawRoundedRectangle(area.reduced(0.5f), 3.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.fillRect(area.getX() + 3.0f, area.getBottom(), area.getWidth() - 6.0f, 1.0f);
    } else {
        g.setColour(colour::panelDark);
        g.fillRoundedRectangle(area, 3.0f);
    }
    if (skin::fillTiled(g, "header", header, 3.0f)) {
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.10f), 0.0f, header.getY(), juce::Colours::transparentWhite, 0.0f,
                                               header.getBottom(), false));
        g.fillRoundedRectangle(header, 3.0f);
    } else {
        g.setColour(colour::header);
        g.fillRoundedRectangle(header, 3.0f);
    }
    g.setColour(colour::legend);
    g.setFont(panelFont(12.5f, true));
    g.drawText(title, header.reduced(8.0f, 0.0f), juce::Justification::centredLeft);
}

void drawSlot(juce::Graphics& g, juce::Rectangle<float> slot, float cornerSize) {
    if (!skin::image("panel").isValid()) {
        g.setColour(colour::slot);
        g.fillRoundedRectangle(slot, cornerSize);
        return;
    }
    // light on the edge below and to the right, then the dark of the slot, darkest under its upper edge
    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.fillRoundedRectangle(slot.translated(0.6f, 0.8f), cornerSize);
    g.setColour(juce::Colour(0xff0b0b0c));
    g.fillRoundedRectangle(slot, cornerSize);
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, slot.getX(), 0.0f, juce::Colours::white.withAlpha(0.13f), slot.getRight(), 0.0f, false));
    g.fillRoundedRectangle(slot.reduced(0.8f), cornerSize);
}

void PanelKeyboard::drawWhiteNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour lineColour,
                                  juce::Colour textColour) {
    if (!skin::drawSliced(g, "piano_white", area.withTrimmedRight(0.6f), 40)) {
        juce::MidiKeyboardComponent::drawWhiteNote(midiNoteNumber, g, area, isDown, isOver, lineColour, textColour);
        return;
    }
    g.setColour(juce::Colours::black.withAlpha(0.55f)); // the gap to the next key
    g.fillRect(area.getRight() - 0.6f, area.getY(), 0.6f, area.getHeight());
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.35f), 0.0f, area.getY(), juce::Colours::transparentBlack, 0.0f, area.getY() + 10.0f, false));
    g.fillRect(area.withHeight(10.0f)); // the panel's shadow on the keys
    if (isDown || isOver) {
        g.setColour(colour::accent.withAlpha(isDown ? 0.55f : 0.18f));
        g.fillRect(area.withTrimmedRight(0.6f));
    }
    if (midiNoteNumber % 12 == 0) {
        g.setColour(colour::ink.withAlpha(0.8f));
        g.setFont(panelFont(11.0f, true));
        g.drawText("C" + juce::String(midiNoteNumber / 12 - 1), area.withTrimmedBottom(5.0f), juce::Justification::centredBottom);
    }
}

void PanelKeyboard::drawBlackNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour noteFillColour) {
    g.setColour(juce::Colours::black.withAlpha(0.35f)); // its shadow on the white keys
    g.fillRect(area.translated(2.5f, 0.0f).withTrimmedBottom(-2.0f));
    if (!skin::drawSliced(g, "piano_black", area, 36)) {
        juce::MidiKeyboardComponent::drawBlackNote(midiNoteNumber, g, area, isDown, isOver, noteFillColour);
        return;
    }
    if (isDown || isOver) {
        g.setColour(colour::accent.withAlpha(isDown ? 0.6f : 0.25f));
        g.fillRect(area.reduced(1.0f));
    }
}

juce::Font panelFont(float height, bool bold) { return juce::Font(juce::FontOptions(face(bold)).withHeight(height * 1.12f)); }

// ---- PanelLook ----------------------------------------------------------------

PanelLook::~PanelLook() {
    if (--looks == 0) faces() = {};
}

PanelLook::PanelLook() {
    ++looks;
    setColour(juce::ComboBox::backgroundColourId, colour::header);
    setColour(juce::ComboBox::textColourId, colour::legend);
    setColour(juce::ComboBox::outlineColourId, colour::ink);
    setColour(juce::ComboBox::arrowColourId, colour::legend);
    setColour(juce::PopupMenu::backgroundColourId, colour::header);
    setColour(juce::PopupMenu::textColourId, colour::legend);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::accent);
}

void PanelLook::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& background, bool highlighted, bool down) {
    const auto area = button.getLocalBounds().toFloat();
    if (!skin::drawSliced(g, button.getToggleState() ? "key_dark_on" : "key_dark", area, 30)) {
        juce::LookAndFeel_V4::drawButtonBackground(g, button, background, highlighted, down);
        return;
    }
    if (down || highlighted) {
        g.setColour(down ? juce::Colours::black.withAlpha(0.25f) : juce::Colours::white.withAlpha(0.07f));
        g.fillRoundedRectangle(area.reduced(1.0f), 3.0f);
    }
}

void PanelLook::drawComboBox(juce::Graphics& g, int width, int height, bool down, int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox& box) {
    const auto area = juce::Rectangle<int>(width, height).toFloat();
    if (!skin::drawSliced(g, "key_dark", area, 30)) {
        juce::LookAndFeel_V4::drawComboBox(g, width, height, down, buttonX, buttonY, buttonW, buttonH, box);
        return;
    }
    juce::Path arrow;
    const auto zone = juce::Rectangle<float>(static_cast<float>(width) - 24.0f, 0.0f, 16.0f, static_cast<float>(height));
    arrow.startNewSubPath(zone.getX() + 3.0f, zone.getCentreY() - 2.0f);
    arrow.lineTo(zone.getCentreX(), zone.getCentreY() + 3.0f);
    arrow.lineTo(zone.getRight() - 3.0f, zone.getCentreY() - 2.0f);
    g.setColour(colour::legend.withAlpha(box.isEnabled() ? 0.9f : 0.3f));
    g.strokePath(arrow, juce::PathStrokeType(2.0f));
}

void PanelLook::drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) {
    g.setColour(colour::header);
    g.fillPath(path);
    g.setColour(colour::legend.withAlpha(0.35f));
    g.strokePath(path, juce::PathStrokeType(1.0f));
}

void PanelLook::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    const auto area = juce::Rectangle<int>(width, height).toFloat();
    if (!skin::fillTiled(g, "header", area)) {
        juce::LookAndFeel_V4::drawPopupMenuBackground(g, width, height);
        return;
    }
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRect(area, 1.0f);
}

juce::Font PanelLook::getLabelFont(juce::Label&) {
    auto& mono = faces().mono;
    if (mono == nullptr) mono = juce::Typeface::createSystemTypefaceFor(FontData::RobotoMonoRegular_ttf, static_cast<size_t>(FontData::RobotoMonoRegular_ttfSize));
    return juce::Font(juce::FontOptions(mono).withHeight(15.5f));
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
    drawSlot(g, juce::Rectangle<float>(centre - 2.5f, area.getY() - 6.0f, 5.0f, area.getHeight() + 12.0f), 2.0f);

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
    setComponentID(paramId); // what a right click finds: the parameter to learn a controller for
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
    // its figures glow in a display window, which paint() draws behind the text box
    slider_.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffff6a48));
    slider_.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider_);
}

ChoiceStack::ChoiceStack(juce::AudioProcessorValueTreeState& state, std::initializer_list<Entry> entries) {
    for (const auto& entry : entries) {
        auto item = std::make_unique<Item>();
        item->caption = entry.caption;
        if (const auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(entry.paramId)))
            for (int i = 0; i < parameter->choices.size(); ++i) item->box.addItem(parameter->choices[i].toUpperCase(), i + 1);
        item->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, entry.paramId, item->box);
        item->box.setComponentID(entry.paramId);
        addAndMakeVisible(item->box);
        items_.push_back(std::move(item));
    }
}

juce::Rectangle<int> ChoiceStack::slot(size_t index) const {
    constexpr int kSlot = 44, kGap = 12; // a caption of 16 over a menu of 26
    const int count = static_cast<int>(items_.size());
    const int top = (getHeight() - count * kSlot - (count - 1) * kGap) / 2;
    return {0, top + static_cast<int>(index) * (kSlot + kGap), getWidth(), kSlot};
}

void ChoiceStack::resized() {
    for (size_t i = 0; i < items_.size(); ++i) items_[i]->box.setBounds(slot(i).removeFromBottom(26));
}

void ChoiceStack::paint(juce::Graphics& g) {
    g.setColour(colour::ink);
    g.setFont(panelFont(11.5f, true));
    for (size_t i = 0; i < items_.size(); ++i) g.drawText(items_[i]->caption, slot(i).removeFromTop(16), juce::Justification::centredLeft);
}

void NumberBox::resized() {
    auto area = getLocalBounds();
    area.removeFromBottom(static_cast<int>(kCaptionHeight) + 12);
    slider_.setTextBoxStyle(juce::Slider::TextBoxLeft, false, getWidth() - 30, 26);
    slider_.setBounds(area.withSizeKeepingCentre(getWidth(), 26));
}

void NumberBox::paint(juce::Graphics& g) {
    const auto window = slider_.getBounds().withWidth(getWidth() - 30).toFloat().expanded(2.0f, 3.0f);
    if (!skin::drawSliced(g, "display", window, 28)) {
        g.setColour(colour::header);
        g.fillRoundedRectangle(window, 3.0f);
    }
    drawCaption(g, caption_, getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 12));
}

// ---- SlideSwitch --------------------------------------------------------------

SlideSwitch::SlideSwitch(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption,
                         const juce::StringArray& positions)
    : caption_(caption), positions_(positions),
      attachment_(*state.getParameter(paramId), [this](float value) {
          value_ = juce::roundToInt(value);
          repaint();
      }) {
    setComponentID(paramId); // what a right click finds: the parameter to learn a controller for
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
    drawSlot(g, slot, 3.0f);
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
    // The caption stands under the switch and its legends, not under the middle of the room they were given.
    const auto font = panelFont(11.5f, true);
    float widest = 0.0f;
    for (const auto& position : positions_) widest = juce::jmax(widest, juce::GlyphArrangement::getStringWidth(panelFont(11.0f, true), position));
    const float middle = 0.5f * (slot.getX() + slot.getRight() + 5.0f + widest);
    const float width = juce::GlyphArrangement::getStringWidth(font, caption_) + 2.0f;
    auto area = getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 12);
    if (!caption_.containsChar('\n') && width <= static_cast<float>(getWidth()))
        area = area.withX(juce::roundToInt(juce::jlimit(0.0f, static_cast<float>(getWidth()) - width, middle - 0.5f * width))).withWidth(juce::roundToInt(width));
    drawCaption(g, caption_, area);
}

void SlideSwitch::pick(float y) {
    int best = 0;
    for (int i = 1; i < positions_.size(); ++i)
        if (std::abs(positionY(i) - y) < std::abs(positionY(best) - y)) best = i;
    if (best != value_) attachment_.setValueAsPartOfGesture(static_cast<float>(best));
}

void SlideSwitch::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu()) return; // the panel's MIDI learn menu
    attachment_.beginGesture();
    pick(event.position.y);
}

void SlideSwitch::mouseDrag(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) pick(event.position.y);
}

void SlideSwitch::mouseUp(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) attachment_.endGesture();
}

// ---- Wheel --------------------------------------------------------------------

Wheel::Wheel(std::atomic<float>& target, bool springsBack, const juce::String& caption)
    : target_(target), springsBack_(springsBack), caption_(caption), value_(target.load()) {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

// A bender held while its window closes gets no mouseUp: it springs back all the same.
Wheel::~Wheel() {
    if (springsBack_) target_.store(0.0f, std::memory_order_relaxed);
}

juce::Rectangle<float> Wheel::slot() const {
    auto area = getLocalBounds().toFloat().reduced(0.0f, 4.0f);
    if (getHeight() > 120) area.removeFromBottom(kCaptionHeight + 8.0f); // room for the caption only where there is some
    return area.withSizeKeepingCentre(juce::jmin(34.0f, area.getWidth()), area.getHeight());
}

void Wheel::set(float value) {
    value_ = juce::jlimit(springsBack_ ? -1.0f : 0.0f, 1.0f, value);
    target_.store(value_, std::memory_order_relaxed);
    repaint();
}

void Wheel::mouseDown(const juce::MouseEvent&) { grabValue_ = value_; }

void Wheel::mouseDrag(const juce::MouseEvent& event) {
    const float range = springsBack_ ? 2.0f : 1.0f;
    set(grabValue_ - range * static_cast<float>(event.getDistanceFromDragStartY()) / (0.8f * slot().getHeight()));
}

void Wheel::mouseUp(const juce::MouseEvent&) {
    if (springsBack_) set(0.0f);
}

void Wheel::paint(juce::Graphics& g) {
    const auto well = slot();
    drawSlot(g, well.expanded(3.0f), 4.0f);
    const auto body = well.reduced(2.0f, 1.0f);

    // the wheel's rim, a cylinder seen from the side: bright where it faces us, dark where it turns away
    juce::ColourGradient shade(juce::Colour(0xff050506), 0.0f, body.getY(), juce::Colour(0xff050506), 0.0f, body.getBottom(), false);
    shade.addColour(0.18, juce::Colour(0xff26272a));
    shade.addColour(0.45, juce::Colour(0xff4a4c50));
    shade.addColour(0.60, juce::Colour(0xff3a3c40));
    shade.addColour(0.85, juce::Colour(0xff17181a));
    g.setGradientFill(shade);
    g.fillRoundedRectangle(body, 3.0f);

    // its ridges and the white mark turn with it
    constexpr float kVisible = 1.35f; // radians of the rim to either side of the middle
    const float turn = springsBack_ ? value_ * 0.75f : (value_ - 0.5f) * 1.5f;
    const float radius = 0.5f * body.getHeight() / std::sin(kVisible);
    const auto line = [&](float angle, juce::Colour colour, float thickness) {
        if (std::abs(angle) >= kVisible) return;
        const float y = body.getCentreY() - radius * std::sin(angle);
        const float facing = std::cos(angle); // thinner and fainter towards the edges
        g.setColour(colour.withMultipliedAlpha(0.35f + 0.65f * facing));
        g.fillRect(juce::Rectangle<float>(body.getX() + 1.5f, y - 0.5f * thickness * facing, body.getWidth() - 3.0f, juce::jmax(0.6f, thickness * facing)));
    };
    constexpr float kRidge = 0.16f;
    for (int i = -24; i <= 24; ++i) {
        if (i == 0) continue;
        const float angle = turn + static_cast<float>(i) * kRidge;
        line(angle, juce::Colours::black.withAlpha(0.6f), 1.6f);
        line(angle + 0.03f, juce::Colours::white.withAlpha(0.10f), 1.0f);
    }
    line(turn, juce::Colour(0xfff0f0ea), 3.0f);

    g.setColour(juce::Colours::white.withAlpha(0.10f)); // a sheen along the rim's left edge
    g.fillRect(body.getX() + 1.0f, body.getY() + 3.0f, 1.2f, body.getHeight() - 6.0f);
    if (getHeight() > 120) drawCaption(g, caption_, getLocalBounds().removeFromBottom(static_cast<int>(kCaptionHeight) + 8));
}

// ---- LampButton ---------------------------------------------------------------

LampButton::LampButton(juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& caption, Kind kind, int index,
                       const juce::String& secondCaption)
    : caption_(caption), secondCaption_(secondCaption), kind_(kind), index_(index),
      attachment_(*state.getParameter(paramId), [this](float value) {
          value_ = value;
          repaint();
      }) {
    setComponentID(paramId); // what a right click finds: the parameter to learn a controller for
    attachment_.sendInitialUpdate();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

bool LampButton::lit() const {
    if (lamp) return lamp();
    return kind_ == Kind::Choice ? juce::roundToInt(value_) == index_ : value_ > 0.5f;
}

void LampButton::paint(juce::Graphics& g) {
    auto area = getLocalBounds().toFloat();
    // lamp, key and legends stand in the middle of the height they are given
    const float top = juce::jmax(0.0f, 0.5f * (area.getHeight() - 84.0f));
    const auto lampArea = juce::Rectangle<float>(9.0f, 9.0f).withCentre({area.getCentreX(), top + 8.0f});
    drawLamp(g, lampArea, lit());

    const auto key = juce::Rectangle<float>(area.getWidth() - 12.0f, 26.0f).withCentre({area.getCentreX(), top + 34.0f});
    const bool pressedPicture = down_ && skin::image("button_down").isValid();
    if (skin::image("button").isValid()) { // its corners kept, its middle stretched to the key's width
        skin::drawSliced(g, pressedPicture ? "button_down" : "button", key.expanded(3.0f).translated(0.0f, down_ && !pressedPicture ? 1.5f : 0.0f), 30);
    } else {
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.fillRoundedRectangle(key.translated(1.0f, down_ ? 1.0f : 2.5f), 3.0f);
        g.setColour(down_ ? colour::legend.darker(0.15f) : colour::legend);
        g.fillRoundedRectangle(key.translated(0.0f, down_ ? 1.5f : 0.0f), 3.0f);
    }

    g.setColour(colour::ink);
    g.setFont(panelFont(11.0f, true));
    const int legend = juce::roundToInt(top) + 52;
    g.drawFittedText(caption_, juce::Rectangle<int>(0, legend, getWidth(), 14), juce::Justification::centred, 1, 0.7f);
    if (secondCaption_.isNotEmpty()) {
        g.setColour(colour::accent);
        g.drawFittedText(secondCaption_, juce::Rectangle<int>(0, legend + 14, getWidth(), 14), juce::Justification::centred, 1, 0.7f);
    }
}

void LampButton::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu()) return; // the panel's MIDI learn menu
    down_ = true;
    if (onPress && onPress()) {
        repaint();
        return;
    }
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

void LampButton::mouseUp(const juce::MouseEvent& event) {
    if (!down_ && event.mods.isPopupMenu()) return;
    const bool wasDown = down_;
    down_ = false;
    if (kind_ == Kind::Momentary && wasDown) {
        attachment_.setValueAsPartOfGesture(0.0f);
        attachment_.endGesture();
    }
    repaint();
}

} // namespace sh1010plug
