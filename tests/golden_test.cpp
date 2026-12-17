// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Golden renders: every factory patch plays the same short phrase, and the
// spectrum of each part of it, in third-octave bands, is compared with the
// one kept in tests/golden/factory_spectra.txt. A change of the sound that
// no one meant shows up here; one that was meant is taken in by rendering
// the references anew:
//
//     SH1010_GOLDEN_UPDATE=1 ./Builds/Tests "[golden]"
//
// The bands are wide and the tolerance a decibel, so that the small
// differences between the maths libraries of the platforms do not count.
#include "FactoryPresets.h"
#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 512;
constexpr size_t kFrame = 16384; // 2.9 Hz a line: four lines even in the lowest band
constexpr int kBands = 27; // third octaves from 50 Hz to 20 kHz
constexpr int kParts = 3;  // the single notes, the chord, the release
constexpr double kPartEnds[kParts] = {1.2, 2.0, 2.8};
constexpr float kTolerance = 1.0f; // dB
constexpr float kFloor = 60.0f;    // dB under the loudest band of a part: what is quieter counts as this

void fft(std::vector<std::complex<double>>& x) {
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(x[i], x[j]);
    }
    for (size_t length = 2; length <= n; length <<= 1) {
        const std::complex<double> turn = std::polar(1.0, -2.0 * 3.14159265358979323846 / static_cast<double>(length));
        for (size_t i = 0; i < n; i += length) {
            std::complex<double> w = 1.0;
            for (size_t k = 0; k < length / 2; ++k) {
                const auto a = x[i + k], b = x[i + k + length / 2] * w;
                x[i + k] = a + b;
                x[i + k + length / 2] = a - b;
                w *= turn;
            }
        }
    }
}

using Spectrum = std::vector<float>; // kParts * kBands, in dB

// The phrase: C3 and G3 one after the other, then a chord of C4, E4 and G4, then nothing.
Spectrum render(size_t slot) {
    DonaldSH1010Processor p;
    p.prepareToPlay(kRate, kBlock);
    p.selectPatch(static_cast<int>(slot));
    juce::AudioBuffer<float> buffer(2, kBlock);
    const auto at = [](double seconds) { return static_cast<int>(seconds * kRate); };
    struct Event {
        int time, key;
        bool on;
    };
    const std::vector<Event> events = {{at(0.01), 48, true}, {at(0.55), 48, false}, {at(0.6), 55, true},  {at(1.15), 55, false},
                                       {at(1.2), 60, true},  {at(1.2), 64, true},   {at(1.2), 67, true},  {at(1.95), 60, false},
                                       {at(1.95), 64, false}, {at(1.95), 67, false}};
    std::vector<float> mid;
    const int total = at(kPartEnds[kParts - 1]);
    for (int start = 0; start < total; start += kBlock) {
        juce::MidiBuffer midi;
        for (const auto& e : events)
            if (e.time >= start && e.time < start + kBlock)
                midi.addEvent(e.on ? juce::MidiMessage::noteOn(1, e.key, 0.8f) : juce::MidiMessage::noteOff(1, e.key), e.time - start);
        buffer.clear();
        p.processBlock(buffer, midi);
        for (int i = 0; i < kBlock; ++i) mid.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));
    }

    Spectrum out(kParts * kBands, -200.0f);
    size_t from = 0;
    for (int part = 0; part < kParts; ++part) {
        const auto to = static_cast<size_t>(kPartEnds[part] * kRate);
        std::vector<double> power(kFrame / 2, 0.0);
        int frames = 0;
        for (size_t f = from; f + kFrame <= to; f += kFrame / 2, ++frames) {
            std::vector<std::complex<double>> x(kFrame);
            for (size_t i = 0; i < kFrame; ++i) {
                const double hann = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * static_cast<double>(i) / static_cast<double>(kFrame));
                x[i] = hann * static_cast<double>(mid[f + i]);
            }
            fft(x);
            for (size_t k = 0; k < kFrame / 2; ++k) power[k] += std::norm(x[k]);
        }
        for (int band = 0; band < kBands; ++band) {
            const double centre = 50.0 * std::pow(2.0, band / 3.0);
            const double low = centre * std::pow(2.0, -1.0 / 6.0), high = centre * std::pow(2.0, 1.0 / 6.0);
            double sum = 0.0;
            for (size_t k = 1; k < kFrame / 2; ++k) {
                const double hz = static_cast<double>(k) * kRate / static_cast<double>(kFrame);
                if (hz >= low && hz < high) sum += power[k];
            }
            if (frames > 0 && sum > 0.0) out[static_cast<size_t>(part * kBands + band)] = static_cast<float>(10.0 * std::log10(sum / frames) - 60.0);
        }
        from = to;
    }
    return out;
}

std::string path() { return std::string(SH1010_GOLDEN_DIR) + "/factory_spectra.txt"; }

std::map<std::string, Spectrum> load() {
    std::map<std::string, Spectrum> kept;
    std::ifstream in(path());
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const auto bar = line.find('|');
        if (bar == std::string::npos) continue;
        std::istringstream values(line.substr(bar + 1));
        Spectrum s;
        float v;
        while (values >> v) s.push_back(v);
        kept[line.substr(0, bar)] = s;
    }
    return kept;
}

} // namespace

TEST_CASE("every factory patch sounds as its golden render", "[plugin][golden]") {
    const auto& factory = sh1010plug::factoryPresets();
    if (std::getenv("SH1010_GOLDEN_UPDATE") != nullptr) {
        std::ofstream out(path());
        out << "# The spectra of the golden renders (tests/golden_test.cpp): for each factory patch, " << kParts << " parts of "
            << kBands << " third-octave bands from 50 Hz, in dB.\n";
        for (size_t slot = 0; slot < factory.size(); ++slot) {
            out << factory[slot].name << '|';
            for (const float v : render(slot)) out << ' ' << std::round(v * 10.0f) / 10.0f;
            out << '\n';
        }
        SUCCEED("written anew: " << path());
        return;
    }
    const auto kept = load();
    REQUIRE(kept.size() == factory.size());
    for (size_t slot = 0; slot < factory.size(); ++slot) {
        const std::string name = factory[slot].name;
        INFO(name);
        const auto found = kept.find(name);
        REQUIRE(found != kept.end());
        const auto& reference = found->second;
        const auto now = render(slot);
        REQUIRE(reference.size() == now.size());
        float worst = 0.0f;
        std::string where;
        for (int part = 0; part < kParts; ++part) {
            float loudest = -200.0f;
            for (int band = 0; band < kBands; ++band) loudest = std::max(loudest, reference[static_cast<size_t>(part * kBands + band)]);
            for (int band = 0; band < kBands; ++band) {
                const auto i = static_cast<size_t>(part * kBands + band);
                const float off = std::abs(std::max(now[i], loudest - kFloor) - std::max(reference[i], loudest - kFloor));
                if (off > worst) {
                    worst = off;
                    std::ostringstream text;
                    text << "part " << part << ", " << std::lround(50.0 * std::pow(2.0, band / 3.0)) << " Hz: " << reference[i] << " dB then, "
                         << now[i] << " dB now";
                    where = text.str();
                }
            }
        }
        INFO("the largest difference: " << where);
        CHECK(worst <= kTolerance);
    }
}
