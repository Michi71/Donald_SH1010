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
#include <cstdint>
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
//
// TAPE makes it an echo machine's: the time wavers slowly (wow) and quickly
// (flutter), the repeats saturate and lose their low end and more of their
// top. PING PONG sends the sum of the two channels to the left and lets each
// repeat cross to the other side. With TAPE at nothing the time stays to the
// sample where it is set.
class Delay {
  public:
    static constexpr double kMaxSeconds = 2.0;

    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < kMaxSeconds * sampleRate + 8.0 + kWowSeconds * sampleRate) size <<= 1;
        for (auto& line : lines_) line.assign(size, 0.0f);
        mask_ = size - 1;
        glide_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.08 * sampleRate)));
        lowCut_ = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 140.0 / sampleRate));
        reset();
    }

    void reset() {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        write_ = 0;
        time_ = -1.0;
        mix_ = 0.0f;
        low_[0] = low_[1] = 0.0f;
        bass_[0] = bass_[1] = 0.0f;
        wow_ = flutter_ = 0.0;
        drift_ = driftTarget_ = 0.0f;
        driftCount_ = 0;
    }

    // seconds: the delay time; feedback 0..1 (kept below the howl); mix 0..1; tape 0..1; pingPong: the repeats cross.
    void process(float* left, float* right, int numSamples, double seconds, float feedback, float mix, float tape = 0.0f,
                 bool pingPong = false) {
        if (mix <= 0.0f && mix_ < 1.0e-4f) {
            if (time_ >= 0.0) reset();
            return;
        }
        const double target = std::clamp(seconds, 0.001, kMaxSeconds - 0.01) * fs_;
        if (time_ < 0.0) time_ = target;
        const float back = 0.9f * std::clamp(feedback, 0.0f, 1.0f);
        const float t = std::clamp(tape, 0.0f, 1.0f);
        const bool worn = t > 0.0f;
        // The top the repeats keep: 6 kHz, down to 2.4 kHz with the tape.
        const auto damp = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 6000.0 * std::pow(0.4, static_cast<double>(t)) / fs_));
        const double wowStep = 2.0 * kPi * 0.55 / fs_, flutterStep = 2.0 * kPi * 6.3 / fs_;
        const double wowDepth = static_cast<double>(t) * kWowSeconds * fs_, flutterDepth = static_cast<double>(t) * 0.00012 * fs_;
        float* io[2] = {left, right};
        for (int i = 0; i < numSamples; ++i) {
            // In double: a float stops short of a long time, and has too few steps left for the part between two samples.
            time_ += (target - time_) * static_cast<double>(glide_);
            mix_ += (mix - mix_) * glide_;
            double delay = time_;
            if (worn) {
                // The wow wanders a little in its depth, as a worn capstan does.
                if (driftCount_-- <= 0) {
                    driftCount_ = static_cast<int>(0.25 * fs_);
                    seed_ = seed_ * 1664525u + 1013904223u;
                    driftTarget_ = static_cast<float>(seed_ >> 8) * (1.0f / 16777216.0f);
                }
                drift_ += (driftTarget_ - drift_) * 2.0e-4f;
                wow_ += wowStep;
                if (wow_ >= 2.0 * kPi) wow_ -= 2.0 * kPi;
                flutter_ += flutterStep;
                if (flutter_ >= 2.0 * kPi) flutter_ -= 2.0 * kPi;
                delay += wowDepth * (0.6 + 0.4 * static_cast<double>(drift_)) * (1.0 + std::sin(wow_)) + flutterDepth * (1.0 + std::sin(flutter_));
            }
            const double position = static_cast<double>(write_) - std::max(2.0, delay);
            const double floor = std::floor(position);
            const auto part = static_cast<float>(position - floor);
            const auto index = static_cast<size_t>(static_cast<long>(floor)) & mask_;
            float wet[2], fed[2];
            for (size_t c = 0; c < 2; ++c) {
                const auto& line = lines_[c];
                wet[c] = line[index] + (line[(index + 1) & mask_] - line[index]) * part;
                low_[c] += (wet[c] - low_[c]) * damp;
                fed[c] = low_[c];
                if (worn) {
                    bass_[c] += (fed[c] - bass_[c]) * lowCut_;
                    fed[c] -= t * bass_[c];
                    fed[c] += t * (std::tanh(fed[c]) - fed[c]);
                }
            }
            if (pingPong) {
                lines_[0][write_] = 0.5f * (io[0][i] + io[1][i]) + back * fed[1];
                lines_[1][write_] = back * fed[0];
            } else {
                for (size_t c = 0; c < 2; ++c) lines_[c][write_] = io[c][i] + back * fed[c];
            }
            for (size_t c = 0; c < 2; ++c) io[c][i] += mix_ * wet[c];
            write_ = (write_ + 1) & mask_;
        }
    }

  private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kWowSeconds = 0.0025; // the wow's swing at the top of TAPE
    double fs_ = 44100.0;
    std::vector<float> lines_[2];
    size_t mask_ = 0, write_ = 0;
    float glide_ = 0.0f, mix_ = 0.0f, lowCut_ = 0.0f;
    double time_ = -1.0; // in samples; negative: not set yet
    float low_[2] = {0.0f, 0.0f}, bass_[2] = {0.0f, 0.0f};
    double wow_ = 0.0, flutter_ = 0.0;
    float drift_ = 0.0f, driftTarget_ = 0.0f;
    int driftCount_ = 0;
    uint32_t seed_ = 0x2545f491u;
};

