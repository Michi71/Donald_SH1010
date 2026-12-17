// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

#include "FactoryPresets.h"

#include "MidiImport.h"
#include "PatchImport.h"
#include "Skin.h"

namespace {

using namespace sh1010plug;

// The text of a patch or a scale. These are small: a file of more than a megabyte is none of them, and is not
// read into memory to find that out.
juce::String smallFileText(const juce::File& file) { return file.getSize() <= 1024 * 1024 ? file.loadFileAsString() : juce::String(); }

constexpr int kWidth = 1348;
constexpr int kMargin = 14;
constexpr int kTitleHeight = 46;
constexpr int kHeader = 22;
constexpr int kSectionGap = 6;
constexpr int kPad = 8;
constexpr int kFader = 46;
constexpr int kKnob = 72;
constexpr int kButton = 64;
constexpr int kUpperBody = 214;
constexpr int kLowerBody = 150;
constexpr int kUpperY = kTitleHeight;
constexpr int kLowerY = kUpperY + kHeader + kUpperBody + 10;
constexpr int kTabsY = kLowerY + kHeader + kLowerBody + 10;
constexpr int kTabsHeight = 26;
constexpr int kLayerY = kTabsY + kTabsHeight + 6;
constexpr int kKeyWidth = 52;                     // a white key: 5.4 times as long as wide
constexpr int kWheelsWidth = 220;
constexpr int kZoneHeight = 280;                  // the keyboard alone: about as deep as on the instrument
constexpr int kLayerHeight = kHeader + kLowerBody; // a layer is a row like the controllers', with the keys below it
constexpr int kHeight = kLayerY + kZoneHeight + kMargin;

constexpr const char* kLayerNames[] = {"KEYBOARD", "SEQUENCER", "VOICE", "DYNAMICS", "MODULATION", "FILTER", "EFFECTS", "VCO 2 / WAVE", "MATRIX"};

template <typename Sections>
void drawSections(juce::Graphics& g, const Sections& sections) {
    for (const auto& section : sections) drawSection(g, section.bounds, kHeader, section.title);
}

} // namespace

void DonaldSH1010Panel::Layer::paint(juce::Graphics& g) { drawSections(g, sections); }

