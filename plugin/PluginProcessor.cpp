// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace {

const juce::Identifier kSequenceTag{"Sequence"};
const juce::Identifier kStepsProperty{"steps"};
const juce::Identifier kKeyShiftProperty{"keyShift"};

} // namespace

DonaldSH1010Processor::DonaldSH1010Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DonaldSH1010", sh1010plug::createLayout()), reader_(apvts) {
    synth_.prepare(44100.0);
    startTimerHz(20);
}

void DonaldSH1010Processor::prepareToPlay(double sampleRate, int) {
    reader_.read(synth_.panel);
    synth_.prepare(sampleRate);
    keyboardState.reset();
}

bool DonaldSH1010Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DonaldSH1010Processor::handleMidi(const juce::MidiMessage& message) {
    if (message.isNoteOn()) {
        synth_.noteOn(message.getNoteNumber());
    } else if (message.isNoteOff()) {
        synth_.noteOff(message.getNoteNumber());
    } else if (message.isPitchWheel()) {
        synth_.setBender(static_cast<float>(message.getPitchWheelValue() - 8192) / 8192.0f);
    } else if (message.isControllerOfType(1)) { // modulation wheel: the bender pushed away
        synth_.setModLever(static_cast<float>(message.getControllerValue()) / 127.0f);
    } else if (message.isSustainPedalOn() || message.isSustainPedalOff()) { // the HOLD jack
        synth_.setHoldPedal(message.isSustainPedalOn());
    } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
        synth_.allNotesOff();
    } else if (message.isResetAllControllers()) {
        synth_.setBender(0.0f);
        synth_.setModLever(0.0f);
        synth_.setHoldPedal(false);
    }
}

void DonaldSH1010Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0) return;

    keyboardState.processNextMidiBuffer(midi, 0, numSamples, true);

    {
        const juce::SpinLock::ScopedTryLockType lock(sequenceLock_);
        if (lock.isLocked() && sequencePending_) {
            synth_.cpu().setSequence(pendingSequence_.steps.data(), pendingSequence_.length);
            synth_.cpu().setKeyShift(pendingSequence_.keyShift);
            sequencePending_ = false;
        }
    }

    reader_.read(synth_.panel);

    // EXT CLK IN: the host's tempo, divided, takes the place of the plug.
    if (reader_.hostClock()) {
        double bpm = 120.0;
        const double steps = sh1010plug::stepsPerBeat(reader_.clockDivision());
        if (auto* head = getPlayHead()) {
            if (const auto position = head->getPosition()) {
                if (const auto tempo = position->getBpm()) bpm = *tempo;
                synth_.setExternalClock(true, bpm / 60.0 * steps);
                if (const auto ppq = position->getPpqPosition(); ppq && position->getIsPlaying()) {
                    const double beats = *ppq * steps;
                    synth_.syncExternalClock(beats - std::floor(beats));
                }
            } else {
                synth_.setExternalClock(true, bpm / 60.0 * steps);
            }
        } else {
            synth_.setExternalClock(true, bpm / 60.0 * steps);
        }
    } else {
        synth_.setExternalClock(false, 0.0);
    }

    float* out = buffer.getWritePointer(0);
    int position = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(0, numSamples, meta.samplePosition);
        if (at > position) {
            synth_.render(out + position, at - position);
            position = at;
        }
        handleMidi(meta.getMessage());
    }
    if (numSamples > position) synth_.render(out + position, numSamples - position);
    for (int channel = 1; channel < numChannels; ++channel) buffer.copyFrom(channel, 0, buffer, 0, 0, numSamples);

    // ---- What the message thread wants to know
    const auto& cpu = synth_.cpu();
    gate_.store(synth_.gate(), std::memory_order_relaxed);
    clock_.store(synth_.clockHigh(), std::memory_order_relaxed);
    sequenceLength_.store(cpu.sequenceLength(), std::memory_order_relaxed);
    keyShift_.store(cpu.keyShift(), std::memory_order_relaxed);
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

void DonaldSH1010Processor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    Sequence sequence;
    {
        const juce::SpinLock::ScopedLockType lock(sequenceLock_);
        sequence = sequencePending_ ? pendingSequence_ : sequenceMirror_;
    }
    // Four hex digits a step: flags (1 rest, 2 tie), then the note.
    juce::String steps;
    for (int i = 0; i < sequence.length; ++i) {
        const auto& step = sequence.steps[static_cast<size_t>(i)];
        const int flags = (step.rest ? 1 : 0) | (step.tie ? 2 : 0);
        steps << juce::String::toHexString(flags).paddedLeft('0', 2) << juce::String::toHexString(static_cast<int>(step.note)).paddedLeft('0', 2);
    }
    state.removeChild(state.getChildWithName(kSequenceTag), nullptr);
    juce::ValueTree node(kSequenceTag);
    node.setProperty(kStepsProperty, steps, nullptr);
    node.setProperty(kKeyShiftProperty, sequence.keyShift, nullptr);
    state.appendChild(node, nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void DonaldSH1010Processor::setStateInformation(const void* data, int sizeInBytes) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);

    Sequence sequence;
    if (const auto node = state.getChildWithName(kSequenceTag); node.isValid()) {
        const juce::String steps = node.getProperty(kStepsProperty).toString();
        sequence.length = juce::jmin(steps.length() / 4, sh1010::Cpu::kMaxSteps);
        for (int i = 0; i < sequence.length; ++i) {
            const int flags = steps.substring(4 * i, 4 * i + 2).getHexValue32();
            const int note = steps.substring(4 * i + 2, 4 * i + 4).getHexValue32();
            sequence.steps[static_cast<size_t>(i)] = {static_cast<uint8_t>(juce::jlimit(0, 127, note)), (flags & 1) != 0, (flags & 2) != 0};
        }
        sequence.keyShift = juce::jlimit(-12, 12, static_cast<int>(node.getProperty(kKeyShiftProperty, 0)));
        state.removeChild(node, nullptr);
    }
    {
        const juce::SpinLock::ScopedLockType lock(sequenceLock_);
        pendingSequence_ = sequence;
        sequencePending_ = true;
    }
    apvts.replaceState(state);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DonaldSH1010Processor(); }
