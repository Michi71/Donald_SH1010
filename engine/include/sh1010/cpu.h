// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The digital half of the instrument: what the 80C49 does. It reads the
// keyboard and the function buttons, assigns the key that sounds, runs the
// arpeggio and the sequencer from the clock, and hands a pitch, a gate and
// trigger events to the analogue voice.
//
// This is a behavioural model written from the service notes ("CPU PROGRAM")
// and the owner's manual, not an emulation of the mask ROM: the dump in doc/
// holds only the first 176 bytes of the program. Unlike the processor, which
// polls everything every 1.5 to 3.5 ms, the model reacts to each event at
// once, so nothing is quantised to a scan period.
//
// Keys are MIDI note numbers. The 32 keys of the instrument are 53 to 84, but
// any note is accepted, so the plugin is not limited to the short keyboard.
#pragma once

#include <array>
#include <bitset>
#include <cstdint>

#include "calibration.h"

namespace sh1010 {

class Cpu {
  public:
    // Random and Played (the order the keys were pressed in) are not in the SH-101.
    enum class Arp : uint8_t { Off, Up, UpDown, Down, Random, Played };
    enum class Seq : uint8_t { Off, Load, Play };
    // The GATE/TRIG switch of the envelope. It also sets the key priority:
    // last note in GATE+TRIG, lowest note in GATE and LFO.
    enum class GateTrig : uint8_t { GateTrig, Gate, Lfo };
    enum class Portamento : uint8_t { On, Off, Auto };

    struct Step {
        uint8_t note = 60; // key plus the transpose switch at loading time
        bool rest = false;
        bool tie = false; // loaded with LEGATO held: joined to the step before
        uint8_t velocity = 127; // not in the SH-101: how hard the key was struck
        bool slide = false;     // not in the SH-101: glides from the step before, without a new trigger
        uint8_t gate = 0;       // not in the SH-101: its length in percent of the step; 0 takes the panel's
        uint8_t ratchet = 1;    // not in the SH-101: how often it sounds within its time, 1..4
        uint8_t chance = 100;   // not in the SH-101: in how many of a hundred passes it sounds at all
        // Not in the SH-101: the keys that sound with the note in poly mode, 0 where there is none.
        std::array<uint8_t, 3> chord{};
    };
    static constexpr int kStepNotes = 4; // the note and its chord

    static constexpr int kMaxSteps = cal::kSequencerSteps;
    static constexpr int kRecordSteps = 16; // what recording into an empty sequencer makes

    void reset() {
        physical_.reset();
        active_.reset();
        orderCount_ = 0;
        gate_ = false;
        glide_ = false;
        fromSequencer_ = false;
        arpRunning_ = false;
        clockReset_ = false;
        playPos_ = -1;
        chordOpen_ = false;
        recordHolding_ = false;
        recordStep_ = -1;
        keyVelocity_ = sequencerVelocity_ = 127;
        if (seq_ == Seq::Load) seq_ = Seq::Off;
    }

    // ---- Panel ------------------------------------------------------------

    void setGateTrig(GateTrig mode) { gateTrig_ = mode; }
    void setPortamento(Portamento mode) { portamento_ = mode; }
    // The L / M / H switch: -1, 0 or +1 octaves.
    void setTranspose(int octaves) { transpose_ = octaves; }

    void setArp(Arp mode) {
        if (mode == arp_) return;
        arp_ = mode;
        arpRunning_ = false;
        if (seq_ == Seq::Off) startArpOrPlayNormally(false);
    }

    void setSeq(Seq mode) {
        if (mode == seq_) return;
        const Seq previous = seq_;
        seq_ = mode;
        arpRunning_ = false;
        switch (mode) {
        case Seq::Load:
            if (previous == Seq::Play) {
                // Editing: loading goes on after the step that is sounding.
                loadPos_ = playPos_ < 0 ? 0 : playPos_ + 1;
                freshLoad_ = loadPos_ == 0;
            } else {
                loadPos_ = 0;
                freshLoad_ = true;
            }
            leaveSequencerPlay();
            break;
        case Seq::Play:
            playPos_ = -1;
            gate_ = false;
            clockReset_ = true;
            break;
        case Seq::Off:
            leaveSequencerPlay();
            break;
        }
    }

