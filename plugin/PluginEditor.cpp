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
constexpr int kStripHeight = 188;
constexpr int kUpperY = kTitleHeight + kStripHeight;
constexpr int kLowerY = kUpperY + kHeader + kUpperBody + 10;
constexpr int kStepsY = kLowerY + kHeader + kLowerBody + 10;
constexpr int kKeyboardY = kStepsY + sh1010plug::StepEditor::kHeight + 10;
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
    : AudioProcessorEditor(&p), processor_(p), keyboard_(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), stepEditor_(p) {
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
    place(slide(id::lfoWave, "WAVE FORM", {"TRI", "SQUARE", "RANDOM", "NOISE", "SAW", "REV SAW"}), 80);
    endSection();
    clockLampArea_ = juce::Rectangle<int>(9, 9).withCentre({sections_.back().bounds.getRight() - 14, kUpperY + kHeader / 2});

    beginSection("VCO");
    place(fader(id::vcoMod, "MOD"), kFader);
    place(slide(id::vcoRange, "RANGE", {"64'", "32'", "16'", "8'", "4'", "2'"}), 54);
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
    clockSource_.addItemList({"LFO (as the SH-101)", "Host tempo", "TEMPO (own)"}, 1);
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
    stepEditor_.setBounds(kMargin, kStepsY, kWidth - 2 * kMargin, sh1010plug::StepEditor::kHeight);
    addAndMakeVisible(stepEditor_);

    buildStrip();

    loadPatch_.setTooltip("Load a patch or pattern file of the Roland SH-01A (.PRM)");
    loadPatch_.setBounds(kWidth - kMargin - 300, 12, 104, 24);
    loadPatch_.onClick = [this] { loadPatch(); };
    loadTuning_.setTooltip("Microtuning: load a scale file of the Scala format (.scl), or return to equal temperament");
    loadTuning_.setBounds(kWidth - kMargin - 520, 12, 210, 24);
    loadTuning_.onClick = [this] { chooseTuning(); };
    addAndMakeVisible(loadTuning_);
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

void DonaldSH1010Editor::buildStrip() {
    auto& state = processor_.apvts;
    int x = kMargin;
    int y = kTitleHeight + 4;
    const int height = 26;
    const auto label = [&](const juce::String& text, int width) {
        stripLabels_.push_back({{x, y, width, height}, text});
        x += width;
    };
    const auto put = [&](juce::Component& component, int width) {
        component.setBounds(x, y, width, height);
        addAndMakeVisible(component);
        x += width + 6;
    };
    const auto combo = [&](juce::ComboBox& box, const char* paramId, const juce::StringArray& items, int width) {
        box.addItemList(items, 1);
        put(box, width);
        comboAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, paramId, box));
    };
    const auto toggle = [&](juce::ToggleButton& button, const char* paramId, int width) {
        button.setColour(juce::ToggleButton::textColourId, colour::ink);
        button.setColour(juce::ToggleButton::tickColourId, colour::ink);
        button.setColour(juce::ToggleButton::tickDisabledColourId, colour::ink.withAlpha(0.5f));
        put(button, width);
        buttonAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, paramId, button));
    };
    const auto number = [&](juce::Slider& slider, const char* paramId, int width) {
        slider.setSliderStyle(juce::Slider::IncDecButtons);
        slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, width - 30, height);
        slider.setColour(juce::Slider::textBoxTextColourId, colour::legend);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, colour::header);
        slider.setColour(juce::Slider::textBoxOutlineColourId, colour::ink);
        put(slider, width);
        sliderAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, paramId, slider));
    };

    // ---- The memory: 8 banks of 8 patches and of 8 patterns
    juce::StringArray slots;
    for (int i = 0; i < DonaldSH1010Processor::kMemorySlots; ++i) slots.add(DonaldSH1010Processor::slotName(i));
    label("PATCH", 44);
    patchSlot_.addItemList(slots, 1);
    patchSlot_.setSelectedId(processor_.currentPatch() + 1, juce::dontSendNotification);
    patchSlot_.onChange = [this] { processor_.selectPatch(patchSlot_.getSelectedId() - 1); };
    put(patchSlot_, 62);
    writePatch_.setTooltip("Store the panel in the selected patch");
    writePatch_.onClick = [this] { processor_.writePatch(patchSlot_.getSelectedId() - 1); };
    put(writePatch_, 58);
    x += 4;
    label("PATTERN", 58);
    patternSlot_.addItemList(slots, 1);
    patternSlot_.setSelectedId(processor_.currentPattern() + 1, juce::dontSendNotification);
    patternSlot_.onChange = [this] { processor_.selectPattern(patternSlot_.getSelectedId() - 1); };
    put(patternSlot_, 62);
    writePattern_.setTooltip("Store the sequencer's steps in the selected pattern");
    writePattern_.onClick = [this] { processor_.writePattern(patternSlot_.getSelectedId() - 1); };
    put(writePattern_, 58);

    // ---- Beyond the SH-101
    x += 6;
    label("ASSIGN", 50);
    combo(assignMode_, id::assignMode, {"MONO", "UNISON", "POLY", "CHORD"}, 84);
    x += 2;
    label("CHORD", 48);
    static constexpr const char* chordIds[] = {id::chord2, id::chord3, id::chord4};
    static constexpr const char* shiftIds[] = {id::chordShift2, id::chordShift3, id::chordShift4};
    for (size_t i = 0; i < 3; ++i) {
        chordOn_[i].setButtonText(juce::String(static_cast<int>(i) + 2));
        chordOn_[i].setTooltip("Chord mode: voice " + juce::String(static_cast<int>(i) + 2) + " and its distance from the key in semitones");
        toggle(chordOn_[i], chordIds[i], 38);
        x -= 6;
        number(chordShift_[i], shiftIds[i], 58);
    }
    x += 8;
    toggle(lfoAdvanced_, id::lfoAdvanced, 76);
    toggle(noiseVariation_, id::noiseVariation, 90);
    label("VELOCITY", 58);
    combo(velocityCurve_, id::velocityCurve, {"FIXED", "LIGHT", "MEDIUM", "HEAVY"}, 82);
    label("A4", 22);
    number(masterTune_, id::masterTune, 84);
    jassert(x <= kWidth);

    // ---- The second row: after Softube's Model 82
    x = kMargin;
    y += height + 4;
    const auto bar = [&](const juce::String& text, int labelWidth, juce::Slider& slider, const char* paramId, const juce::String& tip) {
        label(text, labelWidth);
        slider.setSliderStyle(juce::Slider::LinearBar);
        slider.setColour(juce::Slider::textBoxTextColourId, colour::legend);
        slider.setTooltip(tip);
        put(slider, 70);
        sliderAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, paramId, slider));
        x += 6;
    };
    label("LFO SYNC", 62);
    lfoSync_.setTooltip("The LFO in step with the host's tempo: one cycle in this time. The RATE slider rests.");
    combo(lfoSync_, id::lfoSync, {"OFF", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16"}, 84);
    x += 6;
    label("TRIGGER", 56);
    triggerMode_.setTooltip("The modulation wheel: a switch as the SH-101's bender (ORIGINAL), or by degrees");
    combo(triggerMode_, id::triggerMode, {"ORIGINAL", "CONTINUOUS"}, 112);
    x += 6;
    bar("VEL > VCF", 64, amounts_[0], id::velToVcf, "How far the key velocity opens the filter");
    bar("VEL > VCA", 64, amounts_[1], id::velToVca, "How far the key velocity sets the level");
    bar("AT > VCF", 56, amounts_[2], id::atToVcf, "How far aftertouch opens the filter");
    bar("AT > VCA", 56, amounts_[3], id::atToVca, "How far aftertouch sets the level");
    bar("DRIVE", 42, amounts_[4], id::drive, "Overdrive after the VCA");
    bar("DOUBLING", 64, amounts_[5], id::doubling, "A second voice: beside the first up to 5, spread to the sides above");
    jassert(x <= kWidth);

    // ---- The third row: after the TAL BassLine 101
    x = kMargin;
    y += height + 4;
    label("FILTER FM", 66);
    static constexpr const char* fmIds[] = {id::fmPulse, id::fmSaw, id::fmSub, id::fmNoise};
    static constexpr const char* fmNames[] = {"PULSE", "SAW", "SUB", "NOISE"};
    static constexpr int fmWidths[] = {68, 58, 56, 68};
    for (size_t i = 0; i < 4; ++i) {
        fmSource_[i].setButtonText(fmNames[i]);
        fmSource_[i].setTooltip("This source of the VCO modulates the cutoff at audio rate, whatever its mixer slider says");
        toggle(fmSource_[i], fmIds[i], fmWidths[i]);
    }
    bar("AMOUNT", 54, fmAmount_, id::fmAmount, "Depth of the filter FM: two octaves each way at the top");
    x += 10;
    filter12_.setTooltip("The filter with 12 dB per octave instead of the SH-101's 24");
    toggle(filter12_, id::filter12, 66);
    x += 10;
    lfoInvert_.setTooltip("The LFO's waveform upside down");
    toggle(lfoInvert_, id::lfoInvert, 78);
    lfoKeyTrigger_.setTooltip("Every key restarts the LFO");
    toggle(lfoKeyTrigger_, id::lfoKeyTrigger, 110);
    vcoModSnap_.setTooltip("The depth of the VCO's MOD slider in whole semitones");
    toggle(vcoModSnap_, id::vcoModSnap, 92);
    envFull_.setTooltip("The ENV slider of the VCF sweeps 12.5 octaves instead of 8");
    toggle(envFull_, id::envFull, 88);
    bar("VEL > ENV", 64, velToEnv_, id::velToEnv, "How far the key velocity deepens the filter's envelope");
    jassert(x <= kWidth);

    // ---- The fourth row: voices, arpeggio and sequencer beyond the SH-101
    x = kMargin;
    y += height + 4;
    label("POLY VOICES", 82);
    polyVoices_.setTooltip("How many keys sound at once in poly mode");
    combo(polyVoices_, id::polyVoices, {"1", "2", "3", "4", "5", "6", "7", "8"}, 56);
    x += 6;
    label("UNISON", 54);
    unisonVoices_.setTooltip("How many voices the unison stacks");
    combo(unisonVoices_, id::unisonVoices, {"2", "3", "4", "5", "6", "7", "8"}, 56);
    bar("DETUNE", 52, unisonDetune_, id::unisonDetune, "How far the unison's voices are spread: 11 cents each way in the middle, 22 at the top");
    x += 6;
    label("ARP", 30);
    arpMode_.setTooltip("The arpeggio's order; RANDOM and AS PLAYED go beyond the three buttons");
    combo(arpMode_, id::arpMode, {"OFF", "UP", "U&D", "DOWN", "RANDOM", "AS PLAYED"}, 104);
    label("OCT", 30);
    arpOctaves_.setTooltip("The arpeggio walks over this many octaves");
    combo(arpOctaves_, id::arpOctaves, {"1", "2", "3", "4"}, 56);
    x += 6;
    bar("SHUFFLE", 58, shuffle_, id::shuffle, "Every second step of arpeggio and sequencer comes late, by up to half a step");
    bar("GATE", 38, gateLength_, id::gateLength, "How long a sequencer step sounds: half the step at 5 as in the SH-101, into the next at the top");
    x += 6;
    label("TEMPO", 46);
    tempo_.setTooltip("The tempo of arpeggio and sequencer in BPM, with the clock's SOURCE on TEMPO; STEP sets the note value");
    number(tempo_, id::tempo, 96);
    jassert(x <= kWidth);

    // ---- The fifth and sixth row: more to shape the sound with
    x = kMargin;
    y += height + 4;
    filterEnv_.setTooltip("The VCF follows an envelope of its own, with the four sliders beside; the panel's ENV keeps the VCA");
    toggle(filterEnv_, id::filterEnv, 100);
    bar("A", 14, more_[0], id::filterAttack, "Attack of the filter's envelope");
    bar("D", 14, more_[1], id::filterDecay, "Decay of the filter's envelope");
    bar("S", 14, more_[2], id::filterSustain, "Sustain of the filter's envelope");
    bar("R", 14, more_[3], id::filterRelease, "Release of the filter's envelope");
    x += 6;
    bar("HIGH PASS", 68, more_[4], id::highPass, "A high-pass after the VCA: off at the bottom, then 20 Hz to 2.5 kHz");
    bar("UNI WIDTH", 68, more_[5], id::unisonWidth, "The unison's voices spread between left and right (closes as DRIVE comes up)");
    label("CHORUS", 54);
    chorus_.setTooltip("A stereo chorus behind the voice");
    combo(chorus_, id::chorus, {"OFF", "I", "II", "I+II"}, 74);
    x += 6;
    mpe_.setTooltip("MPE: on the MIDI channels above the first, pitch bend (48 semitones), pressure and controller 74 belong to the single note");
    toggle(mpe_, id::mpe, 60);
    jassert(x <= kWidth);

    x = kMargin;
    y += height + 4;
    label("LFO 2", 44);
    bar("RATE", 36, more_[6], id::lfo2Rate, "Rate of the second LFO: 0.1 to 30 Hz, as the first");
    lfo2Wave_.setTooltip("Waveform of the second LFO");
    combo(lfo2Wave_, id::lfo2Wave, {"TRIANGLE", "SQUARE", "SAW", "RANDOM"}, 100);
    bar("VCO", 30, more_[7], id::lfo2Vco, "The second LFO on the pitch, up to an octave each way");
    bar("VCF", 30, more_[8], id::lfo2Vcf, "The second LFO on the cutoff, up to four octaves each way");
    bar("PW", 24, more_[9], id::lfo2Pw, "The second LFO on the pulse width");
    x += 6;
    label("DELAY", 46);
    bar("TIME", 34, more_[10], id::delayTime, "The delay time, 20 ms to 1.5 s; rests while SYNC is on");
    delaySync_.setTooltip("The delay time as a note value of the tempo (the own TEMPO, or the host's)");
    combo(delaySync_, id::delaySync, {"OFF", "1/4", "1/8.", "1/8", "1/8T", "1/16"}, 74);
    bar("FB", 22, more_[11], id::delayFeedback, "How much of the delay goes round again");
    bar("MIX", 30, more_[12], id::delayMix, "The level of the delay; off at the bottom");
    jassert(x <= kWidth);
    jassert(x <= kWidth);
}

void DonaldSH1010Editor::chooseTuning() {
    juce::PopupMenu menu;
    menu.addItem(1, "Load a scale (.scl) ...");
    menu.addItem(2, "Equal temperament", true, processor_.tuningName().isEmpty());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(loadTuning_), [this](int choice) {
        if (choice == 2) processor_.clearTuning();
        if (choice != 1) return;
        patchChooser_ = std::make_unique<juce::FileChooser>("Load a Scala scale", juce::File(), "*.scl;*.SCL");
        patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                   [this](const juce::FileChooser& chooser) {
                                       const auto file = chooser.getResult();
                                       if (!file.existsAsFile()) return; // cancelled
                                       if (!processor_.loadTuning(file.loadFileAsString(), file.getFileNameWithoutExtension()))
                                           juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Tuning",
                                                                                  file.getFileName() + " is not a scale of the Scala format.");
                                   });
    });
}