// Not in the SH-101: a phaser or a flanger, one at a time, on the two
// channels. The phaser is six all-pass stages whose corner an oscillator
// sweeps between 200 Hz and 4 kHz; the flanger a delay swept between half a
// millisecond and seven. The right channel's oscillator runs a quarter turn
// behind the left one's. Off, it passes the signal untouched.
class ModEffect {
  public:
    void prepare(double sampleRate) {
        fs_ = sampleRate;
        size_t size = 1;
        while (static_cast<double>(size) < 0.012 * sampleRate + 8.0) size <<= 1;
        for (auto& line : lines_) line.assign(size, 0.0f);
        mask_ = size - 1;
        glide_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.02 * sampleRate)));
        reset();
    }

    void reset() {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        for (auto& channel : stages_) channel.fill(0.0f);
        last_[0] = last_[1] = 0.0f;
        write_ = 0;
        phase_ = 0.0;
        mix_ = 0.0f;
        active_ = false;
    }

    // mode: 0 off, 1 phaser, 2 flanger; rate, depth and feedback 0..1.
    void process(float* left, float* right, int numSamples, int mode, float rate, float depth, float feedback) {
        if (mode <= 0 && mix_ < 1.0e-4f) {
            if (active_) reset();
            return;
        }
        active_ = true;
        if (mode > 0) mode_ = mode; // while it fades out it stays what it was
        const float target = mode > 0 ? 1.0f : 0.0f;
        const double step = 0.05 * std::pow(160.0, static_cast<double>(std::clamp(rate, 0.0f, 1.0f))) / fs_; // 0.05..8 Hz
        const float amount = std::clamp(depth, 0.0f, 1.0f);
        const float back = 0.75f * std::clamp(feedback, 0.0f, 1.0f);
        float* io[2] = {left, right};
        for (int i = 0; i < numSamples; ++i) {
            mix_ += (target - mix_) * glide_;
            phase_ += step;
            if (phase_ >= 1.0) phase_ -= 1.0;
            for (size_t c = 0; c < 2; ++c) {
                double turn = phase_ + 0.25 * static_cast<double>(c);
                if (turn >= 1.0) turn -= 1.0;
                const auto sweep = static_cast<float>(turn < 0.5 ? 4.0 * turn - 1.0 : 3.0 - 4.0 * turn) * amount; // a triangle, -1..1
                const float dry = io[c][i];
                float wet;
                if (mode_ == 1) {
                    // the corner in octaves around 900 Hz, and the all-pass coefficient for it
                    const double hz = 900.0 * std::exp2(2.15 * static_cast<double>(sweep));
                    const double t = std::tan(3.14159265358979323846 * std::min(hz, 0.45 * fs_) / fs_);
                    const auto a = static_cast<float>((t - 1.0) / (t + 1.0));
                    float x = dry + back * last_[c];
                    for (float& state : stages_[c]) {
                        const float y = a * x + state;
                        state = x - a * y;
                        x = y;
                    }
                    wet = last_[c] = x;
                } else {
                    const double delay = (0.00375 + 0.00325 * static_cast<double>(sweep)) * fs_; // 0.5..7 ms
                    const double position = static_cast<double>(write_) - delay;
                    const double floor = std::floor(position);
                    const auto part = static_cast<float>(position - floor);
                    const auto index = static_cast<size_t>(static_cast<long>(floor)) & mask_;
                    auto& line = lines_[c];
                    wet = line[index] + (line[(index + 1) & mask_] - line[index]) * part;
                    line[write_] = dry + back * wet;
                }
                // Dry and swept signal at the same level: where they meet in phase the sum is 3 dB up, the notches go to nothing.
                io[c][i] = dry + mix_ * (0.70710678f * (dry + wet) - dry);
            }
            write_ = (write_ + 1) & mask_;
        }
    }

  private:
    double fs_ = 44100.0, phase_ = 0.0;
    std::vector<float> lines_[2];
    std::array<float, 6> stages_[2]{};
    float last_[2] = {0.0f, 0.0f};
    size_t mask_ = 0, write_ = 0;
    float glide_ = 0.0f, mix_ = 0.0f;
    int mode_ = 1;
    bool active_ = false;
};

