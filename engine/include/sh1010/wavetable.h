// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Not in the SH-101: an oscillator that reads its waveform from a table and
// moves through a row of such waveforms. The four sets are made here from
// their harmonics, none is taken from another instrument. Every waveform is
// kept nine times, each with half the harmonics of the one before, and a
// note reads the richest one whose harmonics all stay below half the sample
// rate: nothing folds back, at any pitch.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sh1010 {

enum class WaveSet : uint8_t { Harmonic, Formant, Hollow, Digital };

class WaveTables {
  public:
    static constexpr int kSets = 4, kFrames = 16, kLevels = 9, kSize = 2048, kHarmonics = 256;

    // Made once, when first asked for (not from the audio thread).
    static const WaveTables& get() {
        static const WaveTables tables;
        return tables;
    }

    // One period, kSize samples and one more that repeats the first.
    const float* wave(int set, int frame, int level) const {
        return data_.data() + ((static_cast<size_t>(set) * kFrames + static_cast<size_t>(frame)) * kLevels + static_cast<size_t>(level)) * (kSize + 1);
    }

    // The level of harmonic n (1..kHarmonics) in a frame of a set; `at` runs from 0 to 1 through the set.
    static double harmonic(WaveSet set, double at, int n) {
        const double order = static_cast<double>(n);
        switch (set) {
        case WaveSet::Harmonic: // a sawtooth that opens: from the fundamental alone to all there is
            return std::exp(-(order - 1.0) / (0.35 * std::pow(600.0, at))) / order;
        case WaveSet::Formant: { // a sawtooth with a hump that wanders from the 2nd harmonic to the 40th
            const double centre = 2.0 * std::pow(20.0, at), width = 0.35 * centre + 0.6;
            const double distance = (order - centre) / width;
            return (0.25 + 3.0 * std::exp(-distance * distance)) / order;
        }
        case WaveSet::Hollow: // from the odd harmonics of a square to the even ones over a fundamental
            return n == 1 ? 1.0 : ((n % 2 == 1 ? 1.0 - at : at) / order);
        case WaveSet::Digital: { // every k-th harmonic over the fundamental, k from 2 to 9: wider and wider gaps
            const double spacing = 2.0 + 7.0 * at;
            const double near = std::abs(std::remainder(order - 1.0, spacing));
            return std::max(0.0, 1.0 - near) / std::sqrt(order);
        }
        }
        return 0.0;
    }

  private:
    WaveTables() : data_(static_cast<size_t>(kSets) * kFrames * kLevels * (kSize + 1)) {
        std::vector<std::complex<double>> bins(kSize);
        for (int set = 0; set < kSets; ++set)
            for (int frame = 0; frame < kFrames; ++frame) {
                std::array<double, kHarmonics + 1> levels{};
                for (int n = 1; n <= kHarmonics; ++n) levels[static_cast<size_t>(n)] = harmonic(static_cast<WaveSet>(set), static_cast<double>(frame) / (kFrames - 1), n);
                double gain = 1.0; // set by the richest table, kept for the others: a high note is not louder for its lost harmonics
                for (int level = 0; level < kLevels; ++level) {
                    std::fill(bins.begin(), bins.end(), std::complex<double>{});
                    for (int n = 1; n <= (kHarmonics >> level); ++n) { // sines: -i/2 at the bin, +i/2 at its mirror
                        bins[static_cast<size_t>(n)] = {0.0, -0.5 * levels[static_cast<size_t>(n)]};
                        bins[static_cast<size_t>(kSize - n)] = {0.0, 0.5 * levels[static_cast<size_t>(n)]};
                    }
                    inverse(bins);
                    if (level == 0) { // as loud as a sawtooth between -1 and 1, but no peak above 1.5
                        double sum = 0.0, top = 0.0;
                        for (const auto& bin : bins) {
                            sum += bin.real() * bin.real();
                            top = std::max(top, std::abs(bin.real()));
                        }
                        gain = 0.57735 / std::sqrt(sum / kSize + 1.0e-30);
                        if (top * gain > 1.5) gain = 1.5 / top;
                    }
                    float* out = const_cast<float*>(wave(set, frame, level));
                    for (int i = 0; i < kSize; ++i) out[i] = static_cast<float>(bins[static_cast<size_t>(i)].real() * gain);
                    out[kSize] = out[0];
                }
            }
    }

    // In place, without the division by the length: the sum of the bins' turning pointers.
    static void inverse(std::vector<std::complex<double>>& x) {
        const size_t n = x.size();
        for (size_t i = 1, j = 0; i < n; ++i) {
            size_t bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(x[i], x[j]);
        }
        for (size_t length = 2; length <= n; length <<= 1) {
            const double angle = 6.283185307179586 / static_cast<double>(length);
            const std::complex<double> turn(std::cos(angle), std::sin(angle));
            for (size_t start = 0; start < n; start += length) {
                std::complex<double> w(1.0, 0.0);
                for (size_t k = 0; k < length / 2; ++k) {
                    const auto even = x[start + k], odd = x[start + k + length / 2] * w;
                    x[start + k] = even + odd;
                    x[start + k + length / 2] = even - odd;
                    w *= turn;
                }
            }
        }
    }

    std::vector<float> data_;
};

class WaveOscillator {
  public:
    void reset() { phase_ = 0.0; }

    // increment: periods per sample; position 0..1 through the set.
    float process(double increment, WaveSet set, float position) {
        if (!(increment > 0.0)) increment = 0.0;
        if (increment > 0.45) increment = 0.45;
        phase_ += increment;
        if (phase_ >= 1.0) phase_ -= 1.0;
        // the richest table whose highest harmonic stays below 0.45 of the sample rate
        int level = 0;
        while (level < WaveTables::kLevels - 1 && static_cast<double>(WaveTables::kHarmonics >> level) * increment > 0.45) ++level;
        const float place = std::clamp(position, 0.0f, 1.0f) * static_cast<float>(WaveTables::kFrames - 1);
        const int frame = std::min(static_cast<int>(place), WaveTables::kFrames - 2);
        const float between = place - static_cast<float>(frame);
        const double at = phase_ * WaveTables::kSize;
        const auto index = static_cast<size_t>(at);
        const auto part = static_cast<float>(at - static_cast<double>(index));
        const auto& tables = WaveTables::get();
        const int which = std::clamp(static_cast<int>(set), 0, WaveTables::kSets - 1);
        const float* low = tables.wave(which, frame, level);
        const float* high = tables.wave(which, frame + 1, level);
        const float a = low[index] + (low[index + 1] - low[index]) * part;
        const float b = high[index] + (high[index + 1] - high[index]) * part;
        return a + (b - a) * between;
    }

  private:
    double phase_ = 0.0;
};

} // namespace sh1010
