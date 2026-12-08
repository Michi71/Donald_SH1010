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
#include <cmath>
#include <cstdint>

#include "calibration.h"
#include "cpu.h"
#include "envelope.h"
#include "vcf.h"
#include "vco.h"

namespace sh1010 {

enum class LfoWave : uint8_t { Triangle, Square, Random, Noise };
enum class Range : uint8_t { Feet16, Feet8, Feet4, Feet2 };
enum class PwmMode : uint8_t { Env, Manual, Lfo };
enum class VcaMode : uint8_t { Env, Gate };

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
    Cpu::Arp arp = Cpu::Arp::Off;
    Cpu::Seq seq = Cpu::Seq::Off;
};

// Halves the sample rate: a 95-tap windowed-sinc low-pass at a quarter of the
// input rate (Blackman-Harris, stop band below -90 dB).
class Decimator {
  public:
    Decimator() {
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
    static constexpr int kTaps = 95;
    static constexpr int kMask = 127;
    std::array<float, kTaps> taps_{};
    std::array<float, kMask + 1> history_{};
    int pos_ = 0;
};

class Synth {
  public:
    Panel panel;

    void prepare(double sampleRate) {
        oversampling_ = sampleRate < 88000.0 ? 2 : 1;
        fs_ = sampleRate * oversampling_;
        smooth_ = coefficient(0.005);
        dcCoef_ = coefficient(1.0 / (2.0 * kPi * 5.0));
        gateAttack_ = coefficient(cal::kGateAttackSec);
        gateRelease_ = coefficient(cal::kGateReleaseSec);
        reset();
    }

    void reset() {
        cpu_.reset();
        vco_.reset();
        vcf_.reset();
        env_.reset();
        decimator_.reset();
        lfoPhase_ = 0.0;
        extPhase_ = 0.0;
        clockHigh_ = false;
        pendingRise_ = pendingFall_ = false;
        glideCv_ = cal::kLowestC;
        dc_ = 0.0f;
        gateLevel_ = 0.0f;
        lastTrigger_ = cpu_.triggerCount();
        bender_ = 0.0f;
        modLever_ = 0.0f;
        pedal_ = false;
        requestedSeq_ = cpu_.seq();
        applyPanel();
        cutoff_ = cutoffTarget_;
        resonance_ = resonanceTarget_;
        width_ = widthTarget_;
        volume_ = volumeTarget_;
        for (size_t i = 0; i < 4; ++i) level_[i] = levelTarget_[i];
    }

    Cpu& cpu() { return cpu_; }
    const Cpu& cpu() const { return cpu_; }

    // ---- Playing ----------------------------------------------------------

    // The switches and buttons of the panel count from the moment they are
    // set: a key pressed right after one of them changed already meets it.
    void noteOn(int note) {
        applyButtons();
        cpu_.keyDown(note);
    }
    void noteOff(int note) {
        applyButtons();
        cpu_.keyUp(note);
    }
    void allNotesOff() { cpu_.allKeysUp(); }
    // The bender lever sideways, -1..1.
    void setBender(float position) { bender_ = std::clamp(position, -1.0f, 1.0f); }
    // The bender lever pushed away (in the instrument a switch): 0..1.
    void setModLever(float amount) { modLever_ = std::clamp(amount, 0.0f, 1.0f); }
    // The pedal at the HOLD jack.
    void setHoldPedal(bool down) { pedal_ = down; }