void DonaldSH1010Editor::loadPatch() {
    patchChooser_ = std::make_unique<juce::FileChooser>("Load an SH-01A patch or pattern", juce::File(), "*.PRM;*.prm");
    patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& chooser) {
                                   const auto file = chooser.getResult();
                                   if (!file.existsAsFile()) return; // cancelled
                                   const auto text = file.loadFileAsString();
                                   if (const auto patch = sh1010plug::parseSh01aPatch(text); patch.valid()) {
                                       sh1010plug::applyPatch(patch, processor_.apvts);
                                       return;
                                   }
                                   if (const auto pattern = sh1010plug::parseSh01aPattern(text); pattern.valid()) {
                                       DonaldSH1010Processor::Sequence sequence;
                                       sequence.length = static_cast<int>(pattern.steps.size());
                                       for (size_t i = 0; i < pattern.steps.size(); ++i) sequence.steps[i] = pattern.steps[i];
                                       processor_.setSequence(sequence);
                                       return;
                                   }
                                   juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Load file",
                                                                          file.getFileName() + " is neither a patch nor a pattern of the SH-01A.");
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
    g.setFont(panelFont(11.5f, true));
    for (const auto& [area, text] : stripLabels_) g.drawText(text, area, juce::Justification::centredLeft);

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
    if (const auto tuning = processor_.tuningName(); tuning != tuningShown_ || loadTuning_.getButtonText() == "TUNING") {
        tuningShown_ = tuning;
        loadTuning_.setButtonText("TUNING: " + (tuning.isEmpty() ? juce::String("EQUAL") : tuning.toUpperCase()));
    }
    // A program change or the host may have moved the memory's selection.
    if (const int patch = processor_.currentPatch() + 1; patch != patchSlot_.getSelectedId()) patchSlot_.setSelectedId(patch, juce::dontSendNotification);
    if (const int pattern = processor_.currentPattern() + 1; pattern != patternSlot_.getSelectedId())
        patternSlot_.setSelectedId(pattern, juce::dontSendNotification);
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
