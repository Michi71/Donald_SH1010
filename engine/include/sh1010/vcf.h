// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The VCF: an IR3109 with four 240 pF integrators in a row and the output
// fed back to the input through a BA662 (the RES slider). That is a four-pole
// low-pass, 24 dB per octave, that oscillates when the feedback is turned up.
//
// The four stages are solved without a delay in the feedback loop
// (zero-delay feedback, trapezoidal integrators), so the cutoff and the pitch
// of the self-oscillation stay where they belong up to high frequencies. The
// input stage saturates: it is what limits the oscillation and what the
// mixer overdrives.
#pragma once

#include <cmath>

namespace sh1010 {

class Vcf {
  public:
    void reset() { s_[0] = s_[1] = s_[2] = s_[3] = 0.0f; }

    // g = tan(pi * cutoff / sampleRate); k: feedback, oscillation from 4.
    float process(float in, float g, float k) {
        const float G = g / (1.0f + g);
        const float b = 1.0f - G;
        const float G2 = G * G;
        // The output of the cascade is G^4 * u + S for the input u.
        const float S = b * (G2 * G * s_[0] + G2 * s_[1] + G * s_[2] + s_[3]);
        float u = (in - k * S) / (1.0f + k * G2 * G2);
        u = std::tanh(u);
        for (float& state : s_) {
            const float v = (u - state) * G;
            u = v + state;
            state = u + v;
        }
        return u;
    }

  private:
    float s_[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

} // namespace sh1010
