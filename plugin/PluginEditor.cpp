// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

#include "PatchImport.h"

namespace {

using namespace sh1010plug;

constexpr int kWidth = 1348;
constexpr int kMargin = 14;
constexpr int kTitleHeight = 46;
constexpr int kHeader = 22;
constexpr int kSectionGap = 6;
constexpr int kPad = 8;
constexpr int kFader = 46;
constexpr int kUpperBody = 214;
constexpr int kLowerBody = 150;
constexpr int kKeyboardHeight = 112;
constexpr int kUpperY = kTitleHeight;
constexpr int kLowerY = kUpperY + kHeader + kUpperBody + 10;
constexpr int kKeyboardY = kLowerY + kHeader + kLowerBody + 12;
constexpr int kHeight = kKeyboardY + kKeyboardHeight + kMargin;

void drawLamp(juce::Graphics& g, juce::Rectangle<int> area, bool on) {
    const auto lamp = area.toFloat();
    if (on) {
        g.setColour(colour::lampOn.withAlpha(0.35f));
        g.fillEllipse(lamp.expanded(3.0f));
    }
    g.setColour(on ? colour::lampOn : colour::lampOff);
    g.fillEllipse(lamp);
}

} // namespace

DonaldSH1010Editor::DonaldSH1010Editor(DonaldSH1010Processor& p)
    : AudioProcessorEditor(&p), processor_(p), keyboard_(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    setLookAndFeel(&look_);
    auto& state = processor_.apvts;
    const auto fader = [&state](const char* paramId, const char* caption) { return std::make_unique<PanelSlider>(state, paramId, caption); };
    const auto knob = [&state](const char* paramId, const char* caption) {
        return std::make_unique<PanelSlider>(state, paramId, caption, PanelSlider::Kind::Knob);
    };
    const auto slide = [&state](const char* paramId, const char* caption, const juce::StringArray& positions) {
        return std::make_unique<SlideSwitch>(state, paramId, caption, positions);
    };

    // ---- The synthesizer, left to right
    beginRow(kUpperY, kUpperBody);
    beginSection("MODULATOR");
    place(fader(id::lfoRate, "LFO/CLK\nRATE"), kFader + 8);
    place(slide(id::lfoWave, "WAVE FORM", {"TRI", "SQUARE", "RANDOM", "NOISE"}), 80);
    endSection();
    clockLampArea_ = juce::Rectangle<int>(9, 9).withCentre({sections_.back().bounds.getRight() - 14, kUpperY + kHeader / 2});

    beginSection("VCO");
    place(fader(id::vcoMod, "MOD"), kFader);
    place(slide(id::vcoRange, "RANGE", {"16'", "8'", "4'", "2'"}), 54);
    place(fader(id::pulseWidth, "PULSE\nWIDTH"), kFader);
    place(slide(id::pwmMode, "PWM", {"ENV", "MAN", "LFO"}), 60);
    endSection();

    beginSection("SOURCE MIXER");
    place(fader(id::mixPulse, "PULSE"), kFader);
    place(fader(id::mixSaw, "SAW"), kFader);
    place(fader(id::mixSub, "SUB OSC"), kFader);
    place(slide(id::subMode, "SUB OSC", {"1 OCT DOWN", "2 OCT DOWN", "2 OCT PULSE"}), 92);
    place(fader(id::mixNoise, "NOISE"), kFader);
    endSection();

    beginSection("VCF");
    place(fader(id::vcfFreq, "FREQ"), kFader);
    place(fader(id::vcfRes, "RES"), kFader);
    place(fader(id::vcfEnv, "ENV"), kFader);
    place(fader(id::vcfMod, "MOD"), kFader);
    place(fader(id::vcfKybd, "KYBD"), kFader);
    endSection();

    beginSection("VCA");
    place(slide(id::vcaMode, "", {"ENV", "GATE"}), 66);
    endSection();

    beginSection("ENV");
    place(slide(id::gateTrig, "GATE/TRIG", {"GATE+TRIG", "GATE", "LFO"}), 94);
    place(fader(id::envA, "A"), kFader);
    place(fader(id::envD, "D"), kFader);
    place(fader(id::envS, "S"), kFader);
    place(fader(id::envR, "R"), kFader);
    endSection(kWidth - kMargin - cursorX_ - kPad);
    gateLampArea_ = juce::Rectangle<int>(9, 9).withCentre({sections_.back().bounds.getRight() - 14, kUpperY + kHeader / 2});

    // ---- Controllers and function buttons
    beginRow(kLowerY, kLowerBody);
    beginSection("CONTROLLERS");
    place(knob(id::volume, "VOLUME"), 72);
    place(knob(id::portaTime, "PORTAMENTO"), 72);
    place(slide(id::portaMode, "PORTAMENTO", {"ON", "OFF", "AUTO"}), 70);
    place(slide(id::transpose, "TRANSPOSE", {"L", "M", "H"}), 66);
    place(knob(id::tune, "TUNE"), 72);
    endSection();

    beginSection("BENDER");
    place(fader(id::bendVco, "VCO"), kFader);
    place(fader(id::bendVcf, "VCF"), kFader);
    place(fader(id::lfoMod, "LFO MOD"), kFader);
    endSection();

    beginSection("SEQUENCER");
    place(std::make_unique<LampButton>(state, id::seqMode, "LOAD", LampButton::Kind::Choice, 1), 64);
    place(std::make_unique<LampButton>(state, id::seqMode, "PLAY", LampButton::Kind::Choice, 2), 64);
    endSection();
    stepsArea_ = sections_.back().bounds.withTrimmedTop(kHeader + 96).reduced(6, 4);

    beginSection("ARPEGGIO");
    place(std::make_unique<LampButton>(state, id::arpMode, "UP", LampButton::Kind::Choice, 1), 64);
    place(std::make_unique<LampButton>(state, id::arpMode, "U&D", LampButton::Kind::Choice, 2), 64);
    place(std::make_unique<LampButton>(state, id::arpMode, "DOWN", LampButton::Kind::Choice, 3), 64);
    endSection();

    beginSection("HOLD / KEY TRANSPOSE");
    place(std::make_unique<LampButton>(state, id::hold, "HOLD", LampButton::Kind::Toggle, 1, "LEGATO"), 78);
    keyTransposeButton_ = place(std::make_unique<LampButton>(state, id::keyTranspose, "KEY TRANSPOSE", LampButton::Kind::Momentary, 1, "REST"), 92);
    keyTransposeButton_->lamp = [this] { return keyShift_ != 0; };
    endSection();
    keyShiftArea_ = sections_.back().bounds.withTrimmedTop(kHeader + 96).reduced(6, 4);

    // EXT CLK IN: the host's tempo instead of a plug in the jack
    beginSection("CLOCK");
    const int clockX = cursorX_;
    endSection(kWidth - kMargin - cursorX_ - kPad);
    const int clockWidth = sections_.back().bounds.getRight() - kPad - clockX;
    clockSource_.addItemList({"LFO (internal)", "Host tempo"}, 1);
    clockDivision_.addItemList({"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, 1);
    clockSource_.setBounds(clockX, kLowerY + kHeader + 22, clockWidth, 26);
    clockDivision_.setBounds(clockX, kLowerY + kHeader + 76, clockWidth, 26);
    addAndMakeVisible(clockSource_);
    addAndMakeVisible(clockDivision_);
    clockSourceAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, id::clockSource, clockSource_);
    clockDivisionAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, id::clockDivision, clockDivision_);

    // ---- The 32 keys, F to C
    keyboard_.setAvailableRange(sh1010::cal::kLowestKey, sh1010::cal::kLowestKey + sh1010::cal::kKeyCount - 1);
    keyboard_.setBounds(kMargin, kKeyboardY, kWidth - 2 * kMargin, kKeyboardHeight);
    keyboard_.setKeyWidth(static_cast<float>(keyboard_.getWidth()) / 19.0f); // 19 white keys
    keyboard_.setOctaveForMiddleC(4);
    keyboard_.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, colour::accent.withAlpha(0.7f));
    keyboard_.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colour::accent.withAlpha(0.25f));
    addAndMakeVisible(keyboard_);

    loadPatch_.setTooltip("Load a patch file of the Roland SH-01A (.PRM)");
    loadPatch_.setBounds(kWidth - kMargin - 300, 12, 104, 24);
    loadPatch_.onClick = [this] { loadPatch(); };
    addAndMakeVisible(loadPatch_);

    setSize(kWidth, kHeight);
    startTimerHz(30);
}

