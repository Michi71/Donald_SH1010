// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginProcessor.h"

#include "FactoryPresets.h"

#include <cmath>
#include <cstring>

#include <sh1010/scala.h>

#include "PluginEditor.h"

namespace {

const juce::Identifier kSequenceTag{"Sequence"};
const juce::Identifier kStepsProperty{"steps"};
const juce::Identifier kKeyShiftProperty{"keyShift"};
const juce::Identifier kMemoryTag{"Memory"};
const juce::Identifier kCurrentPatchProperty{"currentPatch"};
const juce::Identifier kCurrentPatternProperty{"currentPattern"};
const juce::Identifier kVersionProperty{"stateVersion"};
// 2: the VCO range gained 64' and 32' below 16'.
constexpr int kStateVersion = 2;
const char* const kPatchFileTag = "SH1010Patch";

// A value of a patch with as few digits as read back to the very same float.
juce::String exactText(float value) {
    if (!std::isfinite(value)) return "0";
    for (int digits = 1; digits < 9; ++digits)
        if (const auto text = juce::String::toDecimalStringWithSignificantFigures(value, digits); juce::exactlyEqual(text.getFloatValue(), value)) return text;
    return juce::String::toDecimalStringWithSignificantFigures(value, 9);
}

// The controllers of the SH-01A's list, by parameter. Switches take the
// controller's range in equal parts.
struct ControlMap {
    int number;
    const char* paramId;
};
constexpr ControlMap kControls[] = {
    {3, sh1010plug::id::lfoRate},      {5, sh1010plug::id::portaTime},     {12, sh1010plug::id::lfoWave},    {13, sh1010plug::id::vcoMod},
    {14, sh1010plug::id::vcoRange},    {15, sh1010plug::id::pulseWidth},   {16, sh1010plug::id::pwmMode},    {17, sh1010plug::id::lfoMod},
    {18, sh1010plug::id::bendVco},     {19, sh1010plug::id::mixPulse},     {20, sh1010plug::id::mixSaw},     {21, sh1010plug::id::mixSub},
    {22, sh1010plug::id::subMode},     {23, sh1010plug::id::mixNoise},     {24, sh1010plug::id::vcfEnv},     {25, sh1010plug::id::vcfMod},
    {26, sh1010plug::id::vcfKybd},     {27, sh1010plug::id::bendVcf},      {28, sh1010plug::id::vcaMode},    {29, sh1010plug::id::gateTrig},
    {30, sh1010plug::id::envS},        {31, sh1010plug::id::portaMode},    {71, sh1010plug::id::vcfRes},     {72, sh1010plug::id::envR},
    {73, sh1010plug::id::envA},        {74, sh1010plug::id::vcfFreq},      {75, sh1010plug::id::envD},       {76, sh1010plug::id::tune},
    {77, sh1010plug::id::transpose},   {78, sh1010plug::id::noiseVariation}, {79, sh1010plug::id::lfoAdvanced}, {80, sh1010plug::id::assignMode},
    {81, sh1010plug::id::chord2},      {82, sh1010plug::id::chord3},       {83, sh1010plug::id::chord4},     {85, sh1010plug::id::chordShift2},
    {86, sh1010plug::id::chordShift3}, {87, sh1010plug::id::chordShift4},
};

} // namespace

DonaldSH1010Processor::DonaldSH1010Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DonaldSH1010", sh1010plug::createLayout()), reader_(apvts) {
    setModulationSink(this);
    mts_ = MTS_RegisterClient();
    synth_.prepare(44100.0);
    doubling_.prepare(44100.0);
    chorus_.prepare(44100.0);
    ensemble_.prepare(44100.0);
    delay_.prepare(44100.0);
    modEffect_.prepare(44100.0);
    reverb_.prepare(44100.0);
    limiter_.prepare(44100.0);
    // Every slot starts as the panel's defaults, the first ones as the factory patches.
    const auto& factory = sh1010plug::factoryPresets();
    for (size_t slot = 0; slot < patches_.size(); ++slot) {
        patches_[slot] = factoryPatch(slot);
        if (slot < factory.size()) {
            patchNames_[slot] = factory[slot].name;
            patchCategories_[slot] = sh1010plug::factoryCategory(factory[slot].name);
        }
        patterns_[slot] = factoryPattern(slot);
    }
    startTimerHz(50);
}

DonaldSH1010Processor::PatchValues DonaldSH1010Processor::defaultPatch() const {
    PatchValues values{};
    for (size_t i = 0; i < values.size(); ++i)
        if (const auto* parameter = apvts.getParameter(sh1010plug::kPatchParameters[i])) values[i] = parameter->convertFrom0to1(parameter->getDefaultValue());
    return values;
}

namespace {
constexpr int kFactoryVersion = 3; // 1: banks 1 to 4, 2: banks 5 to 7 too, 3: the first half of bank 8 with its patterns
constexpr int kFactoryPatches[] = {0, 32, 56}; // how many of the factory patches a version had
}

DonaldSH1010Processor::Sequence DonaldSH1010Processor::factoryPattern(size_t slot) {
    Sequence sequence;
    for (const auto& pattern : sh1010plug::factoryPatterns())
        if (static_cast<size_t>(pattern.slot) == slot) {
            sequence.length = juce::jmin(static_cast<int>(pattern.steps.size()), sh1010::Cpu::kMaxSteps);
            for (int i = 0; i < sequence.length; ++i) sequence.steps[static_cast<size_t>(i)] = pattern.steps[static_cast<size_t>(i)];
        }
    return sequence;
}

DonaldSH1010Processor::PatchValues DonaldSH1010Processor::factoryPatch(size_t slot) const {
    auto values = defaultPatch();
    const auto& factory = sh1010plug::factoryPresets();
    if (slot < factory.size())
        for (const auto& [paramId, value] : factory[slot].values)
            for (size_t i = 0; i < values.size(); ++i)
                if (std::strcmp(sh1010plug::kPatchParameters[i], paramId) == 0) values[i] = value;
    return values;
}

DonaldSH1010Processor::PatchValues DonaldSH1010Processor::panelValues() const {
    PatchValues values{};
    for (size_t i = 0; i < values.size(); ++i) values[i] = apvts.getRawParameterValue(sh1010plug::kPatchParameters[i])->load();
    return values;
}

void DonaldSH1010Processor::selectPatch(int index) {
    if (index < 0 || index >= kMemorySlots) return;
    PatchValues values;
    {
        const juce::ScopedLock lock(memoryLock_);
        values = patches_[static_cast<size_t>(index)];
    }
    currentPatch_.store(index, std::memory_order_relaxed);
    compareReset_.store(true, std::memory_order_release);
    setPanel(values);
}