DonaldSH1010Panel::DonaldSH1010Panel(DonaldSH1010Processor& p)
    : processor_(p), keyboard_(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      bendWheel_(p.wheelBend, true, "BEND"), modWheel_(p.wheelMod, false, "MOD"), stepEditor_(p) {
    setLookAndFeel(&look_);
    auto& state = processor_.apvts;
    const auto fader = [&state](const char* paramId, const char* caption) { return std::make_unique<PanelSlider>(state, paramId, caption); };
    const auto knob = [&state](const char* paramId, const char* caption) {
        return std::make_unique<PanelSlider>(state, paramId, caption, PanelSlider::Kind::Knob);
    };
    const auto slide = [&state](const char* paramId, const char* caption, const juce::StringArray& positions) {
        return std::make_unique<SlideSwitch>(state, paramId, caption, positions);
    };
    const auto lamp = [&state](const char* paramId, const char* caption, LampButton::Kind kind, int index = 1, const char* second = "") {
        return std::make_unique<LampButton>(state, paramId, caption, kind, index, second);
    };

    // ---- The synthesizer, left to right
    beginRow(*this, sections_, kUpperY, kUpperBody);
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
    endSection(rest());
    gateLampArea_ = juce::Rectangle<int>(9, 9).withCentre({sections_.back().bounds.getRight() - 14, kUpperY + kHeader / 2});

    // ---- Controllers and function buttons
    beginRow(*this, sections_, kLowerY, kLowerBody);
    beginSection("CONTROLLERS");
    place(knob(id::volume, "VOLUME"), kKnob);
    place(knob(id::portaTime, "PORTAMENTO"), kKnob);
    place(slide(id::portaMode, "PORTAMENTO", {"ON", "OFF", "AUTO"}), 70);
    place(slide(id::transpose, "TRANSPOSE", {"L", "M", "H"}), 66);
    place(knob(id::tune, "TUNE"), kKnob);
    endSection();

    beginSection("BENDER");
    place(fader(id::bendVco, "VCO"), kFader);
    place(fader(id::bendVcf, "VCF"), kFader);
    place(fader(id::lfoMod, "LFO MOD"), kFader);
    endSection();

    beginSection("SEQUENCER");
    place(lamp(id::seqMode, "LOAD", LampButton::Kind::Choice, 1), kButton);
    place(lamp(id::seqMode, "PLAY", LampButton::Kind::Choice, 2), kButton);
    place(lamp(id::seqRecord, "REC", LampButton::Kind::Toggle), kButton); // while it plays, the keys are written into its steps
    endSection();
    stepsArea_ = sections_.back().bounds.withTrimmedTop(kHeader + 118).reduced(6, 4);

    beginSection("ARPEGGIO");
    place(lamp(id::arpMode, "UP", LampButton::Kind::Choice, 1), kButton);
    place(lamp(id::arpMode, "U&D", LampButton::Kind::Choice, 2), kButton);
    place(lamp(id::arpMode, "DOWN", LampButton::Kind::Choice, 3), kButton);
    place(lamp(id::arpMode, "RANDOM", LampButton::Kind::Choice, 4), kButton);
    place(lamp(id::arpMode, "AS PLAYED", LampButton::Kind::Choice, 5), kButton);
    cursorX_ += 18; // the switch stands apart from the row of buttons
    place(slide(id::arpOctaves, "OCTAVES", {"1", "2", "3", "4"}), 46);
    endSection();

    beginSection("HOLD / KEY TRANSPOSE");
    cursorX_ += (rest() - 2 * 78) / 2; // the two buttons in the middle of what is left of the row
    place(lamp(id::hold, "HOLD", LampButton::Kind::Toggle, 1, "LEGATO"), 78);
    keyTransposeButton_ = place(lamp(id::keyTranspose, "KEY TRANSPOSE", LampButton::Kind::Toggle, 1, "REST"), 78);
    // The lamp is lit while a transposition is set and blinks while the button waits for its key.
    const auto waiting = [this] { return processor_.apvts.getRawParameterValue(id::keyTranspose)->load() > 0.5f; };
    keyTransposeButton_->lamp = [this, waiting] { return waiting() ? (juce::Time::getMillisecondCounter() / 250) % 2 == 0 : keyShift_ != 0; };
    // A click on the lit button takes the transposition away again (not while loading, where it is REST).
    keyTransposeButton_->onPress = [this, waiting] {
        const bool loading = juce::roundToInt(processor_.apvts.getRawParameterValue(id::seqMode)->load()) == 1;
        if (waiting() || loading || keyShift_ == 0) return false;
        processor_.clearKeyShift();
        return true;
    };
    endSection(rest());
    keyShiftArea_ = sections_.back().bounds.withTrimmedTop(kHeader + 118).reduced(6, 4);

    buildTitle();
    buildLayers();

    setSize(kWidth, kHeight);
    showLayer(processor_.editorLayer.load());
    about_.setTooltip("About Donald SH1010");
    about_.setTitle("About Donald SH1010");
    about_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    about_.onClick = [this] { showAbout(); };
    about_.setBounds(kMargin, 8, 250, 32);
    addAndMakeVisible(about_);
    addMouseListener(this, true); // the right clicks on the controls
    startTimerHz(30);
}

DonaldSH1010Panel::~DonaldSH1010Panel() {
    stopTimer();
    removeMouseListener(this);
    processor_.midiLearn().learn({}); // nobody is left to show that a parameter waits
    if (aboutBox_ != nullptr) aboutBox_->dismiss(); // it goes with the panel
    setLookAndFeel(nullptr);
}

void DonaldSH1010Panel::beginRow(juce::Component& parent, std::vector<Section>& sections, int y, int bodyHeight) {
    rowParent_ = &parent;
    rowSections_ = &sections;
    rowY_ = y;
    rowBody_ = bodyHeight;
    cursorX_ = &parent == this ? kMargin : 0;
}

void DonaldSH1010Panel::beginSection(const juce::String& title) {
    sectionTitle_ = title;
    sectionX_ = cursorX_;
    cursorX_ += kPad;
}

void DonaldSH1010Panel::endSection(int extraWidth) {
    cursorX_ += kPad + juce::jmax(0, extraWidth);
    rowSections_->push_back({sectionTitle_, {sectionX_, rowY_, cursorX_ - sectionX_, kHeader + rowBody_}});
    cursorX_ += kSectionGap;
}

int DonaldSH1010Panel::rest() const { return (rowParent_ == this ? kWidth - kMargin : kWidth - 2 * kMargin) - cursorX_ - kPad; }

template <typename Control>
Control* DonaldSH1010Panel::place(std::unique_ptr<Control> control, int width) {
    Control* raw = control.get();
    raw->setBounds(cursorX_, rowY_ + kHeader + 4, width, rowBody_ - 8);
    rowParent_->addAndMakeVisible(*raw);
    controls_.push_back(std::move(control));
    cursorX_ += width;
    return raw;
}

void DonaldSH1010Panel::buildTitle() {
    int x = kMargin + 250;
    const int y = 11, height = 24;
    const auto label = [&](const juce::String& text, int width) {
        titleLabels_.push_back({{x, y, width, height}, text});
        x += width;
    };
    const auto put = [&](juce::Component& component, int width) {
        component.setBounds(x, y, width, height);
        addAndMakeVisible(component);
        x += width + 6;
    };

    // The memory: 8 banks of 8 patches and of 8 patterns
    label("PATCH", 46);
    fillPatchList();
    patchSlot_.onChange = [this] { processor_.selectPatch(patchSlot_.getSelectedId() - 1); };
    put(patchSlot_, 200);
    writePatch_.setTooltip("Store the panel in the selected patch");
    writePatch_.onClick = [this] { processor_.writePatch(patchSlot_.getSelectedId() - 1); };
    put(writePatch_, 62);
    patchMenu_.setTooltip("Rename the patch, restore the factory patches, save or load a patch file");
    patchMenu_.onClick = [this] { showPatchMenu(); };
    put(patchMenu_, 56);
    x += 14;
    label("PATTERN", 60);
    // One bank to a column: in a single column the 64 slots are taller than the screen, the
    // list scrolls, and a click near its ends scrolls it instead of choosing the slot.
    for (int i = 0; i < DonaldSH1010Processor::kMemorySlots; ++i) {
        patternSlot_.addItem(DonaldSH1010Processor::slotName(i), i + 1);
        if (i % 8 == 7) patternSlot_.getRootMenu()->addColumnBreak();
    }
    patternSlot_.setSelectedId(processor_.currentPattern() + 1, juce::dontSendNotification);
    patternSlot_.onChange = [this] { processor_.selectPattern(patternSlot_.getSelectedId() - 1); };
    put(patternSlot_, 66);
    writePattern_.setTooltip("Store the sequencer's steps in the selected pattern");
    writePattern_.onClick = [this] { processor_.writePattern(patternSlot_.getSelectedId() - 1); };
    put(writePattern_, 62);

    // The history of the sound, and the two versions to compare
    x += 10;
    undo_.setTooltip("Undo the last change of the sound (Cmd/Ctrl+Z)");
    undo_.onClick = [this] { processor_.undo(); };
    put(undo_, 52);
    redo_.setTooltip("Redo what was undone (Cmd/Ctrl+Shift+Z)");
    redo_.onClick = [this] { processor_.redo(); };
    put(redo_, 52);
    x += 4;
    for (auto* side : {&sideA_, &sideB_}) {
        const int index = side == &sideA_ ? 0 : 1;
        side->setTooltip("Compare two versions of the patch: " + juce::String(index == 0 ? "A" : "B")
                         + ". MENU copies the panel into the other one.");
        side->setColour(juce::TextButton::buttonOnColourId, colour::accent);
        side->onClick = [this, index] { processor_.compare(index); };
        put(*side, 28);
    }

    loadPatch_.setTooltip("Load a patch or pattern file of the Roland SH-01A (.PRM), or a MIDI file onto the sequencer's steps");
    loadPatch_.setBounds(kWidth - kMargin - 104, y, 104, height);
    loadPatch_.onClick = [this] { loadPatch(); };
    addAndMakeVisible(loadPatch_);
    loadTuning_.setTooltip("Microtuning: load a scale file of the Scala format (.scl), or return to equal temperament");
    loadTuning_.setBounds(kWidth - kMargin - 104 - 8 - 166, y, 166, height);
    loadTuning_.onClick = [this] { chooseTuning(); };
    addAndMakeVisible(loadTuning_);
}

void DonaldSH1010Panel::buildLayers() {
    auto& state = processor_.apvts;
    const auto fader = [&state](const char* paramId, const char* caption) { return std::make_unique<PanelSlider>(state, paramId, caption); };
    const auto knob = [&state](const char* paramId, const char* caption, bool showValue = false) {
        return std::make_unique<PanelSlider>(state, paramId, caption, PanelSlider::Kind::Knob, showValue);
    };
    const auto slide = [&state](const char* paramId, const char* caption, const juce::StringArray& positions) {
        return std::make_unique<SlideSwitch>(state, paramId, caption, positions);
    };
    const auto toggle = [&state](const char* paramId, const char* caption) {
        return std::make_unique<LampButton>(state, paramId, caption, LampButton::Kind::Toggle);
    };
    const auto number = [&state](const char* paramId, const char* caption) { return std::make_unique<NumberBox>(state, paramId, caption); };

    // The buttons that bring a layer up
    const int tabWidth = (kWidth - 2 * kMargin - (kLayers - 1) * 4) / kLayers;
    for (int i = 0; i < kLayers; ++i) {
        auto& button = layerButtons_[static_cast<size_t>(i)];
        button.setButtonText(kLayerNames[i]);
        button.setClickingTogglesState(true);
        button.setRadioGroupId(1);
        button.setColour(juce::TextButton::buttonColourId, colour::header);
        button.setColour(juce::TextButton::buttonOnColourId, colour::accent);
        button.setColour(juce::TextButton::textColourOffId, colour::legend);
        button.setColour(juce::TextButton::textColourOnId, colour::legend);
        button.setBounds(kMargin + i * (tabWidth + 4), kTabsY, tabWidth, kTabsHeight);
        button.onClick = [this, i] { showLayer(i); };
        addAndMakeVisible(button);
        auto& layer = layers_[static_cast<size_t>(i)];
        layer.setBounds(kMargin, kLayerY, kWidth - 2 * kMargin, kLayerHeight);
        addChildComponent(layer);
    }

    // ---- 0: the 32 keys, F to C
    keyboard_.setAvailableRange(sh1010::cal::kLowestKey, sh1010::cal::kLowestKey + sh1010::cal::kKeyCount - 1);
    keyboard_.setKeyWidth(static_cast<float>(kKeyWidth)); // 19 white keys
    keyboard_.setOctaveForMiddleC(4);
    keyboard_.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, colour::accent.withAlpha(0.7f));
    keyboard_.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colour::accent.withAlpha(0.25f));
    addAndMakeVisible(keyboard_);
    addAndMakeVisible(bendWheel_);
    addAndMakeVisible(modWheel_);

    // ---- 1: the clock and the steps
    beginRow(layers_[1], layers_[1].sections, 0, kLowerBody);
    beginSection("CLOCK");
    place(slide(id::clockSource, "SOURCE", {"LFO", "HOST", "TEMPO"}), 76);
    place(slide(id::clockDivision, "STEP", {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}), 66);
    place(number(id::tempo, "TEMPO"), 100);
    place(knob(id::shuffle, "SHUFFLE"), kKnob);
    place(knob(id::gateLength, "GATE"), kKnob);
    place(toggle(id::midiOut, "MIDI OUT"), kButton); // the notes of sequencer and arpeggio go to the host
    endSection();
    beginSection("STEPS");
    const int stepsX = cursorX_;
    endSection(rest());
    stepEditor_.setBounds(stepsX, kHeader + (kLowerBody - StepEditor::kHeight) / 2, layers_[1].sections.back().bounds.getRight() - kPad - stepsX,
                          StepEditor::kHeight);
    layers_[1].addAndMakeVisible(stepEditor_);

    // ---- 2: the voices
    beginRow(layers_[2], layers_[2].sections, 0, kLowerBody);
    beginSection("ASSIGN");
    place(slide(id::assignMode, "MODE", {"MONO", "UNISON", "POLY", "CHORD"}), 90);
    endSection();
    beginSection("UNISON");
    place(knob(id::unisonVoices, "VOICES", true), kKnob);
    place(knob(id::unisonDetune, "DETUNE"), kKnob);
    place(knob(id::unisonWidth, "WIDTH"), kKnob);
    endSection();
    beginSection("POLY");
    place(knob(id::polyVoices, "VOICES", true), kKnob);
    endSection();
    beginSection("ANALOG");
    place(knob(id::drift, "DRIFT"), kKnob);
    endSection();
    beginSection("CHORD");
    static constexpr const char* chordOn[] = {id::chord2, id::chord3, id::chord4};
    static constexpr const char* chordShift[] = {id::chordShift2, id::chordShift3, id::chordShift4};
    static constexpr const char* chordName[] = {"VOICE 2", "VOICE 3", "VOICE 4"};
    for (int i = 0; i < 3; ++i) {
        place(toggle(chordOn[i], chordName[i]), kButton);
        place(knob(chordShift[i], "SHIFT", true), kKnob);
    }
    endSection();
    beginSection("QUALITY");
    place(slide(id::quality, "OVERSAMPLING", {"NORMAL", "HQ", "HQ OFFLINE"}), 110);
    endSection();
    beginSection("MASTER TUNE");
    place(number(id::masterTune, "A4"), 110);
    endSection(rest());

    // ---- 3: velocity, aftertouch, the wheel
    beginRow(layers_[3], layers_[3].sections, 0, kLowerBody);
    beginSection("VELOCITY");
    place(slide(id::velocityCurve, "CURVE", {"FIXED", "LIGHT", "MEDIUM", "HEAVY"}), 90);
    place(fader(id::velToVcf, "VCF"), kFader);
    place(fader(id::velToVca, "VCA"), kFader);
    place(fader(id::velToEnv, "VCF ENV"), kFader + 8);
    endSection();
    beginSection("AFTERTOUCH");
    place(fader(id::atToVcf, "VCF"), kFader + 10);
    place(fader(id::atToVca, "VCA"), kFader + 10);
    endSection();
    beginSection("MOD WHEEL");
    place(slide(id::triggerMode, "LFO MOD", {"SWITCH", "CONTINUOUS"}), 116);
    endSection();
    beginSection("MPE");
    place(toggle(id::mpe, "PER NOTE"), kButton + 10);
    endSection(rest());

    // ---- 4: more of the modulator, and a second one
    beginRow(layers_[4], layers_[4].sections, 0, kLowerBody);
    beginSection("LFO");
    place(knob(id::lfoSync, "TEMPO SYNC", true), kKnob + 14);
    place(toggle(id::lfoAdvanced, "FAST"), kButton);
    place(toggle(id::lfoInvert, "INVERT"), kButton);
    place(toggle(id::lfoKeyTrigger, "KEY TRIG"), kButton);
    endSection();
    beginSection("VCO MOD");
    place(toggle(id::vcoModSnap, "SEMITONES"), kButton + 14);
    endSection();
    beginSection("LFO 2");
    place(fader(id::lfo2Rate, "RATE"), kFader);
    place(slide(id::lfo2Wave, "WAVE FORM", {"TRI", "SQUARE", "SAW", "RANDOM"}), 84);
    place(fader(id::lfo2Vco, "VCO"), kFader);
    place(fader(id::lfo2Vcf, "VCF"), kFader);
    place(fader(id::lfo2Pw, "PULSE\nWIDTH"), kFader);
    endSection();
    beginSection("NOISE");
    place(toggle(id::noiseVariation, "VARIATION"), kButton + 10);
    endSection(rest());

    // ---- 5: more of the filter
    beginRow(layers_[5], layers_[5].sections, 0, kLowerBody);
    beginSection("FILTER FM");
    place(toggle(id::fmPulse, "PULSE"), kButton);
    place(toggle(id::fmSaw, "SAW"), kButton);
    place(toggle(id::fmSub, "SUB OSC"), kButton);
    place(toggle(id::fmNoise, "NOISE"), kButton);
    place(fader(id::fmAmount, "AMOUNT"), kFader + 8);
    endSection();
    beginSection("TYPE / SLOPE");
    place(slide(id::filterType, "TYPE", {"LOW", "BAND", "HIGH", "NOTCH"}), 84);
    place(toggle(id::filter12, "12 dB"), kButton);
    endSection();
    beginSection("STAGES");
    place(knob(id::vcfSaturation, "SATURATE"), kKnob + 10);
    endSection();
    beginSection("HIGH PASS");
    place(fader(id::highPass, "FREQ"), kFader + 30);
    endSection();
    beginSection("FILTER ENVELOPE");
    place(toggle(id::filterEnv, "OWN ENV"), kButton);
    place(toggle(id::envFull, "FULL RANGE"), kButton + 10);
    place(fader(id::filterAttack, "A"), kFader);
    place(fader(id::filterDecay, "D"), kFader);
    place(fader(id::filterSustain, "S"), kFader);
    place(fader(id::filterRelease, "R"), kFader);
    endSection(rest());

    // ---- 6: behind the voice. A full row: its knobs are a little narrower than elsewhere.
    constexpr int kFxKnob = kKnob - 8;
    beginRow(layers_[6], layers_[6].sections, 0, kLowerBody);
    beginSection("DRIVE / DOUBLING");
    place(knob(id::drive, "DRIVE"), kKnob);
    place(knob(id::doubling, "DOUBLING"), kKnob);
    endSection();
    beginSection("PHASER / FLANGER");
    place(slide(id::modFx, "MODE", {"OFF", "PHASER", "FLANGER"}), 96);
    place(knob(id::modFxRate, "RATE"), kFxKnob);
    place(knob(id::modFxDepth, "DEPTH"), kFxKnob);
    place(knob(id::modFxFeedback, "FEEDBACK"), kFxKnob);
    endSection();
    beginSection("CHORUS / ENSEMBLE");
    place(slide(id::chorus, "MODE", {"OFF", "I", "II", "I+II", "ENSEMBLE"}), 130);
    endSection();
    beginSection("DELAY");
    place(knob(id::delayTime, "TIME"), kFxKnob);
    place(slide(id::delaySync, "SYNC", {"OFF", "1/4", "1/8.", "1/8", "1/8T", "1/16"}), 70);
    place(knob(id::delayFeedback, "FEEDBACK"), kFxKnob);
    place(knob(id::delayMix, "MIX"), kFxKnob);
    place(knob(id::delayTape, "TAPE"), kFxKnob);
    place(toggle(id::delayPingPong, "PING PONG"), kButton);
    endSection();
    beginSection("REVERB");
    place(knob(id::reverbPreDelay, "PRE-DELAY"), kFxKnob);
    place(knob(id::reverbDecay, "DECAY"), kFxKnob);
    place(knob(id::reverbDamp, "DAMP"), kFxKnob);
    place(knob(id::reverbMix, "MIX"), kFxKnob);
    endSection(rest());

    // ---- 7: the second oscillator and the envelope of the matrix
    beginRow(layers_[7], layers_[7].sections, 0, kLowerBody);
    beginSection("VCO 2");
    place(slide(id::vco2Wave, "WAVE", {"SAW", "SQUARE", "SINE"}), 84);
    place(knob(id::vco2Interval, "INTERVAL", true), kKnob);
    place(knob(id::vco2Fine, "FINE", true), kKnob);
    place(toggle(id::vco2Sync, "SYNC"), kButton);
    place(knob(id::vco2Fm, "FM"), kKnob);
    place(knob(id::vco2FmEnv, "FM ENV"), kKnob);
    endSection();
    beginSection("SOURCE MIXER");
    place(fader(id::vco2Level, "VCO 2"), kFader + 10);
    place(fader(id::ringLevel, "RING"), kFader + 10);
    place(fader(id::waveLevel, "WAVE"), kFader + 10);
    endSection();
    beginSection("WAVE OSCILLATOR");
    place(slide(id::waveSet, "SET", {"HARMONIC", "FORMANT", "HOLLOW", "DIGITAL"}), 100);
    place(knob(id::wavePosition, "POSITION"), kKnob);
    place(knob(id::waveOctave, "OCTAVE", true), kKnob);
    endSection(rest());

    // ---- 8: four rows from a source to a destination
    beginRow(layers_[8], layers_[8].sections, 0, kLowerBody);
    static constexpr const char* rows[4][3] = {{id::mod1Source, id::mod1Dest, id::mod1Amount}, {id::mod2Source, id::mod2Dest, id::mod2Amount},
                                               {id::mod3Source, id::mod3Dest, id::mod3Amount}, {id::mod4Source, id::mod4Dest, id::mod4Amount}};
    for (int row = 0; row < 4; ++row) {
        beginSection("ROW " + juce::String(row + 1));
        place(std::make_unique<ChoiceStack>(state, std::initializer_list<ChoiceStack::Entry>{{rows[row][0], "SOURCE"}, {rows[row][1], "DESTINATION"}}), 150);
        place(knob(rows[row][2], "AMOUNT", true), kKnob);
        endSection();
    }
    beginSection("ENVELOPE 3");
    place(fader(id::env3Attack, "A"), kFader);
    place(fader(id::env3Decay, "D"), kFader);
    place(fader(id::env3Sustain, "S"), kFader);
    place(fader(id::env3Release, "R"), kFader);
    endSection(rest());
}