DonaldSH1010Editor::~DonaldSH1010Editor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void DonaldSH1010Editor::beginRow(int y, int bodyHeight) {
    rowY_ = y;
    rowBody_ = bodyHeight;
    cursorX_ = kMargin;
}

void DonaldSH1010Editor::beginSection(const juce::String& title) {
    sectionTitle_ = title;
    sectionX_ = cursorX_;
    cursorX_ += kPad;
}

void DonaldSH1010Editor::endSection(int extraWidth) {
    cursorX_ += kPad + juce::jmax(0, extraWidth);
    sections_.push_back({sectionTitle_, {sectionX_, rowY_, cursorX_ - sectionX_, kHeader + rowBody_}});
    cursorX_ += kSectionGap;
}

template <typename Control>
Control* DonaldSH1010Editor::place(std::unique_ptr<Control> control, int width) {
    Control* raw = control.get();
    raw->setBounds(cursorX_, rowY_ + kHeader + 4, width, rowBody_ - 8);
    addAndMakeVisible(*raw);
    controls_.push_back(std::move(control));
    cursorX_ += width;
    return raw;
}

void DonaldSH1010Editor::loadPatch() {
    patchChooser_ = std::make_unique<juce::FileChooser>("Load an SH-01A patch", juce::File(), "*.PRM;*.prm");
    patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& chooser) {
                                   const auto file = chooser.getResult();
                                   if (!file.existsAsFile()) return; // cancelled
                                   const auto patch = sh1010plug::parseSh01aPatch(file.loadFileAsString());
                                   if (!patch.valid()) {
                                       juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Load patch",
                                                                              file.getFileName() + " is not a patch of the SH-01A.");
                                       return;
                                   }
                                   sh1010plug::applyPatch(patch, processor_.apvts);
                                   if (!patch.notes.isEmpty())
                                       juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, file.getFileName(),
                                                                              patch.notes.joinIntoString("\n"));
                               });
}