// Not in the SH-101: a reverb. Eight delay lines feed one another through a
// matrix that loses nothing (each takes its own signal less a quarter of the
// sum of all); what makes the sound die away is a gain and a low pass in each
// line, set so that it falls by 60 dB in the decay time. The length of each
// line wavers a little, each at a pace of its own, so that the tail does not
// ring on fixed tones. Two all-pass stages a channel smear the input first,
// after a PRE-DELAY of up to 200 ms. With the mix at nothing it passes the
// signal untouched.
class Reverb {
  public:
    static constexpr double kMaxPreDelay = 0.2;

    void prepare(double sampleRate) {
        fs_ = sampleRate;
        static constexpr double seconds[kLines] = {0.0297, 0.0371, 0.0411, 0.0437, 0.0533, 0.0599, 0.0677, 0.0731};
        static constexpr double rates[kLines] = {0.31, 0.47, 0.37, 0.59, 0.43, 0.53, 0.29, 0.41}; // Hz
        depth_ = static_cast<float>(0.00025 * sampleRate);
        for (size_t i = 0; i < kLines; ++i) {
            length_[i] = static_cast<size_t>(seconds[i] * sampleRate);
            size_t size = 1;
            while (static_cast<double>(size) < static_cast<double>(length_[i]) + 2.0 * depth_ + 4.0) size <<= 1;
            lines_[i].assign(size, 0.0f);
            const double w = 2.0 * 3.14159265358979323846 * rates[i] / sampleRate;
            turnCos_[i] = static_cast<float>(std::cos(w));
            turnSin_[i] = static_cast<float>(std::sin(w));
        }
        static constexpr double smear[4] = {0.0047, 0.0036, 0.0127, 0.0093};
        for (size_t c = 0; c < 2; ++c)
            for (size_t stage = 0; stage < 2; ++stage) {
                auto& pass = passes_[c][stage];
                pass.length = static_cast<size_t>(smear[2 * stage + c] * sampleRate) + 1;
                size_t size = 1;
                while (size < pass.length + 2) size <<= 1;
                pass.line.assign(size, 0.0f);
            }
        size_t size = 1;
        while (static_cast<double>(size) < kMaxPreDelay * sampleRate + 4.0) size <<= 1;
        for (auto& line : pre_) line.assign(size, 0.0f);
        glide_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.05 * sampleRate)));
        reset();
    }

    void reset() {
        for (auto& line : lines_) std::fill(line.begin(), line.end(), 0.0f);
        for (auto& channel : passes_)
            for (auto& pass : channel) {
                std::fill(pass.line.begin(), pass.line.end(), 0.0f);
                pass.write = 0;
            }
        for (auto& line : pre_) std::fill(line.begin(), line.end(), 0.0f);
        low_.fill(0.0f);
        for (size_t i = 0; i < kLines; ++i) { // each starts at a phase of its own
            const double phase = 0.785398163397 * static_cast<double>(i);
            cos_[i] = static_cast<float>(std::cos(phase));
            sin_[i] = static_cast<float>(std::sin(phase));
        }
        write_ = preWrite_ = 0;
        mix_ = 0.0f;
        preDelay_ = -1.0f;
        active_ = false;
    }

    // decay 0..1: 0.3 to 12 seconds; damp 0..1: how soon the highs die away; mix 0..1: the reverb beside the dry signal;
    // preDelay 0..1: up to 200 ms before it sets in.
    void process(float* left, float* right, int numSamples, float decay, float damp, float mix, float preDelay = 0.0f) {
        if (mix <= 0.0f && mix_ < 1.0e-4f) {
            if (active_) reset();
            return;
        }
        active_ = true;
        const double rt60 = 0.3 * std::pow(40.0, static_cast<double>(std::clamp(decay, 0.0f, 1.0f)));
        const double corner = 14000.0 * std::pow(1500.0 / 14000.0, static_cast<double>(std::clamp(damp, 0.0f, 1.0f)));
        const auto lowpass = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979323846 * std::min(corner, 0.45 * fs_) / fs_));
        std::array<float, kLines> gain;
        for (size_t i = 0; i < kLines; ++i)
            gain[i] = static_cast<float>(std::pow(10.0, -3.0 * (static_cast<double>(length_[i]) + static_cast<double>(depth_)) / (rt60 * fs_)));
        const auto preTarget = static_cast<float>(std::clamp(preDelay, 0.0f, 1.0f) * kMaxPreDelay * fs_);
        if (preDelay_ < 0.0f) preDelay_ = preTarget;
        const size_t preMask = pre_[0].size() - 1;
        for (int n = 0; n < numSamples; ++n) {
            mix_ += (mix - mix_) * glide_;
            preDelay_ += (preTarget - preDelay_) * glide_;
            // the input, after the pre-delay ...
            float in[2] = {left[n], right[n]};
            pre_[0][preWrite_] = in[0];
            pre_[1][preWrite_] = in[1];
            if (preDelay_ > 0.0f) {
                const float position = static_cast<float>(preWrite_ + pre_[0].size()) - preDelay_;
                const auto floor = static_cast<size_t>(position);
                const float part = position - static_cast<float>(floor);
                for (size_t c = 0; c < 2; ++c) in[c] = pre_[c][floor & preMask] + (pre_[c][(floor + 1) & preMask] - pre_[c][floor & preMask]) * part;
            }
            preWrite_ = (preWrite_ + 1) & preMask;
            // ... smeared
            for (size_t c = 0; c < 2; ++c)
                for (auto& pass : passes_[c]) {
                    const size_t mask = pass.line.size() - 1;
                    const float delayed = pass.line[(pass.write - pass.length) & mask];
                    const float fed = in[c] + 0.6f * delayed;
                    pass.line[pass.write] = fed;
                    pass.write = (pass.write + 1) & mask;
                    in[c] = delayed - 0.6f * fed;
                }
            // what the lines give, at their wavering lengths, damped, and its sum
            std::array<float, kLines> out;
            float sum = 0.0f;
            for (size_t i = 0; i < kLines; ++i) {
                const float c = cos_[i] * turnCos_[i] - sin_[i] * turnSin_[i];
                sin_[i] = sin_[i] * turnCos_[i] + cos_[i] * turnSin_[i];
                cos_[i] = c;
                const auto& line = lines_[i];
                const size_t mask = line.size() - 1;
                const float back = static_cast<float>(length_[i]) + depth_ * (1.0f + sin_[i]);
                const auto whole = static_cast<size_t>(back);
                const float part = back - static_cast<float>(whole);
                const float a = line[(write_ - whole) & mask], b = line[(write_ - whole - 1) & mask];
                low_[i] += (a + (b - a) * part - low_[i]) * lowpass;
                out[i] = gain[i] * low_[i];
                sum += out[i];
            }
            sum *= 2.0f / static_cast<float>(kLines);
            float wet[2] = {0.0f, 0.0f};
            for (size_t i = 0; i < kLines; ++i) {
                const size_t mask = lines_[i].size() - 1;
                lines_[i][write_ & mask] = in[i & 1] + out[i] - sum;
                wet[i & 1] += (i & 2) != 0 ? -out[i] : out[i];
            }
            ++write_;
            left[n] += mix_ * 0.5f * wet[0];
            right[n] += mix_ * 0.5f * wet[1];
        }
        // The oscillators turn by multiplication; keep them on the circle.
        for (size_t i = 0; i < kLines; ++i) {
            const float r = 1.0f / std::sqrt(cos_[i] * cos_[i] + sin_[i] * sin_[i]);
            cos_[i] *= r;
            sin_[i] *= r;
        }
    }

  private:
    static constexpr size_t kLines = 8;
    struct Pass {
        std::vector<float> line;
        size_t length = 1, write = 0;
    };
    double fs_ = 44100.0;
    std::vector<float> lines_[kLines];
    size_t length_[kLines] = {};
    Pass passes_[2][2];
    std::vector<float> pre_[2];
    std::array<float, kLines> low_{}, cos_{}, sin_{}, turnCos_{}, turnSin_{};
    size_t write_ = 0, preWrite_ = 0;
    float glide_ = 0.0f, mix_ = 0.0f, depth_ = 0.0f, preDelay_ = -1.0f;
    bool active_ = false;
};

