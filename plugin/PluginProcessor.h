// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>

#include <sh1010/synth.h>

#include "Parameters.h"

// The processor: MIDI in, the engine's one voice out on every channel.
//
// Real time: nothing is allocated, freed or locked on the audio thread. A
// sequence that arrives with a saved state waits behind a spin lock that the
// audio thread only tries.
class DonaldSH1010Processor final : public juce::AudioProcessor, private juce::Timer {
  public:
    DonaldSH1010Processor();
    ~DonaldSH1010Processor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Donald SH-1010"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState; // the editor's keyboard plays through it

    // ---- For the panel's lamps -------------------------------------------
    bool gateLamp() const noexcept { return gate_.load(std::memory_order_relaxed); }
    bool clockLamp() const noexcept { return clock_.load(std::memory_order_relaxed); }
    int sequenceLength() const noexcept { return sequenceLength_.load(std::memory_order_relaxed); }
    int keyShift() const noexcept { return keyShift_.load(std::memory_order_relaxed); }

    // ---- For tests ---------------------------------------------------------
    sh1010::Synth& engine() noexcept { return synth_; }
    // What the timer does: the LOAD lamp goes out when the memory is full.
    void syncSequencerButton();

  private:
    struct Sequence {
        std::array<sh1010::Cpu::Step, sh1010::Cpu::kMaxSteps> steps{};
        int length = 0;
        int keyShift = 0;
    };

    void timerCallback() override { syncSequencerButton(); }
    void handleMidi(const juce::MidiMessage& message);

    sh1010::Synth synth_;
    sh1010plug::PanelReader reader_;

    juce::SpinLock sequenceLock_;
    Sequence sequenceMirror_;         // what getStateInformation saves
    Sequence pendingSequence_;        // what setStateInformation brought
    bool sequencePending_ = false;    // both guarded by sequenceLock_

    std::atomic<bool> gate_{false}, clock_{false}, loadEnded_{false};
    std::atomic<int> sequenceLength_{0}, keyShift_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Processor)
};