void DonaldSH1010Panel::fillPatchList() {
    memoryRevision_ = processor_.memoryRevision();
    patchSlot_.clear(juce::dontSendNotification);
    // Two banks to a column, so that the list fits on the screen and never scrolls: a scrolling
    // list takes a click near its ends as a scroll and does not load the patch under the mouse.
    for (int i = 0; i < DonaldSH1010Processor::kMemorySlots; ++i) {
        if (i % 16 == 8) patchSlot_.addSeparator();
        patchSlot_.addItem(processor_.slotLabel(i), i + 1);
        if (i % 16 == 15) patchSlot_.getRootMenu()->addColumnBreak();
    }
    patchSlot_.setSelectedId(processor_.currentPatch() + 1, juce::dontSendNotification);
}

void DonaldSH1010Panel::showLayer(int index) {
    index = juce::jlimit(0, kLayers - 1, index);
    processor_.editorLayer.store(index);
    for (int i = 0; i < kLayers; ++i) {
        layers_[static_cast<size_t>(i)].setVisible(i == index);
        layerButtons_[static_cast<size_t>(i)].setToggleState(i == index, juce::dontSendNotification);
    }
    // The keys stay: alone they fill the zone, under a layer they are shorter.
    const int top = index == 0 ? kLayerY : kLayerY + kLayerHeight + 6;
    const int height = kLayerY + kZoneHeight - top;
    // The wheels to its left, the keys, and a strip of the panel to their right.
    const auto old = wheelArea_.getUnion(cheekArea_);
    wheelArea_ = {kMargin, top, kWheelsWidth, height};
    keyboard_.setBounds(wheelArea_.getRight() + kSectionGap, top, 19 * kKeyWidth, height);
    cheekArea_ = {keyboard_.getRight() + kSectionGap, top, kWidth - kMargin - keyboard_.getRight() - kSectionGap, height};
    const auto wheels = wheelArea_.withTrimmedTop(kHeader).reduced(0, 4);
    bendWheel_.setBounds(wheels.withWidth(60).withCentre({wheels.getCentreX() - 44, wheels.getCentreY()}));
    modWheel_.setBounds(wheels.withWidth(60).withCentre({wheels.getCentreX() + 44, wheels.getCentreY()}));
    repaint(old.getUnion(wheelArea_).getUnion(cheekArea_));
}