// The last stage: a limiter on both channels at once that keeps the output
// below full scale. It takes the level down at once to where the loudest
// sample fits, holds it while the peaks keep coming (longer than a period of
// the lowest note, so that it does not ripple with the wave) and lets it up
// again slowly. Below the ceiling it passes the signal through untouched.
class Limiter {
public:
    void prepare(double sampleRate) {
        holdSamples_ = static_cast<int>(kHoldSeconds * sampleRate);
        release_ = static_cast<float>(1.0 - std::exp(-1.0 / (kReleaseSeconds * sampleRate)));
        reset();
    }

    void reset() {
        gain_ = 1.0f;
        hold_ = 0;
    }

    void process(float* left, float* right, int numSamples) {
        for (int i = 0; i < numSamples; ++i) {
            const float peak = std::max(std::abs(left[i]), std::abs(right[i]));
            const float fits = peak > 1.0e-9f ? kCeiling / peak : 1.0e9f; // the gain at which this sample just fits
            if (fits < gain_ * kRetrigger) { // as loud as before, or louder
                gain_ = std::min(gain_, fits);
                hold_ = holdSamples_;
            } else if (hold_ > 0) {
                --hold_;
            } else if (gain_ < 1.0f) {
                gain_ = std::min(1.0f, gain_ + (1.0f - gain_) * release_ + 1.0e-6f);
            }
            if (gain_ < 1.0f) {
                left[i] *= gain_;
                right[i] *= gain_;
            }
        }
    }

    // How far the level is taken down now: 1 is not at all.
    float gain() const { return gain_; }

    static constexpr float kCeiling = 0.977f; // -0.2 dB

private:
    static constexpr double kHoldSeconds = 0.06, kReleaseSeconds = 0.25;
    static constexpr float kRetrigger = 1.05f;
    float gain_ = 1.0f, release_ = 0.0f;
    int hold_ = 0, holdSamples_ = 0;
};

} // namespace sh1010
