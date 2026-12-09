// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// DOUBLING: a second voice made from the first by a short delay that sways
// slowly, as when a line is played twice. Not in the SH-101; the function
// follows Softube's Model 82. Up to the middle of the knob the second voice
// comes up beside the first, in the centre; from there on the two move apart
// to the left and to the right.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "calibration.h"

namespace sh1010 {

class Doubling {
  public:
    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < (cal::kDoublingDelaySec + cal::kDoublingSwaySec) * sampleRate + 8.0) size <<= 1;
        buffer_.assign(size, 0.0f);
        mask_ = size - 1;
        smooth_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.02 * sampleRate)));
        reset();
    }

    void reset() {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        write_ = 0;
        phase_ = 0.0;
        amount_ = -1.0f;
    }

    // One voice in, two channels out; `in` may be one of them. With the knob
    // at zero both channels carry the input unchanged.
    void process(const float* in, float* left, float* right, int numSamples, float amount) {
        amount = std::clamp(amount, 0.0f, 1.0f);
        if (amount_ < 0.0f) amount_ = amount; // the first block: no fade
        const double rate = cal::kDoublingRateHz / fs_;
        for (int i = 0; i < numSamples; ++i) {
            const float dry = in[i];
            buffer_[write_] = dry;
            amount_ += (amount - amount_) * smooth_;
            phase_ += rate;
            if (phase_ >= 1.0) phase_ -= 1.0;

            if (amount_ < 1.0e-4f) {
                left[i] = right[i] = dry;
            } else {
                const double delay = (cal::kDoublingDelaySec + cal::kDoublingSwaySec * std::sin(2.0 * kPi * phase_)) * fs_;
                const float presence = std::min(1.0f, 2.0f * amount_);
                const float apart = std::max(0.0f, 2.0f * amount_ - 1.0f);
                const float second = read(delay) * presence;
                // Two voices in one channel are louder than one: taken back.
                const float shared = presence * (1.0f - apart);
                const float level = 1.0f / std::sqrt(1.0f + shared * shared);
                left[i] = (dry + second * (1.0f - apart)) * level;
                right[i] = (dry * (1.0f - apart) + second) * level;
            }
            write_ = (write_ + 1) & mask_;
        }
    }

  private:
    static constexpr double kPi = 3.14159265358979323846;

    // The input `delay` samples ago, between the samples by a cubic (Hermite).
    float read(double delay) const {
        const double position = static_cast<double>(write_) - delay;
        const double whole = std::floor(position);
        const float t = static_cast<float>(position - whole);
        const size_t index = static_cast<size_t>(static_cast<long long>(whole) + static_cast<long long>(buffer_.size()));
        const float a = buffer_[(index - 1) & mask_];
        const float b = buffer_[index & mask_];
        const float c = buffer_[(index + 1) & mask_];
        const float d = buffer_[(index + 2) & mask_];
        const float c1 = 0.5f * (c - a);
        const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
        const float c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }

    std::vector<float> buffer_{std::vector<float>(2, 0.0f)};
    size_t mask_ = 1, write_ = 0;
    double fs_ = 44100.0, phase_ = 0.0;
    float smooth_ = 1.0f, amount_ = -1.0f;
};

} // namespace sh1010