void DonaldSH1010Panel::chooseTuning() {
    juce::PopupMenu menu;
    menu.addItem(1, "Load a scale (.scl) ...");
    menu.addItem(2, "Equal temperament", true, processor_.tuningName().isEmpty() && !processor_.mtsSysExTuning());
    if (processor_.mtsConnected()) {
        menu.addSeparator();
        menu.addItem(3, "Tuned by MTS-ESP: " + processor_.mtsScaleName(), false, true);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(loadTuning_), [this](int choice) {
        if (choice == 2) processor_.clearTuning();
        if (choice != 1) return;
        patchChooser_ = std::make_unique<juce::FileChooser>("Load a Scala scale", juce::File(), "*.scl;*.SCL");
        patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                   [this](const juce::FileChooser& chooser) {
                                       const auto file = chooser.getResult();
                                       if (!file.existsAsFile()) return; // cancelled
                                       if (!processor_.loadTuning(smallFileText(file), file.getFileNameWithoutExtension()))
                                           juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Tuning",
                                                                                  file.getFileName() + " is not a scale of the Scala format.");
                                   });
    });
}

void DonaldSH1010Panel::showPatchMenu() {
    const int slot = patchSlot_.getSelectedId() - 1;
    juce::PopupMenu menu;
    menu.addItem(1, "Rename " + DonaldSH1010Processor::slotName(slot) + " ...");
    menu.addItem(2, "Restore the factory patch of " + DonaldSH1010Processor::slotName(slot));
    menu.addItem(3, "Restore all factory patches ...");
    menu.addSeparator();
    // The categories: the selected patch's, and every patch by its category.
    const auto category = processor_.patchCategory(slot);
    juce::PopupMenu categories, byCategory;
    categories.addItem(100, "None", true, category.isEmpty());
    for (int i = 0; i < static_cast<int>(std::size(sh1010plug::kPatchCategories)); ++i) {
        const juce::String name = sh1010plug::kPatchCategories[i];
        categories.addItem(101 + i, name, true, category == name);
    }
    const int none = static_cast<int>(std::size(sh1010plug::kPatchCategories));
    for (int i = 0; i <= none; ++i) {
        const juce::String name = i < none ? juce::String(sh1010plug::kPatchCategories[i]) : juce::String();
        juce::PopupMenu patches;
        int count = 0;
        for (int index = 0; index < DonaldSH1010Processor::kMemorySlots; ++index)
            if (processor_.patchCategory(index) == name) {
                patches.addItem(1000 + index, processor_.slotLabel(index), true, index == slot);
                ++count;
            }
        if (count > 0) byCategory.addSubMenu((i < none ? name : juce::String("No category")) + " (" + juce::String(count) + ")", patches);
    }
    menu.addSubMenu("Category of " + DonaldSH1010Processor::slotName(slot), categories);
    menu.addSubMenu("Patches by category", byCategory);
    menu.addSeparator();
    menu.addItem(4, "Save the panel as a patch file ...");
    menu.addItem(5, "Load a patch file into " + DonaldSH1010Processor::slotName(slot) + " ...");
    menu.addSeparator();
    menu.addItem(6, juce::String("Copy the panel to ") + (processor_.compareSide() == 0 ? "B" : "A"));
    const juce::Component::SafePointer<DonaldSH1010Panel> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(patchMenu_), [this, safe, slot](int choice) {
        if (safe == nullptr) return;
        if (choice == 1) {
            auto* window = new juce::AlertWindow("Rename " + DonaldSH1010Processor::slotName(slot), {}, juce::MessageBoxIconType::NoIcon, this);
            window->addTextEditor("name", processor_.patchName(slot));
            window->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
            window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            window->enterModalState(true, juce::ModalCallbackFunction::create([safe, window, slot](int result) {
                                        if (result == 1 && safe != nullptr) safe->processor_.changeProgramName(slot, window->getTextEditorContents("name").substring(0, 40));
                                    }),
                                    true);
        } else if (choice == 2) {
            processor_.restoreFactoryPatch(slot);
        } else if (choice == 3) {
            auto* window = new juce::AlertWindow("Restore all factory patches", "All 64 patches are set back to the ones the instrument came with. Patches of your own are lost.",
                                                 juce::MessageBoxIconType::WarningIcon, this);
            window->addButton("Restore", 1);
            window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            window->enterModalState(true, juce::ModalCallbackFunction::create([safe](int result) {
                                        if (result == 1 && safe != nullptr) safe->processor_.restoreFactoryPatches();
                                    }),
                                    true);
        } else if (choice == 4) {
            const auto name = processor_.patchName(slot).isEmpty() ? DonaldSH1010Processor::slotName(slot) : processor_.patchName(slot);
            patchChooser_ = std::make_unique<juce::FileChooser>("Save the panel as a patch file", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(juce::File::createLegalFileName(name) + ".sh1010"), "*.sh1010");
            patchChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                       [this](const juce::FileChooser& chooser) {
                                           const auto file = chooser.getResult();
                                           if (file == juce::File()) return; // cancelled
                                           if (!file.withFileExtension("sh1010").replaceWithText(processor_.patchFileText()))
                                               juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Patch", file.getFileName() + " could not be written.");
                                       });
        } else if (choice >= 1000) {
            patchSlot_.setSelectedId(choice - 1000 + 1); // selects it
        } else if (choice >= 100) {
            processor_.setPatchCategory(slot, choice == 100 ? juce::String() : juce::String(sh1010plug::kPatchCategories[choice - 101]));
        } else if (choice == 6) {
            processor_.copyToOtherSide();
        } else if (choice == 5) {
            patchChooser_ = std::make_unique<juce::FileChooser>("Load a patch file", juce::File(), "*.sh1010");
            patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                       [this, slot](const juce::FileChooser& chooser) {
                                           const auto file = chooser.getResult();
                                           if (!file.existsAsFile()) return; // cancelled
                                           if (!processor_.loadPatchFileText(smallFileText(file), slot))
                                               juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Patch", file.getFileName() + " is not a patch file of this instrument.");
                                       });
        }
    });
}