    // The HOLD button or the pedal. While loading, the same button is LEGATO.
    // Not in the SH-101: the arpeggio over several octaves, and how long a
    // sequencer step sounds (as a part of the step; the SH-101 has one half).
    // Poly mode: keys that are down together while loading are one step, not one after the other.
    void setChordLoad(bool on) { chordLoad_ = on; }
    // Not in the SH-101: while the sequence plays, the keys are written into its steps (see keyDown).
    void setRecord(bool on) {
        record_ = on;
        if (!on) recordHolding_ = false;
    }
    bool record() const { return record_; }
    void setArpOctaves(int octaves) { arpOctaves_ = octaves < 1 ? 1 : (octaves > 4 ? 4 : octaves); }
    void setGateLength(float fraction) { gateLength_ = fraction; }
    // How often the step that is playing sounds within its time, and the notes after the first.
    int ratchet() const {
        if (seq_ != Seq::Play || length_ == 0 || playPos_ < 0 || !stepSounds_) return 1;
        const int count = steps_[static_cast<size_t>(playPos_)].ratchet;
        return count < 1 ? 1 : (count > 4 ? 4 : count);
    }
    void ratchetRise() {
        gate_ = true;
        joined_ = false;
        ++trigger_;
        ++noteCount_;
    }
    void ratchetFall() { gate_ = false; }
    float gateLength() const {
        if (seq_ == Seq::Play && length_ > 0 && playPos_ >= 0)
            if (const int own = steps_[static_cast<size_t>(playPos_)].gate; own > 0) return static_cast<float>(own) * 0.01f;
        return gateLength_;
    }

    void setHold(bool on) {
        if (on == hold_) return;
        hold_ = on;
        if (!on && seq_ == Seq::Off) {
            dropReleasedKeys();
            startArpOrPlayNormally(false);
        }
    }

    // The KEY TRANSPOSE button. While loading, the same button is REST.
    void setKeyTransposeButton(bool down) {
        if (down == keyTransposeButton_) return;
        keyTransposeButton_ = down;
        if (down && seq_ == Seq::Load) {
            storeStep({0, true, false});
            chordOpen_ = false;
        }
    }

    // ---- Keyboard ---------------------------------------------------------

    // The velocity (1..127) is kept for the voice and for a step being loaded;
    // the SH-101's own keyboard has none.
    // ahead: the key comes in the later half of the step that plays, and belongs to the one to come (for the
    // recording of a playing sequence).
    void keyDown(int key, int velocity = 127, bool ahead = false) {
        if (key < 0 || key > 127 || physical_[static_cast<size_t>(key)]) return;
        const bool firstKey = physical_.none();
        physical_.set(static_cast<size_t>(key));

        if (seq_ != Seq::Load && keyTransposeButton_) {
            setKeyShiftFrom(key); // the key sets the transposition and is not played
            return;
        }
        if (seq_ == Seq::Play) { // the sequencer has the voice
            if (record_) recordKey(key, velocity < 1 ? 1 : (velocity > 127 ? 127 : velocity), ahead, firstKey);
            return;
        }
        keyVelocity_ = static_cast<uint8_t>(velocity < 1 ? 1 : (velocity > 127 ? 127 : velocity));

        if (holding() && firstKey) { // a new chord replaces the held one
            active_.reset();
            orderCount_ = 0;
        }
        active_.set(static_cast<size_t>(key));
        orderAdd(key);

        if (seq_ == Seq::Load) {
            const auto note = static_cast<uint8_t>(clampNote(key + 12 * transpose_));
            if (chordLoad_ && chordOpen_ && !firstKey && loadPos_ > 0) { // another key of the step that was just loaded
                auto& step = steps_[static_cast<size_t>(loadPos_ - 1)];
                for (auto& more : step.chord)
                    if (more == 0 && note != 0 && note != step.note) {
                        more = note;
                        break;
                    } else if (more == note) {
                        break;
                    }
            } else {
                storeStep({note, false, hold_, keyVelocity_});
                chordOpen_ = seq_ == Seq::Load;
            }
        }

        if (gateTrig_ == GateTrig::Lfo || arpOn()) clockReset_ = true;
        startArpOrPlayNormally(true);
    }

    void keyUp(int key) {
        if (key < 0 || key > 127 || !physical_[static_cast<size_t>(key)]) return;
        physical_.reset(static_cast<size_t>(key));
        if (physical_.none()) {
            chordOpen_ = false; // the next key is the next step
            recordHolding_ = false;
        }
        if (!active_[static_cast<size_t>(key)] || holding()) return;
        active_.reset(static_cast<size_t>(key));
        orderRemove(key);
        if (seq_ != Seq::Play) startArpOrPlayNormally(false);
    }