void DonaldSH1010Processor::setPanel(const PatchValues& values) {
    for (size_t i = 0; i < values.size(); ++i)
        if (auto* parameter = apvts.getParameter(sh1010plug::kPatchParameters[i])) {
            const float normalised = parameter->convertTo0to1(values[i]);
            if (!juce::exactlyEqual(parameter->getValue(), normalised)) parameter->setValueNotifyingHost(normalised);
        }
}

// ---- Undo, redo and A/B ------------------------------------------------------------

void DonaldSH1010Processor::recordHistory() {
    const auto now = panelValues();
    if (history_.empty()) { // the first state is where the history begins
        history_.push_back(now);
        historyIndex_ = 0;
        pending_ = now;
        return;
    }
    if (now != pending_) { // still moving
        pending_ = now;
        settling_ = 0;
        return;
    }
    if (settling_ < 0 || ++settling_ < kHistorySettle) return;
    settling_ = -1;
    if (now == history_[historyIndex_]) return; // back where it was
    history_.resize(historyIndex_ + 1);         // what could be redone is gone
    history_.push_back(now);
    if (history_.size() > static_cast<size_t>(kHistorySteps) + 1) history_.erase(history_.begin());
    historyIndex_ = history_.size() - 1;
}

void DonaldSH1010Processor::undo() {
    recordHistory(); // a change still settling counts first
    if (settling_ >= 0) { // it has not settled: take it as a step now
        settling_ = kHistorySettle - 1;
        recordHistory();
    }
    if (!canUndo()) return;
    setPanel(history_[--historyIndex_]);
    pending_ = history_[historyIndex_];
    settling_ = -1;
}

void DonaldSH1010Processor::redo() {
    if (!canRedo()) return;
    setPanel(history_[++historyIndex_]);
    pending_ = history_[historyIndex_];
    settling_ = -1;
}

void DonaldSH1010Processor::takeCompareReset() {
    if (!compareReset_.exchange(false, std::memory_order_acq_rel)) return;
    compareKept_ = {};
    compareSide_ = 0;
}

void DonaldSH1010Processor::compare(int side) {
    takeCompareReset();
    side = juce::jlimit(0, 1, side);
    if (side == compareSide_) return;
    compared_[static_cast<size_t>(compareSide_)] = panelValues();
    compareKept_[static_cast<size_t>(compareSide_)] = true;
    if (!compareKept_[static_cast<size_t>(side)]) {
        compared_[static_cast<size_t>(side)] = compared_[static_cast<size_t>(compareSide_)];
        compareKept_[static_cast<size_t>(side)] = true;
    }
    compareSide_ = side;
    setPanel(compared_[static_cast<size_t>(side)]);
}

void DonaldSH1010Processor::copyToOtherSide() {
    takeCompareReset();
    const auto other = static_cast<size_t>(1 - compareSide_);
    compared_[other] = panelValues();
    compareKept_[other] = true;
}

void DonaldSH1010Processor::writePatch(int index) {
    if (index < 0 || index >= kMemorySlots) return;
    const auto values = panelValues();
    const juce::ScopedLock lock(memoryLock_);
    patches_[static_cast<size_t>(index)] = values;
    // The name and the category go along: a patch stored elsewhere is still that patch.
    patchNames_[static_cast<size_t>(index)] = patchNames_[static_cast<size_t>(currentPatch())];
    patchCategories_[static_cast<size_t>(index)] = patchCategories_[static_cast<size_t>(currentPatch())];
    currentPatch_.store(index, std::memory_order_relaxed);
    memoryRevision_.fetch_add(1, std::memory_order_relaxed);
}

juce::String DonaldSH1010Processor::patchName(int index) const {
    if (index < 0 || index >= kMemorySlots) return {};
    const juce::ScopedLock lock(memoryLock_);
    return patchNames_[static_cast<size_t>(index)];
}

juce::String DonaldSH1010Processor::knownCategory(const juce::String& category) {
    for (const auto* known : sh1010plug::kPatchCategories)
        if (category.trim().equalsIgnoreCase(known)) return known;
    return {};
}

juce::String DonaldSH1010Processor::patchCategory(int index) const {
    if (index < 0 || index >= kMemorySlots) return {};
    const juce::ScopedLock lock(memoryLock_);
    return patchCategories_[static_cast<size_t>(index)];
}

void DonaldSH1010Processor::setPatchCategory(int index, const juce::String& category) {
    if (index < 0 || index >= kMemorySlots) return;
    const juce::ScopedLock lock(memoryLock_);
    patchCategories_[static_cast<size_t>(index)] = knownCategory(category);
    memoryRevision_.fetch_add(1, std::memory_order_relaxed);
}

juce::String DonaldSH1010Processor::slotLabel(int index) const {
    const auto name = patchName(index);
    return name.isEmpty() ? slotName(index) : slotName(index) + " " + name;
}

void DonaldSH1010Processor::changeProgramName(int index, const juce::String& name) {
    if (index < 0 || index >= kMemorySlots) return;
    const juce::ScopedLock lock(memoryLock_);
    patchNames_[static_cast<size_t>(index)] = name.trim();
    memoryRevision_.fetch_add(1, std::memory_order_relaxed);
}

void DonaldSH1010Processor::restoreFactoryPatch(int index) {
    if (index < 0 || index >= kMemorySlots) return;
    const auto& factory = sh1010plug::factoryPresets();
    const auto slot = static_cast<size_t>(index);
    {
        const juce::ScopedLock lock(memoryLock_);
        patches_[slot] = factoryPatch(slot);
        patchNames_[slot] = slot < factory.size() ? juce::String(factory[slot].name) : juce::String();
        patchCategories_[slot] = slot < factory.size() ? juce::String(sh1010plug::factoryCategory(factory[slot].name)) : juce::String();
        memoryRevision_.fetch_add(1, std::memory_order_relaxed);
    }
    if (index == currentPatch()) selectPatch(index);
}

void DonaldSH1010Processor::restoreFactoryPatches() {
    for (int index = 0; index < kMemorySlots; ++index) restoreFactoryPatch(index);
}

// <SH1010Patch name="..."><P id="vcfFreq" v="0.5"/>...</SH1010Patch>: by the parameters' names, so that a file
// outlives a change of their order, and holds none but those of a patch.
juce::String DonaldSH1010Processor::patchFileText() const {
    juce::XmlElement xml(kPatchFileTag);
    xml.setAttribute("name", patchName(currentPatch()));
    if (const auto category = patchCategory(currentPatch()); category.isNotEmpty()) xml.setAttribute("category", category);
    const auto values = panelValues();
    for (size_t i = 0; i < values.size(); ++i) {
        auto* entry = xml.createNewChildElement("P");
        entry->setAttribute("id", sh1010plug::kPatchParameters[i]);
        entry->setAttribute("v", exactText(values[i]));
    }
    return xml.toString();
}