void DonaldSH1010Panel::loadPatch() {
    patchChooser_ = std::make_unique<juce::FileChooser>("Load an SH-01A patch or pattern, or a MIDI file", juce::File(), "*.PRM;*.prm;*.mid;*.midi");
    patchChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& chooser) {
                                   const auto file = chooser.getResult();
                                   if (!file.existsAsFile()) return; // cancelled
                                   if (sh1010plug::isMidiFileName(file)) { // onto the sequencer's steps
                                       if (!stepEditor_.importMidiFile(file))
                                           juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Load file",
                                                                                  file.getFileName() + " has no notes the sequencer could take.");
                                       return;
                                   }
                                   const auto text = smallFileText(file);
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

void DonaldSH1010Panel::paint(juce::Graphics& g) {
    g.fillAll(colour::panel);
    skin::fillTiled(g, "panel", getLocalBounds().toFloat());

    // the name plate
    g.setColour(colour::accent);
    g.fillRect(kMargin, 14, 6, 20);
    if (learning_.isNotEmpty()) { // a parameter waits for a controller
        g.setFont(panelFont(12.0f, true));
        g.drawFittedText("MIDI LEARN: MOVE A CONTROLLER FOR " + learning_.toUpperCase(), kMargin + 14, 8, 230, 32, juce::Justification::centredLeft, 2);
    } else {
        g.setColour(colour::ink);
        g.setFont(panelFont(22.0f, true));
        g.drawText("DONALD SH1010", kMargin + 14, 10, 230, 28, juce::Justification::centredLeft);
    }
    g.setFont(panelFont(11.5f, true));
    for (const auto& [area, text] : titleLabels_) g.drawText(text, area, juce::Justification::centredLeft);

    drawSections(g, sections_);
    drawSection(g, wheelArea_, kHeader, "PITCH / MOD");
    drawSection(g, cheekArea_, 0, {});
    drawLamp(g, clockLampArea_.toFloat(), clockLamp_);
    drawLamp(g, gateLampArea_.toFloat(), gateLamp_);

    g.setColour(colour::ink);
    g.setFont(panelFont(12.0f, true));
    g.drawText(juce::String(steps_) + " / " + juce::String(sh1010::Cpu::kMaxSteps) + " STEPS", stepsArea_, juce::Justification::centred);
    const juce::String shift = keyShift_ == 0 ? juce::String("KEY OF C") : "KEY " + juce::String(keyShift_ > 0 ? "+" : "") + juce::String(keyShift_);
    g.drawText(shift, keyShiftArea_, juce::Justification::centred);
}