    void allKeysUp() {
        physical_.reset();
        chordOpen_ = false;
        recordHolding_ = false;
        if (holding()) return;
        active_.reset();
        orderCount_ = 0;
        arpRunning_ = false;
        if (seq_ != Seq::Play) gate_ = false;
    }

    // ---- Clock (the LFO's square wave, or the external clock) --------------

    void clockRise() {
        stepRandom();
        if (seq_ == Seq::Play) {
            if (length_ == 0) return;
            playPos_ = (playPos_ + 1) % length_;
            if (record_ && recordHolding_ && recordStep_ >= 0 && playPos_ != recordStep_) {
                // The keys that were recorded are still down: the step is theirs too, tied to the one before.
                Step held = steps_[static_cast<size_t>(recordStep_)];
                held.tie = true;
                held.slide = false;
                held.ratchet = 1;
                steps_[static_cast<size_t>(playPos_)] = held;
                recordStep_ = playPos_;
            }
            const Step& step = steps_[static_cast<size_t>(playPos_)];
            stepSounds_ = !step.rest;
            if (stepSounds_ && step.chance < 100) { // a draw of its own, which leaves the LFO's random wave as it was
                chanceSeed_ = chanceSeed_ * 1664525u + 1013904223u;
                stepSounds_ = (chanceSeed_ >> 16) % 100u < step.chance;
            }
            if (!stepSounds_) {
                gate_ = false;
                return;
            }
            const bool slid = gate_ && step.slide;
            const bool legato = gate_ && (step.tie || step.slide);
            glide_ = slid || portamento_ == Portamento::On || (portamento_ == Portamento::Auto && legato);
            sequencerNote_ = step.note;
            sequencerVelocity_ = step.velocity;
            fromSequencer_ = true;
            joined_ = legato;
            gate_ = true;
            if (!slid) ++trigger_;
            ++noteCount_;
            return;
        }
        if (arpRunning_) {
            const int key = nextArpKey();
            if (key < 0) return;
            arpKey_ = key;
            currentKey_ = key;
            fromSequencer_ = false;
            glide_ = portamento_ == Portamento::On;
            joined_ = false;
            gate_ = true;
            ++trigger_;
            ++noteCount_;
        }
    }

    void clockFall() {
        // A sequencer step sounds for the high half of the clock, unless the
        // next step is tied to it.
        if (seq_ != Seq::Play || length_ == 0 || !gate_) return;
        if (record_ && recordHolding_ && recordStep_ == playPos_) return; // a key held while recording: the next step will be tied
        const Step& next = steps_[static_cast<size_t>((playPos_ + 1) % length_)];
        if (next.rest || !(next.tie || next.slide)) gate_ = false;
    }

    // ---- What the voice gets ----------------------------------------------

    // The keyboard CV as a MIDI note number: key plus the transpose switch.
    // The VCF's key follow uses this alone.
    int note() const { return fromSequencer_ ? sequencerNote_ : clampNote(currentKey_ + 12 * transpose_ + (arpRunning_ ? 12 * arpOctave_ : 0)); }
    // The key that sounds (without the transpositions), or -1 while the sequencer plays.
    int key() const { return fromSequencer_ ? -1 : currentKey_; }
    // The velocity of the last key, or of the step that is playing (1..127).
    int velocity() const { return fromSequencer_ ? sequencerVelocity_ : keyVelocity_; }
    // KEY TRANSPOSE, in semitones. The processor adds it to the range data,
    // so it reaches the VCO but not the key follow of the VCF.
    int keyShift() const { return keyShift_; }
    bool gate() const { return gate_; }
    // Counts the notes that start: the envelope restarts on each in GATE+TRIG.
    uint32_t triggerCount() const { return trigger_; }
    // Counts every note that begins, also one that glides in without a trigger: poly mode gives each its voices.
    uint32_t noteCount() const { return noteCount_; }
    // Whether that note was joined to the one before (tied or slid) rather than begun anew.
    bool joined() const { return joined_; }
    // Whether the sequencer has the voice; its step is step(playPosition()).
    bool fromSequencer() const { return fromSequencer_; }
    // Whether the portamento circuit is switched in for the current note.
    bool glide() const { return glide_; }
    // The six bits the processor sends to the D/A converter on every clock:
    // the RANDOM waveform of the modulator.
    uint8_t random() const { return random_; }
    // The CLK RST line: the LFO has to start its cycle anew.
    bool takeClockReset() {
        const bool reset = clockReset_;
        clockReset_ = false;
        return reset;
    }

