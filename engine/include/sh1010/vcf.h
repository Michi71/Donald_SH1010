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
//
// Not in that model: each stage can saturate, its input and its output each
// through a tanh (dy/dt = wc * (tanh(x) - tanh(y))). A hot input is rounded
// off in every stage, so its overtones grow with its level, and the
// resonance takes on grit rather than only being held at the ceiling. Taken
// on the difference of the two, as an OTA strictly would, the saturation
// would pull the self-oscillation far below the cutoff: with the feedback up
// the first stages run at several times the output's level. The loop is
// still solved without a delay: each tanh is replaced by its slope tanh(v)/v
// at the value it had on the sample before, which leaves every stage linear
// for the sample, and the four, now unlike each other, are solved together
// as before. At no saturation all four are linear, as in the measurements.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace sh1010 {

// Not in the SH-101: what is taken from the four stages. The low pass is the
// instrument's; the others mix the input with the first two stages, which
// gives 12 dB per octave on each side.
enum class FilterType : uint8_t { LowPass, BandPass, HighPass, Notch };

class Vcf {
  public:
    void reset() {
        for (int i = 0; i < 4; ++i) s_[i] = x_[i] = y_[i] = 0.0f;
    }

    // g = tan(pi * cutoff / sampleRate); k: feedback, oscillation from 4.
    // twoPole: the output is taken after the second stage, 12 dB per octave
    // (not in the SH-101); the feedback still comes from the fourth.
    // saturation: how hard the stages' OTAs limit, as the inverse of the
    // difference at which tanh begins to bend (0: not at all).
    float process(float in, float g, float k, bool twoPole = false, FilterType type = FilterType::LowPass, float saturation = 0.0f) {
        // Each stage gives a * u + b for its input u: y = (g * bend * u + s) / (1 + g * out), where bend and
        // out are the slopes of the tanh at its input and its output (both 1 while it is linear).
        float a[4], b[4];
        const float raise = std::sqrt(1.0f + k); // what the input is raised by, below
        if (saturation > 0.0f) saturation /= raise;  // the stages bend at the level the input had before that
        for (int stage = 0; stage < 4; ++stage) {
            const float bend = saturation > 0.0f ? slope(x_[stage] * saturation) : 1.0f;
            const float d = 1.0f / (1.0f + g);
            a[stage] = g * bend * d;
            b[stage] = s_[stage] * d;
        }
        // The output of the cascade is A * u + S for the input u.
        float A = 1.0f, S = 0.0f;
        for (int stage = 0; stage < 4; ++stage) {
            S = a[stage] * S + b[stage];
            A *= a[stage];
        }
        const float x = in * raise;
        // The loop is solved as if it were linear; the feedback then takes
        // the limited value of the output that solution gives.
        const float linear = (x - k * S) / (1.0f + k * A);
        float u = x - k * kCeiling * saturate((A * linear + S) / kCeiling);
        const float driven = u; // what goes into the first stage
        float first = 0.0f, second = 0.0f;
        for (int stage = 0; stage < 4; ++stage) {
            const float out = a[stage] * u + b[stage];
            x_[stage] = u;
            y_[stage] = out;
            s_[stage] = 2.0f * out - s_[stage]; // the trapezoidal integrator's state
            u = out;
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
    // tanh(x) / x: the part of its current an OTA passes at the difference x.
    // A Pade approximant to |x| = 3, where it meets 1 / |x|, which it follows
    // beyond (tanh is all but 1 there).
    static float slope(float x) {
        const float x2 = x * x;
        if (x2 >= 9.0f) return 1.0f / std::sqrt(x2);
        return (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    // Straight up to about two thirds of the ceiling of 1, then a firm knee.
    static float saturate(float x) {
        const float x2 = x * x;
        return x / std::sqrt(std::sqrt(1.0f + x2 * x2));
    }

    float s_[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float x_[4] = {0.0f, 0.0f, 0.0f, 0.0f}; // each stage's input ...
    float y_[4] = {0.0f, 0.0f, 0.0f, 0.0f}; // ... and output, on the sample before
};

// The filters of all voices side by side, one lane a voice: the same filter as Vcf, sample for sample, with
// every lane's state in an array of its own, so that each step is one loop over the lanes without a branch,
// which the compiler turns into vector code (NEON, SSE, AVX). A lane that is not active keeps its state, as a
// voice at rest keeps its filter.
template <size_t N>
class VcfBank {
  public:
    using Lanes = std::array<float, N>;

    void reset(size_t lane) {
        for (int i = 0; i < 4; ++i) s_[i][lane] = x_[i][lane] = 0.0f;
    }

    // in: each lane's input; g, k and saturation as for Vcf::process; active: 1 for a lane that runs, 0 for one
    // that rests. out: each lane's output.
    void process(const Lanes& in, const Lanes& g, const Lanes& k, const Lanes& saturation, const Lanes& active, bool twoPole,
                 FilterType type, Lanes& out) {
        // One pass over the lanes, the four stages written out: straight code for each lane, which the
        // compiler runs for several lanes at once.
        Lanes u, driven, first, second;
        // Clang's cost model judges this loop not worth it; measured, the voices take 6 % less time with it.
#if defined(__clang__)
#pragma clang loop vectorize(enable)
#elif defined(__GNUC__)
#pragma GCC ivdep
#endif
        for (size_t l = 0; l < N; ++l) {
            const float raise = std::sqrt(1.0f + k[l]);
            const float sat = saturation[l] > 0.0f ? saturation[l] / raise : 0.0f;
            const float d = 1.0f / (1.0f + g[l]);
            float a[4], b[4];
            for (int stage = 0; stage < 4; ++stage) {
                const float v = x_[stage][l] * sat;
                const float v2 = v * v;
                const float slope = v2 >= 9.0f ? 1.0f / std::sqrt(v2) : (27.0f + v2) / (27.0f + 9.0f * v2); // 1 at sat 0
                a[stage] = g[l] * slope * d;
                b[stage] = s_[stage][l] * d;
            }
            float A = 1.0f, S = 0.0f;
            for (int stage = 0; stage < 4; ++stage) {
                S = a[stage] * S + b[stage];
                A *= a[stage];
            }
            const float x = in[l] * raise;
            const float linear = (x - k[l] * S) / (1.0f + k[l] * A);
            const float u0 = x - k[l] * Vcf::kCeiling * saturate((A * linear + S) / Vcf::kCeiling);
            const float o0 = a[0] * u0 + b[0];
            const float o1 = a[1] * o0 + b[1];
            const float o2 = a[2] * o1 + b[2];
            const float o3 = a[3] * o2 + b[3];
            const bool on = active[l] != 0.0f;
            x_[0][l] = on ? u0 : x_[0][l];
            x_[1][l] = on ? o0 : x_[1][l];
            x_[2][l] = on ? o1 : x_[2][l];
            x_[3][l] = on ? o2 : x_[3][l];
            s_[0][l] = on ? 2.0f * o0 - s_[0][l] : s_[0][l];
            s_[1][l] = on ? 2.0f * o1 - s_[1][l] : s_[1][l];
            s_[2][l] = on ? 2.0f * o2 - s_[2][l] : s_[2][l];
            s_[3][l] = on ? 2.0f * o3 - s_[3][l] : s_[3][l];
            driven[l] = u0;
            first[l] = o0;
            second[l] = o1;
            u[l] = o3;
        }
        // A lane whose state is no longer a number (from an input that was not one) starts afresh rather than
        // staying silent for good.
        for (size_t l = 0; l < N; ++l)
            if (!std::isfinite(s_[0][l] + s_[1][l] + s_[2][l] + s_[3][l] + u[l])) {
                reset(l);
                u[l] = driven[l] = first[l] = second[l] = 0.0f;
            }
        // As Vcf takes its output (its ceiling is 1); the type is the same in every lane, so it is asked once.
        static_assert(Vcf::kCeiling == 1.0f);
        if (type == FilterType::LowPass && twoPole)
            for (size_t l = 0; l < N; ++l) out[l] = 2.0f * saturate(second[l] * 0.5f);
        else if (type == FilterType::LowPass)
            for (size_t l = 0; l < N; ++l) out[l] = saturate(u[l]);
        else if (type == FilterType::BandPass)
            for (size_t l = 0; l < N; ++l) out[l] = saturate(2.0f * (first[l] - second[l]));
        else if (type == FilterType::HighPass)
            for (size_t l = 0; l < N; ++l) out[l] = saturate(driven[l] - 2.0f * first[l] + second[l]);
        else
            for (size_t l = 0; l < N; ++l) out[l] = saturate(driven[l] - 2.0f * first[l] + 2.0f * second[l]);
    }

  private:
    static float saturate(float x) {
        const float x2 = x * x;
        return x / std::sqrt(std::sqrt(1.0f + x2 * x2));
    }

    Lanes s_[4]{}, x_[4]{};
};

} // namespace sh1010