bool DonaldSH1010Processor::loadPatchFileText(const juce::String& text, int index) {
    if (index < 0 || index >= kMemorySlots) return false;
    const auto xml = juce::parseXML(text);
    if (xml == nullptr || !xml->hasTagName(kPatchFileTag)) return false;
    auto values = defaultPatch(); // what the file does not name stays at its default
    int known = 0;
    for (const auto* entry : xml->getChildWithTagNameIterator("P"))
        for (size_t i = 0; i < values.size(); ++i)
            if (entry->getStringAttribute("id") == sh1010plug::kPatchParameters[i]) {
                if (const float value = entry->getStringAttribute("v").getFloatValue(); std::isfinite(value)) values[i] = value;
                ++known;
            }
    if (known == 0) return false;
    {
        const juce::ScopedLock lock(memoryLock_);
        patches_[static_cast<size_t>(index)] = values;
        patchNames_[static_cast<size_t>(index)] = xml->getStringAttribute("name").trim().substring(0, 40);
        // A file from before the categories: a factory patch's name still tells it.
        patchCategories_[static_cast<size_t>(index)] = xml->hasAttribute("category")
                                                           ? knownCategory(xml->getStringAttribute("category"))
                                                           : juce::String(sh1010plug::factoryCategory(patchNames_[static_cast<size_t>(index)].toRawUTF8()));
        memoryRevision_.fetch_add(1, std::memory_order_relaxed);
    }
    selectPatch(index); // out-of-range values are brought within the parameters' ranges here
    return true;
}

void DonaldSH1010Processor::collectMidiOut(int offset, bool enabled) {
    if (!enabled) return;
    for (int i = 0; i < synth_.lineEventCount(); ++i) {
        const auto& event = synth_.lineEvent(i);
        // A note that is begun again without having ended (a key held on by two chords) ends first: one note, one end.
        if (event.on) {
            if (midiOutNotes_[event.note]) midiOut_.addEvent(juce::MidiMessage::noteOff(1, event.note), offset + event.sample);
            midiOut_.addEvent(juce::MidiMessage::noteOn(1, event.note, static_cast<juce::uint8>(event.velocity)), offset + event.sample);
            midiOutNotes_.set(event.note);
        } else if (midiOutNotes_[event.note]) {
            midiOut_.addEvent(juce::MidiMessage::noteOff(1, event.note), offset + event.sample);
            midiOutNotes_.reset(event.note);
        }
    }
}

void DonaldSH1010Processor::setSequence(const Sequence& sequence) {
    const juce::SpinLock::ScopedLockType lock(sequenceLock_);
    pendingSequence_ = sequence;
    sequencePending_ = true;
    pendingKeepsPosition_ = false;
    pendingSetsKeyShift_ = true;
}

bool DonaldSH1010Processor::loadTuning(const juce::String& scalaText, const juce::String& name) {
    std::array<float, 128> offsets{};
    if (!sh1010::parseScala(scalaText.toStdString(), offsets)) return false;
    {
        const juce::ScopedLock lock(memoryLock_);
        tuningText_ = scalaText;
        tuningName_ = name.isEmpty() ? juce::String("scale") : name;
    }
    const juce::SpinLock::ScopedLockType lock(sequenceLock_);
    pendingTuning_ = offsets;
    tuningPending_ = 1;
    mtsSysEx_.store(false);
    return true;
}

void DonaldSH1010Processor::clearTuning() {
    {
        const juce::ScopedLock lock(memoryLock_);
        tuningText_.clear();
        tuningName_.clear();
    }
    const juce::SpinLock::ScopedLockType lock(sequenceLock_);
    tuningPending_ = 2;
    mtsSysEx_.store(false);
}

bool DonaldSH1010Processor::mtsConnected() const { return mts_ != nullptr && MTS_HasMaster(mts_); }

juce::String DonaldSH1010Processor::mtsScaleName() const {
    if (!mtsConnected()) return {};
    const char* name = MTS_GetScaleName(mts_);
    return name != nullptr ? juce::String(juce::CharPointer_UTF8(name)) : juce::String();
}

bool DonaldSH1010Processor::mtsSysExTuning() const {
    return mts_ != nullptr && !MTS_HasMaster(mts_) && mtsSysEx_.load(std::memory_order_relaxed) && MTS_HasReceivedMTSSysEx(mts_);
}

juce::String DonaldSH1010Processor::tuningLabel() const {
    if (mtsConnected()) {
        const auto scale = mtsScaleName();
        return scale.isEmpty() ? juce::String("MTS-ESP") : "MTS-ESP: " + scale;
    }
    if (mtsSysExTuning()) return "MTS SYSEX";
    const auto name = tuningName();
    return name.isEmpty() ? juce::String("EQUAL") : name;
}

bool DonaldSH1010Processor::mtsTuning() const {
    return mts_ != nullptr && (MTS_HasMaster(mts_) || (mtsSysEx_.load(std::memory_order_relaxed) && MTS_HasReceivedMTSSysEx(mts_)));
}

void DonaldSH1010Processor::updateTuning() {
    if (mtsTuning()) {
        // The master may change its tuning at any time: read it anew each block (128 look-ups), and hand it on
        // when it differs.
        std::array<float, 128> table;
        for (int key = 0; key < 128; ++key) table[static_cast<size_t>(key)] = static_cast<float>(MTS_RetuningInSemitones(mts_, static_cast<char>(key), -1));
        if (tuningSource_ != 2 || table != mtsTuning_) {
            mtsTuning_ = table;
            synth_.setTuning(mtsTuning_.data());
            tuningSource_ = 2;
        }
        return;
    }
    const int source = scaleTuned_ ? 1 : 0;
    if (source != tuningSource_) {
        synth_.setTuning(scaleTuned_ ? scaleTuning_.data() : nullptr);
        tuningSource_ = source;
    }
}

juce::String DonaldSH1010Processor::tuningName() const {
    const juce::ScopedLock lock(memoryLock_);
    return tuningName_;
}

DonaldSH1010Processor::Sequence DonaldSH1010Processor::sequence() {
    const juce::SpinLock::ScopedLockType lock(sequenceLock_);
    return sequencePending_ ? pendingSequence_ : sequenceMirror_;
}

void DonaldSH1010Processor::editSequence(const Sequence& sequence) {
    const juce::SpinLock::ScopedLockType lock(sequenceLock_);
    pendingKeepsPosition_ = !sequencePending_ || pendingKeepsPosition_; // a pattern still waiting starts from its head
    // The steps only: the transposition is the one of a pattern still waiting, or stays as the keys set it.
    const int keyShift = pendingSequence_.keyShift;
    pendingSetsKeyShift_ = sequencePending_ && pendingSetsKeyShift_;
    pendingSequence_ = sequence;
    pendingSequence_.keyShift = keyShift;
    sequencePending_ = true;
}

