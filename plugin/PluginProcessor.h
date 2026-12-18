// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <libMTSClient.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <bitset>
#include <atomic>

#include <sh1010/doubling.h>
#include <sh1010/effects.h>
#include <sh1010/synth.h>

#include "MidiLearn.h"
#include "Parameters.h"

// The processor: MIDI in, the engine's one voice out on every channel.
//
// Real time: nothing is allocated, freed or locked on the audio thread. A
// sequence that arrives with a saved state waits behind a spin lock that the
// audio thread only tries.
class DonaldSH1010Processor final : public juce::AudioProcessor,
                                    public clap_juce_extensions::clap_juce_audio_processor_capabilities,
                                    private sh1010plug::NoteModulationSink,
                                    private juce::Timer {
  public:
    DonaldSH1010Processor();
    ~DonaldSH1010Processor() override {
        stopTimer();
        setModulationSink(nullptr);
        if (mts_ != nullptr) MTS_DeregisterClient(mts_);
    }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Donald SH1010"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; } // with MIDI OUT: the notes of the sequencer and the arpeggio
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // The 64 patches of the memory are the host's programs.
    int getNumPrograms() override { return kMemorySlots; }
    int getCurrentProgram() override { return currentPatch(); }
    void setCurrentProgram(int index) override { selectPatch(index); }
    const juce::String getProgramName(int index) override { return slotLabel(index); }
    void changeProgramName(int index, const juce::String& name) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    // Controllers that move parameters; armed from the panel, kept with the state.
    sh1010plug::MidiLearn& midiLearn() noexcept { return midiLearn_; }
    juce::MidiKeyboardState keyboardState; // the editor's keyboard plays through it

    // ---- Patch and pattern memory (as the SH-01A: 8 banks of 8) ------------
    // Called on the message thread. A patch holds the sound's parameters
    // (sh1010plug::kPatchParameters), a pattern the sequencer's steps.
    static constexpr int kMemorySlots = 64;
    struct Sequence {
        std::array<sh1010::Cpu::Step, sh1010::Cpu::kMaxSteps> steps{};
        int length = 0;
        int keyShift = 0;
    };
    static juce::String slotName(int index) { return juce::String(index / 8 + 1) + "-" + juce::String(index % 8 + 1); }
    int currentPatch() const noexcept { return currentPatch_.load(std::memory_order_relaxed); }
    int currentPattern() const noexcept { return currentPattern_.load(std::memory_order_relaxed); }
    juce::String patchName(int index) const; // empty: a slot without a name
    juce::String slotLabel(int index) const; // "2-3 Name"
    // The patch's category: one of sh1010plug::kPatchCategories, or empty for none.
    juce::String patchCategory(int index) const;
    void setPatchCategory(int index, const juce::String& category); // one that is not in the list: none
    // Counts up when a name of the memory changes, for the editor's list.
    int memoryRevision() const noexcept { return memoryRevision_.load(std::memory_order_relaxed); }
    void selectPatch(int index);   // sets the panel from the slot
    void writePatch(int index);    // stores the panel in the slot
    // The slot as the instrument came: its factory patch, or the panel's defaults without a name. Sets the panel
    // when it is the selected slot.
    void restoreFactoryPatch(int index);
    void restoreFactoryPatches(); // all of them
    // A patch as a file: the panel as it stands, under the name of the selected slot.
    juce::String patchFileText() const;
    // Puts such a file into the slot and on the panel; false, changing nothing, when the text is none.
    bool loadPatchFileText(const juce::String& text, int index);
    // ---- Undo, redo and A/B (message thread) ---------------------------------
    // Each change of the sound's parameters is a step of the history once the panel has rested from it for
    // kHistorySettle ticks of the timer: a turn of a knob is one step, so is a patch that was selected. The
    // history goes back kHistorySteps steps and is not saved with the state.
    static constexpr int kHistorySteps = 100;
    static constexpr int kHistorySettle = 20; // at 50 Hz: 0.4 s
    bool canUndo() const noexcept { return historyIndex_ > 0; }
    bool canRedo() const noexcept { return historyIndex_ + 1 < history_.size(); }
    void undo();
    void redo();
    // A and B: two versions of the patch to compare. Choosing the other one keeps the panel in the one it
    // leaves and puts the other on it; at first the other is a copy. Selecting a patch begins anew with A.
    int compareSide() const noexcept { return compareReset_.load(std::memory_order_acquire) ? 0 : compareSide_; } // 0: A, 1: B
    void compare(int side);
    void copyToOtherSide(); // the panel into the other version, which stays as it is otherwise
    // What the timer does: a change that has settled becomes a step.
    void recordHistory();

    void selectPattern(int index); // loads the slot into the sequencer
    void writePattern(int index);  // stores the sequencer's steps in the slot
    // Puts a sequence into the sequencer (a pattern read from a file).
    void setSequence(const Sequence& sequence);
    // For the step editor: what the sequencer holds, and a changed version
    // of it, which a running sequence takes up without starting anew.
    Sequence sequence();
    void editSequence(const Sequence& sequence);
    int playPosition() const noexcept { return playPosition_.load(std::memory_order_relaxed); } // -1 while it does not play

    // ---- Microtuning: a scale file of the Scala format (.scl) ---------------
    // Middle C is the scale's first degree and keeps its pitch. False when
    // the text is not a scale; the tuning in use stays then.
    bool loadTuning(const juce::String& scalaText, const juce::String& name);
    void clearTuning(); // back to equal temperament
    juce::String tuningName() const; // empty: equal temperament
    // MTS-ESP: a master plug-in in the host tunes every client, this one too, and comes before the scale file.
    // Without one, MTS SysEx that comes in over MIDI tunes it, until a scale file is loaded or cleared.
    bool mtsConnected() const;   // a master is there
    juce::String mtsScaleName() const; // the master's scale; empty without one
    bool mtsSysExTuning() const;       // without a master: SysEx tunes now
    // What the TUNING button shows: "EQUAL", the scale file's name, "MTS-ESP: <scale>" or "MTS SYSEX".
    juce::String tuningLabel() const;

    // ---- For the panel's lamps -------------------------------------------
    bool gateLamp() const noexcept { return gate_.load(std::memory_order_relaxed); }
    bool clockLamp() const noexcept { return clock_.load(std::memory_order_relaxed); }
    int sequenceLength() const noexcept { return sequenceLength_.load(std::memory_order_relaxed); }
    int keyShift() const noexcept { return keyShift_.load(std::memory_order_relaxed); }
    void clearKeyShift() noexcept { clearKeyShift_.store(true, std::memory_order_relaxed); } // back to the key of C

    // The layer the editor showed last (not saved with the state).
    std::atomic<int> editorLayer{0};
    // The editor's wheels: pitch bend -1..1 and modulation 0..1. They reach the synth as MIDI would.
    std::atomic<float> wheelBend{0.0f}, wheelMod{0.0f};

    // ---- For tests ---------------------------------------------------------
    sh1010::Synth& engine() noexcept { return synth_; }
    float limiterGain() const noexcept { return limiter_.gain(); } // 1: the limiter does nothing now
    // What the timer does: the LOAD lamp goes out when the memory is full.
    void syncSequencerButton();

    // What the timer does with the controllers and program changes that
    // came in over MIDI: they move the panel on the message thread.
    void applyMidiControls();

  private:
    using PatchValues = std::array<float, static_cast<size_t>(sh1010plug::kPatchParameterCount)>;
    struct ControlChange {
        uint8_t number, value;
    };

    void timerCallback() override {
        recordHistory();
        syncSequencerButton();
        applyMidiControls();
        midiLearn_.apply();
    }
    void handleMidi(const juce::MidiMessage& message);
    PatchValues panelValues() const;
    void setPanel(const PatchValues& values);

    std::vector<PatchValues> history_;
    size_t historyIndex_ = 0;
    PatchValues pending_{}; // the panel as the timer saw it last
    int settling_ = -1;     // ticks since it changed; negative: nothing waits
    std::array<PatchValues, 2> compared_{};
    std::array<bool, 2> compareKept_{};
    int compareSide_ = 0;
    // A patch chosen or a state loaded starts A/B afresh. Either may come from a thread other than the editor's,
    // which alone touches the versions: it is told, and starts afresh when it next asks.
    std::atomic<bool> compareReset_{false};
    void takeCompareReset();

    // CLAP notes (audio thread). A note is kept from its NOTE_ON until the host has been told of its end.
    struct ClapNote {
        int32_t id = -1;
        int16_t port = 0, channel = 0, key = 0;
        bool active = false, held = false;
    };
    static constexpr size_t kClapNotes = 64;
    std::array<ClapNote, kClapNotes> clapNotes_{};
    struct ClapNoteEvent { // what came this block, for the MIDI buffer
        int time;
        int16_t channel, key;
        float velocity;
        bool on;
    };
    std::array<ClapNoteEvent, 256> clapNoteEvents_{};
    int clapNoteEventCount_ = 0;
    std::array<ClapNote, kClapNotes> clapNoteEnds_{}; // ended in the last block, for addOutboundEventsToQueue
    int clapNoteEndCount_ = 0, lastBlockSamples_ = 0;
    void noteModulation(int32_t noteId, int16_t channel, int16_t key, sh1010::NoteTarget target, float amount) noexcept override;
    void endClapNotes(); // the released notes that no longer sound
    void setModulationSink(sh1010plug::NoteModulationSink* sink) {
        for (const auto& modulatable : sh1010plug::kModulatable)
            if (auto* parameter = dynamic_cast<sh1010plug::ModulatableParameter*>(apvts.getParameter(modulatable.id))) parameter->setSink(sink);
    }
  public: // the steps as the text a state keeps them in
    static juce::String encodeSteps(const Sequence& sequence);
    static Sequence decodeSteps(const juce::String& steps);
    static Sequence factoryPattern(size_t slot); // empty where there is none

    int oversampling() const noexcept { return synth_.oversampling(); } // for the tests

    // ---- CLAP: notes with their ids, modulation per note, and the end of each note ----------
    // The notes come in CLAP's own form, so that each keeps its id; a host may then modulate the parameters of
    // sh1010plug::kModulatable for one note alone. When a released note no longer sounds, the host is told.
    bool supportsNoteDialectClap(bool isInput) override { return isInput; }
    bool supportsDirectEvent(uint16_t spaceId, uint16_t type) override;
    void handleDirectEvent(const clap_event_header_t* event, int sampleOffset) override;
    bool supportsOutboundEvents() override { return true; }
    void addOutboundEventsToQueue(const clap_output_events* out, const juce::MidiBuffer& midi, int sampleOffset) override;
    bool supportsVoiceInfo() override { return true; }
    bool voiceInfoGet(clap_voice_info* info) override;

  private:
    // The QUALITY switch: HQ, or HQ while the host renders offline.
    bool highQuality() const noexcept {
        const int quality = reader_.quality();
        return quality == 1 || (quality == 2 && isNonRealtime());
    }

    sh1010::Synth synth_;
    sh1010::Doubling doubling_;
    sh1010::Chorus chorus_;
    sh1010::Ensemble ensemble_;
    sh1010::Delay delay_;
    sh1010::ModEffect modEffect_;
    sh1010::Reverb reverb_;
    sh1010::Limiter limiter_; // last: keeps the output below full scale
    static constexpr int kScratchSamples = 1024;
    // What goes out to the host: the notes of the sequencer and the arpeggio, on channel 1.
    juce::MidiBuffer midiOut_;
    juce::MidiBuffer midiIn_; // the host's MIDI with CLAP's notes, when there are any
    std::bitset<128> midiOutNotes_; // the notes that were begun there and not yet ended
    void collectMidiOut(int offset, bool enabled);
    juce::AudioBuffer<float> scratch_{3, kScratchSamples}; // the unison's side signal, and the channels the host does not give

    juce::String tuningText_, tuningName_; // message thread, guarded by memoryLock_
    std::array<float, 128> pendingTuning_{};
    int tuningPending_ = 0; // 1: set, 2: clear; guarded by sequenceLock_
    // The tuning on the audio thread: the scale file's table, and the one MTS-ESP gives while it tunes.
    MTSClient* mts_ = nullptr;
    std::array<float, 128> scaleTuning_{}, mtsTuning_{};
    bool scaleTuned_ = false;
    int tuningSource_ = 0;                    // 0: equal temperament, 1: the scale file, 2: MTS-ESP
    std::atomic<bool> mtsSysEx_{false};       // SysEx has tuned since the scale file was last loaded or cleared
    bool mtsTuning() const;                   // whether MTS-ESP tunes now
    void updateTuning();                      // at the start of a block
    sh1010plug::PanelReader reader_;

    juce::SpinLock sequenceLock_;
    Sequence sequenceMirror_;         // what getStateInformation saves
    Sequence pendingSequence_;        // what setStateInformation brought
    bool sequencePending_ = false;    // both guarded by sequenceLock_
    bool pendingKeepsPosition_ = false;
    bool pendingSetsKeyShift_ = false; // an edit of the steps leaves the transposition alone

    float wheelBendSent_ = 0.0f, wheelModSent_ = 0.0f; // audio thread
    mutable juce::CriticalSection memoryLock_; // the two memories
    std::array<juce::String, kMemorySlots> patchNames_, patchCategories_;
    static juce::String knownCategory(const juce::String& category); // as in the list, or empty
    PatchValues defaultPatch() const;       // the parameters' defaults
    PatchValues factoryPatch(size_t slot) const; // the defaults for a slot without a factory patch
    std::atomic<int> memoryRevision_{0};
    std::array<PatchValues, kMemorySlots> patches_{};
    std::array<Sequence, kMemorySlots> patterns_{};
    std::atomic<int> currentPatch_{0}, currentPattern_{0};

    // From the audio thread to the timer
    juce::AbstractFifo controlFifo_{256};
    std::array<ControlChange, 256> controls_{};
    std::atomic<int> pendingProgram_{-1};
    // KEY TRANSPOSE stays down after a click until it has done its work: the timer lets it go then.
    std::atomic<bool> releaseKeyTranspose_{false}, clearKeyShift_{false};

    std::atomic<bool> gate_{false}, clock_{false}, loadEnded_{false};
    std::atomic<int> sequenceLength_{0}, keyShift_{0}, playPosition_{-1};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DonaldSH1010Processor)
    sh1010plug::MidiLearn midiLearn_{apvts};
};