// ---- about and MIDI learn

namespace {
// Name, version, licence and credits (packaging/CREDITS.md in short), the links as buttons.
class AboutPanel final : public juce::Component {
  public:
    AboutPanel() {
        const auto link = [this](const char* text, const char* url) {
            auto& button = links_.emplace_back(std::make_unique<juce::HyperlinkButton>(text, juce::URL(url)));
            button->setFont(panelFont(13.0f, true), false, juce::Justification::centredLeft);
            button->setColour(juce::HyperlinkButton::textColourId, colour::lampOn);
            addAndMakeVisible(*button);
        };
        link("Project page", "https://github.com/Michi71/Donald_SH1010");
        link("JUCE", "https://juce.com");
        setSize(440, 388);
    }

    void paint(juce::Graphics& g) override {
        g.setColour(colour::accent);
        g.fillRect(24, 22, 6, 24);
        g.setFont(panelFont(28.0f, true));
        g.setColour(colour::legend);
        g.drawText("DONALD SH1010", 40, 16, 300, 36, juce::Justification::centredLeft);
        g.setFont(panelFont(10.5f, true));
        g.setColour(colour::legend.withAlpha(0.6f));
        g.drawText(juce::String(juce::CharPointer_UTF8("VIRTUAL-ANALOGUE SYNTHESIZER  \xc2\xb7  v")) + VERSION, 25, 56, 390, 14, juce::Justification::centredLeft);
        paragraph(g, "A monosynth of the early eighties and what came to it since: more voices, two more oscillators, "
                     "more filter types, a modulation matrix and effects.",
                  82, 34);
        heading(g, "LICENCE", 128);
        paragraph(g, juce::String(juce::CharPointer_UTF8("AGPL-3.0-or-later. \xc2\xa9 2026 Michi71. An independent project, not affiliated with or "
                                                         "endorsed by Roland Corporation.")),
                  146, 34);
        heading(g, "CREDITS", 192);
        paragraph(g, "Built with JUCE (AGPLv3), the CLAP and VST3 SDKs, clap-juce-extensions, Pamplejuce (MIT) "
                     "and ODDSound's MTS-ESP client (0BSD).",
                  210, 34);
        paragraph(g, "Fonts: Roboto Condensed by Google (Apache License 2.0), Roboto Mono by The Roboto Mono Project "
                     "Authors (SIL Open Font License 1.1).",
                  248, 34);
        heading(g, "MIDI LEARN", 294);
        paragraph(g, "Right click a fader, knob, switch or button, choose MIDI learn and move a controller.", 312, 34);
    }

