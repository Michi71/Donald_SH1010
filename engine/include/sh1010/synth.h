// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The whole instrument: the panel, the processor model and the one analogue
// voice it drives, following the block diagram of the service notes:
//
//   LFO/CLK --+--> VCO --+                       +--> ENV --+
//   bender ---+          +--> mixer --> VCF --> VCA --> volume
//   CPU: KCV, gate ------+--> sub osc, noise
//
// The voice runs at twice the host rate below 88.2 kHz and is brought back
// down by a half-band filter, so the saturating filter does not alias.
#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>

#include "calibration.h"
#include "cpu.h"
#include "envelope.h"
#include "fastmath.h"
#include "vcf.h"
#include "vco.h"
#include "wavetable.h"

namespace sh1010 {

// The last two LFO waveforms, the two lowest ranges, the assign modes and the
// velocity curves are not in the SH-101: they follow Roland's SH-01A.
enum class LfoWave : uint8_t { Triangle, Square, Random, Noise, Saw, ReverseSaw };
enum class Lfo2Wave : uint8_t { Triangle, Square, Saw, Random };
enum class Range : uint8_t { Feet64, Feet32, Feet16, Feet8, Feet4, Feet2 };
enum class Assign : uint8_t { Mono, Unison, Poly, Chord };
enum class VelocityCurve : uint8_t { Fixed, Light, Medium, Heavy };
enum class PwmMode : uint8_t { Env, Manual, Lfo };
enum class VcaMode : uint8_t { Env, Gate };
// Not in the SH-101: what a row of the modulation matrix takes, and where it sends it.
enum class ModSource : uint8_t { Off, Env3, Env, Lfo, Lfo2, Velocity, Pressure, ModWheel, Key };
// Not in the SH-101: what a host may move for one note alone (CLAP's polyphonic modulation), each by the
// panel's own measure: sliders 0..1, TUNE -1..1.
enum class NoteTarget : uint8_t {
    Cutoff, Resonance, VcfEnv, PulseWidth, PulseLevel, SawLevel, SubLevel, NoiseLevel, Vco2Level, WaveLevel, WavePosition, Tune, Saturation
};
inline constexpr size_t kNoteTargets = 13;

enum class ModDest : uint8_t { Pitch, Vco2Pitch, PulseWidth, Vco2Level, Cutoff, FilterFm, Level, WavePosition };

// Every control of the front panel. Sliders and knobs are 0..1 as they stand.
struct Panel {
    // MODULATOR
    float lfoRate = 0.6f;
    LfoWave lfoWave = LfoWave::Triangle;
    // VCO
    float vcoMod = 0.0f;
    Range range = Range::Feet8;
    float pulseWidth = 0.0f;
    PwmMode pwmMode = PwmMode::Manual;
    // SOURCE MIXER
    float pulseLevel = 0.0f;
    float sawLevel = 1.0f;
    float subLevel = 0.0f;
    SubMode subMode = SubMode::OneOctave;
    float noiseLevel = 0.0f;
    // VCF
    float cutoff = 1.0f;
    float resonance = 0.0f;
    float vcfEnv = 0.0f;
    float vcfMod = 0.0f;
    float vcfKybd = 0.0f;
    // VCA
    VcaMode vcaMode = VcaMode::Env;
    // ENV
    float attack = 0.0f;
    float decay = 0.5f;
    float sustain = 1.0f;
    float release = 0.2f;
    Cpu::GateTrig gateTrig = Cpu::GateTrig::GateTrig;
    // Controllers
    float volume = 0.8f;
    float portamentoTime = 0.0f;
    Cpu::Portamento portamentoMode = Cpu::Portamento::Off;
    int transpose = 0;     // L / M / H: -1, 0, +1
    float bendVco = 0.17f; // sensitivity sliders of the bender
    float bendVcf = 0.0f;
    float lfoMod = 0.3f; // depth of the LFO when the bender is pushed away
    float tune = 0.0f;   // -1..1, 50 cents each way
    // Function buttons
    bool hold = false;
    bool keyTranspose = false;
    bool seqRecord = false;     // not in the SH-101: the keys are written into the steps of the sequence that plays
    Cpu::Arp arp = Cpu::Arp::Off;
    Cpu::Seq seq = Cpu::Seq::Off;
    // Beyond the SH-101 (after the SH-01A)
    bool lfoAdvanced = false;    // the RATE slider reaches far into the audio range
    bool noiseVariation = false; // a darker noise
    Assign assign = Assign::Mono;
    std::array<bool, 3> chordOn{};   // chord mode: voices 2 to 4 ...
    std::array<int, 3> chordShift{}; // ... and their distance from the key in semitones
    VelocityCurve velocity = VelocityCurve::Fixed;
    float masterTune = 440.0f; // Hz for A4
    // Beyond the SH-101 (after Softube's Model 82)
    bool leverSwitch = true;    // LFO MOD as in the instrument, on or off; otherwise by degrees
    float velToVcf = 0.0f;      // how far the key velocity opens the filter ...
    float velToVca = 0.0f;      // ... and how far it sets the level
    float pressureToVcf = 0.0f; // the same for the pressure on the keys (aftertouch)
    float pressureToVca = 0.0f;
    float drive = 0.0f; // overdrive after the VCA
    // Beyond the SH-101 (after the TAL BassLine 101)
    bool fmPulse = false, fmSaw = false, fmSub = false, fmNoise = false; // what modulates the cutoff at audio rate ...
    float fmAmount = 0.0f;                                               // ... and how far
    bool filterTwoPole = false; // 12 dB per octave instead of 24
    bool lfoInvert = false;     // the LFO's waveform upside down
    bool lfoKeyTrigger = false; // every key restarts the LFO
    bool vcoModSnap = false;    // the depth of the VCO's MOD slider in whole semitones
    // Beyond the SH-101: more voices, and a sequencer and arpeggio with swing.
    int polyVoices = 4;         // 1..8 keys at once in poly mode
    int unisonVoices = 4;       // 2..8 voices in the unison stack ...
    float unisonDetune = 0.5f;  // ... and how far they are spread: 11 cents each way in the middle
    int arpOctaves = 1;         // the arpeggio's walk over 1..4 octaves
    float shuffle = 0.0f;       // every second step late, by up to half a step
    float gateLength = 0.5f;    // how long a sequencer step sounds, as a part of the step
    // Beyond the SH-101: more to shape the sound with.
    bool filterEnv = false; // the VCF follows an envelope of its own ...
    float filterAttack = 0.0f, filterDecay = 0.5f, filterSustain = 0.5f, filterRelease = 0.3f; // ... with these sliders
    float lfo2Rate = 0.5f;  // a second LFO, with the first one's range ...
    Lfo2Wave lfo2Wave = Lfo2Wave::Triangle;
    float lfo2Vco = 0.0f, lfo2Vcf = 0.0f, lfo2Pw = 0.0f; // ... to pitch, cutoff and pulse width
    float highPass = 0.0f;    // a high-pass after the VCA: off at the bottom, 20 Hz to 2.5 kHz
    float unisonWidth = 0.0f; // the unison's voices spread between left and right
    bool mpe = false;         // bend, pressure and timbre arrive per note, by its MIDI channel
    bool envFull = false;       // the ENV slider of the VCF over the filter's whole range
    float velToEnv = 0.0f;      // how far the key velocity deepens the filter's envelope
    // Beyond the SH-101: a second oscillator, a third envelope and a matrix that sends modulation about.
    float vco2Level = 0.0f; // in the source mixer; at nothing, and with no ring modulation, the oscillator rests
    Vco2Wave vco2Wave = Vco2Wave::Saw;
    int vco2Interval = 0;    // semitones from the first oscillator, -24..24
    float vco2Fine = 0.0f;   // -1..1, a semitone each way
    bool vco2Sync = false;   // it starts anew with every period of the first
    float ringLevel = 0.0f;  // the product of the two oscillators, in the source mixer
    float env3Attack = 0.0f, env3Decay = 0.5f, env3Sustain = 0.0f, env3Release = 0.3f;
    struct ModRow {
        ModSource source = ModSource::Off;
        ModDest dest = ModDest::Pitch;
        float amount = 0.0f; // -1..1
    };
    std::array<ModRow, 4> matrix{};
    // Beyond the SH-101: an oscillator that reads tables, and more outputs of the filter.
    float waveLevel = 0.0f; // in the source mixer; at nothing the oscillator rests
    WaveSet waveSet = WaveSet::Harmonic;
    float wavePosition = 0.0f; // 0..1 through the set's waveforms
    int waveOctave = 0;        // -2..2 from the first oscillator
    FilterType filterType = FilterType::LowPass;
    // Beyond the SH-101: the voices are not alike, as the parts of an analogue instrument are not. Each has
    // its own tuning, cutoff, envelope times and pulse width a little off, and its pitch wanders slowly.
    float drift = 0.0f; // 0..1, nothing at the bottom
    // Beyond the SH-101: the filter's four stages limit as their OTAs would when driven hard (see vcf.h).
    float filterSaturation = 0.0f; // 0..1, linear at the bottom as in the measurements
    // Beyond the SH-101: the second oscillator moves the first one's frequency (linear FM), by a depth of its own
    // and by the envelope.
    float vco2Fm = 0.0f;    // 0..1
    float vco2FmEnv = 0.0f; // 0..1, added by the envelope
};

// Halves the sample rate: a windowed-sinc low-pass at a quarter of the input
// rate (Blackman-Harris). With 95 taps, the last stage, its stop band lies
// below -90 dB. In the HQ mode a shorter one comes before it, from four times
// the rate to twice: there only what would fold into the audible band below
// the final rate's half must go, and the second stage takes the rest.
template <int Taps, int Mask>
class HalvingFilter {
  public:
    HalvingFilter() {
        const double pi = 3.14159265358979323846;
        double sum = 0.0;
        for (int n = 0; n < kTaps; ++n) {
            const int m = n - (kTaps - 1) / 2;
            const double sinc = m == 0 ? 0.5 : std::sin(0.5 * pi * m) / (pi * m);
            const double x = 2.0 * pi * n / (kTaps - 1);
            const double window = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2.0 * x) - 0.01168 * std::cos(3.0 * x);
            taps_[static_cast<size_t>(n)] = static_cast<float>(sinc * window);
            sum += sinc * window;
        }
        for (float& tap : taps_) tap = static_cast<float>(tap / sum);
    }

