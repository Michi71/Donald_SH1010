// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// How much of real time the voices take: eight of them in poly mode, a
// chord held, everything of the voice in use that costs (both oscillators,
// the filter with its envelope and resonance, drift). Not run by default:
//
//     ./Builds/Tests "[.bench]"
//
// SH1010_BENCH_SECONDS sets how long it renders (for a profiler: long).
#include <sh1010/synth.h>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace sh1010;

namespace {

double share(bool highQuality, double seconds) {
    constexpr double fs = 48000.0;
    Synth synth;
    synth.panel = Panel{};
    synth.panel.assign = Assign::Poly;
    synth.panel.polyVoices = 8;
    synth.panel.sawLevel = 0.8f;
    synth.panel.pulseLevel = 0.5f;
    synth.panel.subLevel = 0.4f;
    synth.panel.vco2Level = 0.5f;
    synth.panel.cutoff = 0.4f;
    synth.panel.resonance = 0.5f;
    synth.panel.vcfEnv = 0.5f;
    synth.panel.sustain = 0.6f;
    synth.panel.drift = 0.5f;
    synth.prepare(fs);
    synth.setHighQuality(highQuality);
    for (const int key : {48, 52, 55, 59, 60, 64, 67, 71}) synth.noteOn(key);
    std::vector<float> out(512), side(512);
    const auto blocks = static_cast<int>(seconds * fs / 512.0);
    const auto start = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) synth.render(out.data(), 512, side.data());
    const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
    return took.count() / (blocks * 512.0 / fs);
}

} // namespace

TEST_CASE("the voices' share of real time", "[.bench]") {
    const char* env = std::getenv("SH1010_BENCH_SECONDS");
    const double seconds = env != nullptr ? std::atof(env) : 20.0;
    std::printf("8 voices, normal: %.2f %% of real time\n", 100.0 * share(false, seconds));
    std::printf("8 voices, HQ:     %.2f %% of real time\n", 100.0 * share(true, seconds));
    SUCCEED();
}