    void resized() override {
        int x = 24;
        for (auto& button : links_) {
            button->setSize(10, 22);
            button->changeWidthToFitText();
            button->setTopLeftPosition(x, getHeight() - 32);
            x += button->getWidth() + 16;
        }
    }

  private:
    void heading(juce::Graphics& g, const juce::String& text, int y) {
        g.setColour(colour::lampOn);
        g.setFont(panelFont(10.5f, true));
        g.drawText(text, 24, y, 200, 12, juce::Justification::centredLeft);
    }
    void paragraph(juce::Graphics& g, const juce::String& text, int y, int height) {
        g.setColour(colour::legend);
        g.setFont(panelFont(13.0f));
        g.drawFittedText(text, juce::Rectangle<int>(24, y, getWidth() - 48, height), juce::Justification::topLeft, 4, 1.0f);
    }

    std::vector<std::unique_ptr<juce::HyperlinkButton>> links_;
};
} // namespace

void DonaldSH1010Panel::showAbout() {
    // Inside the editor: its look, and closed with it.
    if (aboutBox_ != nullptr) return;
    aboutBox_ = &juce::CallOutBox::launchAsynchronously(std::make_unique<AboutPanel>(), getLocalArea(&about_, about_.getLocalBounds()), this);
}

void DonaldSH1010Panel::mouseDown(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) return;
    // The control under the mouse, or the one it is a part of, carries its parameter's id.
    for (auto* component = event.eventComponent; component != nullptr && component != this; component = component->getParentComponent())
        if (const auto id = component->getComponentID(); id.isNotEmpty() && processor_.apvts.getParameter(id) != nullptr) {
            showMidiMenu(id, *component);
            return;
        }
    // On the bare panel: the size of the window.
    if (onSizeMenu && (event.eventComponent == this || dynamic_cast<Layer*>(event.eventComponent) != nullptr)) onSizeMenu();
}