    void reset() { history_.fill(0.0f); }

    float process(float first, float second) {
        history_[static_cast<size_t>(pos_)] = first;
        pos_ = (pos_ + 1) & kMask;
        history_[static_cast<size_t>(pos_)] = second;
        pos_ = (pos_ + 1) & kMask;
        float out = 0.0f;
        int index = pos_;
        for (int n = 0; n < kTaps; ++n) {
            index = (index - 1) & kMask;
            out += taps_[static_cast<size_t>(n)] * history_[static_cast<size_t>(index)];
        }
        return out;
    }

  private:
    static constexpr int kTaps = Taps;
    static constexpr int kMask = Mask;
    static_assert(Mask + 1 >= Taps && ((Mask + 1) & Mask) == 0);
    std::array<float, kTaps> taps_{};
    std::array<float, kMask + 1> history_{};
    int pos_ = 0;
};

using Decimator = HalvingFilter<95, 127>;
using PreDecimator = HalvingFilter<47, 63>;

class Synth {
  public:
    Panel panel;

    void prepare(double sampleRate) {
        WaveTables::get(); // made here, not when the first note needs them
        sampleRate_ = sampleRate;
        oversampling_ = factor();
        setRate();
        reset();
    }

    // Not in the SH-101: the HQ mode runs the voices at twice the rate again (four times at 44.1 and 48 kHz,
    // twice at 88.2 and 96 kHz, where they otherwise run at the output's rate). What the voices make above
    // the audible band then folds back less: the saturating filter, the drive, the ring modulator, hard
    // sync and fast filter FM. It may change while notes sound; they go on.
    void setHighQuality(bool high) {
        if (high == highQuality_) return;
        highQuality_ = high;
        if (sampleRate_ <= 0.0) return; // prepare() comes yet
        oversampling_ = factor();
        setRate();
        decimator_.reset();
        sideDecimator_.reset();
        preDecimator_.reset();
        preSideDecimator_.reset();
        noiseTick_ = 0;
        applyPanel(); // the increments and envelopes in the new rate
    }
    bool highQuality() const { return highQuality_; }

    // Not in the SH-101: modulation for one key alone, added to the panel for the voices that play it (in mono
    // mode the one voice while that key sounds). It stays until it is set to nothing or cleared.
    void setNoteModulation(int key, NoteTarget target, float amount) {
        if (key < 0 || key > 127) return;
        if (!std::isfinite(amount)) amount = 0.0f; // not a number: none, rather than a filter stuck at NaN
        noteMod_[static_cast<size_t>(key)][static_cast<size_t>(target)] = amount;
        noteModded_.set(static_cast<size_t>(key));
    }
    void clearNoteModulation(int key) {
        if (key < 0 || key > 127) return;
        noteMod_[static_cast<size_t>(key)].fill(0.0f);
        noteModded_.reset(static_cast<size_t>(key));
    }
    // Whether a voice still sounds the key, its release included: until then its note has not ended.
    bool keySounding(int key) const {
        for (const auto& voice : voices_)
            if (voice.modKey == key && !voice.idle()) return true;
        return false;
    }

  private:
    int factor() const { return (sampleRate_ < 88000.0 ? 2 : 1) * (highQuality_ ? 2 : 1); }
    void setRate() {
        fs_ = sampleRate_ * oversampling_;
        smooth_ = coefficient(0.005);
        dcCoef_ = coefficient(1.0 / (2.0 * kPi * 5.0));
        gateAttack_ = coefficient(cal::kGateAttackSec);
        gateRelease_ = coefficient(cal::kGateReleaseSec);
        wanderCoef_ = coefficient(cal::kDriftWanderSec);
        wanderStep_ = static_cast<float>(cal::kDriftWanderStepSec * fs_);
    }

  public:

    void reset() {
        cpu_.reset();
        for (size_t i = 0; i < voices_.size(); ++i) {
            voices_[i] = Voice{};
            vcfs_.reset(i);
            seedSpread(voices_[i], i);
        }
        decimator_.reset();
        sideDecimator_.reset();
        preDecimator_.reset();
        preSideDecimator_.reset();
        noiseTick_ = 0;
        lfoPhase_ = 0.0;
        extPhase_ = 0.0;
        clockHigh_ = false;
        pendingRise_ = pendingFall_ = false;
        lastTrigger_ = cpu_.triggerCount();
        lastNote_ = cpu_.noteCount();
        keysToLine_ = lineToVoices_ = lineGate_ = false;
        lineCount_ = 0;
        bender_ = 0.0f;
        modLever_ = 0.0f;
        pressureTarget_ = pressure_ = 0.0f;
        pedal_ = false;
        lfoJump_ = lfoRestart_ = false;
        drive_ = panel.drive;
        driveDc_ = 0.0f;
        pink_ = {};
        age_ = 0;
        assign_ = panel.assign;
        requestedSeq_ = cpu_.seq();
        applyPanel();
        cutoff_ = cutoffTarget_;
        resonance_ = resonanceTarget_;
        width_ = widthTarget_;
        volume_ = volumeTarget_;
        for (size_t i = 0; i < level_.size(); ++i) level_[i] = levelTarget_[i];
    }

    Cpu& cpu() { return cpu_; }
    const Cpu& cpu() const { return cpu_; }

    // ---- Playing ----------------------------------------------------------

    // The switches and buttons of the panel count from the moment they are
    // set: a key pressed right after one of them changed already meets it.
    // The velocity (0..1) counts with a velocity curve or one of the velocity
    // sliders only.
    // channel: the MIDI channel the key came on (0..15), for MPE.
    void noteOn(int note, float velocity = 1.0f, int channel = 0) {
        applyButtons();
        lastChannel_ = static_cast<size_t>(std::clamp(channel, 0, 15));
        if (panel.lfoKeyTrigger && cpu_.seq() != Cpu::Seq::Play) lfoRestart_ = true;
        const bool sets = panel.keyTranspose && cpu_.seq() != Cpu::Seq::Load; // the key sets the transposition and is not played
        // In poly mode the processor reads the keys only where it has a use for them: for the arpeggio, for
        // a step being loaded, for KEY TRANSPOSE; else they go to the voices alone, as they always did.
        const bool poly = assign_ == Assign::Poly;
        if (!poly || keysToLine_ || sets || cpu_.seq() != Cpu::Seq::Off)
            cpu_.keyDown(note, static_cast<int>(std::lround(std::clamp(velocity, 0.0f, 1.0f) * 127.0f)), lateInStep());
        if (poly && !keysToLine_ && !sets) polyOn(note, velocity);
    }
    // Whether the clock is past the middle of the step that plays: a key recorded now belongs to the next.
    bool lateInStep() const {
        if (riseLate_) return true; // a shuffled step that has not begun yet
        const double late = clockOdd_ ? 0.5 * static_cast<double>(panel.shuffle) : 0.0;
        const double clockPhase = extClock_ ? extPhase_ : lfoPhase_;
        return (clockPhase - late) / (1.0 - late) > 0.5;
    }
    void noteOff(int note) {
        applyButtons();
        if (assign_ == Assign::Poly) polyOff(note);
        cpu_.keyUp(note);
    }
    void allNotesOff() {
        cpu_.allKeysUp();
        for (auto& voice : voices_) voice.gate = voice.held = voice.line = false;
        lineCount_ = 0;
    }
    // The bender lever sideways, -1..1.
    void setBender(float position) { bender_ = std::clamp(position, -1.0f, 1.0f); }
    // The bender lever pushed away (in the instrument a switch): 0..1.
    void setModLever(float amount) { modLever_ = std::clamp(amount, 0.0f, 1.0f); }
    // The pressure on the keys after they are down (aftertouch), 0..1.
    void setPressure(float amount) { pressureTarget_ = std::clamp(amount, 0.0f, 1.0f); }
    // MPE: what a note's own channel says. bend in semitones, pressure 0..1,
    // timbre -1..1 (controller 74 about its middle).
    void setChannelBend(int channel, float semitones) { channelBend_[static_cast<size_t>(channel & 15)] = semitones; }
    void setChannelPressure(int channel, float amount) { channelPressure_[static_cast<size_t>(channel & 15)] = std::clamp(amount, 0.0f, 1.0f); }
    void setChannelTimbre(int channel, float amount) { channelTimbre_[static_cast<size_t>(channel & 15)] = std::clamp(amount, -1.0f, 1.0f); }
    // Microtuning: how far each MIDI note lies from equal temperament, in
    // semitones (128 values), or nullptr for equal temperament.
    void setTuning(const float* offsets) {
        tuned_ = offsets != nullptr;
        for (size_t i = 0; i < 128; ++i) tuning_[i] = tuned_ ? offsets[i] : 0.0f;
    }
    // The pedal at the HOLD jack.
    void setHoldPedal(bool down) { pedal_ = down; }

