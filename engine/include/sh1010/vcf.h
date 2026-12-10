// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The VCF: an IR3109 with four 240 pF integrators in a row and the output
// fed back to the input through a BA662 (the RES slider). That is a four-pole
// low-pass, 24 dB per octave, that oscillates when the feedback is turned up.
//
// The four stages are solved without a delay in the feedback loop
// (zero-delay feedback, trapezoidal integrators), so the cutoff and the pitch
// of the self-oscillation stay where they belong up to high frequencies.
//
// The filter limits at its output, and the feedback takes the limited
// signal: that holds the oscillation at one level whatever the RES slider
// says beyond its onset, and it is what the mixer overdrives. With the
// feedback up, the input is raised by the root of (1 + k), which gives back
// half of the level, in decibels, that the pass band loses. Both follow
// measurements of Softube's Model 82 (see calibration.h).
#pragma once

#include <cmath>
#include <cstdint>

namespace sh1010 {

// Not in the SH-101: what is taken from the four stages. The low pass is the
// instrument's; the others mix the input with the first two stages, which
// gives 12 dB per octave on each side.
enum class FilterType : uint8_t { LowPass, BandPass, HighPass, Notch };

class Vcf {
  public:
    void reset() { s_[0] = s_[1] = s_[2] = s_[3] = 0.0f; }

    // g = tan(pi * cutoff / sampleRate); k: feedback, oscillation from 4.
    // twoPole: the output is taken after the second stage, 12 dB per octave
    // (not in the SH-101); the feedback still comes from the fourth.
    float process(float in, float g, float k, bool twoPole = false, FilterType type = FilterType::LowPass) {
        const float G = g / (1.0f + g);
        const float b = 1.0f - G;
        const float G2 = G * G;
        // The output of the cascade is G^4 * u + S for the input u.
        const float S = b * (G2 * G * s_[0] + G2 * s_[1] + G * s_[2] + s_[3]);
        const float G4 = G2 * G2;
        const float x = in * std::sqrt(1.0f + k);
        // The loop is solved as if it were linear; the feedback then takes
        // the limited value of the output that solution gives.
        const float linear = (x - k * S) / (1.0f + k * G4);
        float u = x - k * kCeiling * saturate((G4 * linear + S) / kCeiling);
        const float driven = u; // what goes into the first stage
        float first = 0.0f, second = 0.0f;
        for (int stage = 0; stage < 4; ++stage) {
            const float v = (u - s_[stage]) * G;
            u = v + s_[stage];
            s_[stage] = u + v;
            if (stage == 0) first = u;
            if (stage == 1) second = u;
        }
        if (type != FilterType::LowPass) {
            const float mixed = type == FilterType::BandPass ? 2.0f * (first - second) : (type == FilterType::HighPass ? driven - 2.0f * first + second : driven - 2.0f * first + 2.0f * second);
            return kCeiling * saturate(mixed / kCeiling); // the same ceiling as the low pass, so that the resonance is no louder
        }
        // At the cutoff the second stage stands at twice the fourth: its
        // ceiling is twice as high, so that the oscillation keeps that ratio.
        if (twoPole) return 2.0f * kCeiling * saturate(second / (2.0f * kCeiling));
        return kCeiling * saturate(u / kCeiling);
    }

    // The level the output cannot pass.
    static constexpr float kCeiling = 1.0f;

  private:
    // Straight up to about two thirds of the ceiling of 1, then a firm knee.
    static float saturate(float x) {
        const float x2 = x * x;
        return x / std::sqrt(std::sqrt(1.0f + x2 * x2));
    }

    float s_[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

} // namespace sh1010
