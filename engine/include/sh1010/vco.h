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

#include <cstdint>

namespace sh1010 {

enum class SubMode : uint8_t { OneOctave, TwoOctaves, TwoOctavesPulse };

class Vco {
  public:
    struct Out {
        float saw, pulse, sub;
    };

    void reset() { phase_ = 0.0; }

    // increment: VCO periods per sample; width: the high part of the pulse.
    Out process(double increment, float width, SubMode subMode) {
        if (increment > 0.45) increment = 0.45;
        phase_ += increment;
        if (phase_ >= 4.0) phase_ -= 4.0;

        const double dt = increment;
        const int period = static_cast<int>(phase_);
        const double p = phase_ - period; // phase of the VCO itself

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
};

} // namespace sh1010