    // EXT CLK IN: with a plug in the jack the arpeggio, the sequencer and the
    // random voltage follow the external clock and the LFO only modulates.
    // restarts: the clock is the instrument's own (a tempo of its own, not in
    // the SH-101) and starts anew where the LFO would: with a key in arpeggio
    // or LFO trigger mode, and when the sequencer starts.
    void setExternalClock(bool plugged, double stepsPerSecond, bool restarts = false) {
        extClock_ = plugged;
        extHz_ = stepsPerSecond;
        extRestarts_ = restarts;
    }

    // Where the external clock stands in its cycle (0..1, high in the first
    // half). Small deviations from the model's own count are left alone; a
    // jump, as when the transport starts or loops, is followed.
    void syncExternalClock(double phase) {
        double difference = phase - extPhase_;
        difference -= std::floor(difference + 0.5);
        if (std::abs(difference) < 0.02) return;
        extPhase_ = phase - std::floor(phase);
        if (!extClock_) return;
        pendingRise_ = extPhase_ < 0.5;
        pendingFall_ = !pendingRise_;
    }

    // The LFO in step with a tempo: so many cycles a second instead of what
    // the RATE slider says. A key no longer restarts it.
    void setLfoSync(bool on, double cyclesPerSecond) {
        lfoSync_ = on;
        lfoSyncHz_ = cyclesPerSecond;
    }

    // Where the synced LFO stands in its cycle (0..1), as for the external clock.
    void syncLfo(double phase) {
        double difference = phase - lfoPhase_;
        difference -= std::floor(difference + 0.5);
        if (std::abs(difference) < 0.02) return;
        lfoPhase_ = phase - std::floor(phase);
        lfoJump_ = true;
    }

    // ---- Audio ------------------------------------------------------------

    // side: what the unison's width puts between the channels; left is
    // out + side, right out - side. Without it the output is the SH-101's one.
    void render(float* out, int numSamples, float* side = nullptr) {
        applyPanel();
        lineEventCount_ = 0;
        const bool wide = side != nullptr && sideGain_ > 0.0f;
        if (wide && !wasWide_) {
            sideDecimator_.reset();
            preSideDecimator_.reset();
        }
        wasWide_ = wide;
        if (oversampling_ == 4) {
            for (int i = 0; i < numSamples; ++i) {
                renderSample_ = i;
                float main[4], sides[4];
                for (int j = 0; j < 4; ++j) {
                    main[j] = tick();
                    sides[j] = side_;
                }
                const float a = preDecimator_.process(main[0], main[1]);
                out[i] = decimator_.process(a, preDecimator_.process(main[2], main[3]));
                if (wide) {
                    const float b = preSideDecimator_.process(sides[0], sides[1]);
                    side[i] = sideDecimator_.process(b, preSideDecimator_.process(sides[2], sides[3]));
                }
            }
        } else if (oversampling_ == 2) {
            for (int i = 0; i < numSamples; ++i) {
                renderSample_ = i;
                const float first = tick();
                const float firstSide = side_;
                out[i] = decimator_.process(first, tick());
                if (wide) side[i] = sideDecimator_.process(firstSide, side_);
            }
        } else {
            for (int i = 0; i < numSamples; ++i) {
                renderSample_ = i;
                out[i] = tick();
                if (wide) side[i] = side_;
            }
        }
        if (side != nullptr && !wide) std::fill(side, side + numSamples, 0.0f);
    }

    // ---- The notes of the sequencer and the arpeggio, for a MIDI output ------

    // Not in the SH-101: what the sequencer and the arpeggio play, as notes that begin and end, with the key
    // transposition and, in poly mode, the chords of the steps. A step that is tied or slid to begins its note
    // before the one before ends (legato); on the same key the note goes on. The keys themselves are not among
    // them. The events are those of the last call of render(), `sample` counting from its first.
    struct LineEvent {
        int sample = 0;
        uint8_t note = 60, velocity = 127;
        bool on = false;
    };
    static constexpr int kLineEvents = 256;
    int lineEventCount() const { return lineEventCount_; }
    const LineEvent& lineEvent(int index) const { return lineEvents_[static_cast<size_t>(index)]; }

    // ---- For the panel's lamps and for tests -------------------------------

    bool gate() const {
        if (assign_ != Assign::Poly) return cpu_.gate();
        for (const auto& voice : voices_)
            if (voice.gate) return true;
        return false;
    }
    bool clockHigh() const { return clockHigh_; }
    float envelope() const { return voices_[0].env.level(); }
    double lfoHz() const { return lfoInc_ * fs_; }
    int oversampling() const { return oversampling_; }
    // Voices with their gate on.
    int soundingVoices() const {
        int count = 0;
        for (const auto& voice : voices_) count += voice.gate ? 1 : 0;
        return count;
    }

  private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr size_t kVoices = static_cast<size_t>(cal::kVoices);

    // One VCO, VCF, VCA and envelope. The SH-101 is the first of them.
    struct Voice {
        Vco vco;
        Envelope env;
        Envelope env2; // the filter's own, when it is switched in
        Vco2 vco2;
        WaveOscillator wave;
        Envelope env3; // for the matrix
        double glideCv = cal::kLowestC; // the keyboard CV after the portamento, as a note number
        double target = cal::kLowestC;
        float dc = 0.0f;
        float gateLevel = 0.0f;
        float velocity = 1.0f;
        float detune = 0.0f; // semitones
        float pan = 0.0f;    // -1..1, the unison's place between the channels
        size_t channel = 0;  // MPE: the MIDI channel of its key
        float bend = 0.0f, pressure = 0.0f, timbre = 0.0f; // ... and what that channel says, smoothed
        // DRIFT: the voice's own offsets of tuning, cutoff, envelope times and pulse width, -1..1 ...
        std::array<float, 4> spread{};
        // ... and the slow wander of its pitch, -1..1, towards a target that changes now and then.
        float wander = 0.0f, wanderTarget = 0.0f;
        int wanderCount = 0;
        uint32_t wanderSeed = 1;
        // Modulation of its note alone: the key it is taken from (-1: none), what it comes to in the voice's
        // own measures (see NoteTarget), and where that is moving to.
        int modKey = -1;
        std::array<float, kNoteTargets> noteMod{}, noteModTarget{};
        float fmLast = 0.0f; // the second oscillator's last sample, for the FM
        bool noteModded = false;
        bool gate = false;
        bool glide = false;
        bool retrigger = false;
        // Poly mode only
        int key = -1;
        bool held = false; // the key is down (the gate may outlast it with HOLD)
        bool line = false; // played by the sequencer or the arpeggio, not by a key
        uint32_t age = 0;

        bool idle() const { return !gate && env.level() <= 0.0f && gateLevel < 1.0e-4f; }
    };