void DonaldSH1010Panel::showMidiMenu(const juce::String& paramId, juce::Component& target) {
    const auto* parameter = processor_.apvts.getParameter(paramId);
    if (parameter == nullptr) return;
    auto& learn = processor_.midiLearn();
    const int cc = learn.controllerOf(paramId);
    const bool armed = learn.learning() == paramId;
    juce::PopupMenu menu;
    menu.setLookAndFeel(&look_);
    menu.addSectionHeader(parameter->getName(64) + (cc >= 0 ? "  (CC " + juce::String(cc) + ")" : juce::String()));
    menu.addItem(1, armed ? "Cancel MIDI learn" : "MIDI learn");
    menu.addItem(2, cc >= 0 ? "Remove CC " + juce::String(cc) : juce::String("Remove controller"), cc >= 0);
    menu.addSeparator();
    menu.addItem(3, "Remove all controllers", learn.any());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
                       [safe = juce::Component::SafePointer<DonaldSH1010Panel>(this), paramId, armed](int result) {
                           if (safe == nullptr) return;
                           auto& midiLearn = safe->processor_.midiLearn();
                           if (result == 1)
                               midiLearn.learn(armed ? juce::String() : paramId);
                           else if (result == 2)
                               midiLearn.clear(paramId);
                           else if (result == 3)
                               midiLearn.clearAll();
                       });
}

void DonaldSH1010Panel::timerCallback() {
    undo_.setEnabled(processor_.canUndo());
    redo_.setEnabled(processor_.canRedo());
    sideA_.setToggleState(processor_.compareSide() == 0, juce::dontSendNotification);
    sideB_.setToggleState(processor_.compareSide() == 1, juce::dontSendNotification);
    {
        juce::String learning;
        if (const auto id = processor_.midiLearn().learning(); id.isNotEmpty())
            if (const auto* parameter = processor_.apvts.getParameter(id)) learning = parameter->getName(40);
        if (learning != learning_) {
            learning_ = learning;
            repaint(0, 0, 280, 44);
        }
    }
    if (const auto tuning = processor_.tuningLabel(); tuning != tuningShown_ || loadTuning_.getButtonText() == "TUNING") {
        tuningShown_ = tuning;
        loadTuning_.setButtonText("TUNING: " + tuning.toUpperCase());
        loadTuning_.setTooltip(processor_.mtsConnected()
                                   ? "Tuned by the MTS-ESP master in the host (" + tuning + "); a scale file comes into use again without it"
                                   : "Microtuning: load a scale file of the Scala format (.scl), or return to equal temperament. An MTS-ESP master in the host, or MTS SysEx, tunes it as well");
    }
    if (processor_.memoryRevision() != memoryRevision_) fillPatchList();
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
    if (keyTransposeButton_ != nullptr && processor_.apvts.getRawParameterValue(id::keyTranspose)->load() > 0.5f) keyTransposeButton_->repaint(); // it blinks
    if (keyShift != keyShift_) {
        keyShift_ = keyShift;
        repaint(keyShiftArea_);
        if (keyTransposeButton_ != nullptr) keyTransposeButton_->repaint();
    }
}

// ---- the editor: the panel at the size of the window

namespace {

constexpr float kMinScale = 0.5f, kMaxScale = 2.0f;
constexpr const char* kScaleKey = "windowScale";

// One file for every instance: the size is the user's, not the project's.
juce::PropertiesFile::Options settingsOptions() {
    juce::PropertiesFile::Options options;
    options.applicationName = "Window";
    options.filenameSuffix = ".settings";
    options.folderName = "Donald SH1010";
    options.osxLibrarySubFolder = "Application Support";
    options.millisecondsBeforeSaving = 1000;
    return options;
}

} // namespace

DonaldSH1010Editor::DonaldSH1010Editor(DonaldSH1010Processor& p)
    : AudioProcessorEditor(&p), processor_(p), panel_(p), settings_(settingsOptions()) {
    panel_.onSizeMenu = [this] { showSizeMenu(); };
    setWantsKeyboardFocus(true);
    addAndMakeVisible(panel_);
    setResizable(true, true);
    setResizeLimits(juce::roundToInt(kWidth * kMinScale), juce::roundToInt(kHeight * kMinScale), juce::roundToInt(kWidth * kMaxScale),
                    juce::roundToInt(kHeight * kMaxScale));
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setScale(static_cast<float>(settings_.getDoubleValue(kScaleKey, 1.0)));
}

float DonaldSH1010Editor::scale() const noexcept { return static_cast<float>(getWidth()) / kWidth; }

void DonaldSH1010Editor::setScale(float scale) {
    scale = juce::jlimit(kMinScale, kMaxScale, scale);
    setSize(juce::roundToInt(kWidth * scale), juce::roundToInt(kHeight * scale));
}

bool DonaldSH1010Editor::keyPressed(const juce::KeyPress& key) {
    if (key.getKeyCode() != 'Z' || !key.getModifiers().isCommandDown()) return false;
    if (key.getModifiers().isShiftDown())
        processor_.redo();
    else
        processor_.undo();
    return true;
}

void DonaldSH1010Editor::resized() {
    // The panel keeps its own size and is drawn larger or smaller as a whole.
    panel_.setTransform(juce::AffineTransform::scale(scale()));
    panel_.setBounds(0, 0, kWidth, kHeight);
    if (getPeer() != nullptr) settings_.setValue(kScaleKey, static_cast<double>(scale())); // a window of the user's, not one of the tests
}

void DonaldSH1010Editor::showSizeMenu() {
    juce::PopupMenu menu;
    menu.setLookAndFeel(&panel_.getLookAndFeel());
    menu.addSectionHeader("Window size");
    const int percent = juce::roundToInt(scale() * 100.0f);
    for (const int size : {50, 75, 100, 125, 150, 200}) menu.addItem(size, juce::String(size) + " %", true, size == percent);
    menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<DonaldSH1010Editor>(this)](int result) {
        if (safe != nullptr && result > 0) safe->setScale(static_cast<float>(result) / 100.0f);
    });
}