void DonaldSH1010Processor::selectPattern(int index) {
    if (index < 0 || index >= kMemorySlots) return;
    Sequence sequence;
    {
        const juce::ScopedLock lock(memoryLock_);
        sequence = patterns_[static_cast<size_t>(index)];
    }
    currentPattern_.store(index, std::memory_order_relaxed);
    setSequence(sequence);
}

void DonaldSH1010Processor::writePattern(int index) {
    if (index < 0 || index >= kMemorySlots) return;
    Sequence sequence;
    {
        const juce::SpinLock::ScopedLockType lock(sequenceLock_);
        sequence = sequencePending_ ? pendingSequence_ : sequenceMirror_;
    }
    const juce::ScopedLock lock(memoryLock_);
    patterns_[static_cast<size_t>(index)] = sequence;
    currentPattern_.store(index, std::memory_order_relaxed);
}

void DonaldSH1010Processor::applyMidiControls() {
    if (const int program = pendingProgram_.exchange(-1); program >= 0) selectPatch(program);
    if (releaseKeyTranspose_.exchange(false))
        if (auto* parameter = apvts.getParameter(sh1010plug::id::keyTranspose); parameter != nullptr && parameter->getValue() > 0.5f)
            parameter->setValueNotifyingHost(0.0f);
    int start1, size1, start2, size2;
    controlFifo_.prepareToRead(controlFifo_.getNumReady(), start1, size1, start2, size2);
    const auto apply = [this](const ControlChange& change) {
        for (const auto& map : kControls) {
            if (map.number != change.number) continue;
            auto* parameter = apvts.getParameter(map.paramId);
            if (parameter == nullptr) return;
            const int steps = parameter->getNumSteps();
            // A switch: equal parts of 0..127. A slider: the travel.
            const float value = steps > 1 && steps <= 32 ? static_cast<float>(change.value * steps / 128) / static_cast<float>(steps - 1)
                                                         : static_cast<float>(change.value) / 127.0f;
            parameter->setValueNotifyingHost(value);
            return;
        }
    };
    for (int i = 0; i < size1; ++i) apply(controls_[static_cast<size_t>(start1 + i)]);
    for (int i = 0; i < size2; ++i) apply(controls_[static_cast<size_t>(start2 + i)]);
    controlFifo_.finishedRead(size1 + size2);
}

void DonaldSH1010Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    midiOut_.ensureSize(4096); // nothing is allocated while it plays
    midiIn_.ensureSize(4096);
    midiOutNotes_.reset();
    reader_.read(synth_.panel);
    synth_.setHighQuality(highQuality());
    synth_.prepare(sampleRate);
    doubling_.prepare(sampleRate);
    chorus_.prepare(sampleRate);
    ensemble_.prepare(sampleRate);
    delay_.prepare(sampleRate);
    modEffect_.prepare(sampleRate);
    reverb_.prepare(sampleRate);
    limiter_.prepare(sampleRate);
    scratch_.setSize(3, juce::jmax(kScratchSamples, samplesPerBlock)); // processBlock never makes it larger
    keyboardState.reset();
    clapNotes_.fill({});
    clapNoteEventCount_ = clapNoteEndCount_ = 0;
}

// ---- CLAP ------------------------------------------------------------------------

bool DonaldSH1010Processor::supportsDirectEvent(uint16_t spaceId, uint16_t type) {
    return spaceId == CLAP_CORE_EVENT_SPACE_ID && (type == CLAP_EVENT_NOTE_ON || type == CLAP_EVENT_NOTE_OFF || type == CLAP_EVENT_NOTE_CHOKE);
}

void DonaldSH1010Processor::handleDirectEvent(const clap_event_header_t* event, int sampleOffset) {
    const auto* note = reinterpret_cast<const clap_event_note*>(event);
    const bool on = event->type == CLAP_EVENT_NOTE_ON;
    const auto matches = [note](const ClapNote& n) {
        return n.active && (note->key < 0 || n.key == note->key) && (note->channel < 0 || n.channel == note->channel)
               && (note->note_id < 0 || n.id == note->note_id);
    };
    const auto pushEnd = [this](ClapNote& n) {
        if (clapNoteEndCount_ < static_cast<int>(clapNoteEnds_.size())) clapNoteEnds_[static_cast<size_t>(clapNoteEndCount_++)] = n;
        n.active = false;
    };
    const auto queue = [&](int16_t channel, int16_t key) {
        if (clapNoteEventCount_ < static_cast<int>(clapNoteEvents_.size()))
            clapNoteEvents_[static_cast<size_t>(clapNoteEventCount_++)] = {static_cast<int>(event->time) - sampleOffset, channel, key,
                                                                            static_cast<float>(note->velocity), on};
    };
    if (on) {
        if (note->key < 0 || note->key > 127) return;
        const auto channel = static_cast<int16_t>(juce::jlimit(0, 15, static_cast<int>(note->channel)));
        // A note on a key and channel that still has one: the older ends here.
        for (auto& n : clapNotes_)
            if (n.active && n.key == note->key && n.channel == channel) pushEnd(n);
        synth_.clearNoteModulation(note->key); // a new note begins without the modulation of the one before
        for (auto& n : clapNotes_)
            if (!n.active) {
                n = {note->note_id, note->port_index, channel, note->key, true, true};
                break;
            }
        queue(channel, note->key);
        return;
    }
    // Off or choke: the keys let go (a choke as a key let go: the release is short or long as the panel says).
    for (auto& n : clapNotes_)
        if (matches(n) && n.held) {
            n.held = false;
            queue(n.channel, n.key);
        }
}

void DonaldSH1010Processor::noteModulation(int32_t noteId, int16_t channel, int16_t key, sh1010::NoteTarget target, float amount) noexcept {
    if (noteId >= 0)
        for (const auto& n : clapNotes_)
            if (n.active && n.id == noteId) {
                synth_.setNoteModulation(n.key, target, amount);
                return;
            }
    if (key >= 0) {
        // Only for a key that plays: a modulation of a note that has ended would stay with the next on its key.
        const bool clapKey = std::any_of(clapNotes_.begin(), clapNotes_.end(), [&](const ClapNote& n) { return n.active && n.key == key; });
        if (clapKey || synth_.keySounding(key)) synth_.setNoteModulation(key, target, amount);
        return;
    }
    for (const auto& n : clapNotes_) // every note, or every one of a channel
        if (n.active && (channel < 0 || n.channel == channel)) synth_.setNoteModulation(n.key, target, amount);
}

void DonaldSH1010Processor::endClapNotes() {
    for (auto& n : clapNotes_) {
        if (!n.active || n.held || synth_.keySounding(n.key)) continue;
        if (clapNoteEndCount_ >= static_cast<int>(clapNoteEnds_.size())) break; // told in a later block
        clapNoteEnds_[static_cast<size_t>(clapNoteEndCount_++)] = n;
        n.active = false;
        if (std::none_of(clapNotes_.begin(), clapNotes_.end(), [&](const ClapNote& other) { return other.active && other.key == n.key; }))
            synth_.clearNoteModulation(n.key);
    }
}