    float coefficient(double seconds) const { return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * fs_))); }

    enum Spread : size_t { kSpreadPitch, kSpreadCutoff, kSpreadEnv, kSpreadWidth };

    // DRIFT: every voice draws its offsets once, the same each time, so that a patch sounds alike from one
    // load to the next. The first voice is the reference and keeps none.
    static uint32_t nextRandom(uint32_t& seed) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    }
    static float uniform(uint32_t& seed) { return static_cast<float>(nextRandom(seed) >> 8) * (2.0f / 16777215.0f) - 1.0f; }
    static void seedSpread(Voice& voice, size_t index) {
        uint32_t seed = 0x2545F491u * static_cast<uint32_t>(index + 1);
        for (int i = 0; i < 4; ++i) nextRandom(seed); // away from the plain multiples
        for (float& offset : voice.spread) offset = index == 0 ? 0.0f : uniform(seed);
        voice.wanderSeed = seed | 1u;
    }
    // The next step of a voice's wander: a new target, now and then, which the pitch follows slowly.
    void wander(Voice& voice) {
        if (--voice.wanderCount <= 0) {
            voice.wanderTarget = uniform(voice.wanderSeed);
            voice.wanderCount = static_cast<int>(wanderStep_ * (0.5f + 0.5f * (uniform(voice.wanderSeed) + 1.0f))); // a half to one and a half times the step
        }
        voice.wander += (voice.wanderTarget - voice.wander) * wanderCoef_;
    }

    // ---- Poly mode: the keys go to the voices directly.
    void polyOn(int note, float velocity) {
        const int pitch = std::clamp(note + 12 * panel.transpose, 0, 127);
        Voice* pick = nullptr;
        const auto count = static_cast<size_t>(polyVoices_);
        for (size_t i = 0; i < count; ++i)
            if (voices_[i].key == note && voices_[i].gate) pick = &voices_[i]; // the same key again
        if (pick == nullptr)
            for (size_t i = 0; i < count; ++i)
                if (!voices_[i].gate && (pick == nullptr || voices_[i].age < pick->age)) pick = &voices_[i]; // the one silent longest
        if (pick == nullptr) pick = oldestVoice(false);
        pick->retrigger = pick->gate;
        pick->key = note;
        if (pick->modKey != note) { // a key of its own: none of the last one's modulation
            pick->noteMod.fill(0.0f);
            pick->noteModded = false;
        }
        pick->modKey = note;
        pick->target = pitch;
        pick->glide = panel.portamentoMode == Cpu::Portamento::On;
        pick->velocity = velocity;
        pick->channel = lastChannel_;
        pick->pan = 0.0f;
        pick->detune = 0.0f;
        pick->line = false;
        pick->gate = pick->held = true;
        pick->age = ++age_;
    }
    // The voice a new note takes when none is free: the oldest of its own kind (the keys' or the line's), so
    // that neither silences the other while it has voices of its own; then the oldest of all.
    Voice* oldestVoice(bool line) {
        const auto count = static_cast<size_t>(polyVoices_);
        Voice* pick = nullptr;
        for (size_t i = 0; i < count; ++i)
            if (voices_[i].line == line && (pick == nullptr || voices_[i].age < pick->age)) pick = &voices_[i];
        if (pick == nullptr)
            for (size_t i = 0; i < count; ++i)
                if (pick == nullptr || voices_[i].age < pick->age) pick = &voices_[i];
        return pick;
    }

    // ---- Poly mode: what the sequencer and the arpeggio play goes to voices of its own, so that every note
    // rings out while the next ones sound, and the keys play along on the voices that are left.
    size_t lineOn(int pitch, float velocity, bool glide) {
        const auto count = static_cast<size_t>(polyVoices_);
        Voice* pick = nullptr;
        for (size_t i = 0; i < count; ++i)
            if (!voices_[i].gate && (pick == nullptr || voices_[i].age < pick->age)) pick = &voices_[i]; // the one silent longest
        if (pick == nullptr) pick = oldestVoice(true);
        pick->retrigger = pick->gate;
        pick->key = -1;
        pick->modKey = -1; // the sequencer's and the arpeggio's notes are their own
        pick->held = false;
        pick->line = true;
        pick->target = pitch;
        pick->glide = glide;
        pick->velocity = velocity;
        pick->channel = lastChannel_;
        pick->pan = 0.0f;
        pick->detune = 0.0f;
        pick->gate = true;
        pick->age = ++age_;
        return static_cast<size_t>(pick - voices_.data());
    }
    void lineOff() {
        for (auto& voice : voices_)
            if (voice.line && voice.gate) {
                voice.gate = false;
                voice.age = ++age_;
            }
        lineCount_ = 0;
    }
    void playLine() {
        const uint32_t count = cpu_.noteCount();
        const uint32_t trigger = cpu_.triggerCount();
        const bool begins = count != lastNote_;
        const bool retrigger = trigger != lastTrigger_ && panel.gateTrig == Cpu::GateTrig::GateTrig;
        lastNote_ = count;
        lastTrigger_ = trigger;
        if (!cpu_.gate()) {
            if (lineCount_ > 0 || lineGate_) lineOff();
            lineGate_ = false;
            return;
        }
        lineGate_ = true;
        if (!begins) return;
        // The notes of what begins: a sequencer step may hold a chord.
        std::array<int, Cpu::kStepNotes> notes{};
        size_t wanted = 0;
        notes[wanted++] = cpu_.note();
        if (cpu_.fromSequencer() && cpu_.playPosition() >= 0)
            for (const uint8_t more : cpu_.step(cpu_.playPosition()).chord)
                if (more != 0) notes[wanted++] = more;
        const float velocity = static_cast<float>(cpu_.velocity()) * (1.0f / 127.0f);
        std::array<size_t, Cpu::kStepNotes> now{};
        if (cpu_.joined()) { // tied or slid: the voices that sound move on
            size_t kept = 0;
            for (size_t i = 0; i < lineCount_; ++i) {
                auto& voice = voices_[lineVoice_[i]];
                if (!(voice.line && voice.gate)) continue; // a key took it
                if (kept < wanted) {
                    voice.target = notes[kept];
                    voice.glide = cpu_.glide();
                    voice.velocity = velocity;
                    if (retrigger) voice.retrigger = true;
                    now[kept++] = lineVoice_[i];
                } else {
                    voice.gate = false;
                    voice.age = ++age_;
                }
            }
            for (size_t i = kept; i < wanted; ++i) now[i] = lineOn(notes[i], velocity, cpu_.glide());
        } else {
            lineOff(); // what sounded rings out
            for (size_t i = 0; i < wanted; ++i) now[i] = lineOn(notes[i], velocity, cpu_.glide());
        }
        lineVoice_ = now;
        lineCount_ = wanted;
    }
    void polyOff(int note) {
        for (auto& voice : voices_) {
            if (voice.key != note || !voice.held) continue;
            voice.held = false;
            if (!(panel.hold || pedal_)) {
                voice.gate = false;
                voice.age = ++age_;
            }
        }
    }

    // What the processor reads from the panel.
    void applyButtons() {
        const int polyVoices = std::clamp(panel.polyVoices, 1, cal::kVoices);
        if (panel.assign != assign_ || polyVoices != polyVoices_) { // nothing hangs over from the other mode
            allNotesOff();
            assign_ = panel.assign;
            polyVoices_ = polyVoices;
        }
        cpu_.setChordLoad(assign_ == Assign::Poly);
        cpu_.setArpOctaves(panel.arpOctaves);
        cpu_.setGateLength(panel.gateLength);
        cpu_.setGateTrig(panel.gateTrig);
        cpu_.setPortamento(panel.portamentoMode);
        cpu_.setTranspose(panel.transpose);
        // The LOAD and PLAY buttons act when they change: loading ends by
        // itself when the memory is full (see Cpu::seq()), and a panel that
        // still shows LOAD must not start it again.
        if (panel.seq != requestedSeq_) {
            requestedSeq_ = panel.seq;
            cpu_.setSeq(panel.seq);
        }
        cpu_.setArp(panel.arp);
        cpu_.setHold(panel.hold || pedal_);
        cpu_.setKeyTransposeButton(panel.keyTranspose);
        cpu_.setRecord(panel.seqRecord);
        // Poly mode: the sequencer's steps and the arpeggio's notes go to the voices (see playLine). The
        // arpeggio takes the keys with it; over a playing sequence they sound themselves.
        const bool poly = assign_ == Assign::Poly;
        const bool keysToLine = poly && cpu_.arp() != Cpu::Arp::Off && cpu_.seq() == Cpu::Seq::Off;
        const bool lineToVoices = keysToLine || (poly && cpu_.seq() == Cpu::Seq::Play);
        if (keysToLine && !keysToLine_) // the keys that sound belong to the arpeggio now
            for (auto& voice : voices_)
                if (!voice.line && voice.gate) {
                    voice.gate = voice.held = false;
                    voice.age = ++age_;
                }
        if (lineToVoices != lineToVoices_) {
            if (!lineToVoices) lineOff();
            lastNote_ = cpu_.noteCount() - (lineToVoices && cpu_.gate() ? 1u : 0u); // a note that sounds already is taken up
            lastTrigger_ = cpu_.triggerCount();
            lineGate_ = false;
        }
        keysToLine_ = keysToLine;
        lineToVoices_ = lineToVoices;
        if (assign_ == Assign::Poly && !(panel.hold || pedal_)) // HOLD let go: the released keys end
            for (auto& voice : voices_)
                if (voice.gate && !voice.held && !voice.line) {
                    voice.gate = false;
                    voice.age = ++age_;
                }
    }

    void applyPanel() {
        applyButtons();
        // The slider sets the integrator's current: the rate follows its taper.
        const double lfoMax = panel.lfoAdvanced ? cal::kLfoAdvancedMaxHz : cal::kLfoMaxHz;
        const double lfoHz = lfoSync_ ? lfoSyncHz_ : cal::kLfoMinHz + (lfoMax - cal::kLfoMinHz) * cal::taperA(panel.lfoRate);
        lfoInc_ = lfoHz / fs_;
        extInc_ = extHz_ / fs_;
        const float drift = std::clamp(panel.drift, 0.0f, 1.0f);
        for (auto& voice : voices_) {
            const double times = 1.0 + static_cast<double>(drift * voice.spread[kSpreadEnv] * cal::kDriftEnvTime);
            voice.env.set(panel.attack, panel.decay, panel.sustain, panel.release, fs_, times);
            voice.env2.set(panel.filterAttack, panel.filterDecay, panel.filterSustain, panel.filterRelease, fs_, times);
        }
        // The matrix: only rows that do something count, and the third envelope runs only if one of them asks for it.
        matrixOn_ = env3On_ = false;
        for (const auto& row : panel.matrix)
            if (row.source != ModSource::Off && std::abs(row.amount) > 1.0e-3f) {
                matrixOn_ = true;
                env3On_ = env3On_ || row.source == ModSource::Env3;
            }
        if (env3On_)
            for (auto& voice : voices_)
                voice.env3.set(panel.env3Attack, panel.env3Decay, panel.env3Sustain, panel.env3Release, fs_,
                               1.0 + static_cast<double>(drift * voice.spread[kSpreadEnv] * cal::kDriftEnvTime));
        lfo2Inc_ = (cal::kLfoMinHz + (cal::kLfoMaxHz - cal::kLfoMinHz) * cal::taperA(panel.lfo2Rate)) / fs_;
        highPassCoef_ = panel.highPass > 0.0f ? coefficient(1.0 / (2.0 * kPi * 20.0 * std::exp2(7.0 * static_cast<double>(panel.highPass)))) : 0.0f;
        // The overdrive works on the sum of the voices: with it the width closes.
        sideGain_ = assign_ == Assign::Unison ? panel.unisonWidth * std::max(0.0f, 1.0f - 4.0f * panel.drive) : 0.0f;

        cutoffTarget_ = static_cast<float>(cal::loaded(panel.cutoff, cal::kVcfFreqLoad)) * cal::kVcfFreqOctaves;
        resonanceTarget_ = std::pow(panel.resonance, cal::kResonanceCurve) * cal::kResonanceMax;
        widthTarget_ = panel.pulseWidth;
        volumeTarget_ = panel.volume * panel.volume * cal::kOutputGain;
        if (assign_ == Assign::Unison) {
            voiceGain_ = cal::kUnisonGain * 2.0f / std::sqrt(static_cast<float>(std::clamp(panel.unisonVoices, 2, cal::kVoices)));
        } else if (assign_ == Assign::Poly || assign_ == Assign::Chord) { // keys or chord notes that may sound together
            const int together = assign_ == Assign::Poly ? polyVoices_
                                                         : 1 + static_cast<int>(std::count(panel.chordOn.begin(), panel.chordOn.end(), true));
            voiceGain_ = std::min(1.0f, cal::kPolyGain / std::sqrt(static_cast<float>(together)));
        } else {
            voiceGain_ = 1.0f;
        }
        levelTarget_[0] = panel.pulseLevel * cal::kPulseLevel * cal::kMixerGain;
        levelTarget_[1] = panel.sawLevel * cal::kSawLevel * cal::kMixerGain;
        levelTarget_[2] = panel.subLevel * cal::kSubLevel * cal::kMixerGain;
        levelTarget_[3] = panel.noiseLevel * cal::kNoiseLevel * cal::kMixerGain;
        levelTarget_[4] = panel.vco2Level * cal::kSawLevel * cal::kMixerGain;
        levelTarget_[5] = panel.ringLevel * cal::kSawLevel * cal::kMixerGain;
        levelTarget_[6] = panel.waveLevel * cal::kSawLevel * cal::kMixerGain;
        vco2Semis_ = static_cast<float>(std::clamp(panel.vco2Interval, -24, 24)) + std::clamp(panel.vco2Fine, -1.0f, 1.0f);
        fmOn_ = panel.vco2Fm > 1.0e-4f || panel.vco2FmEnv > 1.0e-4f;

        vcoModSemis_ = static_cast<float>(cal::taperA(panel.vcoMod)) * cal::kVcoModSemis;
        if (panel.vcoModSnap) vcoModSemis_ = std::round(vcoModSemis_);
        vcfModOct_ = static_cast<float>(cal::loaded(cal::taperA(panel.vcfMod), cal::kVcfModLoad)) * cal::kVcfModOctaves;
        vcfEnvOct_ = static_cast<float>(cal::loaded(panel.vcfEnv, cal::kVcfEnvLoad)) * (panel.envFull ? cal::kVcfEnvFullOctaves : cal::kVcfEnvOctaves);
        // The lever closes a switch in the instrument: half way counts as pushed.
        const float pushed = panel.leverSwitch ? (modLever_ >= 0.5f ? 1.0f : 0.0f) : modLever_;
        const float lever = pushed * panel.lfoMod;
        leverVcoSemis_ = lever * cal::kLeverVcoSemis;
        leverVcfOct_ = lever * cal::kLeverVcfOctaves;
        bendVcfOct_ = bender_ * panel.bendVcf * cal::kBendVcfOctaves;
        pitchOffset_ = 12.0f * (static_cast<float>(panel.range) - static_cast<float>(Range::Feet8)) + panel.tune * cal::kTuneCents * 0.01f
                       + bender_ * panel.bendVco * cal::kBendVcoSemis;
        a4Hz_ = std::clamp(static_cast<double>(panel.masterTune), static_cast<double>(cal::kMasterTuneMinHz), static_cast<double>(cal::kMasterTuneMaxHz));

        // The time follows the pot's taper, read as four time constants.
        const double glideSec = cal::kPortamentoMaxSec * cal::taperA(panel.portamentoTime);
        glide_ = glideSec < 1.0e-4 ? 1.0 : 1.0 - std::exp(-4.0 / (glideSec * fs_));

        // Modulation per note, in the voices' own measures: what the panel would give with it, less what it gives.
        for (auto& voice : voices_) {
            if (voice.modKey < 0 || !noteModded_.test(static_cast<size_t>(voice.modKey))) {
                voice.noteModTarget.fill(0.0f);
                continue;
            }
            const auto& by = noteMod_[static_cast<size_t>(voice.modKey)];
            const auto at = [&](NoteTarget target) { return by[static_cast<size_t>(target)]; };
            const auto moved = [](float value, float amount) { return std::clamp(value + amount, 0.0f, 1.0f); };
            auto& to = voice.noteModTarget;
            to[0] = static_cast<float>(cal::loaded(moved(panel.cutoff, at(NoteTarget::Cutoff)), cal::kVcfFreqLoad) - cal::loaded(panel.cutoff, cal::kVcfFreqLoad))
                    * cal::kVcfFreqOctaves;
            to[1] = (std::pow(moved(panel.resonance, at(NoteTarget::Resonance)), cal::kResonanceCurve) - std::pow(panel.resonance, cal::kResonanceCurve)) * cal::kResonanceMax;
            to[2] = static_cast<float>(cal::loaded(moved(panel.vcfEnv, at(NoteTarget::VcfEnv)), cal::kVcfEnvLoad) - cal::loaded(panel.vcfEnv, cal::kVcfEnvLoad))
                    * (panel.envFull ? cal::kVcfEnvFullOctaves : cal::kVcfEnvOctaves);
            to[3] = moved(panel.pulseWidth, at(NoteTarget::PulseWidth)) - panel.pulseWidth;
            to[4] = (moved(panel.pulseLevel, at(NoteTarget::PulseLevel)) - panel.pulseLevel) * cal::kPulseLevel * cal::kMixerGain;
            to[5] = (moved(panel.sawLevel, at(NoteTarget::SawLevel)) - panel.sawLevel) * cal::kSawLevel * cal::kMixerGain;
            to[6] = (moved(panel.subLevel, at(NoteTarget::SubLevel)) - panel.subLevel) * cal::kSubLevel * cal::kMixerGain;
            to[7] = (moved(panel.noiseLevel, at(NoteTarget::NoiseLevel)) - panel.noiseLevel) * cal::kNoiseLevel * cal::kMixerGain;
            to[8] = (moved(panel.vco2Level, at(NoteTarget::Vco2Level)) - panel.vco2Level) * cal::kSawLevel * cal::kMixerGain;
            to[9] = (moved(panel.waveLevel, at(NoteTarget::WaveLevel)) - panel.waveLevel) * cal::kSawLevel * cal::kMixerGain;
            to[10] = moved(panel.wavePosition, at(NoteTarget::WavePosition)) - panel.wavePosition;
            to[11] = (std::clamp(panel.tune + at(NoteTarget::Tune), -1.0f, 1.0f) - panel.tune) * cal::kTuneCents * 0.01f;
            to[12] = (moved(panel.filterSaturation, at(NoteTarget::Saturation)) - std::clamp(panel.filterSaturation, 0.0f, 1.0f)) * cal::kVcfSaturation;
        }
    }

    float white() {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(static_cast<int32_t>(rng_)) * (1.0f / 2147483648.0f);
    }

    // The noise of the mixer and of the LFO: white, or its variation with
    // 3 dB less per octave (three first-order sections, after Paul Kellet).
    float noise() {
        const float w = white();
        if (!panel.noiseVariation) return w;
        pink_[0] = 0.99765f * pink_[0] + w * 0.0990460f;
        pink_[1] = 0.96300f * pink_[1] + w * 0.2965164f;
        pink_[2] = 0.57000f * pink_[2] + w * 1.0526913f;
        return (pink_[0] + pink_[1] + pink_[2] + w * 0.1848f) * 0.25f;
    }

    // See LineEvent.
    void pushLineEvent(int note, int velocity, bool on) {
        if (lineEventCount_ >= kLineEvents) return; // more than a block could hold of notes: never in earnest
        lineEvents_[static_cast<size_t>(lineEventCount_++)] = {renderSample_, static_cast<uint8_t>(note), static_cast<uint8_t>(std::clamp(velocity, 1, 127)), on};
    }
    void tapLine() {
        const bool line = cpu_.seq() == Cpu::Seq::Play || cpu_.arp() != Cpu::Arp::Off;
        const uint32_t count = cpu_.noteCount();
        if (!line || !cpu_.gate()) {
            for (size_t i = 0; i < tapCount_; ++i) pushLineEvent(tapNotes_[i], 0, false);
            tapCount_ = 0;
            tapNote_ = count;
            return;
        }
        if (count == tapNote_ && tapCount_ > 0) return; // it sounds on
        tapNote_ = count;
        std::array<int, Cpu::kStepNotes> notes{};
        size_t wanted = 0;
        const int shift = cpu_.keyShift();
        const auto add = [&notes, &wanted, shift](int note) {
            note = std::clamp(note + shift, 0, 127);
            for (size_t i = 0; i < wanted; ++i)
                if (notes[i] == note) return;
            notes[wanted++] = note;
        };
        add(cpu_.note());
        if (assign_ == Assign::Poly && cpu_.fromSequencer() && cpu_.playPosition() >= 0)
            for (const uint8_t more : cpu_.step(cpu_.playPosition()).chord)
                if (more != 0) add(more);
        const auto holds = [](const std::array<int, Cpu::kStepNotes>& in, size_t size, int note) {
            for (size_t i = 0; i < size; ++i)
                if (in[i] == note) return true;
            return false;
        };
        const bool joined = cpu_.joined() && tapCount_ > 0;
        const int velocity = cpu_.velocity();
        if (!joined)
            for (size_t i = 0; i < tapCount_; ++i) pushLineEvent(tapNotes_[i], 0, false);
        for (size_t i = 0; i < wanted; ++i)
            if (!joined || !holds(tapNotes_, tapCount_, notes[i])) pushLineEvent(notes[i], velocity, true);
        if (joined) // legato: the new notes have begun, the ones that are not played on end
            for (size_t i = 0; i < tapCount_; ++i)
                if (!holds(notes, wanted, tapNotes_[i])) pushLineEvent(tapNotes_[i], 0, false);
        tapNotes_ = notes;
        tapCount_ = wanted;
    }

    // Where the voices take pitch and gate from, by assign mode.
    void assignVoices() {
        if (assign_ == Assign::Poly) { // set by the keys, and by the sequencer or the arpeggio when they run
            if (lineToVoices_) playLine();
            return;
        }
        const bool gate = cpu_.gate();
        const uint32_t trigger = cpu_.triggerCount();
        const bool retrigger = trigger != lastTrigger_ && panel.gateTrig == Cpu::GateTrig::GateTrig;
        lastTrigger_ = trigger;
        for (size_t i = 0; i < kVoices; ++i) {
            auto& voice = voices_[i];
            bool on = i == 0;
            float detune = 0.0f;
            if (assign_ == Assign::Unison) {
                const int count = std::clamp(panel.unisonVoices, 2, cal::kVoices);
                on = static_cast<int>(i) < count;
                const float place = count == 4 ? cal::kUnisonCents[i & 3] / cal::kUnisonCents[3]
                                               : 2.0f * static_cast<float>(i) / static_cast<float>(count - 1) - 1.0f;
                detune = place * panel.unisonDetune * 2.0f * cal::kUnisonCents[3] * 0.01f;
                // Neighbours in pitch on opposite sides, and as much on one side as on the other: with an even
                // number of voices the two at the same distance from the key would else share a side.
                const float out = count % 2 == 0 ? -std::abs(place) : place;
                if (on) voice.pan = (i & 1) != 0 ? -out : out;
            } else if (assign_ == Assign::Chord && i > 0 && i < 4) {
                on = panel.chordOn[i - 1];
                detune = static_cast<float>(panel.chordShift[i - 1]);
            }
            voice.target = cpu_.note();
            // A voice that is off may still ring out: it keeps its pitch and its side until it is used again.
            if (on) {
                voice.detune = detune;
                if (assign_ != Assign::Unison) voice.pan = 0.0f;
            }
            voice.channel = lastChannel_;
            if (on) voice.modKey = cpu_.key();
            voice.glide = cpu_.glide();
            voice.velocity = static_cast<float>(cpu_.velocity()) * (1.0f / 127.0f);
            voice.gate = on && gate;
            if (on && retrigger) voice.retrigger = true;
        }
    }

    // One sample at the internal rate.
    float tick() {
        // ---- LFO and clock
        bool rise = false, fall = false;
        const double before = lfoPhase_;
        lfoPhase_ += lfoInc_;
        if (lfoPhase_ >= 1.0) {
            lfoPhase_ -= 1.0;
            rise = true;
        } else if (before < 0.5 && lfoPhase_ >= 0.5) {
            fall = true;
        }
        if (lfoJump_) { // the tempo it follows has jumped
            lfoJump_ = false;
            rise = lfoPhase_ < 0.5;
            fall = !rise;
        }
        const bool restart = cpu_.takeClockReset() || lfoRestart_;
        lfoRestart_ = false;
        if (restart && !lfoSync_) { // the LFO starts from its head
            lfoPhase_ = 0.0;
            rise = true;
            fall = false;
            clockOdd_ = true; // the step that begins now is an even one
        }
        if (extClock_) {
            if (restart && extRestarts_) {
                extPhase_ = -extInc_; // this very sample begins the step
                pendingRise_ = true;
                pendingFall_ = false;
                clockOdd_ = true;
            }
            const double extBefore = extPhase_;
            extPhase_ += extInc_;
            rise = pendingRise_;
            fall = pendingFall_;
            pendingRise_ = pendingFall_ = false;
            if (extPhase_ >= 1.0) {
                extPhase_ -= 1.0;
                rise = true;
            } else if (extBefore < 0.5 && extPhase_ >= 0.5) {
                fall = true;
            }
        }
        // Not in the SH-101: every second step may come late (shuffle), and a
        // step ends where its length says, not at the clock's own fall.
        const float gateLength = cpu_.gateLength();
        const int ratchet = cpu_.ratchet();
        if (panel.shuffle > 0.0f || gateLength != 0.5f || riseLate_ || ratchet > 1) {
            const double clockPhase = extClock_ ? extPhase_ : lfoPhase_;
            if (rise) {
                clockOdd_ = !clockOdd_;
                if (clockOdd_ && panel.shuffle > 0.0f) {
                    riseLate_ = true;
                    rise = false;
                }
            }
            const double late = clockOdd_ ? 0.5 * static_cast<double>(panel.shuffle) : 0.0;
            if (riseLate_ && clockPhase >= late) {
                riseLate_ = false;
                rise = true;
            }
            fall = clockHigh_ && !rise && !riseLate_ && clockPhase >= late + (1.0 - late) * static_cast<double>(gateLength);
            // A step that sounds several times: its time in as many parts, each with a note of the gate's length.
            if (rise) ratchetIndex_ = 0;
            if (ratchet > 1 && !rise && !riseLate_ && clockPhase >= late) {
                const double within = std::min((clockPhase - late) / (1.0 - late), 0.999999) * ratchet;
                const int part = static_cast<int>(within);
                fall = false;
                if (part > ratchetIndex_) {
                    ratchetIndex_ = part;
                    clockHigh_ = true;
                    cpu_.ratchetRise();
                } else if (clockHigh_ && within - part >= static_cast<double>(gateLength)) {
                    clockHigh_ = false;
                    if (part == ratchet - 1)
                        cpu_.clockFall(); // the last one may be tied to the next step
                    else
                        cpu_.ratchetFall();
                }
            }
        } else if (rise) {
            clockOdd_ = !clockOdd_;
        }
        if (rise) {
            clockHigh_ = true;
            cpu_.clockRise();
        } else if (fall) {
            clockHigh_ = false;
            cpu_.clockFall();
        }

        const float phase = static_cast<float>(lfoPhase_);
        float triangle = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
        // The noise is made at the output's rate: on the first of every two or four samples.
        if (noiseTick_ == 0) hiss_ = noise();
        if (++noiseTick_ >= static_cast<uint32_t>(oversampling_)) noiseTick_ = 0;
        const float hiss = hiss_;
        float mod = triangle;
        switch (panel.lfoWave) {
        case LfoWave::Triangle: break;
        case LfoWave::Square: mod = phase < 0.5f ? cal::kLfoSquareLevel : -cal::kLfoSquareLevel; break;
        case LfoWave::Random: mod = (static_cast<float>(cpu_.random()) * (2.0f / 63.0f) - 1.0f) * cal::kLfoRandomLevel; break;
        case LfoWave::Noise: mod = hiss; break;
        case LfoWave::Saw: mod = 2.0f * phase - 1.0f; break;
        case LfoWave::ReverseSaw: mod = 1.0f - 2.0f * phase; break;
        }
        if (panel.lfoInvert) {
            mod = -mod;
            triangle = -triangle;
        }

        // ---- Smoothed controls
        cutoff_ += (cutoffTarget_ - cutoff_) * smooth_;
        resonance_ += (resonanceTarget_ - resonance_) * smooth_;
        width_ += (widthTarget_ - width_) * smooth_;
        wavePosition_ += (panel.wavePosition - wavePosition_) * smooth_;
        volume_ += (volumeTarget_ - volume_) * smooth_;
        pressure_ += (pressureTarget_ - pressure_) * smooth_;
        drive_ += (panel.drive - drive_) * smooth_;
        for (size_t i = 0; i < level_.size(); ++i) level_[i] += (levelTarget_[i] - level_[i]) * smooth_;

        // ---- The second LFO (not in the SH-101)
        lfo2Phase_ += lfo2Inc_;
        if (lfo2Phase_ >= 1.0) {
            lfo2Phase_ -= 1.0;
            lfo2Seed_ = lfo2Seed_ * 1664525u + 1013904223u;
            lfo2Random_ = static_cast<float>(lfo2Seed_ >> 8) * (2.0f / 16777215.0f) - 1.0f;
        }
        const float phase2 = static_cast<float>(lfo2Phase_);
        float mod2 = phase2 < 0.5f ? 4.0f * phase2 - 1.0f : 3.0f - 4.0f * phase2;
        if (panel.lfo2Wave == Lfo2Wave::Square) mod2 = phase2 < 0.5f ? 1.0f : -1.0f;
        if (panel.lfo2Wave == Lfo2Wave::Saw) mod2 = 2.0f * phase2 - 1.0f;
        if (panel.lfo2Wave == Lfo2Wave::Random) mod2 = lfo2Random_;

        // ---- The voices
        assignVoices();
        tapLine();
        const float shift = pitchOffset_ + static_cast<float>(cpu_.keyShift()) + mod * vcoModSemis_ + triangle * leverVcoSemis_
                            + mod2 * panel.lfo2Vco * panel.lfo2Vco * cal::kLfo2VcoSemis;
        const float cutoffBase = cutoff_ + mod * vcfModOct_ + bendVcfOct_ + triangle * leverVcfOct_ + mod2 * panel.lfo2Vcf * cal::kLfo2VcfOctaves;
        const bool mpe = panel.mpe;
        const float fmOct = panel.fmAmount * panel.fmAmount * cal::kFilterFmOctaves;
        const double maxHz = std::min(0.45 * fs_, 28000.0);
        const bool lfoGate = panel.gateTrig == Cpu::GateTrig::Lfo;
        const float saturation = panel.filterSaturation > 0.0f ? cal::kVcfSaturation * std::min(panel.filterSaturation, 1.0f) : 0.0f;
        const float drift = std::clamp(panel.drift, 0.0f, 1.0f);
        // What each voice gives its filter, which all voices then run side by side (VcfBank): a voice at rest
        // gives nothing and keeps its filter as it is.
        Lanes laneIn{}, laneOctaves{}, laneK{}, laneSaturation{}, laneGain{}, lanePan{}, laneActive{};
        for (size_t v = 0; v < voices_.size(); ++v) {
            auto& voice = voices_[v];
            // Keyboard CV and portamento (in double: a slow glide moves by
            // less than a float can resolve). It runs on while a voice rests.
            if (voice.glide && glide_ < 1.0)
                voice.glideCv += (voice.target - voice.glideCv) * glide_;
            else
                voice.glideCv = voice.target;
            if (voice.idle()) {
                voice.retrigger = false;
                continue;
            }
            const float cv = static_cast<float>(voice.glideCv);
            // The modulation of its note, glided as the panel's controls are.
            if (voice.noteModded || (voice.modKey >= 0 && noteModded_.test(static_cast<size_t>(voice.modKey)))) {
                bool any = false;
                for (size_t i = 0; i < kNoteTargets; ++i) {
                    float& value = voice.noteMod[i];
                    value += (voice.noteModTarget[i] - value) * smooth_;
                    if (std::abs(value) < 1.0e-7f && voice.noteModTarget[i] == 0.0f) value = 0.0f;
                    any = any || value != 0.0f;
                }
                voice.noteModded = any;
            }
            const auto& nm = voice.noteMod;

            // Envelope
            if (voice.retrigger) {
                voice.retrigger = false;
                voice.env.retrigger();
                voice.env2.retrigger();
                voice.env3.retrigger();
            }
            const bool gated = lfoGate ? (voice.gate && clockHigh_) : voice.gate;
            const float env = voice.env.process(gated);
            const float filterEnv = panel.filterEnv ? voice.env2.process(gated) : env;

            // MPE: the key's own bend, pressure and timbre; otherwise the one pressure of the channel.
            voice.bend += ((mpe ? channelBend_[voice.channel] : 0.0f) - voice.bend) * smooth_;
            voice.pressure += ((mpe ? channelPressure_[voice.channel] : pressure_) - voice.pressure) * smooth_;
            voice.timbre += ((mpe ? channelTimbre_[voice.channel] : 0.0f) - voice.timbre) * smooth_;

            // The matrix: what each row's source gives, times its amount, summed by where it goes.
            std::array<float, 8> to{};
            if (matrixOn_) {
                const float env3 = env3On_ ? voice.env3.process(gated) : 0.0f;
                for (const auto& row : panel.matrix) {
                    float from = 0.0f;
                    switch (row.source) {
                    case ModSource::Off: break;
                    case ModSource::Env3: from = env3; break;
                    case ModSource::Env: from = env; break;
                    case ModSource::Lfo: from = mod; break;
                    case ModSource::Lfo2: from = mod2; break;
                    case ModSource::Velocity: from = voice.velocity; break;
                    case ModSource::Pressure: from = voice.pressure; break;
                    case ModSource::ModWheel: from = modLever_; break;
                    case ModSource::Key: from = (cv - static_cast<float>(cal::kLowestC)) * (1.0f / 24.0f); break; // 1 at two octaves up
                    }
                    to[std::min<size_t>(static_cast<size_t>(row.dest), to.size() - 1)] += from * row.amount;
                }
            }
            const float toPitch = to[static_cast<size_t>(ModDest::Pitch)] * kMatrixSemis;

            // DRIFT: the voice's own tuning and the slow wander of its pitch, in semitones.
            float driftSemis = 0.0f;
            if (drift > 0.0f) {
                wander(voice);
                driftSemis = drift * (voice.spread[kSpreadPitch] * cal::kDriftCents + voice.wander * cal::kDriftWanderCents) * 0.01f;
            }

            // VCO
            const double semis = static_cast<double>(cv + shift + voice.detune + voice.bend + (tuned_ ? tuningAt(cv) : 0.0f) + toPitch + driftSemis + nm[11]);
            const double hz = a4Hz_ * std::exp2((semis - 69.0) / 12.0);
            float depth = std::clamp(width_ + nm[3], 0.0f, 1.0f);
            if (panel.pwmMode == PwmMode::Lfo) depth *= 0.5f + 0.5f * triangle;
            if (panel.pwmMode == PwmMode::Env) depth *= env;
            depth = std::clamp(depth + 0.5f * mod2 * panel.lfo2Pw + to[static_cast<size_t>(ModDest::PulseWidth)] + drift * voice.spread[kSpreadWidth] * cal::kDriftWidth, 0.0f, 1.0f);
            const float width = 0.5f - (0.5f - cal::kMinPulseWidth) * depth;
            // Linear FM: the second oscillator's last sample moves the frequency itself, in proportion to it,
            // so that the pitch stays where it is while the depth is below 1; beyond that the frequency stops at
            // nothing for part of the period (not through zero) and the tone rises.
            double increment = hz / fs_;
            const bool fm = fmOn_;
            if (fm) {
                const float fmDepth = std::clamp(panel.vco2Fm + panel.vco2FmEnv * env, 0.0f, 1.0f);
                increment *= std::max(1.0e-6, 1.0 + static_cast<double>(cal::kVcoFmIndex * fmDepth * fmDepth * voice.fmLast));
            }
            const Vco::Out vco = voice.vco.process(increment, width, panel.subMode);

            // Source mixer, AC coupled
            float mix = vco.pulse * std::max(0.0f, level_[0] + nm[4]) + vco.saw * std::max(0.0f, level_[1] + nm[5]) + vco.sub * std::max(0.0f, level_[2] + nm[6])
                        + hiss * (std::max(0.0f, level_[3] + nm[7]) + cal::kFilterHiss);
            // The second oscillator, and the product of the two. It rests while nothing of it is heard.
            const float level2 = std::max(0.0f, level_[4] + nm[8] + to[static_cast<size_t>(ModDest::Vco2Level)] * cal::kSawLevel * cal::kMixerGain);
            if (level2 > 1.0e-6f || level_[5] > 1.0e-6f || fm) {
                const double semis2 = semis + static_cast<double>(vco2Semis_ + to[static_cast<size_t>(ModDest::Vco2Pitch)] * kMatrixSemis);
                const float second = voice.vco2.process(a4Hz_ * std::exp2((semis2 - 69.0) / 12.0) / fs_, panel.vco2Wave, panel.vco2Sync && voice.vco.wrapped(), voice.vco.sinceWrap());
                mix += second * level2 + vco.saw * second * level_[5];
                voice.fmLast = second;
            }
            if (const float waveLevel = std::max(0.0f, level_[6] + nm[9]); waveLevel > 1.0e-6f) {
                const double waveHz = hz * std::exp2(static_cast<double>(std::clamp(panel.waveOctave, -2, 2)));
                mix += voice.wave.process(waveHz / fs_, panel.waveSet, wavePosition_ + nm[10] + to[static_cast<size_t>(ModDest::WavePosition)]) * waveLevel;
            }
            voice.dc += (mix - voice.dc) * dcCoef_;
            mix -= voice.dc;

            // VCF
            const float octaves = cutoffBase + nm[0] + filterEnv * nm[2] + drift * voice.spread[kSpreadCutoff] * cal::kDriftCutoffOctaves + voice.pressure * panel.pressureToVcf * cal::kPressureVcfOctaves + voice.timbre * cal::kMpeTimbreOctaves
                                  + filterEnv * (vcfEnvOct_ + voice.velocity * panel.velToEnv * cal::kVelocityEnvOctaves) + panel.vcfKybd * (cv - static_cast<float>(cal::kKeyFollowZero)) / 12.0f
                                  + voice.velocity * panel.velToVcf * cal::kVelocityVcfOctaves + to[static_cast<size_t>(ModDest::Cutoff)] * kMatrixOctaves
                                  + std::max(0.0f, fmOct + to[static_cast<size_t>(ModDest::FilterFm)] * cal::kFilterFmOctaves) * ((panel.fmPulse ? vco.pulse : 0.0f) + (panel.fmSaw ? vco.saw : 0.0f) + (panel.fmSub ? vco.sub : 0.0f)
                                             + (panel.fmNoise ? hiss : 0.0f));
            laneIn[v] = mix;
            laneOctaves[v] = octaves;
            laneK[v] = std::max(0.0f, resonance_ + nm[1]);
            laneSaturation[v] = std::max(0.0f, saturation + nm[12]);
            laneActive[v] = 1.0f;

            // VCA: what the filter's output is multiplied by
            voice.gateLevel += ((voice.gate ? 1.0f : 0.0f) - voice.gateLevel) * (voice.gate ? gateAttack_ : gateRelease_);
            const float amp = panel.vcaMode == VcaMode::Env ? env : voice.gateLevel;
            float gain = amp * velocityGain(voice.velocity) * (1.0f - panel.pressureToVca * (1.0f - voice.pressure));
            if (matrixOn_) gain *= std::clamp(1.0f + to[static_cast<size_t>(ModDest::Level)], 0.0f, 2.0f);
            laneGain[v] = gain;
            lanePan[v] = voice.pan;
        }

        // VCF, of all voices at once
        Lanes laneG, filtered;
        const auto lowest = static_cast<float>(2.0 / cal::kVcfFreqZeroHz), highest = static_cast<float>(maxHz / cal::kVcfFreqZeroHz);
        const auto toAngle = static_cast<float>(kPi * cal::kVcfFreqZeroHz / fs_);
        for (size_t v = 0; v < kVoices; ++v) {
            const float ratio = std::clamp(fastExp2f(laneOctaves[v]), lowest, highest);
            laneG[v] = fastTanf(toAngle * ratio);
        }
        vcfs_.process(laneIn, laneG, laneK, laneSaturation, laneActive, panel.filterTwoPole, panel.filterType, filtered);
        float sum = 0.0f, side = 0.0f;
        for (size_t v = 0; v < kVoices; ++v) {
            const float sounding = laneActive[v] != 0.0f ? filtered[v] * laneGain[v] : 0.0f; // a voice at rest adds nothing
            sum += sounding;
            side += sounding * lanePan[v];
        }
        float out = sum * voiceGain_;
        side *= voiceGain_ * sideGain_;
        if (highPassCoef_ > 0.0f) { // one pole, for both
            highPassState_[0] += (out - highPassState_[0]) * highPassCoef_;
            highPassState_[1] += (side - highPassState_[1]) * highPassCoef_;
            out -= highPassState_[0];
            side -= highPassState_[1];
        }
        if (drive_ > 1.0e-4f) out = overdrive(out);
        side_ = side * volume_;
        return out * volume_;
    }

    // The level a key's velocity gives: by the curve (after the SH-01A) and
    // by the velocity slider (after the Model 82), which reaches silence.
    float velocityGain(float velocity) const {
        const float slider = 1.0f - panel.velToVca * (1.0f - velocity);
        if (panel.velocity == VelocityCurve::Fixed) return slider;
        const float floor = cal::kVelocityFloor[static_cast<size_t>(panel.velocity) - 1];
        return slider * (floor + (1.0f - floor) * velocity);
    }

    // A fuzz after the VCA: a gain into a soft limiter that sits off centre,
    // so both even and odd overtones appear. The first quarter of the knob
    // fades it in.
    float overdrive(float in) {
        const float gain = 1.0f + cal::kDriveGain * drive_ * drive_;
        const float bias = cal::kDriveBias * drive_;
        float shaped = std::tanh(gain * in + bias) - std::tanh(bias);
        driveDc_ += (shaped - driveDc_) * dcCoef_;
        shaped = (shaped - driveDc_) / (1.0f + cal::kDriveMakeup * std::sqrt(drive_));
        return in + std::min(1.0f, 4.0f * drive_) * (shaped - in);
    }

    Cpu cpu_;
    std::array<Voice, kVoices> voices_{};
    using Lanes = VcfBank<kVoices>::Lanes;
    VcfBank<kVoices> vcfs_; // the voices' filters, side by side
    Decimator decimator_, sideDecimator_;
    PreDecimator preDecimator_, preSideDecimator_; // HQ only
    double sampleRate_ = 0.0;
    bool highQuality_ = false;
    bool fmOn_ = false; // the second oscillator moves the first
    std::array<std::array<float, kNoteTargets>, 128> noteMod_{}; // modulation by key, see setNoteModulation()
    std::bitset<128> noteModded_;
    float side_ = 0.0f, sideGain_ = 0.0f;
    bool wasWide_ = false;
    double lfo2Phase_ = 0.0, lfo2Inc_ = 0.0;
    uint32_t lfo2Seed_ = 0x9E3779B9u;
    float lfo2Random_ = 0.0f;
    float highPassCoef_ = 0.0f, highPassState_[2] = {0.0f, 0.0f};
    size_t lastChannel_ = 0;
    std::array<float, 16> channelBend_{}, channelPressure_{}, channelTimbre_{};
    std::array<float, 128> tuning_{};
    bool tuned_ = false;
    // The tuning table between two notes, so that a glide passes through it.
    float tuningAt(float cv) const {
        const float clamped = std::clamp(cv, 0.0f, 127.0f);
        const auto low = static_cast<size_t>(clamped);
        const size_t high = low < 127 ? low + 1 : low;
        const float part = clamped - static_cast<float>(low);
        return tuning_[low] + (tuning_[high] - tuning_[low]) * part;
    }

    double fs_ = 88200.0;
    int oversampling_ = 2;

    double lfoPhase_ = 0.0, lfoInc_ = 0.0;
    bool extClock_ = false;
    double extHz_ = 8.0, extPhase_ = 0.0, extInc_ = 0.0;
    bool pendingRise_ = false, pendingFall_ = false;
    bool clockHigh_ = false, clockOdd_ = true, riseLate_ = false, extRestarts_ = false;
    int polyVoices_ = 4;

    bool lfoSync_ = false, lfoJump_ = false, lfoRestart_ = false;
    double lfoSyncHz_ = 2.0;

    float bender_ = 0.0f, modLever_ = 0.0f;
    float pressureTarget_ = 0.0f, pressure_ = 0.0f;
    float drive_ = 0.0f, driveDc_ = 0.0f, voiceGain_ = 1.0f;
    bool pedal_ = false;
    Assign assign_ = Assign::Mono;
    bool keysToLine_ = false, lineToVoices_ = false, lineGate_ = false;
    std::array<size_t, Cpu::kStepNotes> lineVoice_{};
    size_t lineCount_ = 0;
    uint32_t lastNote_ = 0;
    uint32_t age_ = 0;

    double glide_ = 1.0;
    double a4Hz_ = cal::kA4Hz;
    float pitchOffset_ = 0.0f;
    float vcoModSemis_ = 0.0f, vcfModOct_ = 0.0f, vcfEnvOct_ = 0.0f;
    float leverVcoSemis_ = 0.0f, leverVcfOct_ = 0.0f, bendVcfOct_ = 0.0f;

    float wanderCoef_ = 1.0f, wanderStep_ = 1.0f; // DRIFT: the wander's smoothing, and its step in samples
    float smooth_ = 1.0f, dcCoef_ = 0.0f, gateAttack_ = 1.0f, gateRelease_ = 1.0f;
    float cutoffTarget_ = 0.0f, cutoff_ = 0.0f;
    float resonanceTarget_ = 0.0f, resonance_ = 0.0f;
    float widthTarget_ = 0.0f, width_ = 0.0f;
    float volumeTarget_ = 0.0f, volume_ = 0.0f;
    std::array<float, 7> levelTarget_{}, level_{}; // pulse, saw, sub, noise, the second oscillator, the ring modulator, the wave oscillator
    int ratchetIndex_ = 0;
    float wavePosition_ = 0.0f;
    float vco2Semis_ = 0.0f;
    bool matrixOn_ = false, env3On_ = false;
    // What a row of the matrix moves at full amount with a source at 1: two octaves of pitch, five of the cutoff.
    static constexpr float kMatrixSemis = 24.0f, kMatrixOctaves = 5.0f;

    std::array<float, 3> pink_{};
    float hiss_ = 0.0f;
    uint32_t noiseTick_ = 0;
    uint32_t lastTrigger_ = 0;
    Cpu::Seq requestedSeq_ = Cpu::Seq::Off;
    uint32_t rng_ = 0x12345678u;

    std::array<LineEvent, kLineEvents> lineEvents_{};
    int lineEventCount_ = 0;
    int renderSample_ = 0;
    std::array<int, Cpu::kStepNotes> tapNotes_{}; // the notes that sound by the line
    size_t tapCount_ = 0;
    uint32_t tapNote_ = 0;
};

} // namespace sh1010
