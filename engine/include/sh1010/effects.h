// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Chorus and delay behind the voice. Neither is in the SH-101; switched off
// they pass the signal through untouched.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace sh1010 {

// A chorus of the kind Roland built into its string machines and polysynths
// of the time: one short delay line, swept by a triangle, read in opposite
// phase for the two channels. Modes: 0 off, 1 slow, 2 faster, 3 a quick
// shallow shimmer. The figures are chosen.
class Chorus {
  public:
    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < 0.012 * sampleRate + 8.0) size <<= 1;
        buffer_.assign(size, 0.0f);
        mask_ = size - 1;
        smooth_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.03 * sampleRate)));
        reset();
    }

    void reset() {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        write_ = 0;
        phase_ = 0.0;
        wet_ = 0.0f;
    }

    void process(float* left, float* right, int numSamples, int mode) {
        if (mode <= 0 && wet_ < 1.0e-4f) {
            if (wet_ != 0.0f) reset();
            return;
        }
        if (mode > 0) mode_ = mode;
        const double rate = mode_ == 1 ? 0.513 : (mode_ == 2 ? 0.863 : 9.75);
        const float centre = static_cast<float>((mode_ == 3 ? 0.0035 : 0.0035) * fs_);
        const float sweep = static_cast<float>((mode_ == 3 ? 0.0002 : 0.00185) * fs_);
        const float target = mode > 0 ? 1.0f : 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            wet_ += (target - wet_) * smooth_;
            phase_ += rate / fs_;
            if (phase_ >= 1.0) phase_ -= 1.0;
            const auto p = static_cast<float>(phase_);
            const float triangle = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
            buffer_[write_] = 0.5f * (left[i] + right[i]);
            const float a = tap(centre + sweep * triangle), b = tap(centre - sweep * triangle);
            write_ = (write_ + 1) & mask_;
            left[i] += 0.5f * wet_ * (a - left[i]);
            right[i] += 0.5f * wet_ * (b - right[i]);
        }
    }

  private:
    float tap(float delay) const {
        const float position = static_cast<float>(write_) - delay;
        const float floor = std::floor(position);
        const float part = position - floor;
        const auto index = static_cast<size_t>(static_cast<long>(floor)) & mask_;
        return buffer_[index] + (buffer_[(index + 1) & mask_] - buffer_[index]) * part;
    }

    double fs_ = 44100.0, phase_ = 0.0;
    std::vector<float> buffer_;
    size_t mask_ = 0, write_ = 0;
    float smooth_ = 0.0f, wet_ = 0.0f;
    int mode_ = 1;
};

// A stereo delay: the two channels run side by side, the repeats lose a
// little of their top each time round. A change of the time glides.
class Delay {
  public:
    static constexpr double kMaxSeconds = 2.0;

    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < kMaxSeconds * sampleRate + 8.0) size <<= 1;
        for (auto& line : lines_) line.assign(size, 0.0f);
        mask_ = size - 1;
        glide_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.08 * sampleRate)));
        damp_ = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979323846 * 6000.0 / sampleRate));
        reset();
    }

    void reset() {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        write_ = 0;
        time_ = -1.0f;
        mix_ = 0.0f;
        low_[0] = low_[1] = 0.0f;
    }

    // seconds: the delay time; feedback 0..1 (kept below the howl); mix 0..1.
    void process(float* left, float* right, int numSamples, double seconds, float feedback, float mix) {
        if (mix <= 0.0f && mix_ < 1.0e-4f) {
            if (time_ >= 0.0f) reset();
            return;
        }
        const auto target = static_cast<float>(std::clamp(seconds, 0.001, kMaxSeconds - 0.01) * fs_);
        if (time_ < 0.0f) time_ = target;
        const float back = 0.9f * std::clamp(feedback, 0.0f, 1.0f);
        float* io[2] = {left, right};
        for (int i = 0; i < numSamples; ++i) {
            time_ += (target - time_) * glide_;
            mix_ += (mix - mix_) * glide_;
            const float position = static_cast<float>(write_) - time_;
            const float floor = std::floor(position);
            const float part = position - floor;
            const auto index = static_cast<size_t>(static_cast<long>(floor)) & mask_;
            for (size_t c = 0; c < 2; ++c) {
                auto& line = lines_[c];
                const float wet = line[index] + (line[(index + 1) & mask_] - line[index]) * part;
                low_[c] += (wet - low_[c]) * damp_;
                line[write_] = io[c][i] + back * low_[c];
                io[c][i] += mix_ * wet;
            }
            write_ = (write_ + 1) & mask_;
        }
    }

  private:
    double fs_ = 44100.0;
    std::vector<float> lines_[2];
    size_t mask_ = 0, write_ = 0;
    float glide_ = 0.0f, damp_ = 0.0f, time_ = -1.0f, mix_ = 0.0f;
    float low_[2] = {0.0f, 0.0f};
};

} // namespace sh1010