    Arp arp() const { return arp_; }
    bool keyTransposeButton() const { return keyTransposeButton_; }
    Seq seq() const { return seq_; } // leaves Load by itself when the memory is full
    bool hold() const { return hold_; }

    // ---- Sequencer memory (kept by the battery in the instrument) ----------

    int sequenceLength() const { return length_; }
    int playPosition() const { return playPos_; }
    const Step& step(int index) const { return steps_[static_cast<size_t>(index)]; }
    void setSequence(const Step* steps, int count) {
        length_ = count < 0 ? 0 : (count > kMaxSteps ? kMaxSteps : count);
        for (int i = 0; i < length_; ++i) {
            steps_[static_cast<size_t>(i)] = steps[i];
            auto& step = steps_[static_cast<size_t>(i)];
            if (step.note > 127) step.note = 127; // a damaged state may hold anything
            for (auto& more : step.chord)
                if (more > 127) more = 0;
            if (step.ratchet < 1) step.ratchet = 1;
            if (step.ratchet > 4) step.ratchet = 4;
            if (step.chance > 100) step.chance = 100;
        }
        playPos_ = -1;
        if (loadPos_ > length_) loadPos_ = length_; // while loading: the next step follows these, not the ones that were there
    }
    void setKeyShift(int semitones) { keyShift_ = semitones; }
    // Not in the SH-101: the steps are changed while the sequence runs on
    // from where it stands.
    void editSequence(const Step* steps, int count) {
        const int position = playPos_;
        setSequence(steps, count);
        playPos_ = position < length_ ? position : length_ - 1;
    }

  private:
    static int clampNote(int note) { return note < 0 ? 0 : (note > 127 ? 127 : note); }

    // A key while the sequence plays and records: it takes the place of the step that plays, or of the next when
    // it comes late in it. Keys that are down together are one step with a chord in poly mode; held on, they are
    // tied into the steps that follow (see clockRise). An empty sequencer gets a bar of rests to record into.
    void recordKey(int key, int velocity, bool ahead, bool firstKey) {
        if (length_ == 0) {
            length_ = kRecordSteps < kMaxSteps ? kRecordSteps : kMaxSteps;
            for (int i = 0; i < length_; ++i) {
                steps_[static_cast<size_t>(i)] = Step{};
                steps_[static_cast<size_t>(i)].rest = true;
            }
            playPos_ = -1;
        }
        // The step sounds at the pitch the key has: what is added when it plays is taken off here.
        const auto note = static_cast<uint8_t>(clampNote(key + 12 * transpose_ - keyShift_));
        if (chordLoad_ && recordHolding_ && !firstKey && recordStep_ >= 0 && recordStep_ < length_) { // another key of that step
            auto& step = steps_[static_cast<size_t>(recordStep_)];
            for (auto& more : step.chord)
                if (more == 0 && note != 0 && note != step.note) {
                    more = note;
                    break;
                } else if (more == note) {
                    break;
                }
            return;
        }
        const int target = playPos_ < 0 ? 0 : (ahead ? (playPos_ + 1) % length_ : playPos_);
        Step step;
        step.note = note;
        step.velocity = static_cast<uint8_t>(velocity);
        steps_[static_cast<size_t>(target)] = step;
        recordStep_ = target;
        recordHolding_ = true;
        // The step that plays is heard at once, as the sequencer would have played it. In poly mode the key
        // sounds on a voice of its own.
        if (target == playPos_ && !chordLoad_) {
            sequencerNote_ = note;
            sequencerVelocity_ = step.velocity;
            fromSequencer_ = true;
            stepSounds_ = true;
            glide_ = portamento_ == Portamento::On;
            joined_ = false;
            gate_ = true;
            ++trigger_;
            ++noteCount_;
        }
    }

    bool holding() const { return hold_ && seq_ != Seq::Load; }
    bool arpOn() const { return arp_ != Arp::Off && seq_ == Seq::Off; }

    void orderAdd(int key) {
        orderRemove(key);
        order_[static_cast<size_t>(orderCount_++)] = static_cast<uint8_t>(key);
    }