    // EXT CLK IN: with a plug in the jack the arpeggio, the sequencer and the
    // random voltage follow the external clock and the LFO only modulates.
    void setExternalClock(bool plugged, double stepsPerSecond) {
        extClock_ = plugged;
        extHz_ = stepsPerSecond;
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

    // ---- Audio ------------------------------------------------------------

    void render(float* out, int numSamples) {
        applyPanel();
        if (oversampling_ == 2) {
            for (int i = 0; i < numSamples; ++i) {
                const float first = tick();
                out[i] = decimator_.process(first, tick());
            }
        } else {
            for (int i = 0; i < numSamples; ++i) out[i] = tick();
        }
    }

    // ---- For the panel's lamps and for tests -------------------------------

    bool gate() const { return cpu_.gate(); }
    bool clockHigh() const { return clockHigh_; }
    float envelope() const { return env_.level(); }
    double lfoHz() const { return lfoInc_ * fs_; }
    int oversampling() const { return oversampling_; }

  private:
    static constexpr double kPi = 3.14159265358979323846;

    float coefficient(double seconds) const { return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * fs_))); }

    // What the processor reads from the panel.
    void applyButtons() {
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
    }

    void applyPanel() {
        applyButtons();
        // The slider sets the integrator's current: the rate follows its taper.
        const double lfoHz = cal::kLfoMinHz + (cal::kLfoMaxHz - cal::kLfoMinHz) * cal::taperA(panel.lfoRate);
        lfoInc_ = lfoHz / fs_;
        extInc_ = extHz_ / fs_;
        env_.set(panel.attack, panel.decay, panel.sustain, panel.release, fs_);

        cutoffTarget_ = panel.cutoff * std::log2(cal::kCutoffMaxHz / cal::kCutoffMinHz);
        resonanceTarget_ = panel.resonance * cal::kResonanceMax;
        widthTarget_ = panel.pulseWidth;
        volumeTarget_ = panel.volume * panel.volume * cal::kOutputGain;
        levelTarget_[0] = panel.pulseLevel * cal::kPulseLevel * cal::kMixerGain;
        levelTarget_[1] = panel.sawLevel * cal::kSawLevel * cal::kMixerGain;
        levelTarget_[2] = panel.subLevel * cal::kSubLevel * cal::kMixerGain;
        levelTarget_[3] = panel.noiseLevel * cal::kNoiseLevel * cal::kMixerGain;

        vcoModSemis_ = static_cast<float>(cal::taperA(panel.vcoMod)) * cal::kVcoModSemis;
        vcfModOct_ = static_cast<float>(cal::taperA(panel.vcfMod)) * cal::kVcfModOctaves;
        vcfEnvOct_ = panel.vcfEnv * cal::kVcfEnvOctaves;
        const float lever = modLever_ * panel.lfoMod * panel.lfoMod;
        leverVcoSemis_ = lever * cal::kLeverVcoSemis;
        leverVcfOct_ = lever * cal::kLeverVcfOctaves;
        bendVcfOct_ = bender_ * panel.bendVcf * cal::kBendVcfOctaves;
        pitchOffset_ = 12.0f * (static_cast<float>(panel.range) - 1.0f) + panel.tune * cal::kTuneCents * 0.01f
                       + bender_ * panel.bendVco * cal::kBendVcoSemis;

        // The time is the pot's travel squared, read as four time constants.
        const double glideSec = cal::kPortamentoMaxSec * panel.portamentoTime * panel.portamentoTime;
        glide_ = glideSec < 1.0e-4 ? 1.0 : 1.0 - std::exp(-4.0 / (glideSec * fs_));
    }

    float noise() {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(static_cast<int32_t>(rng_)) * (1.0f / 2147483648.0f);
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
        if (cpu_.takeClockReset()) { // the LFO starts from its head
            lfoPhase_ = 0.0;
            rise = true;
            fall = false;
        }
        if (extClock_) {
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
        if (rise) {
            clockHigh_ = true;
            cpu_.clockRise();
        } else if (fall) {
            clockHigh_ = false;
            cpu_.clockFall();
        }

        const float phase = static_cast<float>(lfoPhase_);
        const float triangle = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
        const float white = noise();
        float mod = triangle;
        switch (panel.lfoWave) {
        case LfoWave::Triangle: break;
        case LfoWave::Square: mod = phase < 0.5f ? 1.0f : -1.0f; break;
        case LfoWave::Random: mod = static_cast<float>(cpu_.random()) * (2.0f / 63.0f) - 1.0f; break;
        case LfoWave::Noise: mod = white; break;
        }

        // ---- Keyboard CV and portamento
        // (in double: a slow glide moves by less than a float can resolve)
        const double target = cpu_.note();
        if (cpu_.glide() && glide_ < 1.0)
            glideCv_ += (target - glideCv_) * glide_;
        else
            glideCv_ = target;
        const float cv = static_cast<float>(glideCv_);

        // ---- Envelope
        const bool gate = cpu_.gate();
        const uint32_t trigger = cpu_.triggerCount();
        if (trigger != lastTrigger_) {
            lastTrigger_ = trigger;
            if (panel.gateTrig == Cpu::GateTrig::GateTrig) env_.retrigger();
        }
        const bool envGate = panel.gateTrig == Cpu::GateTrig::Lfo ? (gate && clockHigh_) : gate;
        const float env = env_.process(envGate);

        // ---- Smoothed controls
        cutoff_ += (cutoffTarget_ - cutoff_) * smooth_;
        resonance_ += (resonanceTarget_ - resonance_) * smooth_;
        width_ += (widthTarget_ - width_) * smooth_;
        volume_ += (volumeTarget_ - volume_) * smooth_;
        for (size_t i = 0; i < 4; ++i) level_[i] += (levelTarget_[i] - level_[i]) * smooth_;

        // ---- VCO
        const float semis = cv + pitchOffset_ + static_cast<float>(cpu_.keyShift()) + mod * vcoModSemis_ + triangle * leverVcoSemis_;
        const double hz = cal::kA4Hz * std::exp2((static_cast<double>(semis) - 69.0) / 12.0);
        float depth = width_;
        if (panel.pwmMode == PwmMode::Lfo) depth *= 0.5f + 0.5f * triangle;
        if (panel.pwmMode == PwmMode::Env) depth *= env;
        const float width = 0.5f - (0.5f - cal::kMinPulseWidth) * depth;
        const Vco::Out vco = vco_.process(hz / fs_, width, panel.subMode);

        // ---- Source mixer, AC coupled
        float mix = vco.pulse * level_[0] + vco.saw * level_[1] + vco.sub * level_[2] + white * level_[3];
        dc_ += (mix - dc_) * dcCoef_;
        mix -= dc_;

        // ---- VCF
        const float octaves = cutoff_ + env * vcfEnvOct_ + mod * vcfModOct_ + panel.vcfKybd * (cv - static_cast<float>(cal::kLowestC)) / 12.0f
                              + bendVcfOct_ + triangle * leverVcfOct_;
        const double maxHz = std::min(0.45 * fs_, 28000.0);
        const double cutoffHz = std::clamp(static_cast<double>(cal::kCutoffMinHz) * std::exp2(static_cast<double>(octaves)), 5.0, maxHz);
        const float filtered = vcf_.process(mix, static_cast<float>(std::tan(kPi * cutoffHz / fs_)), resonance_);

        // ---- VCA
        gateLevel_ += ((gate ? 1.0f : 0.0f) - gateLevel_) * (gate ? gateAttack_ : gateRelease_);
        const float amp = panel.vcaMode == VcaMode::Env ? env : gateLevel_;
        return filtered * amp * volume_;
    }

    Cpu cpu_;
    Vco vco_;
    Vcf vcf_;
    Envelope env_;
    Decimator decimator_;

    double fs_ = 88200.0;
    int oversampling_ = 2;

    double lfoPhase_ = 0.0, lfoInc_ = 0.0;
    bool extClock_ = false;
    double extHz_ = 8.0, extPhase_ = 0.0, extInc_ = 0.0;
    bool pendingRise_ = false, pendingFall_ = false;
    bool clockHigh_ = false;

    float bender_ = 0.0f, modLever_ = 0.0f;
    bool pedal_ = false;

    double glideCv_ = 60.0; // the keyboard CV after the portamento, as a note number
    double glide_ = 1.0;
    float pitchOffset_ = 0.0f;
    float vcoModSemis_ = 0.0f, vcfModOct_ = 0.0f, vcfEnvOct_ = 0.0f;
    float leverVcoSemis_ = 0.0f, leverVcfOct_ = 0.0f, bendVcfOct_ = 0.0f;

    float smooth_ = 1.0f, dcCoef_ = 0.0f, gateAttack_ = 1.0f, gateRelease_ = 1.0f;
    float cutoffTarget_ = 0.0f, cutoff_ = 0.0f;
    float resonanceTarget_ = 0.0f, resonance_ = 0.0f;
    float widthTarget_ = 0.0f, width_ = 0.0f;
    float volumeTarget_ = 0.0f, volume_ = 0.0f;
    std::array<float, 4> levelTarget_{}, level_{};

    float dc_ = 0.0f;
    float gateLevel_ = 0.0f;
    uint32_t lastTrigger_ = 0;
    Cpu::Seq requestedSeq_ = Cpu::Seq::Off;
    uint32_t rng_ = 0x12345678u;
};

} // namespace sh1010
