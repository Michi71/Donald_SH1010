// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Chorus, ensemble and delay behind the voice. Neither is in the SH-101; switched off
// they pass the signal through untouched.
#pragma once

#include <algorithm>
#include <array>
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

// The ensemble of a string machine: three short delay lines whose lengths are
// swept by two oscillators at once, a quick one and a slow one, each reaching
// the three lines 120 degrees apart. Taken from the author's model of the
// Solina's modulator circuits (PicoFaceSM, solina_ensemble): rates, delay,
// sweep and filters are that model's. The Solina is mono and sums the lines;
// here their sum is the middle and the difference of the outer two the side.
// What lay between the channels before (doubling, the unison's width) stays.
class Ensemble {
  public:
    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < 0.008 * sampleRate + 8.0) size <<= 1;
        for (auto& line : lines_) line.assign(size, 0.0f);
        mask_ = size - 1;
        smooth_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.03 * sampleRate)));
        centre_ = static_cast<float>(0.005 * sampleRate);
        sweep_ = static_cast<float>(0.001 * sampleRate);
        const double top = 0.45 * sampleRate;
        // ahead of the lines, as ahead of the bucket brigades
        before_[0].lowpass(std::min(9561.0, top), 1.4706, sampleRate);
        before_[1].lowpass(std::min(9561.0, top), 1.4706, sampleRate);
        before_[2].lowpass(std::min(5751.0, top), 1.0870, sampleRate);
        // and behind them, one pair to a channel
        for (auto& channel : after_) {
            channel[0].lowpass(std::min(11653.0, top), 0.7071, sampleRate);
            channel[1].lowpass(std::min(5883.0, top), 0.7071, sampleRate);
        }
        reset();
    }

    void reset() {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        for (auto& filter : before_) filter.clear();
        for (auto& channel : after_)
            for (auto& filter : channel) filter.clear();
        write_ = 0;
        quick_ = slow_ = 0.0;
        wet_ = 0.0f;
    }

    void process(float* left, float* right, int numSamples, bool on) {
        if (!on && wet_ < 1.0e-4f) {
            if (wet_ != 0.0f) reset();
            return;
        }
        constexpr double kTwoPi = 6.28318530717958647692;
        constexpr float kDepth = 0.5f; // of either oscillator
        constexpr float kWidth = 0.7f;
        const float target = on ? 1.0f : 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            wet_ += (target - wet_) * smooth_;
            const float mono = 0.5f * (left[i] + right[i]);
            const float in = before_[2].process(before_[1].process(before_[0].process(mono)));
            float tapped[3];
            for (size_t l = 0; l < 3; ++l) {
                const double shift = static_cast<double>(l) / 3.0;
                const auto mod = static_cast<float>(std::sin(kTwoPi * (quick_ + shift)) + std::sin(kTwoPi * (slow_ + shift))) * kDepth;
                lines_[l][write_] = in;
                tapped[l] = tap(lines_[l], centre_ + sweep_ * mod);
            }
            write_ = (write_ + 1) & mask_;
            quick_ += 5.83 / fs_;
            if (quick_ >= 1.0) quick_ -= 1.0;
            slow_ += 0.58 / fs_;
            if (slow_ >= 1.0) slow_ -= 1.0;
            const float mid = (tapped[0] + tapped[1] + tapped[2]) * (1.0f / 3.0f);
            const float side = (tapped[0] - tapped[2]) * (0.5f * kWidth);
            const float a = after_[0][1].process(after_[0][0].process(mid + side));
            const float b = after_[1][1].process(after_[1][0].process(mid - side));
            left[i] += wet_ * (a - mono);
            right[i] += wet_ * (b - mono);
        }
    }

  private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
        void lowpass(double hz, double q, double fs) {
            const double w = 6.28318530717958647692 * hz / fs, cw = std::cos(w), alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
            b0 = b2 = static_cast<float>((1.0 - cw) * 0.5 / a0);
            b1 = static_cast<float>((1.0 - cw) / a0);
            a1 = static_cast<float>(-2.0 * cw / a0);
            a2 = static_cast<float>((1.0 - alpha) / a0);
        }
        void clear() { z1 = z2 = 0.0f; }
        float process(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Read between the samples with a cubic: a line swept this quickly would
    // otherwise lose and regain its top in step with the sweep.
    float tap(const std::vector<float>& line, float delay) const {
        const float position = static_cast<float>(write_) - delay;
        const float floor = std::floor(position);
        const float mu = position - floor;
        const auto i1 = static_cast<size_t>(static_cast<long>(floor)) & mask_;
        const float y0 = line[(i1 - 1) & mask_], y1 = line[i1], y2 = line[(i1 + 1) & mask_], y3 = line[(i1 + 2) & mask_];
        const float a = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        const float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c = 0.5f * (y2 - y0);
        return ((a * mu + b) * mu + c) * mu + y1;
    }

    double fs_ = 44100.0, quick_ = 0.0, slow_ = 0.0;
    std::array<std::vector<float>, 3> lines_;
    std::array<Biquad, 3> before_;
    std::array<std::array<Biquad, 2>, 2> after_;
    size_t mask_ = 0, write_ = 0;
    float smooth_ = 0.0f, wet_ = 0.0f, centre_ = 0.0f, sweep_ = 0.0f;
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
        time_ = -1.0;
        mix_ = 0.0f;
        low_[0] = low_[1] = 0.0f;
    }

    // seconds: the delay time; feedback 0..1 (kept below the howl); mix 0..1.
    void process(float* left, float* right, int numSamples, double seconds, float feedback, float mix) {
        if (mix <= 0.0f && mix_ < 1.0e-4f) {
            if (time_ >= 0.0) reset();
            return;
        }
        const double target = std::clamp(seconds, 0.001, kMaxSeconds - 0.01) * fs_;
        if (time_ < 0.0) time_ = target;
        const float back = 0.9f * std::clamp(feedback, 0.0f, 1.0f);
        float* io[2] = {left, right};
        for (int i = 0; i < numSamples; ++i) {
            // In double: a float stops short of a long time, and has too few steps left for the part between two samples.
            time_ += (target - time_) * static_cast<double>(glide_);
            mix_ += (mix - mix_) * glide_;
            const double position = static_cast<double>(write_) - time_;
            const double floor = std::floor(position);
            const auto part = static_cast<float>(position - floor);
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
    float glide_ = 0.0f, damp_ = 0.0f, mix_ = 0.0f;
    double time_ = -1.0; // in samples; negative: not set yet
    float low_[2] = {0.0f, 0.0f};
};

} // namespace sh1010