void DonaldSH1010Editor::paint(juce::Graphics& g) {
    g.fillAll(colour::panel);

    // the name plate
    g.setColour(colour::accent);
    g.fillRect(kMargin, 14, 6, 20);
    g.setColour(colour::ink);
    g.setFont(panelFont(22.0f, true));
    g.drawText("DONALD SH-1010", kMargin + 14, 10, 300, 28, juce::Justification::centredLeft);
    g.setFont(panelFont(12.0f, true));
    g.drawText("MONOPHONIC SYNTHESIZER", getWidth() - kMargin - 190, 10, 190, 28, juce::Justification::centredRight);

    for (const auto& section : sections_) {
        g.setColour(colour::panelDark);
        g.fillRoundedRectangle(section.bounds.toFloat(), 3.0f);
        g.setColour(colour::header);
        g.fillRoundedRectangle(section.bounds.withHeight(kHeader).toFloat(), 3.0f);
        g.setColour(colour::legend);
        g.setFont(panelFont(12.5f, true));
        g.drawText(section.title, section.bounds.withHeight(kHeader).reduced(8, 0), juce::Justification::centredLeft);
    }

    drawLamp(g, clockLampArea_, clockLamp_);
    drawLamp(g, gateLampArea_, gateLamp_);

    g.setColour(colour::ink);
    g.setFont(panelFont(12.0f, true));
    g.drawText(juce::String(steps_) + " / " + juce::String(sh1010::Cpu::kMaxSteps) + " STEPS", stepsArea_, juce::Justification::centred);
    const juce::String shift = keyShift_ == 0 ? juce::String("KEY OF C") : "KEY " + juce::String(keyShift_ > 0 ? "+" : "") + juce::String(keyShift_);
    g.drawText(shift, keyShiftArea_, juce::Justification::centred);

    g.setFont(panelFont(11.0f, true));
    g.drawText("SOURCE (EXT CLK IN)", clockSource_.getBounds().translated(0, -18).withHeight(16), juce::Justification::centredLeft);
    g.drawText("STEP", clockDivision_.getBounds().translated(0, -18).withHeight(16), juce::Justification::centredLeft);
}

void DonaldSH1010Editor::timerCallback() {
    const bool clock = processor_.clockLamp();
    const bool gate = processor_.gateLamp();
    const int steps = processor_.sequenceLength();
    const int keyShift = processor_.keyShift();
    if (clock != clockLamp_) {
        clockLamp_ = clock;
        repaint(clockLampArea_.expanded(4));
    }
    if (gate != gateLamp_) {
        gateLamp_ = gate;
        repaint(gateLampArea_.expanded(4));
    }
    if (steps != steps_) {
        steps_ = steps;
        repaint(stepsArea_);
    }
    if (keyShift != keyShift_) {
        keyShift_ = keyShift;
        repaint(keyShiftArea_);
        if (keyTransposeButton_ != nullptr) keyTransposeButton_->repaint();
    }
}