    void orderRemove(int key) {
        int kept = 0;
        for (int i = 0; i < orderCount_; ++i)
            if (order_[static_cast<size_t>(i)] != key) order_[static_cast<size_t>(kept++)] = order_[static_cast<size_t>(i)];
        orderCount_ = kept;
    }

    void dropReleasedKeys() {
        active_ &= physical_;
        int kept = 0;
        for (int i = 0; i < orderCount_; ++i)
            if (active_[order_[static_cast<size_t>(i)]]) order_[static_cast<size_t>(kept++)] = order_[static_cast<size_t>(i)];
        orderCount_ = kept;
    }

    int lowestActive() const {
        for (int key = 0; key < 128; ++key)
            if (active_[static_cast<size_t>(key)]) return key;
        return -1;
    }

    int nextAbove(int key) const {
        for (int k = key + 1; k < 128; ++k)
            if (active_[static_cast<size_t>(k)]) return k;
        return -1;
    }

    int nextBelow(int key) const {
        for (int k = (key > 128 ? 128 : key) - 1; k >= 0; --k)
            if (active_[static_cast<size_t>(k)]) return k;
        return -1;
    }

    // The arpeggio walks the key buffer in the order of the key numbers, not
    // in the order the keys were pressed. Up & down turns round without
    // repeating the outer notes.
    // With more than one octave the walk is repeated an octave further on
    // before it starts anew or turns.
    int nextArpKey() {
        if (active_.none()) return -1;
        const int top = arpOctaves_ - 1;
        if (arpOctave_ > top) arpOctave_ = top;
        int key = -1;
        switch (arp_) {
        case Arp::Up:
            key = nextAbove(arpKey_);
            if (key < 0) {
                key = nextAbove(-1);
                arpOctave_ = arpOctave_ >= top ? 0 : arpOctave_ + 1;
            }
            break;
        case Arp::Down:
            key = nextBelow(arpKey_);
            if (key < 0) {
                key = nextBelow(128);
                arpOctave_ = arpOctave_ <= 0 ? top : arpOctave_ - 1;
            }
            break;
        case Arp::UpDown:
            key = arpUp_ ? nextAbove(arpKey_) : nextBelow(arpKey_);
            if (key < 0 && arpUp_ && arpOctave_ < top) { // on into the next octave
                ++arpOctave_;
                key = nextAbove(-1);
            } else if (key < 0 && !arpUp_ && arpOctave_ > 0) {
                --arpOctave_;
                key = nextBelow(128);
            } else if (key < 0) {
                arpUp_ = !arpUp_;
                key = arpUp_ ? nextAbove(arpKey_) : nextBelow(arpKey_);
            }
            if (key < 0) key = arpKey_;
            break;
        case Arp::Random: {
            arpSeed_ = arpSeed_ * 1664525u + 1013904223u;
            int pick = static_cast<int>((arpSeed_ >> 16) % static_cast<uint32_t>(active_.count()));
            for (key = nextAbove(-1); pick > 0; --pick) key = nextAbove(key);
            arpOctave_ = static_cast<int>((arpSeed_ >> 8) % static_cast<uint32_t>(arpOctaves_));
            break;
        }
        case Arp::Played: {
            if (orderCount_ == 0) return -1;
            if (++arpIndex_ >= orderCount_) {
                arpIndex_ = 0;
                if (arpKey_ >= 0) arpOctave_ = arpOctave_ >= top ? 0 : arpOctave_ + 1;
            }
            key = order_[static_cast<size_t>(arpIndex_)];
            break;
        }
        case Arp::Off:
            break;
        }
        return key;
    }

    // After the set of keys changed: an arpeggio needs a chord; a single key
    // is played as usual.
    void startArpOrPlayNormally(bool keyPressed) {
        if (arpOn() && active_.count() >= 2) {
            if (!arpRunning_) {
                arpRunning_ = true;
                arpUp_ = true;
                arpKey_ = arp_ == Arp::Down ? 128 : -1;
                arpIndex_ = -1;
                arpOctave_ = arp_ == Arp::Down ? arpOctaves_ - 1 : 0; // downwards from the top octave
            }
            gate_ = true;
            return;
        }
        arpRunning_ = false;
        playNormally(keyPressed);
    }

