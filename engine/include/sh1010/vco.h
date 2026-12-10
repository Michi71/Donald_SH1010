// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The VCO with its sub oscillator. In the instrument a CEM3340 makes a
// sawtooth, a comparator turns it into the pulse, and two flip-flops divide
// the oscillator down for the sub oscillator: a square one octave down, a
// square two octaves down, or the two combined to a 25% pulse two octaves
// down. All of them are therefore locked in phase, which the model keeps by
// deriving everything from one phase that runs over four VCO periods.
//
// The steps are band-limited with polyBLEP.
#pragma once

#include <cmath>
#include <cstdint>

namespace sh1010 {

enum class SubMode : uint8_t { OneOctave, TwoOctaves, TwoOctavesPulse };

class Vco {
  public:
    struct Out {
        float saw, pulse, sub;
    };

    void reset() { phase_ = 0.0; }

    // Whether the sawtooth fell back in the sample just made, and how long ago, as a part of that sample.
    bool wrapped() const { return wrapped_; }
    double sinceWrap() const { return since_; }

    // increment: VCO periods per sample; width: the high part of the pulse.
    Out process(double increment, float width, SubMode subMode) {
        if (increment > 0.45) increment = 0.45;
        phase_ += increment;
        if (phase_ >= 4.0) phase_ -= 4.0;

        const double dt = increment;
        const int period = static_cast<int>(phase_);
        const double p = phase_ - period; // phase of the VCO itself
        wrapped_ = p < dt;                // for a second oscillator in sync
        since_ = wrapped_ ? p / dt : 0.0;

        Out out;
        const double edge = blep(wrap(p, 1.0), dt); // the reset of the sawtooth
        out.saw = static_cast<float>(2.0 * p - 1.0 - edge);

        // The pulse is high while the ramp is above the width threshold: it
        // rises on the ramp and falls with the reset, so that pulse and saw
        // step the same way there (as single cycles of a real unit show).
        const double rise = 1.0 - width;
        out.pulse = static_cast<float>((p >= rise ? 1.0 : -1.0) + blep(wrap(p - rise, 1.0), dt) - edge);

        double sub = 0.0;
        switch (subMode) {
        case SubMode::OneOctave: { // high in the periods 0 and 2
            const double q = phase_ >= 2.0 ? phase_ - 2.0 : phase_;
            sub = (q < 1.0 ? 1.0 : -1.0) + blep(wrap(q, 2.0), dt) - blep(wrap(q - 1.0, 2.0), dt);
            break;
        }
        case SubMode::TwoOctaves: // high in the periods 0 and 1
            sub = (phase_ < 2.0 ? 1.0 : -1.0) + blep(wrap(phase_, 4.0), dt) - blep(wrap(phase_ - 2.0, 4.0), dt);
            break;
        case SubMode::TwoOctavesPulse: // high in the period 0 only
            sub = (phase_ < 1.0 ? 1.0 : -1.0) + blep(wrap(phase_, 4.0), dt) - blep(wrap(phase_ - 1.0, 4.0), dt);
            break;
        }
        out.sub = static_cast<float>(sub);
        return out;
    }

  private:
    // Distance from a step, folded into [-length / 2, length / 2).
    static double wrap(double d, double length) {
        const double half = 0.5 * length;
        if (d >= half) d -= length;
        if (d < -half) d += length;
        return d;
    }

    // The polyBLEP residual of a step at d = 0, d in VCO periods: add it for a
    // rising step of height 2, subtract it for a falling one.
    static double blep(double d, double dt) {
        if (d >= 0.0 && d < dt) {
            const double x = d / dt;
            return x + x - x * x - 1.0;
        }
        if (d < 0.0 && d > -dt) {
            const double x = d / dt;
            return x * x + x + x + 1.0;
        }
        return 0.0;
    }

    double phase_ = 0.0; // 0..4 VCO periods
    bool wrapped_ = false;
    double since_ = 0.0;
};

// Not in the SH-101: a second oscillator beside the first, a sawtooth, a
// square or a sine. In sync it starts its period anew whenever the first one
// does, so that its own pitch only shapes the sound. Every step, its own and
// the one a restart makes, is rounded over the sample before and the one
// after it; for that the output runs one sample late.
enum class Vco2Wave : uint8_t { Saw, Square, Sine };

class Vco2 {
  public:
    void reset() {
        phase_ = 0.0;
        last_ = 0.0;
    }

    // increment: periods per sample. restart: the first oscillator fell back in this sample, `since` of a sample ago.
    float process(double increment, Vco2Wave wave, bool restart, double since) {
        if (increment > 0.45) increment = 0.45;
        if (!(increment > 1.0e-9)) increment = 1.0e-9;
        double before = 0.0, now = 0.0; // what the steps of this sample add to the sample before and to this one
        const auto step = [&](double height, double ago) { // a step of that height, that part of a sample ago
            before += 0.5 * height * ago * ago;
            now -= 0.5 * height * (1.0 - ago) * (1.0 - ago);
        };
        double next = phase_ + increment;
        double reached = restart ? next - increment * since : next; // where it stands when the restart comes
        if (wave == Vco2Wave::Square && phase_ < 0.5 && reached >= 0.5) step(-2.0, (next - 0.5) / increment);
        if (reached >= 1.0) {
            if (wave != Vco2Wave::Sine) step(wave == Vco2Wave::Saw ? -2.0 : 2.0, (next - 1.0) / increment);
            reached -= 1.0;
            next -= 1.0;
        }
        if (restart) {
            step(value(wave, 0.0) - value(wave, reached), since);
            next = increment * since;
        }
        phase_ = next;
        const double raw = value(wave, phase_) + now;
        const double out = last_ + before;
        last_ = raw;
        return static_cast<float>(out);
    }

  private:
    static double value(Vco2Wave wave, double phase) {
        switch (wave) {
        case Vco2Wave::Saw: return 2.0 * phase - 1.0;
        case Vco2Wave::Square: return phase < 0.5 ? 1.0 : -1.0;
        case Vco2Wave::Sine: break;
        }
        return std::sin(6.283185307179586 * phase);
    }

    double phase_ = 0.0, last_ = 0.0;
};

} // namespace sh1010