void DonaldSH1010Processor::addOutboundEventsToQueue(const clap_output_events* out, const juce::MidiBuffer& midi, int sampleOffset) {
    // What the sequencer and the arpeggio played, as the wrapper would send it ...
    for (const auto meta : midi) {
        const auto message = meta.getMessage();
        const int size = message.getRawDataSize();
        if (size != 2 && size != 3) continue;
        clap_event_midi event{};
        event.header.size = sizeof(clap_event_midi);
        event.header.type = CLAP_EVENT_MIDI;
        event.header.time = static_cast<uint32_t>(meta.samplePosition + sampleOffset);
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        std::memcpy(event.data, message.getRawData(), static_cast<size_t>(size));
        out->try_push(out, &event.header);
    }
    // ... then the notes that have ended, at the block's last sample.
    for (int i = 0; i < clapNoteEndCount_; ++i) {
        const auto& n = clapNoteEnds_[static_cast<size_t>(i)];
        clap_event_note event{};
        event.header.size = sizeof(clap_event_note);
        event.header.type = CLAP_EVENT_NOTE_END;
        event.header.time = static_cast<uint32_t>(sampleOffset + juce::jmax(0, lastBlockSamples_ - 1));
        event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        event.note_id = n.id;
        event.port_index = n.port;
        event.channel = n.channel;
        event.key = n.key;
        out->try_push(out, &event.header);
    }
    clapNoteEndCount_ = 0;
}

bool DonaldSH1010Processor::voiceInfoGet(clap_voice_info* info) {
    info->voice_count = static_cast<uint32_t>(sh1010::cal::kVoices);
    info->voice_capacity = static_cast<uint32_t>(sh1010::cal::kVoices);
    info->flags = CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES;
    return true;
}

bool DonaldSH1010Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DonaldSH1010Processor::handleMidi(const juce::MidiMessage& message) {
    // MPE: on the channels above the first, bend, pressure and controller 74
    // belong to the note that is played there.
    const int channel = message.getChannel() - 1;
    const bool ofNote = reader_.mpe() && channel > 0;
    // A learned controller moves its parameter and keeps its own meaning (the modulation wheel stays one).
    if (message.isController() && !ofNote) midiLearn_.controller(message.getControllerNumber(), message.getControllerValue());
    if (message.isSysEx()) { // MTS SysEx: a tuning sent over MIDI
        if (mts_ != nullptr) {
            const auto* data = message.getRawData();
            const int size = message.getRawDataSize();
            MTS_ParseMIDIDataU(mts_, data, size);
            // Only a tuning message (F0 7E/7F <device> 08 ...) takes over from a scale file: the client remembers
            // that one ever came, and any other SysEx would bring the old tuning back.
            const bool tuning = size >= 4 && (data[1] == 0x7E || data[1] == 0x7F) && data[3] == 0x08;
            if (tuning && MTS_HasReceivedMTSSysEx(mts_)) mtsSysEx_.store(true, std::memory_order_relaxed);
            updateTuning(); // the notes that follow in this block are tuned already
        }
        return;
    }
    // A key the master leaves out of its scale sounds not at all.
    if (message.isNoteOn() && mts_ != nullptr && MTS_HasMaster(mts_) && MTS_ShouldFilterNote(mts_, static_cast<char>(message.getNoteNumber()), static_cast<signed char>(channel)))
        return;
    if (message.isNoteOn()) {
        if (synth_.cpu().keyTransposeButton()) releaseKeyTranspose_.store(true, std::memory_order_relaxed); // this key sets the transposition
        synth_.noteOn(message.getNoteNumber(), message.getFloatVelocity(), juce::jmax(0, channel));
    } else if (message.isNoteOff()) {
        synth_.noteOff(message.getNoteNumber());
    } else if (ofNote && message.isPitchWheel()) {
        synth_.setChannelBend(channel, static_cast<float>(message.getPitchWheelValue() - 8192) / 8192.0f * sh1010::cal::kMpeBendSemis);
    } else if (ofNote && message.isChannelPressure()) {
        synth_.setChannelPressure(channel, static_cast<float>(message.getChannelPressureValue()) / 127.0f);
    } else if (ofNote && message.isControllerOfType(74)) {
        synth_.setChannelTimbre(channel, static_cast<float>(message.getControllerValue() - 64) / 63.0f);
    } else if (message.isPitchWheel()) {
        synth_.setBender(static_cast<float>(message.getPitchWheelValue() - 8192) / 8192.0f);
    } else if (message.isControllerOfType(1)) { // modulation wheel: the bender pushed away
        synth_.setModLever(static_cast<float>(message.getControllerValue()) / 127.0f);
    } else if (message.isChannelPressure()) { // aftertouch
        synth_.setPressure(static_cast<float>(message.getChannelPressureValue()) / 127.0f);
    } else if (message.isSustainPedalOn() || message.isSustainPedalOff()) { // the HOLD jack
        synth_.setHoldPedal(message.isSustainPedalOn());
    } else if (message.isProgramChange()) { // a patch of the memory; the timer sets the panel
        if (message.getProgramChangeNumber() < kMemorySlots) pendingProgram_.store(message.getProgramChangeNumber(), std::memory_order_relaxed);
    } else if (message.isController() && message.getControllerNumber() < 120) { // the panel by controller, likewise
        int start1, size1, start2, size2;
        controlFifo_.prepareToWrite(1, start1, size1, start2, size2);
        if (size1 + size2 == 1) {
            controls_[static_cast<size_t>(size1 == 1 ? start1 : start2)] = {static_cast<uint8_t>(message.getControllerNumber()),
                                                                              static_cast<uint8_t>(message.getControllerValue())};
            controlFifo_.finishedWrite(1);
        }
    } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
        synth_.allNotesOff();
    } else if (message.isResetAllControllers()) {
        synth_.setBender(0.0f);
        synth_.setModLever(0.0f);
        synth_.setPressure(0.0f);
        synth_.setHoldPedal(false);
    }
}