    void playNormally(bool keyPressed) {
        if (orderCount_ == 0) {
            gate_ = false;
            return;
        }
        const int key = gateTrig_ == GateTrig::GateTrig ? order_[static_cast<size_t>(orderCount_ - 1)] : lowestActive();
        const bool legato = gate_;
        if (key != currentKey_ || fromSequencer_ || !legato)
            glide_ = portamento_ == Portamento::On || (portamento_ == Portamento::Auto && legato);
        if (keyPressed || key != currentKey_ || !legato) {
            joined_ = false;
            ++noteCount_;
        }
        currentKey_ = key;
        fromSequencer_ = false;
        gate_ = true;
        if (keyPressed) ++trigger_;
    }

    void leaveSequencerPlay() {
        fromSequencer_ = false;
        gate_ = false;
        dropReleasedKeys();
        if (!physical_.none() && active_.none()) { // keys pressed while the sequencer ran
            active_ = physical_;
            orderCount_ = 0;
            for (int key = 0; key < 128; ++key)
                if (active_[static_cast<size_t>(key)]) order_[static_cast<size_t>(orderCount_++)] = static_cast<uint8_t>(key);
        }
        startArpOrPlayNormally(false);
    }

    void storeStep(Step step) {
        if (freshLoad_) { // loading from the start cancels what was there
            length_ = 0;
            freshLoad_ = false;
        }
        if (loadPos_ < kMaxSteps) {
            steps_[static_cast<size_t>(loadPos_++)] = step;
            if (loadPos_ > length_) length_ = loadPos_;
        }
        if (loadPos_ >= kMaxSteps) seq_ = Seq::Off; // memory full: back to normal playing
    }

    // The interval between the key and the lowest C of the keyboard. The
    // lowest F gives a fifth down, the C keys above give an octave up; keys
    // beyond that octave fold back into it.
    void setKeyShiftFrom(int key) {
        int interval = key - cal::kLowestC;
        if (interval > 12) interval = (interval - 1) % 12 + 1;
        if (interval < -12) interval = -((-interval - 1) % 12 + 1);
        keyShift_ = interval;
    }

    void stepRandom() {
        for (int bit = 0; bit < 6; ++bit) { // six fresh bits, not a shifted copy
            const uint16_t lsb = lfsr_ & 1u;
            lfsr_ = static_cast<uint16_t>(lfsr_ >> 1);
            if (lsb) lfsr_ ^= 0xB400u;
        }
        random_ = static_cast<uint8_t>(lfsr_ & 0x3Fu);
    }

    GateTrig gateTrig_ = GateTrig::GateTrig;
    Portamento portamento_ = Portamento::Off;
    Arp arp_ = Arp::Off;
    Seq seq_ = Seq::Off;
    int transpose_ = 0;
    bool hold_ = false;
    bool chordLoad_ = false;
    bool record_ = false;
    bool recordHolding_ = false; // a recorded key is still down
    int recordStep_ = -1;        // the step it was written to
    bool chordOpen_ = false; // loading: the step just stored takes the keys that follow while one is down
    bool joined_ = false;
    uint32_t noteCount_ = 0;
    bool keyTransposeButton_ = false;

    std::bitset<128> physical_; // keys held down
    std::bitset<128> active_;   // keys that count: held down, or kept by HOLD
    std::array<uint8_t, 128> order_{};
    int orderCount_ = 0;

    int currentKey_ = cal::kLowestC;
    int sequencerNote_ = cal::kLowestC;
    uint8_t sequencerVelocity_ = 127, keyVelocity_ = 127;
    bool fromSequencer_ = false;
    int keyShift_ = 0;
    bool gate_ = false;
    bool glide_ = false;
    uint32_t trigger_ = 0;
    bool clockReset_ = false;

    bool arpRunning_ = false;
    bool arpUp_ = true;
    int arpKey_ = -1;
    int arpOctaves_ = 1, arpOctave_ = 0, arpIndex_ = -1;
    uint32_t arpSeed_ = 0x2545F491u;
    float gateLength_ = 0.5f;
    bool stepSounds_ = false;
    uint32_t chanceSeed_ = 0x1010u;

    std::array<Step, kMaxSteps> steps_{};
    int length_ = 0;
    int loadPos_ = 0;
    int playPos_ = -1;
    bool freshLoad_ = false;

    uint16_t lfsr_ = 0xACE1u;
    uint8_t random_ = 0;
};

} // namespace sh1010