void DonaldSH1010Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (clearKeyShift_.exchange(false, std::memory_order_relaxed)) synth_.cpu().setKeyShift(0);
    if (const float bend = wheelBend.load(std::memory_order_relaxed); !juce::exactlyEqual(bend, wheelBendSent_)) {
        wheelBendSent_ = bend;
        handleMidi(juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, juce::roundToInt(8192.0f + bend * 8191.0f)))); // not through the host's buffer, which might have to grow
    }
    if (const float mod = wheelMod.load(std::memory_order_relaxed); !juce::exactlyEqual(mod, wheelModSent_)) {
        wheelModSent_ = mod;
        handleMidi(juce::MidiMessage::controllerEvent(1, 1, juce::jlimit(0, 127, juce::roundToInt(mod * 127.0f))));
    }
    // CLAP's notes, which came with their ids, join the others here: in a buffer of our own, made big enough
    // before playing, not in the host's, which might have to grow.
    juce::MidiBuffer* input = &midi;
    if (clapNoteEventCount_ > 0) {
        midiIn_.clear();
        midiIn_.addEvents(midi, 0, -1, 0);
        for (int i = 0; i < clapNoteEventCount_; ++i) {
            const auto& e = clapNoteEvents_[static_cast<size_t>(i)];
            const int at = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.time);
            // A note on of the least velocity stays one (a velocity that rounds to 0 would be a note off).
            midiIn_.addEvent(e.on ? juce::MidiMessage::noteOn(e.channel + 1, e.key, static_cast<juce::uint8>(juce::jlimit(1, 127, juce::roundToInt(e.velocity * 127.0f))))
                                  : juce::MidiMessage::noteOff(e.channel + 1, e.key, e.velocity),
                             at);
        }
        input = &midiIn_;
    }
    clapNoteEventCount_ = 0;
    lastBlockSamples_ = numSamples;
    if (numSamples > 0) keyboardState.processNextMidiBuffer(*input, 0, numSamples, true); // an empty block leaves the keys for the next

    {
        const juce::SpinLock::ScopedTryLockType lock(sequenceLock_);
        if (lock.isLocked() && sequencePending_) {
            if (pendingKeepsPosition_)
                synth_.cpu().editSequence(pendingSequence_.steps.data(), pendingSequence_.length);
            else
                synth_.cpu().setSequence(pendingSequence_.steps.data(), pendingSequence_.length);
            if (pendingSetsKeyShift_) synth_.cpu().setKeyShift(pendingSequence_.keyShift);
            sequencePending_ = false;
            // What the editor and a saved state read is the new sequence from here on, not only after this block.
            sequenceMirror_ = pendingSequence_;
            sequenceMirror_.keyShift = synth_.cpu().keyShift();
        }
        if (lock.isLocked() && tuningPending_ != 0) {
            scaleTuned_ = tuningPending_ == 1;
            if (scaleTuned_) scaleTuning_ = pendingTuning_;
            tuningSource_ = -1; // hand it on anew
            tuningPending_ = 0;
        }
    }
    updateTuning();

    reader_.read(synth_.panel);
    synth_.setHighQuality(highQuality());

    // The host's tempo, and where its transport stands while it runs.
    double bpm = 120.0;
    juce::Optional<double> playing;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition()) {
            if (const auto tempo = position->getBpm()) bpm = *tempo;
            if (position->getIsPlaying()) playing = position->getPpqPosition();
        }

    // EXT CLK IN: the tempo, divided, takes the place of the plug.
    // Not in the SH-101: a tempo of the instrument's own, which leaves the
    // LFO free for the modulation.
    if (const int source = reader_.clockSource(); source == 1) {
        const double steps = sh1010plug::stepsPerBeat(reader_.clockDivision());
        synth_.setExternalClock(true, bpm / 60.0 * steps);
        if (playing) synth_.syncExternalClock(*playing * steps - std::floor(*playing * steps));
    } else if (source == 2) {
        synth_.setExternalClock(true, reader_.tempo() / 60.0 * sh1010plug::stepsPerBeat(reader_.clockDivision()), true);
    } else {
        synth_.setExternalClock(false, 0.0);
    }

    // The LFO in step with the tempo. It runs on while the transport stands.
    if (const int sync = reader_.lfoSync(); sync > 0) {
        const double cycles = sh1010plug::lfoCyclesPerBeat(sync);
        synth_.setLfoSync(true, bpm / 60.0 * cycles);
        if (playing) synth_.syncLfo(*playing * cycles - std::floor(*playing * cycles));
    } else {
        synth_.setLfoSync(false, 0.0);
    }

    const int chorus = reader_.chorus(); // 1..3 the chorus, 4 the ensemble
    static constexpr double beats[] = {0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25};
    const int delaySync = juce::jlimit(0, 5, reader_.delaySync());
    const double delayBpm = reader_.clockSource() == 2 ? reader_.tempo() : bpm; // the instrument's own tempo, or the host's
    const double delaySeconds = delaySync > 0 ? beats[delaySync] * 60.0 / delayBpm : 0.02 * std::pow(75.0, static_cast<double>(reader_.delayTime()));

    // The block in parts no longer than the scratch buffer: a host may send more than it announced, and nothing
    // is allocated here. A block without samples or without channels still takes its MIDI.
    const int capacity = scratch_.getNumSamples();
    const bool midiOut = reader_.midiOut();
    midiOut_.clear();
    auto event = input->begin();
    int start = 0;
    do {
        const int count = juce::jmin(capacity, numSamples - start);
        const bool last = start + count >= numSamples;
        float* side = scratch_.getWritePointer(0);
        float* out = numChannels >= 1 ? buffer.getWritePointer(0) + start : scratch_.getWritePointer(2);
        float* right = numChannels >= 2 ? buffer.getWritePointer(1) + start : scratch_.getWritePointer(1);
        int position = 0;
        for (; event != input->end(); ++event) {
            const auto meta = *event;
            if (!last && meta.samplePosition >= start + count) break; // of a later part
            const int at = juce::jlimit(0, count, meta.samplePosition - start);
            if (at > position) {
                synth_.render(out + position, at - position, side + position);
                collectMidiOut(start + position, midiOut);
                position = at;
            }
            handleMidi(meta.getMessage());
        }
        if (count > position) {
            synth_.render(out + position, count - position, side + position);
            collectMidiOut(start + position, midiOut);
        }

        // Two channels: DOUBLING makes them of the one voice, the unison's width
        // lies between them, then phaser or flanger, chorus, delay, reverb and the limiter. A single output gets their sum.
        doubling_.process(out, out, right, count, reader_.doubling());
        for (int i = 0; i < count; ++i) {
            out[i] += side[i];
            right[i] -= side[i];
        }
        modEffect_.process(out, right, count, reader_.modFx(), reader_.modFxRate(), reader_.modFxDepth(), reader_.modFxFeedback());
        chorus_.process(out, right, count, chorus < 4 ? chorus : 0);
        ensemble_.process(out, right, count, chorus == 4);
        delay_.process(out, right, count, delaySeconds, reader_.delayFeedback(), reader_.delayMix(), reader_.delayTape(), reader_.delayPingPong());
        reverb_.process(out, right, count, reader_.reverbDecay(), reader_.reverbDamp(), reader_.reverbMix(), reader_.reverbPreDelay());
        limiter_.process(out, right, count);
        if (numChannels == 1)
            for (int i = 0; i < count; ++i) out[i] = 0.5f * (out[i] + right[i]);
        start += count;
    } while (start < numSamples);
    for (int channel = 2; channel < numChannels; ++channel) buffer.clear(channel, 0, numSamples);

    // The host gets what the sequencer and the arpeggio played, and nothing of what came in. With MIDI OUT off
    // the notes that still sound there end.
    if (!midiOut && midiOutNotes_.any()) {
        for (int note = 0; note < 128; ++note)
            if (midiOutNotes_[static_cast<size_t>(note)]) midiOut_.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        midiOutNotes_.reset();
    }
    midi.swapWith(midiOut_);
    endClapNotes();

    // While loading, the button is REST: it has stored its rest by now and comes up again.
    if (synth_.cpu().keyTransposeButton() && synth_.cpu().seq() == sh1010::Cpu::Seq::Load) releaseKeyTranspose_.store(true, std::memory_order_relaxed);

    // ---- What the message thread wants to know
    const auto& cpu = synth_.cpu();
    gate_.store(synth_.gate(), std::memory_order_relaxed);
    clock_.store(synth_.clockHigh(), std::memory_order_relaxed);
    sequenceLength_.store(cpu.sequenceLength(), std::memory_order_relaxed);
    keyShift_.store(cpu.keyShift(), std::memory_order_relaxed);
    playPosition_.store(cpu.seq() == sh1010::Cpu::Seq::Play ? cpu.playPosition() : -1, std::memory_order_relaxed);
    if (synth_.panel.seq == sh1010::Cpu::Seq::Load && cpu.seq() == sh1010::Cpu::Seq::Off) loadEnded_.store(true, std::memory_order_relaxed);

    const juce::SpinLock::ScopedTryLockType lock(sequenceLock_);
    if (lock.isLocked() && !sequencePending_) {
        sequenceMirror_.length = cpu.sequenceLength();
        sequenceMirror_.keyShift = cpu.keyShift();
        for (int i = 0; i < sequenceMirror_.length; ++i) sequenceMirror_.steps[static_cast<size_t>(i)] = cpu.step(i);
    }
}

void DonaldSH1010Processor::syncSequencerButton() {
    if (!loadEnded_.exchange(false)) return;
    if (auto* parameter = apvts.getParameter(sh1010plug::id::seqMode)) parameter->setValueNotifyingHost(0.0f);
}

juce::AudioProcessorEditor* DonaldSH1010Processor::createEditor() { return new DonaldSH1010Editor(*this); }

// A "V", then six hex digits a step: flags (1 rest, 2 tie), the note, the
// velocity. Without the "V" (before the steps had a velocity): four digits.
juce::String DonaldSH1010Processor::encodeSteps(const Sequence& sequence) {
    if (sequence.length == 0) return {};
    // "X": flags, note, velocity, gate length, ratchet, chance. "Y": and the three notes of the step's chord.
    // A sequence without chords is written as "X", which the versions before the chords read too.
    bool chords = false;
    for (int i = 0; i < sequence.length; ++i)
        for (const uint8_t more : sequence.steps[static_cast<size_t>(i)].chord) chords = chords || more != 0;
    juce::String steps{chords ? "Y" : "X"};
    const auto hex = [](int value) { return juce::String::toHexString(value).paddedLeft('0', 2); };
    for (int i = 0; i < sequence.length; ++i) {
        const auto& step = sequence.steps[static_cast<size_t>(i)];
        steps << hex((step.rest ? 1 : 0) | (step.tie ? 2 : 0) | (step.slide ? 4 : 0)) << hex(step.note) << hex(step.velocity) << hex(step.gate) << hex(step.ratchet) << hex(step.chance);
        if (chords)
            for (const uint8_t more : step.chord) steps << hex(more);
    }
    return steps;
}

DonaldSH1010Processor::Sequence DonaldSH1010Processor::decodeSteps(const juce::String& text) {
    Sequence sequence;
    const bool withChord = text.startsWithChar('Y');
    const bool withMore = withChord || text.startsWithChar('X'); // older: 'W' without ratchet and chance, 'V' also without the gate length, or neither
    const bool withGate = withMore || text.startsWithChar('W');
    const bool withVelocity = withGate || text.startsWithChar('V');
    const juce::String steps = withVelocity ? text.substring(1) : text;
    const int digits = withChord ? 18 : withMore ? 12 : (withGate ? 8 : (withVelocity ? 6 : 4));
    sequence.length = juce::jmin(steps.length() / digits, sh1010::Cpu::kMaxSteps);
    for (int i = 0; i < sequence.length; ++i) {
        const auto field = [&](int n) { return steps.substring(digits * i + 2 * n, digits * i + 2 * n + 2).getHexValue32(); };
        const int flags = field(0);
        sequence.steps[static_cast<size_t>(i)] = {static_cast<uint8_t>(juce::jlimit(0, 127, field(1))), (flags & 1) != 0, (flags & 2) != 0,
                                                  static_cast<uint8_t>(withVelocity ? juce::jlimit(1, 127, field(2)) : 127), (flags & 4) != 0,
                                                  static_cast<uint8_t>(withGate ? juce::jlimit(0, 100, field(3)) : 0),
                                                  static_cast<uint8_t>(withMore ? juce::jlimit(1, 4, field(4)) : 1), static_cast<uint8_t>(withMore ? juce::jlimit(0, 100, field(5)) : 100)};
        if (withChord)
            for (int n = 0; n < 3; ++n) sequence.steps[static_cast<size_t>(i)].chord[static_cast<size_t>(n)] = static_cast<uint8_t>(juce::jlimit(0, 127, field(6 + n)));
    }
    return sequence;
}

void DonaldSH1010Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty(kVersionProperty, kStateVersion, nullptr);
    if (midiLearn_.any())
        state.setProperty("midiLearn", juce::JSON::toString(midiLearn_.toVar(), true), nullptr);
    else
        state.removeProperty("midiLearn", nullptr);
    {
        const juce::ScopedLock lock(memoryLock_);
        if (tuningText_.isEmpty()) {
            state.removeProperty("tuning", nullptr);
            state.removeProperty("tuningName", nullptr);
        } else {
            state.setProperty("tuning", tuningText_, nullptr);
            state.setProperty("tuningName", tuningName_, nullptr);
        }
    }
    Sequence sequence;
    {
        const juce::SpinLock::ScopedLockType lock(sequenceLock_);
        sequence = sequencePending_ ? pendingSequence_ : sequenceMirror_;
    }
    state.removeChild(state.getChildWithName(kSequenceTag), nullptr);
    juce::ValueTree node(kSequenceTag);
    node.setProperty(kStepsProperty, encodeSteps(sequence), nullptr);
    node.setProperty(kKeyShiftProperty, sequence.keyShift, nullptr);
    state.appendChild(node, nullptr);

    // The memory: a patch as its values in the order of kPatchParameters,
    // a pattern as its steps.
    state.removeChild(state.getChildWithName(kMemoryTag), nullptr);
    juce::ValueTree memory(kMemoryTag);
    memory.setProperty(kCurrentPatchProperty, currentPatch(), nullptr);
    memory.setProperty("factory", kFactoryVersion, nullptr); // which of the factory patches the saving version had
    memory.setProperty(kCurrentPatternProperty, currentPattern(), nullptr);
    memory.setProperty("categories", 1, nullptr); // a slot without a category property has none
    {
        const juce::ScopedLock lock(memoryLock_);
        for (int slot = 0; slot < kMemorySlots; ++slot) {
            juce::StringArray values;
            for (const float value : patches_[static_cast<size_t>(slot)]) values.add(exactText(value));
            memory.setProperty("patch" + juce::String(slot), values.joinIntoString(" "), nullptr);
            if (patchNames_[static_cast<size_t>(slot)].isNotEmpty()) memory.setProperty("name" + juce::String(slot), patchNames_[static_cast<size_t>(slot)], nullptr);
            if (patchCategories_[static_cast<size_t>(slot)].isNotEmpty())
                memory.setProperty("category" + juce::String(slot), patchCategories_[static_cast<size_t>(slot)], nullptr);
            if (patterns_[static_cast<size_t>(slot)].length > 0)
                memory.setProperty("pattern" + juce::String(slot), encodeSteps(patterns_[static_cast<size_t>(slot)]), nullptr);
        }
    }
    state.appendChild(memory, nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void DonaldSH1010Processor::setStateInformation(const void* data, int sizeInBytes) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    const int version = state.getProperty(kVersionProperty, 1);
    compareReset_.store(true, std::memory_order_release); // the versions compared were of the sound before

    Sequence sequence;
    if (const auto node = state.getChildWithName(kSequenceTag); node.isValid()) {
        sequence = decodeSteps(node.getProperty(kStepsProperty).toString());
        sequence.keyShift = juce::jlimit(-12, 12, static_cast<int>(node.getProperty(kKeyShiftProperty, 0)));
        state.removeChild(node, nullptr);
    }
    setSequence(sequence);

    if (const auto memory = state.getChildWithName(kMemoryTag); memory.isValid()) {
        const auto defaults = defaultPatch();
        const auto& factory = sh1010plug::factoryPresets();
        // 0: a state from before the factory patches; 1: one that has the first 32 of them only; 2: the first 56.
        const int factoryVersion = juce::jlimit(0, kFactoryVersion, static_cast<int>(memory.getProperty("factory", 0)));
        const juce::ScopedLock lock(memoryLock_);
        for (int slot = 0; slot < kMemorySlots; ++slot) {
            const auto values = juce::StringArray::fromTokens(memory.getProperty("patch" + juce::String(slot)).toString(), " ", "");
            auto& patch = patches_[static_cast<size_t>(slot)];
            patch = defaults; // what an older state does not know stays at its default
            for (size_t i = 0; i < patch.size() && static_cast<int>(i) < values.size(); ++i)
                if (const float value = values[static_cast<int>(i)].getFloatValue(); std::isfinite(value)) patch[i] = value; // "nan" is a number to the parser
            patterns_[static_cast<size_t>(slot)] = decodeSteps(memory.getProperty("pattern" + juce::String(slot)).toString());
            patchNames_[static_cast<size_t>(slot)] = memory.getProperty("name" + juce::String(slot)).toString();
            // A state from before some of the factory patches: a slot of theirs never written to gets its factory patch.
            const bool newer = factoryVersion < kFactoryVersion && slot >= kFactoryPatches[factoryVersion];
            // ... and an empty pattern slot its factory pattern, where the saving version had none yet
            if (newer && factoryVersion < 3 && patterns_[static_cast<size_t>(slot)].length == 0) patterns_[static_cast<size_t>(slot)] = factoryPattern(static_cast<size_t>(slot));
            if (newer && factoryVersion < kFactoryVersion && static_cast<size_t>(slot) < factory.size() && patchNames_[static_cast<size_t>(slot)].isEmpty()) {
                bool untouched = true;
                for (size_t i = 0; i < patch.size(); ++i) untouched = untouched && std::abs(patch[i] - defaults[i]) < 1.0e-3f;
                if (untouched) {
                    patch = factoryPatch(static_cast<size_t>(slot));
                    patchNames_[static_cast<size_t>(slot)] = factory[static_cast<size_t>(slot)].name;
                }
            }
            // A state from before the categories: a factory patch's name still tells it.
            patchCategories_[static_cast<size_t>(slot)] = memory.hasProperty("categories")
                                                              ? knownCategory(memory.getProperty("category" + juce::String(slot)).toString())
                                                              : juce::String(sh1010plug::factoryCategory(patchNames_[static_cast<size_t>(slot)].toRawUTF8()));
        }
        memoryRevision_.fetch_add(1, std::memory_order_relaxed);
        currentPatch_.store(juce::jlimit(0, kMemorySlots - 1, static_cast<int>(memory.getProperty(kCurrentPatchProperty, 0))));
        currentPattern_.store(juce::jlimit(0, kMemorySlots - 1, static_cast<int>(memory.getProperty(kCurrentPatternProperty, 0))));
        state.removeChild(memory, nullptr);
    }

    // Before version 2 the VCO range began at 16'.
    if (version < 2)
        for (auto child : state)
            if (child.getProperty("id").toString() == sh1010plug::id::vcoRange) child.setProperty("value", static_cast<int>(child.getProperty("value")) + 2, nullptr);
    // A value that is not a number would go through the parameter into the filter: such a parameter takes its default.
    for (auto child : state)
        if (child.hasProperty("value") && !std::isfinite(static_cast<double>(child.getProperty("value")))) child.removeProperty("value", nullptr);
    // The recording is nothing to come back to: a project opens with it off.
    for (auto child : state)
        if (child.getProperty("id").toString() == sh1010plug::id::seqRecord) child.removeProperty("value", nullptr);
    if (const auto tuning = state.getProperty("tuning").toString(); tuning.isEmpty() || !loadTuning(tuning, state.getProperty("tuningName").toString()))
        clearTuning();
    // a state from before MIDI learn has no such property: no controllers
    midiLearn_.fromVar(juce::JSON::parse(state.getProperty("midiLearn").toString()));
    state.removeProperty("midiLearn", nullptr);
    apvts.replaceState(state);
    // A switch or a choice a host left between two of its positions reads as the nearer one, so the state finds
    // nothing to change and the value in between would stay. Every parameter is put on the position it reads as.
    for (auto* parameter : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter)) {
            const float value = ranged->convertTo0to1(apvts.getRawParameterValue(ranged->getParameterID())->load());
            if (!juce::exactlyEqual(ranged->getValue(), value)) ranged->setValueNotifyingHost(value);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DonaldSH1010Processor(); }
