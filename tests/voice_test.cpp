// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The analogue voice and the way the processor model drives it: pitch,
// sub oscillator, filter, envelope, portamento, and the clocked modes.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <vector>

#include <sh1010/doubling.h>
#include <sh1010/effects.h>
#include <sh1010/fastmath.h>
#include <sh1010/scala.h>

#include <clocale>
#include <functional>
#include <sh1010/synth.h>

using namespace sh1010;
using Catch::Approx;

namespace {

constexpr double kRate = 48000.0;

std::vector<float> render(Synth& synth, double seconds) {
    std::vector<float> out(static_cast<size_t>(seconds * kRate));
    synth.render(out.data(), static_cast<int>(out.size()));
    return out;
}

// The frequency from the upward zero crossings of the second half.
double frequency(const std::vector<float>& x) {
    int count = 0;
    size_t first = 0, last = 0;
    for (size_t i = x.size() / 2 + 1; i < x.size(); ++i) {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) {
            if (count == 0) first = i;
            last = i;
            ++count;
        }
    }
    return count > 1 ? (count - 1) * kRate / static_cast<double>(last - first) : 0.0;
}

float rms(const std::vector<float>& x) {
    double sum = 0.0;
    for (const float v : x) sum += static_cast<double>(v) * v;
    return static_cast<float>(std::sqrt(sum / static_cast<double>(x.size())));
}

float peak(const std::vector<float>& x) {
    float value = 0.0f;
    for (const float sample : x) value = std::max(value, std::abs(sample));
    return value;
}

// A plain sawtooth through an open filter, the VCA following the gate.
Synth plainSynth() {
    Synth synth;
    synth.panel = Panel{};
    synth.panel.vcaMode = VcaMode::Gate;
    synth.panel.cutoff = 1.0f;
    synth.prepare(kRate);
    return synth;
}

double semitones(double a, double b) { return 12.0 * std::log2(a / b); }

} // namespace

TEST_CASE("8', transpose M: the keys sound at concert pitch", "[voice]") {
    auto synth = plainSynth();
    synth.noteOn(69);
    CHECK(frequency(render(synth, 0.5)) == Approx(440.0).epsilon(0.001));
    synth.noteOff(69);
    synth.noteOn(60);
    CHECK(frequency(render(synth, 0.5)) == Approx(261.626).epsilon(0.001));
}

TEST_CASE("range, transpose, key transpose and tune move the VCO", "[voice]") {
    auto synth = plainSynth();
    synth.noteOn(69);
    synth.panel.range = Range::Feet16;
    CHECK(frequency(render(synth, 0.5)) == Approx(220.0).epsilon(0.001));
    synth.panel.range = Range::Feet2;
    CHECK(frequency(render(synth, 0.5)) == Approx(1760.0).epsilon(0.001));
    synth.panel.range = Range::Feet8;
    synth.panel.transpose = -1;
    CHECK(frequency(render(synth, 0.5)) == Approx(220.0).epsilon(0.001));
    synth.panel.transpose = 0;
    synth.cpu().setKeyShift(7);
    CHECK(semitones(frequency(render(synth, 0.5)), 440.0) == Approx(7.0).margin(0.01));
    synth.cpu().setKeyShift(0);
    synth.panel.tune = 1.0f;
    CHECK(semitones(frequency(render(synth, 0.5)), 440.0) == Approx(0.5).margin(0.01));
}

TEST_CASE("the bender reaches an octave at full sensitivity", "[voice]") {
    auto synth = plainSynth();
    synth.panel.bendVco = 1.0f;
    synth.noteOn(69);
    synth.setBender(1.0f);
    CHECK(frequency(render(synth, 0.5)) == Approx(880.0).epsilon(0.001));
    synth.setBender(-1.0f);
    CHECK(frequency(render(synth, 0.5)) == Approx(220.0).epsilon(0.001));
}

TEST_CASE("the sub oscillator sits one or two octaves below", "[voice]") {
    auto synth = plainSynth();
    synth.panel.sawLevel = 0.0f;
    synth.panel.subLevel = 1.0f;
    synth.noteOn(69);
    synth.panel.subMode = SubMode::OneOctave;
    CHECK(frequency(render(synth, 0.5)) == Approx(220.0).epsilon(0.001));
    synth.panel.subMode = SubMode::TwoOctaves;
    CHECK(frequency(render(synth, 0.5)) == Approx(110.0).epsilon(0.001));
    synth.panel.subMode = SubMode::TwoOctavesPulse;
    CHECK(frequency(render(synth, 0.5)) == Approx(110.0).epsilon(0.001));
}

TEST_CASE("pulse: the width slider narrows it, and it never falls silent", "[voice]") {
    auto synth = plainSynth();
    synth.panel.sawLevel = 0.0f;
    synth.panel.pulseLevel = 1.0f;
    synth.noteOn(57);
    const auto square = render(synth, 0.5);
    synth.panel.pulseWidth = 1.0f;
    const auto narrow = render(synth, 0.5);
    CHECK(frequency(square) == Approx(220.0).epsilon(0.001));
    CHECK(peak(narrow) > 0.05f);

    // the share of the time the wave spends high
    const auto high = [](const std::vector<float>& x) {
        const float half = 0.5f * peak(x);
        size_t count = 0;
        for (size_t i = x.size() / 2; i < x.size(); ++i) count += x[i] > half ? 1u : 0u;
        return static_cast<double>(count) / static_cast<double>(x.size() / 2);
    };
    CHECK(high(square) == Approx(0.5).margin(0.06));
    CHECK(high(narrow) < 0.12);
}

TEST_CASE("the filter oscillates at the cutoff and follows the keyboard", "[voice]") {
    auto synth = plainSynth();
    synth.panel.sawLevel = 0.0f;
    synth.panel.resonance = 1.0f;
    synth.panel.cutoff = 0.6f;
    synth.noteOn(cal::kLowestC);
    render(synth, 2.0);
    const auto tone = render(synth, 1.0);
    // The FREQ slider is loaded by the resistor it feeds: 0.6 of its travel is 0.524 of the range.
    const double expected = cal::kVcfFreqZeroHz * std::exp2(cal::kVcfFreqOctaves * cal::loaded(0.6, cal::kVcfFreqLoad));
    CHECK(peak(tone) > 0.05f);
    CHECK(frequency(tone) == Approx(expected).epsilon(0.005));
    CHECK(frequency(tone) == Approx(433.8).epsilon(0.05)); // what the Model 82 does there

    // KYBD at the top: the cutoff follows the keys octave for octave, from
    // the key two octaves below the keyboard's lowest C.
    synth.panel.vcfKybd = 1.0f;
    render(synth, 1.0);
    CHECK(frequency(render(synth, 1.0)) == Approx(4.0 * expected).epsilon(0.005));
    synth.noteOff(cal::kLowestC);
    synth.noteOn(cal::kLowestC + 12);
    render(synth, 1.0);
    CHECK(frequency(render(synth, 1.0)) == Approx(8.0 * expected).epsilon(0.005));
}

TEST_CASE("the closed filter takes the overtones away", "[voice]") {
    auto synth = plainSynth();
    synth.noteOn(45);
    const float open = peak(render(synth, 0.5));
    synth.panel.cutoff = 0.0f;
    render(synth, 0.5);
    const float closed = peak(render(synth, 0.5));
    CHECK(open > 0.1f);
    CHECK(closed < 0.02f * open);
}

TEST_CASE("the envelope keeps the times of the specification", "[voice]") {
    auto synth = plainSynth();
    synth.panel.vcaMode = VcaMode::Env;
    synth.panel.sustain = 0.5f;

    synth.panel.attack = 1.0f; // 4 s to the peak
    synth.noteOn(60);
    render(synth, 3.8);
    CHECK(synth.envelope() < 1.0f);
    CHECK(synth.envelope() > 0.9f);
    render(synth, 0.4);
    CHECK(synth.envelope() <= 1.0f);

    synth.panel.decay = 0.0f; // a millisecond
    render(synth, 0.05);
    CHECK(synth.envelope() == Approx(0.5).margin(0.01));

    synth.panel.release = 1.0f; // 4.7 s time constant, a tenth after about 10 s
    synth.noteOff(60);
    const double tau = (cal::kReleaseSeriesOhms + cal::kEnvPotOhms) * cal::kEnvCapFarad;
    render(synth, tau);
    CHECK(synth.envelope() == Approx(0.5 * std::exp(-1.0)).margin(0.01));
    synth.panel.release = 0.0f;
    render(synth, 0.05);
    CHECK(synth.envelope() < 0.001f);
    CHECK(peak(render(synth, 0.1)) < 1.0e-4f);
}

TEST_CASE("GATE+TRIG restarts the envelope for a legato note, GATE does not", "[voice]") {
    for (const auto mode : {Cpu::GateTrig::GateTrig, Cpu::GateTrig::Gate}) {
        auto synth = plainSynth();
        synth.panel.gateTrig = mode;
        synth.panel.attack = 0.2f;
        synth.panel.decay = 0.3f;
        synth.panel.sustain = 0.2f;
        synth.noteOn(64);
        render(synth, 1.5);
        const float settled = synth.envelope();
        synth.noteOn(60); // legato, and the lowest key as well
        render(synth, 0.05);
        if (mode == Cpu::GateTrig::GateTrig)
            CHECK(synth.envelope() > settled + 0.2f);
        else
            CHECK(synth.envelope() == Approx(settled).margin(0.02));
    }
}

TEST_CASE("in LFO mode the envelope repeats at the LFO rate", "[voice]") {
    auto synth = plainSynth();
    synth.panel.gateTrig = Cpu::GateTrig::Lfo;
    synth.panel.sustain = 1.0f;
    synth.panel.release = 0.0f;
    synth.panel.lfoRate = 0.8f;
    synth.prepare(kRate);
    synth.noteOn(60);
    int rises = 0;
    bool high = false;
    std::vector<float> block(48);
    for (int i = 0; i < 2000; ++i) { // two seconds
        synth.render(block.data(), 48);
        const bool now = synth.envelope() > 0.5f;
        if (now && !high) ++rises;
        high = now;
    }
    CHECK(rises == Approx(2.0 * synth.lfoHz()).margin(1.5));
    CHECK(synth.lfoHz() == Approx(cal::kLfoMinHz + (cal::kLfoMaxHz - cal::kLfoMinHz) * cal::taperA(0.8)).epsilon(0.001));
}

TEST_CASE("portamento glides to the new note in the set time", "[voice]") {
    auto synth = plainSynth();
    synth.panel.portamentoMode = Cpu::Portamento::On;
    synth.panel.portamentoTime = 1.0f; // 5 s
    synth.noteOn(57);
    render(synth, 0.2);
    synth.panel.portamentoMode = Cpu::Portamento::Off;
    synth.noteOff(57);
    synth.noteOn(57);
    render(synth, 0.2); // now exactly on 220 Hz
    synth.panel.portamentoMode = Cpu::Portamento::On;
    synth.noteOn(69);
    const double early = frequency(render(synth, 0.5));
    CHECK(early > 225.0);
    CHECK(early < 400.0);
    render(synth, 6.0);
    CHECK(frequency(render(synth, 0.5)) == Approx(440.0).epsilon(0.01));
}

TEST_CASE("the arpeggio and the sequencer run from the LFO clock", "[voice]") {
    auto synth = plainSynth();
    synth.panel.lfoRate = 1.0f; // 30 Hz
    synth.panel.arp = Cpu::Arp::Up;
    synth.prepare(kRate);
    synth.noteOn(60);
    synth.noteOn(64);
    synth.noteOn(67);
    std::vector<float> block(64);
    std::vector<int> notes;
    for (int i = 0; i < 400; ++i) {
        synth.render(block.data(), 64);
        if (notes.empty() || notes.back() != synth.cpu().note()) notes.push_back(synth.cpu().note());
    }
    REQUIRE(notes.size() >= 6);
    CHECK(notes[0] == 60); // the key press restarts the clock: the pattern begins at once
    CHECK(notes[1] == 64);
    CHECK(notes[2] == 67);
    CHECK(notes[3] == 60);
    CHECK(static_cast<double>(notes.size()) == Approx(30.0 * 400.0 * 64.0 / kRate).margin(2.0));
}

TEST_CASE("with an external clock the steps follow it, not the LFO", "[voice]") {
    auto synth = plainSynth();
    synth.panel.lfoRate = 1.0f;
    synth.panel.arp = Cpu::Arp::Up;
    synth.prepare(kRate);
    synth.setExternalClock(true, 4.0);
    synth.syncExternalClock(0.0);
    synth.noteOn(60);
    synth.noteOn(64);
    std::vector<float> block(64);
    int changes = 0;
    int last = -1;
    for (int i = 0; i < 1500; ++i) { // two seconds
        synth.render(block.data(), 64);
        if (synth.cpu().note() != last) ++changes;
        last = synth.cpu().note();
    }
    CHECK(changes == Approx(8.0).margin(1.5));
}

TEST_CASE("the output stays finite and within bounds with everything turned up", "[voice]") {
    Synth synth;
    Panel& p = synth.panel;
    p.pulseLevel = p.sawLevel = p.subLevel = p.noiseLevel = 1.0f;
    p.resonance = 1.0f;
    p.vcfEnv = p.vcfMod = p.vcoMod = 1.0f;
    p.lfoWave = LfoWave::Noise;
    p.volume = 1.0f;
    for (const double rate : {44100.0, 96000.0}) {
        synth.prepare(rate);
        synth.noteOn(84);
        std::vector<float> out(static_cast<size_t>(rate));
        synth.render(out.data(), static_cast<int>(out.size()));
        for (const float sample : out) REQUIRE(std::isfinite(sample));
        CHECK(peak(out) < 2.0f);
        CHECK(peak(out) > 0.05f);
    }
}

// ---- Beyond the SH-101: what follows Roland's SH-01A --------------------------

TEST_CASE("the two lowest ranges reach down to 64'", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.range = Range::Feet64;
    synth.noteOn(84); // the top C: 1046.5 Hz at 8', three octaves lower at 64'
    render(synth, 0.2);
    CHECK(frequency(render(synth, 1.0)) == Approx(130.81).epsilon(0.005));
}

TEST_CASE("the advanced LFO runs into the audio range", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.lfoRate = 1.0f;
    synth.panel.lfoAdvanced = true;
    render(synth, 0.01);
    CHECK(synth.lfoHz() == Approx(cal::kLfoAdvancedMaxHz));
    synth.panel.lfoAdvanced = false;
    render(synth, 0.01);
    CHECK(synth.lfoHz() == Approx(cal::kLfoMaxHz));
}

TEST_CASE("the master tune moves A4", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.masterTune = 445.0f;
    synth.noteOn(69);
    render(synth, 0.2);
    CHECK(frequency(render(synth, 1.0)) == Approx(445.0).epsilon(0.002));
}

TEST_CASE("poly mode plays four keys at once and takes the oldest for a fifth", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    render(synth, 0.01);
    const float one = [&] {
        synth.noteOn(60);
        render(synth, 0.2);
        return rms(render(synth, 0.3));
    }();
    synth.noteOn(64);
    synth.noteOn(67);
    synth.noteOn(72);
    render(synth, 0.2);
    CHECK(synth.soundingVoices() == 4);
    CHECK(rms(render(synth, 0.3)) > 1.6f * one);
    synth.noteOn(76); // no voice left
    CHECK(synth.soundingVoices() == 4);
    synth.noteOff(60); // its voice went to the new key: nothing ends
    CHECK(synth.soundingVoices() == 4);
    synth.noteOff(64);
    CHECK(synth.soundingVoices() == 3);
    synth.panel.assign = Assign::Mono; // leaving the mode ends the notes
    render(synth, 0.01);
    CHECK(synth.soundingVoices() == 0);
    CHECK_FALSE(synth.gate());
}

TEST_CASE("HOLD keeps the notes of poly mode", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    synth.panel.hold = true;
    synth.noteOn(60);
    synth.noteOn(64);
    synth.noteOff(60);
    synth.noteOff(64);
    render(synth, 0.05);
    CHECK(synth.soundingVoices() == 2);
    synth.panel.hold = false;
    render(synth, 0.05);
    CHECK(synth.soundingVoices() == 0);
}

TEST_CASE("unison stacks four detuned voices on the key", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.noteOn(69);
    render(synth, 0.2);
    const auto single = render(synth, 2.0);
    synth.panel.assign = Assign::Unison;
    render(synth, 0.05);
    synth.noteOn(69);
    render(synth, 0.2);
    CHECK(synth.soundingVoices() == 4);
    const auto stack = render(synth, 2.0);
    // The detuned voices beat: the level moves, which one voice's does not.
    const auto swing = [](const std::vector<float>& x) {
        float low = 1.0e9f, high = 0.0f;
        for (size_t i = 0; i + 2048 <= x.size(); i += 2048) {
            const float level = rms(std::vector<float>(x.begin() + static_cast<long>(i), x.begin() + static_cast<long>(i + 2048)));
            low = std::min(low, level);
            high = std::max(high, level);
        }
        return high / low;
    };
    CHECK(swing(single) < 1.05f);
    CHECK(swing(stack) > 1.3f);
}

TEST_CASE("chord mode adds the switched voices at their distance", "[voice][sh01a]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Chord;
    synth.panel.chordOn = {true, false, true};
    synth.panel.chordShift = {7, 3, 12};
    synth.noteOn(57);
    render(synth, 0.2);
    CHECK(synth.soundingVoices() == 3);
    synth.noteOff(57);
    render(synth, 0.05);
    CHECK(synth.soundingVoices() == 0);
}

TEST_CASE("a velocity curve makes soft notes quieter, the fixed one does not", "[voice][sh01a]") {
    const auto level = [](VelocityCurve curve, float velocity) {
        auto synth = plainSynth();
        synth.panel.velocity = curve;
        synth.noteOn(60, velocity);
        render(synth, 0.2);
        return rms(render(synth, 0.3));
    };
    CHECK(level(VelocityCurve::Fixed, 0.1f) == Approx(level(VelocityCurve::Fixed, 1.0f)).epsilon(0.01));
    CHECK(level(VelocityCurve::Medium, 0.1f) < 0.5f * level(VelocityCurve::Medium, 1.0f));
    CHECK(level(VelocityCurve::Heavy, 0.1f) < level(VelocityCurve::Light, 0.1f));
}

TEST_CASE("the sawtooth LFO ramps the pitch up and its reverse down", "[voice][sh01a]") {
    for (const auto wave : {LfoWave::Saw, LfoWave::ReverseSaw}) {
        auto synth = plainSynth();
        synth.panel.lfoWave = wave;
        synth.panel.lfoRate = 0.0f; // 0.1 Hz: ten seconds a ramp
        synth.panel.vcoMod = 1.0f;
        synth.noteOn(69);
        render(synth, 5.5); // past the middle of the ramp
        const double early = frequency(render(synth, 0.5));
        render(synth, 2.0);
        const double late = frequency(render(synth, 0.5));
        if (wave == LfoWave::Saw)
            CHECK(late > early * 1.05);
        else
            CHECK(late < early / 1.05);
    }
}

// ---- After Softube's Model 82 -------------------------------------------

namespace {

// How far the pitch sways: the longest against the shortest cycle of the
// second half, in semitones.
double sway(const std::vector<float>& x) {
    size_t last = 0, shortest = x.size(), longest = 0;
    for (size_t i = x.size() / 2 + 1; i < x.size(); ++i) {
        if (!(x[i - 1] < 0.0f && x[i] >= 0.0f)) continue;
        if (last != 0) {
            shortest = std::min(shortest, i - last);
            longest = std::max(longest, i - last);
        }
        last = i;
    }
    return longest == 0 ? 0.0 : semitones(static_cast<double>(longest), static_cast<double>(shortest));
}

} // namespace

TEST_CASE("the velocity sliders set the level down to silence and open the filter", "[voice][model82]") {
    const auto level = [](float toVca, float toVcf, float velocity) {
        auto synth = plainSynth();
        synth.panel.cutoff = 0.3f;
        synth.panel.velToVca = toVca;
        synth.panel.velToVcf = toVcf;
        synth.noteOn(60, velocity);
        render(synth, 0.2);
        return rms(render(synth, 0.3));
    };
    CHECK(level(0.0f, 0.0f, 0.1f) == Approx(level(0.0f, 0.0f, 1.0f)).epsilon(0.01));
    CHECK(level(1.0f, 0.0f, 0.0f) < 0.02f * level(1.0f, 0.0f, 1.0f));
    CHECK(level(0.5f, 0.0f, 0.0f) == Approx(0.5f * level(0.5f, 0.0f, 1.0f)).epsilon(0.03));
    CHECK(level(0.0f, 1.0f, 1.0f) > 1.5f * level(0.0f, 1.0f, 0.1f)); // more of the sawtooth comes through
}

TEST_CASE("aftertouch sets the level and opens the filter by its sliders", "[voice][model82]") {
    const auto level = [](float toVca, float toVcf, float pressure) {
        auto synth = plainSynth();
        synth.panel.cutoff = 0.3f;
        synth.panel.pressureToVca = toVca;
        synth.panel.pressureToVcf = toVcf;
        synth.noteOn(60);
        synth.setPressure(pressure);
        render(synth, 0.2);
        return rms(render(synth, 0.3));
    };
    CHECK(level(0.0f, 0.0f, 1.0f) == Approx(level(0.0f, 0.0f, 0.0f)).epsilon(0.01));
    CHECK(level(1.0f, 0.0f, 0.0f) < 0.01f * level(1.0f, 0.0f, 1.0f));
    CHECK(level(1.0f, 0.0f, 1.0f) == Approx(level(0.0f, 0.0f, 0.0f)).epsilon(0.01)); // full pressure: the level of the volume knob
    CHECK(level(0.0f, 1.0f, 1.0f) > 1.5f * level(0.0f, 1.0f, 0.0f));
}

TEST_CASE("the modulation lever is a switch, or works by degrees", "[voice][model82]") {
    const auto vibrato = [](bool asSwitch, float lever) {
        auto synth = plainSynth();
        synth.panel.lfoRate = 0.8f;
        synth.panel.lfoMod = 1.0f;
        synth.panel.leverSwitch = asSwitch;
        synth.setModLever(lever);
        synth.noteOn(69);
        return sway(render(synth, 2.0));
    };
    const double full = vibrato(true, 1.0f);
    CHECK(full > 4.0); // three semitones each way
    CHECK(vibrato(true, 0.4f) < 0.2);
    CHECK(vibrato(true, 0.6f) == Approx(full).margin(0.3));
    CHECK(vibrato(false, 0.5f) == Approx(0.5 * full).margin(0.5));
}

TEST_CASE("the synced LFO takes its rate and its place from the tempo", "[voice][model82]") {
    auto synth = plainSynth();
    synth.panel.lfoRate = 1.0f;
    synth.setLfoSync(true, 2.0);
    render(synth, 0.01);
    CHECK(synth.lfoHz() == Approx(2.0).epsilon(0.001));

    synth.syncLfo(0.75); // the second half of the cycle: the clock is low
    render(synth, 0.001);
    CHECK_FALSE(synth.clockHigh());
    synth.syncLfo(0.1);
    render(synth, 0.001);
    CHECK(synth.clockHigh());

    // A key does not restart it, as it does the free LFO in LFO mode.
    synth.panel.gateTrig = Cpu::GateTrig::Lfo;
    synth.syncLfo(0.75);
    render(synth, 0.001);
    synth.noteOn(60);
    render(synth, 0.001);
    CHECK_FALSE(synth.clockHigh());

    synth.setLfoSync(false, 0.0);
    render(synth, 0.01);
    CHECK(synth.lfoHz() > 20.0);
}

TEST_CASE("drive flattens the wave and stays within bounds", "[voice][model82]") {
    const auto play = [](float drive) {
        auto synth = plainSynth();
        synth.panel.volume = 1.0f;
        synth.panel.drive = drive;
        synth.noteOn(57);
        render(synth, 0.2);
        return render(synth, 0.3);
    };
    const auto clean = play(0.0f), driven = play(1.0f);
    CHECK(peak(driven) / rms(driven) < peak(clean) / rms(clean) - 0.15f);
    CHECK(peak(driven) <= 1.0f);
    CHECK(rms(driven) > rms(clean));
    double offset = 0.0;
    for (const float v : driven) offset += v;
    CHECK(std::abs(offset / static_cast<double>(driven.size())) < 0.01); // no DC from the lopsided limiter
}

TEST_CASE("doubling: nothing at zero, a second voice in the centre, then to the sides", "[voice][model82]") {
    std::vector<float> in(static_cast<size_t>(kRate) / 2);
    for (size_t i = 0; i < in.size(); ++i) in[i] = std::sin(2.0f * 3.14159265f * 220.0f * static_cast<float>(i) / static_cast<float>(kRate));
    const auto run = [&](float amount, std::vector<float>& left, std::vector<float>& right) {
        Doubling doubling;
        doubling.prepare(kRate);
        left.assign(in.size(), 0.0f);
        right.assign(in.size(), 0.0f);
        doubling.process(in.data(), left.data(), right.data(), static_cast<int>(in.size()), amount);
    };
    std::vector<float> left, right;
    run(0.0f, left, right);
    CHECK(left == in);
    CHECK(right == in);
    run(0.5f, left, right);
    CHECK(left == right);
    CHECK(left != in);
    run(1.0f, left, right);
    CHECK(left == in); // the first voice alone on the left ...
    CHECK(right != in); // ... and the second on the right
    CHECK(rms(right) == Approx(rms(in)).epsilon(0.05));
}

TEST_CASE("the ENV slider sweeps the cutoff as a loaded slider, and the portamento pot follows its taper", "[voice][model82]") {
    const auto oscillation = [](float env) {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.3f;
        synth.panel.vcfEnv = env;
        synth.noteOn(60);
        render(synth, 2.0);
        return frequency(render(synth, 1.0));
    };
    const double base = oscillation(0.0f);
    CHECK(base == Approx(38.5).epsilon(0.08)); // the Model 82 at 3 of FREQ
    CHECK(std::log2(oscillation(0.5f) / base) == Approx(0.4 * cal::kVcfEnvOctaves).margin(0.05)); // 3.2 octaves, as the TAL BassLine 101
    CHECK(std::log2(oscillation(1.0f) / base) == Approx(cal::kVcfEnvOctaves).margin(0.05));

    // Half way up the knob the glide takes 15 % of the full time: after a
    // quarter of that the pitch has covered 63 % of the octave.
    auto synth = plainSynth();
    synth.panel.portamentoTime = 0.5f;
    synth.noteOn(57);
    render(synth, 0.2);
    synth.panel.portamentoMode = Cpu::Portamento::On;
    synth.noteOn(69);
    const double tau = cal::kPortamentoMaxSec * cal::taperA(0.5) / 4.0;
    render(synth, tau - 0.01);
    const double covered = semitones(frequency(render(synth, 0.04)), 220.0) / 12.0;
    CHECK(covered == Approx(0.66).margin(0.05));
}

TEST_CASE("the filter starts to oscillate by itself just below 8 and holds its level", "[voice][model82]") {
    const auto level = [](float resonance) {
        Synth synth;
        synth.panel = Panel{};
        synth.panel.vcaMode = VcaMode::Gate;
        synth.panel.sawLevel = 0.0f; // the mixer closed from the start
        synth.panel.cutoff = 0.6f;
        synth.panel.resonance = resonance;
        synth.panel.volume = 1.0f;
        synth.prepare(kRate);
        synth.noteOn(60);
        render(synth, 3.0);
        return rms(render(synth, 0.5));
    };
    CHECK(level(0.75f) < 0.001f);
    CHECK(level(0.82f) > 0.2f);
    CHECK(level(1.0f) < 1.6f * level(0.85f)); // the ceiling, not the slider, sets the level
}

TEST_CASE("the mixer overdrives the filter: the saw alone passes, the noise is limited", "[voice][model82]") {
    const auto level = [](float saw, float noise) {
        auto synth = plainSynth();
        synth.panel.sawLevel = saw;
        synth.panel.noiseLevel = noise;
        synth.panel.volume = 1.0f;
        synth.noteOn(57);
        render(synth, 0.3);
        return rms(render(synth, 1.0));
    };
    CHECK(level(1.0f, 0.0f) == Approx(4.0f * level(0.25f, 0.0f)).epsilon(0.05));
    CHECK(level(0.0f, 0.1f) == Approx(4.5f * level(0.1f, 0.0f)).epsilon(0.15)); // as measured on the Model 82
    CHECK(level(0.0f, 1.0f) < 6.0f * level(0.0f, 0.1f));                        // ten times the slider, far less at the output
}

// ---- After the TAL BassLine 101 -------------------------------------------

TEST_CASE("filter FM: a source of the VCO moves the cutoff, by the square of the amount", "[voice][tal]") {
    const auto spread = [](bool sub, float amount) {
        auto synth = plainSynth();
        synth.panel.range = Range::Feet16;
        synth.panel.subMode = SubMode::TwoOctaves; // a slow square: 8 Hz under the key
        synth.panel.sawLevel = 0.0f;               // the mixer is closed: the FM does not ask it
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.6f;
        synth.panel.fmSub = sub;
        synth.panel.fmAmount = amount;
        synth.noteOn(36);
        return sway(render(synth, 4.0));
    };
    CHECK(spread(false, 1.0f) < 0.2);
    CHECK(spread(true, 0.0f) < 0.2);
    CHECK(spread(true, 0.5f) == Approx(12.0).margin(1.5));  // an octave between the two states, as measured there
    CHECK(spread(true, 0.75f) == Approx(27.0).margin(3.0)); // 2.25 octaves
}

TEST_CASE("the 12 dB mode lets more through above the cutoff", "[voice][tal]") {
    const auto level = [](bool twoPole) {
        auto synth = plainSynth();
        synth.panel.cutoff = 0.4f; // 84 Hz, the saw at 220 Hz
        synth.panel.filterTwoPole = twoPole;
        synth.noteOn(57);
        render(synth, 0.3);
        return rms(render(synth, 0.5));
    };
    CHECK(level(true) > 4.0f * level(false));

    // The resonance still works: the filter oscillates at the same pitch.
    auto synth = plainSynth();
    synth.panel.sawLevel = 0.0f;
    synth.panel.resonance = 1.0f;
    synth.panel.cutoff = 0.6f;
    synth.panel.filterTwoPole = true;
    synth.noteOn(60);
    render(synth, 2.0);
    CHECK(frequency(render(synth, 1.0)) == Approx(433.8).epsilon(0.05));
}

TEST_CASE("the LFO can be turned upside down and restarted by every key", "[voice][tal]") {
    const auto pitches = [](bool invert, bool keyTrigger) {
        auto synth = plainSynth();
        synth.panel.lfoWave = LfoWave::Square;
        synth.panel.lfoRate = 0.3f; // 1.9 Hz: half a cycle is a good quarter of a second
        synth.panel.vcoMod = 0.5f;
        synth.panel.lfoInvert = invert;
        synth.panel.lfoKeyTrigger = keyTrigger;
        render(synth, 0.37); // the free LFO is in its second half
        synth.noteOn(69);
        const double first = frequency(render(synth, 0.1));
        render(synth, 0.27); // again in a second half
        synth.noteOff(69);
        synth.noteOn(69);
        const double second = frequency(render(synth, 0.1));
        return std::pair<double, double>{first, second};
    };
    CHECK(pitches(false, false).first < 440.0); // the square's low half
    CHECK(pitches(true, false).first > 440.0);
    const auto triggered = pitches(false, true);
    CHECK(triggered.first > 440.0); // from its head: the high half
    CHECK(triggered.second > 440.0);
    CHECK(pitches(true, true).second < 440.0);
}

TEST_CASE("the 12 dB mode oscillates at twice the level", "[voice][tal]") {
    const auto level = [](bool twoPole) {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.6f;
        synth.panel.filterTwoPole = twoPole;
        synth.noteOn(60);
        render(synth, 2.0);
        return rms(render(synth, 1.0));
    };
    CHECK(level(true) / level(false) == Approx(2.0).epsilon(0.1)); // as measured there
}

TEST_CASE("MOD SNAP, ENV FULL and velocity into the envelope's depth", "[voice][tal]") {
    // The square LFO at a slider position that gives a crooked depth.
    const auto depth = [](bool snap) {
        auto synth = plainSynth();
        synth.panel.lfoWave = LfoWave::Triangle;
        synth.panel.lfoRate = 0.5f;
        synth.panel.vcoMod = 0.6f;
        synth.panel.vcoModSnap = snap;
        synth.noteOn(69);
        return sway(render(synth, 3.0)) / 2.0;
    };
    const double free = depth(false), snapped = depth(true);
    CHECK(std::abs(snapped - std::round(snapped)) < 0.08);
    CHECK(std::abs(snapped - free) <= 0.55);

    double base = 0.0; // the filter's pitch without any envelope
    {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.3f;
        synth.noteOn(60);
        render(synth, 1.0);
        base = frequency(render(synth, 1.0));
    }
    const auto sweep = [base](bool full, float velToEnv, float velocity) {
        const auto oscillation = [&](float env) {
            auto synth = plainSynth();
            synth.panel.sawLevel = 0.0f;
            synth.panel.resonance = 1.0f;
            synth.panel.cutoff = 0.3f;
            synth.panel.sustain = 1.0f;
            synth.panel.vcfEnv = env;
            synth.panel.envFull = full;
            synth.panel.velToEnv = velToEnv;
            synth.noteOn(60, velocity);
            render(synth, 1.0);
            return frequency(render(synth, 1.0));
        };
        return std::log2(oscillation(0.5f) / base);
    };
    CHECK(sweep(false, 0.0f, 1.0f) == Approx(0.4 * cal::kVcfEnvOctaves).margin(0.05));
    CHECK(sweep(true, 0.0f, 1.0f) == Approx(0.4 * cal::kVcfEnvFullOctaves).margin(0.05)); // 5 octaves: 5.1 there
    CHECK(sweep(false, 0.5f, 0.5f) == Approx(0.4 * cal::kVcfEnvOctaves + 0.25 * cal::kVelocityEnvOctaves).margin(0.05));
}

// ---- Beyond the SH-101: voices, shuffle, gate length -----------------------------

TEST_CASE("poly mode and unison take up to eight voices", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    synth.panel.polyVoices = 6;
    render(synth, 0.01);
    for (const int key : {48, 52, 55, 60, 64, 67, 72}) synth.noteOn(key);
    render(synth, 0.1);
    CHECK(synth.soundingVoices() == 6);

    const auto stack = [](int voices, float detune) {
        auto unison = plainSynth();
        unison.panel.assign = Assign::Unison;
        unison.panel.unisonVoices = voices;
        unison.panel.unisonDetune = detune;
        render(unison, 0.01);
        unison.noteOn(57);
        render(unison, 0.5);
        const int sounding = unison.soundingVoices();
        return std::pair<int, float>{sounding, rms(render(unison, 2.0))};
    };
    const auto four = stack(4, 0.5f), eight = stack(8, 0.5f), two = stack(2, 1.0f);
    CHECK(four.first == 4);
    CHECK(eight.first == 8);
    CHECK(two.first == 2);
    CHECK(eight.second == Approx(four.second).epsilon(0.25)); // about as loud
    CHECK(two.second == Approx(four.second).epsilon(0.25));
}

TEST_CASE("shuffle delays every second step, and the gate length sets how long a step sounds", "[voice][modern]") {
    const auto run = [](float shuffle, float gateLength) {
        auto synth = plainSynth();
        const Cpu::Step steps[] = {{60, false, false, 127, false, 0}, {60, false, false, 127, false, 0}};
        synth.cpu().setSequence(steps, 2);
        synth.panel.shuffle = shuffle;
        synth.panel.gateLength = gateLength;
        synth.setExternalClock(true, 10.0); // a step is 100 ms
        synth.panel.seq = Cpu::Seq::Play;
        std::vector<double> starts, lengths;
        bool gate = false;
        double since = 0.0;
        for (int ms = 0; ms < 1000; ++ms) {
            render(synth, 0.001);
            const bool now = synth.cpu().gate();
            if (now && !gate) {
                starts.push_back(ms);
                since = ms;
            }
            if (!now && gate) lengths.push_back(ms - since);
            gate = now;
        }
        return std::pair<std::vector<double>, std::vector<double>>{starts, lengths};
    };
    const auto straight = run(0.0f, 0.5f);
    REQUIRE(straight.first.size() >= 6);
    CHECK(straight.first[3] - straight.first[2] == Approx(100.0).margin(2.0));
    CHECK(straight.first[4] - straight.first[3] == Approx(100.0).margin(2.0));
    CHECK(straight.second[2] == Approx(50.0).margin(2.0));

    const auto swung = run(0.5f, 0.5f); // a quarter of a step late
    REQUIRE(swung.first.size() >= 6);
    const double a = swung.first[3] - swung.first[2], b = swung.first[4] - swung.first[3];
    CHECK(a + b == Approx(200.0).margin(3.0));
    CHECK(std::abs(a - b) == Approx(50.0).margin(4.0));

    const auto shortSteps = run(0.0f, 0.2f);
    REQUIRE(shortSteps.second.size() >= 4);
    CHECK(shortSteps.second[2] == Approx(20.0).margin(2.0));
}

// ---- Beyond the SH-101: more to shape the sound with ------------------------

TEST_CASE("the filter can follow an envelope of its own", "[voice][modern]") {
    const auto pitch = [](bool own) {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.3f;
        synth.panel.sustain = 1.0f; // the panel's envelope stays up
        synth.panel.vcfEnv = 0.5f;
        synth.panel.filterEnv = own;
        synth.panel.filterAttack = 0.0f;
        synth.panel.filterDecay = 0.1f;
        synth.panel.filterSustain = 0.0f; // its own has run down after a second
        synth.noteOn(60);
        render(synth, 1.5);
        return frequency(render(synth, 1.0));
    };
    CHECK(std::log2(pitch(false) / pitch(true)) == Approx(0.4 * cal::kVcfEnvOctaves).margin(0.1));
}

TEST_CASE("the second LFO reaches pitch, cutoff and pulse width", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.lfo2Rate = 0.5f;
    synth.panel.lfo2Wave = Lfo2Wave::Square;
    synth.panel.lfo2Vco = 0.5f; // a quarter of an octave each way
    synth.noteOn(69);
    CHECK(sway(render(synth, 3.0)) == Approx(6.0).margin(0.4));

    const auto level = [](float toVcf, float toPw) {
        auto voice = plainSynth();
        voice.panel.sawLevel = 0.0f;
        voice.panel.pulseLevel = 1.0f;
        voice.panel.cutoff = toVcf > 0.0f ? 0.5f : 1.0f;
        voice.panel.lfo2Rate = 0.3f;
        voice.panel.lfo2Vcf = toVcf;
        voice.panel.lfo2Pw = toPw;
        voice.noteOn(57);
        render(voice, 0.2);
        std::vector<float> levels;
        for (int i = 0; i < 40; ++i) levels.push_back(rms(render(voice, 0.05)));
        return *std::max_element(levels.begin(), levels.end()) / *std::min_element(levels.begin(), levels.end());
    };
    CHECK(level(0.0f, 0.0f) < 1.05f);
    CHECK(level(0.5f, 0.0f) > 1.5f);
    CHECK(level(0.0f, 1.0f) > 1.1f);
}

TEST_CASE("the high-pass takes the bottom away", "[voice][modern]") {
    const auto level = [](float highPass) {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.subLevel = 1.0f; // a square at 55 Hz
        synth.panel.cutoff = 0.5f;   // and little above it
        synth.panel.highPass = highPass;
        synth.noteOn(57);
        render(synth, 0.3);
        return rms(render(synth, 0.5));
    };
    CHECK(level(0.3f) < level(0.0f));
    CHECK(level(1.0f) < 0.1f * level(0.0f));
}

TEST_CASE("the unison's width puts a side signal between the channels", "[voice][modern]") {
    const auto side = [](Assign assign, float width, float drive) {
        auto synth = plainSynth();
        synth.panel.assign = assign;
        synth.panel.unisonWidth = width;
        synth.panel.drive = drive;
        std::vector<float> out(48000), between(48000);
        synth.render(out.data(), 480, between.data());
        synth.noteOn(57);
        synth.render(out.data(), 48000, between.data());
        return std::pair<float, float>{rms(out), rms(between)};
    };
    const auto wide = side(Assign::Unison, 1.0f, 0.0f);
    CHECK(wide.second > 0.2f * wide.first);
    CHECK(side(Assign::Unison, 0.0f, 0.0f).second == 0.0f);
    CHECK(side(Assign::Mono, 1.0f, 0.0f).second == 0.0f);
    CHECK(side(Assign::Unison, 1.0f, 0.5f).second == 0.0f); // the overdrive works on the sum
    CHECK(side(Assign::Unison, 0.0f, 0.0f).first == Approx(wide.first).epsilon(0.01)); // the middle is not changed by it
}

TEST_CASE("MPE: a note takes bend, pressure and timbre from its own channel", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    synth.panel.mpe = true;
    render(synth, 0.01);
    synth.setChannelBend(2, 12.0f);
    synth.noteOn(69, 1.0f, 2);
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) == Approx(880.0).epsilon(0.002));
    synth.noteOff(69);
    render(synth, 0.3);
    synth.noteOn(69, 1.0f, 3); // another channel: not bent
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) == Approx(440.0).epsilon(0.002));
    synth.panel.mpe = false;
    synth.noteOff(69);
    render(synth, 0.3);
    synth.noteOn(69, 1.0f, 2); // without MPE the channel's bend is not heard
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) == Approx(440.0).epsilon(0.002));

    const auto level = [](float pressure, float timbre) {
        auto voice = plainSynth();
        voice.panel.mpe = true;
        voice.panel.cutoff = 0.5f;
        voice.panel.pressureToVca = 1.0f;
        voice.setChannelPressure(4, pressure);
        voice.setChannelTimbre(4, timbre);
        voice.noteOn(57, 1.0f, 4);
        render(voice, 0.3);
        return rms(render(voice, 0.3));
    };
    CHECK(level(0.0f, 0.0f) < 0.01f); // no pressure: silent
    CHECK(level(1.0f, 1.0f) > 1.3f * level(1.0f, -1.0f)); // the timbre opens the filter
}

TEST_CASE("a Scala scale retunes the keys from middle C", "[voice][modern]") {
    std::array<float, 128> offsets{};
    offsets.fill(9.0f);
    CHECK_FALSE(parseScala("not a scale", offsets));
    CHECK_FALSE(parseScala("! comment\nname\n3\n100.0\n", offsets));
    CHECK(offsets[60] == 9.0f); // left alone
    REQUIRE(parseScala("! five equal steps\r\nfive\r\n 5\r\n!\r\n 240.0\r\n 480.0 cents\r\n 720.\r\n 960.0\r\n 2/1\r\n", offsets));
    CHECK(offsets[60] == 0.0f);
    CHECK(offsets[61] == Approx(1.4f));
    CHECK(offsets[65] == Approx(7.0f));  // five keys up: an octave
    CHECK(offsets[55] == Approx(-7.0f)); // and down
    CHECK(offsets[59] == Approx(-1.4f));
    REQUIRE(parseScala("just fifth and octave\n2\n3/2\n2\n", offsets));
    CHECK(offsets[61] == Approx(7.01955f - 1.0f).margin(1.0e-4));

    REQUIRE(parseScala("five\n5\n240.\n480.\n720.\n960.\n2/1\n", offsets));
    auto synth = plainSynth();
    synth.setTuning(offsets.data());
    synth.noteOn(65);
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) == Approx(523.25).epsilon(0.002));
    synth.noteOff(65);
    synth.setTuning(nullptr);
    render(synth, 0.3);
    synth.noteOn(65);
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) == Approx(349.23).epsilon(0.002));
}

TEST_CASE("chorus and delay pass the signal untouched when off", "[voice][modern]") {
    std::vector<float> left(24000), right(24000);
    const auto fill = [&] {
        for (size_t i = 0; i < left.size(); ++i) left[i] = right[i] = std::sin(0.05f * static_cast<float>(i)) * (i < 2400 ? 1.0f : 0.0f);
    };
    Chorus chorus;
    chorus.prepare(48000.0);
    Delay delay;
    delay.prepare(48000.0);
    fill();
    const auto dry = left;
    chorus.process(left.data(), right.data(), 24000, 0);
    delay.process(left.data(), right.data(), 24000, 0.1, 0.5f, 0.0f);
    CHECK(left == dry);
    CHECK(right == dry);

    chorus.process(left.data(), right.data(), 24000, 1);
    CHECK(left != right); // the two channels are swept in opposite phase

    fill();
    delay.reset();
    delay.process(left.data(), right.data(), 24000, 0.1, 0.5f, 1.0f); // the burst of 50 ms comes back after 100, and again
    const auto part = [&](size_t from) { return rms(std::vector<float>(left.begin() + static_cast<long>(from), left.begin() + static_cast<long>(from + 2400))); };
    CHECK(part(2400) < 0.01f);
    CHECK(part(9600) > 0.1f);  // the last two thirds of the mix have glided in
    CHECK(part(14400) > 0.02f);
    CHECK(part(14400) < part(9600));
}

TEST_CASE("the ensemble spreads a tone over two channels and keeps its level", "[voice][modern]") {
    std::vector<float> left(96000), right(96000);
    for (size_t i = 0; i < left.size(); ++i) left[i] = right[i] = 0.5f * std::sin(6.2831853f * 220.0f * static_cast<float>(i) / 48000.0f);
    const auto dry = left;
    Ensemble ensemble;
    ensemble.prepare(48000.0);
    ensemble.process(left.data(), right.data(), 96000, false);
    CHECK(left == dry); // off: untouched
    CHECK(right == dry);

    ensemble.process(left.data(), right.data(), 96000, true);
    const std::vector<float> l(left.begin() + 48000, left.end()), r(right.begin() + 48000, right.end());
    std::vector<float> difference(l.size());
    for (size_t i = 0; i < l.size(); ++i) difference[i] = l[i] - r[i];
    CHECK(rms(difference) > 0.02f); // the lines move apart
    const float level = rms(std::vector<float>(dry.begin(), dry.begin() + 48000));
    CHECK(rms(l) > 0.6f * level);
    CHECK(rms(l) < 1.2f * level);
    CHECK(rms(r) > 0.6f * level);
    CHECK(rms(r) < 1.2f * level);

    // switched off it fades out and is then exact again
    ensemble.process(left.data(), right.data(), 96000, false);
    left = right = dry;
    ensemble.process(left.data(), right.data(), 96000, false);
    CHECK(left == dry);
}

TEST_CASE("a Scala text with a degree that is not a number, or beyond ten octaves, is no scale", "[voice][modern]") {
    std::array<float, 128> offsets{};
    offsets.fill(0.25f);
    for (const char* text : {"x\n1\nnan\n", "x\n2\nnan.\n2/1\n", "x\n2\n1e400\n2/1\n", "x\n1\n1e300/1e-300\n", "x\n1\n1e45.\n", "x\n1\ninf.\n", "x\n2\n100.0\n2/nan\n",
                             "x\n1\n12000.1\n"})
        CHECK_FALSE(parseScala(text, offsets));
    for (const float offset : offsets) CHECK(offset == 0.25f); // the table is left alone
    REQUIRE(parseScala("three octaves to the step\n1\n8/1\n", offsets));
    for (const float offset : offsets) CHECK(std::isfinite(offset));
}

TEST_CASE("unison voices that are switched off while they sound ring out where they were", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Unison;
    synth.panel.unisonVoices = 8;
    synth.panel.unisonWidth = 1.0f;
    synth.panel.release = 0.8f;
    std::vector<float> out(4800), side(4800);
    synth.render(out.data(), 480, side.data());
    synth.noteOn(57);
    synth.render(out.data(), 4800, side.data());
    const auto peak = [](const std::vector<float>& signal) {
        float most = 0.0f;
        for (const float value : signal) most = std::max(most, std::abs(value));
        return most;
    };
    CHECK(peak(side) < peak(out));
    synth.panel.unisonVoices = 2; // six voices fall silent in their own time
    synth.render(out.data(), 4800, side.data());
    // No voice lies further out than a channel: what is between the channels stays below their sum. It was three times as much.
    CHECK(peak(side) < peak(out));
}

TEST_CASE("the delay reaches a long time it is set to, to the sample", "[voice][modern]") {
    const double fs = 48000.0;
    Delay delay;
    delay.prepare(fs);
    std::vector<float> left(4800), right(4800);
    delay.process(left.data(), right.data(), 4800, 0.5, 0.0f, 1.0f);
    for (int block = 0; block < 40; ++block) { // four seconds for the time to glide to its new place
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        delay.process(left.data(), right.data(), 4800, 1.9, 0.0f, 1.0f);
    }
    std::vector<float> probe(static_cast<size_t>(2.5 * fs)), other(probe.size());
    probe[0] = 1.0f;
    delay.process(probe.data(), other.data(), static_cast<int>(probe.size()), 1.9, 0.0f, 1.0f);
    double weighted = 0.0, sum = 0.0;
    for (size_t i = 1; i < probe.size(); ++i) {
        weighted += static_cast<double>(i) * std::abs(probe[i]);
        sum += std::abs(probe[i]);
    }
    REQUIRE(sum > 0.5);
    CHECK(std::abs(weighted / sum - 1.9 * fs) < 0.5); // a float stopped 15 samples short
}

TEST_CASE("the unison's width puts as much on one side as on the other, for any number of voices", "[voice][modern]") {
    for (int voices = 2; voices <= 8; ++voices) {
        auto synth = plainSynth();
        synth.panel.assign = Assign::Unison;
        synth.panel.unisonVoices = voices;
        synth.panel.unisonWidth = 1.0f;
        synth.panel.unisonDetune = 0.5f;
        std::vector<float> mid(48000), side(48000);
        synth.render(mid.data(), 480, side.data());
        synth.noteOn(57);
        synth.render(mid.data(), 48000, side.data());
        std::vector<float> left(mid.size()), right(mid.size());
        for (size_t i = 0; i < mid.size(); ++i) {
            left[i] = mid[i] + side[i];
            right[i] = mid[i] - side[i];
        }
        INFO(voices << " voices");
        CHECK(rms(side) > 0.3f * rms(mid));
        CHECK(rms(left) == Catch::Approx(rms(right)).epsilon(0.03)); // with two voices one side was silent
    }
}

TEST_CASE("a Scala scale reads the same under a locale with a decimal comma", "[voice][modern]") {
    const std::string text = "a fifth and an octave\n2\n701.955\n1200.0\n";
    std::array<float, 128> plain{}, german{};
    REQUIRE(parseScala(text, plain));
    CHECK(plain[61] == Approx(6.01955f).margin(1.0e-4)); // 701.955 cents above middle C, one key up
    const std::string before = std::setlocale(LC_NUMERIC, nullptr);
    if (std::setlocale(LC_NUMERIC, "de_DE.UTF-8") == nullptr) {
        WARN("no German locale on this machine: not checked");
        return;
    }
    const bool read = parseScala(text, german);
    std::setlocale(LC_NUMERIC, before.c_str());
    REQUIRE(read);
    CHECK(german == plain);

    double value = 0.0;
    CHECK(scalaNumber("-12.5e1 cents", value));
    CHECK(value == Approx(-125.0));
    CHECK(scalaNumber("3", value));
    CHECK(value == 3.0);
    CHECK_FALSE(scalaNumber("nan", value));
    CHECK_FALSE(scalaNumber(".", value));
    CHECK_FALSE(scalaNumber("", value));
}

TEST_CASE("the phaser and the flanger sweep the two channels apart and pass the signal untouched when off", "[voice][modern]") {
    for (const double fs : {44100.0, 96000.0}) {
        const auto count = static_cast<size_t>(2.0 * fs);
        std::vector<float> dry(count);
        unsigned seed = 1;
        for (float& value : dry) {
            seed = seed * 1664525u + 1013904223u;
            value = 0.3f * (static_cast<float>((seed >> 8) & 0xffff) / 32768.0f - 1.0f);
        }
        ModEffect effect;
        effect.prepare(fs);
        auto left = dry, right = dry;
        effect.process(left.data(), right.data(), static_cast<int>(count), 0, 0.5f, 1.0f, 1.0f);
        CHECK(left == dry);
        CHECK(right == dry);
        for (const int mode : {1, 2}) {
            INFO("mode " << mode << " at " << fs);
            left = right = dry;
            effect.reset();
            effect.process(left.data(), right.data(), static_cast<int>(count), mode, 0.5f, 1.0f, 1.0f);
            CHECK(left != dry);
            CHECK(left != right); // the right channel's sweep runs behind
            float peak = 0.0f;
            bool finite = true;
            for (size_t i = 0; i < count; ++i) {
                finite = finite && std::isfinite(left[i]) && std::isfinite(right[i]);
                peak = std::max({peak, std::abs(left[i]), std::abs(right[i])});
            }
            CHECK(finite);
            CHECK(peak < 1.2f); // noise of 0.3 at the most, with all the feedback there is
            CHECK(rms(left) == Approx(rms(dry)).epsilon(0.6));
            // switched off, it fades out and then is out of the way again
            for (int block = 0; block < 4; ++block) effect.process(left.data(), right.data(), static_cast<int>(count), 0, 0.5f, 1.0f, 1.0f);
            left = right = dry;
            effect.process(left.data(), right.data(), static_cast<int>(count), 0, 0.5f, 1.0f, 1.0f);
            CHECK(left == dry);
        }
    }
}

TEST_CASE("the reverb rings on for its decay time and passes the signal untouched when off", "[voice][modern]") {
    for (const double fs : {44100.0, 96000.0}) {
        const auto count = static_cast<size_t>(3.0 * fs), burst = static_cast<size_t>(0.05 * fs);
        std::vector<float> dry(count, 0.0f);
        for (size_t i = 0; i < burst; ++i) dry[i] = 0.3f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(i) / fs));
        Reverb reverb;
        reverb.prepare(fs);
        auto left = dry, right = dry;
        reverb.process(left.data(), right.data(), static_cast<int>(count), 0.5f, 0.3f, 0.0f);
        CHECK(left == dry);
        CHECK(right == dry);

        // the level of a tenth of a second, so many seconds in
        const auto tail = [&](float decay, double at) {
            left = right = dry;
            reverb.reset();
            reverb.process(left.data(), right.data(), static_cast<int>(count), decay, 0.0f, 1.0f); // no damping: a low tone dies away in the time set
            for (const float value : left) REQUIRE(std::isfinite(value));
            const auto from = static_cast<long>(at * fs);
            return rms(std::vector<float>(left.begin() + from, left.begin() + from + static_cast<long>(0.1 * fs)));
        };
        INFO("at " << fs);
        const float early = tail(0.5f, 0.2), late = tail(0.5f, 0.2 + 0.95); // half of its 1.9 seconds on: 30 dB down
        CHECK(early > 0.003f);
        CHECK(left != right);
        CHECK(20.0f * std::log10(late / early) == Approx(-30.0f).margin(6.0f));
        CHECK(tail(0.0f, 1.0) < 1.0e-4f);            // a third of a second: long gone
        CHECK(20.0f * std::log10(tail(1.0f, 2.6) / tail(1.0f, 0.2)) == Approx(-12.0f).margin(4.0f)); // twelve seconds: a fifth of the way
    }
}

TEST_CASE("poly and chord mode take the sum down by the root of the voices that may sound together", "[voice][modern]") {
    const auto level = [](Assign assign, int voices, int chordNotes) {
        auto synth = plainSynth();
        synth.panel.assign = assign;
        synth.panel.polyVoices = voices;
        for (int i = 0; i < 3; ++i) synth.panel.chordOn[static_cast<size_t>(i)] = i < chordNotes - 1;
        render(synth, 0.01);
        synth.noteOn(57);
        render(synth, 0.2);
        return rms(render(synth, 0.5));
    };
    const float mono = level(Assign::Mono, 1, 1);
    CHECK(level(Assign::Poly, 1, 1) == Approx(mono).epsilon(0.01)); // one or two voices: as loud as mono
    CHECK(level(Assign::Poly, 2, 1) == Approx(mono).epsilon(0.01));
    CHECK(level(Assign::Poly, 8, 1) == Approx(mono * cal::kPolyGain / std::sqrt(8.0f)).epsilon(0.01));
    CHECK(level(Assign::Chord, 1, 1) == Approx(mono).epsilon(0.01)); // the chord with only its key
}

TEST_CASE("the limiter keeps the output below full scale and passes what fits untouched", "[voice][modern]") {
    for (const double fs : {44100.0, 96000.0}) {
        INFO("at " << fs);
        const auto count = static_cast<size_t>(2.0 * fs);
        const auto tone = [&](float amplitude, double hz) {
            std::vector<float> x(count);
            for (size_t i = 0; i < count; ++i) x[i] = amplitude * static_cast<float>(std::sin(2.0 * 3.14159265358979 * hz * static_cast<double>(i) / fs));
            return x;
        };
        Limiter limiter;
        limiter.prepare(fs);

        const auto quiet = tone(0.9f, 220.0);
        auto left = quiet, right = quiet;
        limiter.process(left.data(), right.data(), static_cast<int>(count));
        CHECK(left == quiet);
        CHECK(limiter.gain() == 1.0f);

        // Three times full scale, in a low tone: below the ceiling at every sample, and held steady, so the wave keeps its shape.
        left = tone(3.0f, 40.0);
        right = tone(-1.0f, 40.0);
        limiter.process(left.data(), right.data(), static_cast<int>(count));
        CHECK(peak(left) <= Limiter::kCeiling + 1.0e-6f); // give or take the rounding
        CHECK(peak(right) <= Limiter::kCeiling / 3.0f + 1.0e-4f); // both channels by the same gain
        const auto second = std::vector<float>(left.begin() + static_cast<long>(fs), left.end());
        CHECK(peak(second) == Approx(Limiter::kCeiling).epsilon(0.01));
        CHECK(rms(second) == Approx(Limiter::kCeiling / std::sqrt(2.0f)).epsilon(0.02)); // a sine still, not squared off

        // Then quiet again: within a second it lets the level up all the way.
        left = right = std::vector<float>(count, 0.1f);
        limiter.process(left.data(), right.data(), static_cast<int>(count));
        CHECK(left.back() == 0.1f);
        CHECK(limiter.gain() == 1.0f);
    }
}

TEST_CASE("the second oscillator rests until it is asked for, and sounds at its interval", "[voice][modern]") {
    const auto play = [](const std::function<void(Panel&)>& set) {
        auto synth = plainSynth();
        set(synth.panel);
        render(synth, 0.01);
        synth.noteOn(57); // 220 Hz
        return render(synth, 0.5);
    };
    const auto plain = play([](Panel&) {});
    // Everything about it set, but neither its level nor the ring modulator's: not a sample changes.
    CHECK(play([](Panel& panel) {
              panel.vco2Interval = 7;
              panel.vco2Fine = 0.3f;
              panel.vco2Sync = true;
              panel.vco2Wave = Vco2Wave::Square;
          }) == plain);

    const auto alone = [&](int interval, float fine, Vco2Wave wave) {
        return play([=](Panel& panel) {
            panel.sawLevel = 0.0f;
            panel.vco2Level = 1.0f;
            panel.vco2Interval = interval;
            panel.vco2Fine = fine;
            panel.vco2Wave = wave;
        });
    };
    for (const auto wave : {Vco2Wave::Saw, Vco2Wave::Square, Vco2Wave::Sine}) {
        INFO("wave " << static_cast<int>(wave));
        CHECK(frequency(alone(0, 0.0f, wave)) == Approx(220.0).epsilon(0.002));
        CHECK(frequency(alone(12, 0.0f, wave)) == Approx(440.0).epsilon(0.002));
        CHECK(frequency(alone(-12, 1.0f, wave)) == Approx(110.0 * std::pow(2.0, 1.0 / 12.0)).epsilon(0.002));
    }
    CHECK(rms(alone(0, 0.0f, Vco2Wave::Saw)) == Approx(rms(plain)).epsilon(0.05)); // as loud as the first one's sawtooth

    // The ring modulator: sawtooth times a sine an octave up, with nothing of either alone.
    const auto ring = play([](Panel& panel) {
        panel.sawLevel = 0.0f;
        panel.ringLevel = 1.0f;
        panel.vco2Interval = 12;
        panel.vco2Wave = Vco2Wave::Sine;
    });
    CHECK(rms(ring) > 0.2f * rms(plain));
    CHECK(peak(ring) < 1.5f * peak(plain));
}

TEST_CASE("in sync the second oscillator repeats with the first, and its steps are rounded", "[voice][modern]") {
    // The first at 200 samples a period, the second one and a half times as fast.
    const auto run = [](bool sync, Vco2Wave wave) {
        Vco first;
        Vco2 second;
        std::vector<float> out;
        for (int i = 0; i < 4000; ++i) {
            first.process(1.0 / 200.0, 0.5f, SubMode::OneOctave);
            out.push_back(second.process(1.5 / 200.0, wave, sync && first.wrapped(), first.sinceWrap()));
        }
        return out;
    };
    const auto apart = [](const std::vector<float>& out) { // from the same place a period of the first later
        float most = 0.0f;
        for (size_t i = 1000; i + 200 < out.size(); ++i) most = std::max(most, std::abs(out[i] - out[i + 200]));
        return most;
    };
    for (const auto wave : {Vco2Wave::Saw, Vco2Wave::Square, Vco2Wave::Sine}) {
        INFO("wave " << static_cast<int>(wave));
        CHECK(apart(run(true, wave)) < 1.0e-6f);
        CHECK(apart(run(false, wave)) > 0.5f);
        CHECK(peak(run(true, wave)) < 1.2f);
    }
    // A step that falls between two samples is spread over both: no sample-to-sample jump of the full height.
    const auto saw = run(true, Vco2Wave::Saw);
    float jump = 0.0f;
    for (size_t i = 1; i < saw.size(); ++i) jump = std::max(jump, std::abs(saw[i] - saw[i - 1]));
    CHECK(jump < 1.7f); // the sawtooth falls by 2
}

TEST_CASE("a row of the matrix moves what it is sent to, and none changes nothing", "[voice][modern]") {
    const auto play = [](const std::function<void(Panel&)>& set) {
        auto synth = plainSynth();
        synth.panel.env3Sustain = 1.0f; // the third envelope: up at once and held
        set(synth.panel);
        render(synth, 0.01);
        synth.noteOn(57);
        return render(synth, 0.5);
    };
    const auto row = [](ModSource source, ModDest dest, float amount) {
        return [=](Panel& panel) { panel.matrix[2] = {source, dest, amount}; };
    };
    const auto plain = play([](Panel&) {});
    CHECK(play(row(ModSource::Env3, ModDest::Pitch, 0.0f)) == plain);
    CHECK(play(row(ModSource::Off, ModDest::Pitch, 1.0f)) == plain);

    CHECK(frequency(play(row(ModSource::Env3, ModDest::Pitch, 0.5f))) == Approx(440.0).epsilon(0.002));  // half of two octaves up
    CHECK(frequency(play(row(ModSource::Env3, ModDest::Pitch, -0.5f))) == Approx(110.0).epsilon(0.002));
    CHECK(frequency(play(row(ModSource::Key, ModDest::Pitch, 0.5f))) == Approx(220.0 * std::pow(2.0, -3.0 / 24.0)).epsilon(0.002)); // A3 lies 3 keys below C4
    CHECK(rms(play(row(ModSource::Env3, ModDest::Level, -1.0f))) < 0.02f * rms(plain)); // but for the moment the envelope takes to rise
    CHECK(rms(play(row(ModSource::Env3, ModDest::Level, 1.0f))) == Approx(2.0f * rms(plain)).epsilon(0.02));
    CHECK(rms(play(row(ModSource::Env3, ModDest::Cutoff, -1.0f))) < 0.9f * rms(plain)); // five octaves down from the top: the sawtooth loses its highs
    CHECK(play(row(ModSource::Lfo2, ModDest::PulseWidth, 1.0f)) == plain); // no pulse in the mixer: nothing to hear of its width
    CHECK(rms(play(row(ModSource::Env3, ModDest::Vco2Level, 1.0f))) > 1.2f * rms(plain)); // brings the second oscillator in
    const auto fm = play([&](Panel& panel) {
        panel.fmSaw = true;
        panel.cutoff = 0.5f;
        row(ModSource::Env3, ModDest::FilterFm, 1.0f)(panel);
    });
    CHECK(fm != play([](Panel& panel) {
        panel.fmSaw = true;
        panel.cutoff = 0.5f;
    }));
    // The second oscillator's pitch alone: in sync a sweep of its colour, the pitch stays.
    CHECK(frequency(play([&](Panel& panel) {
              panel.sawLevel = 0.0f;
              panel.vco2Level = 1.0f;
              row(ModSource::Env3, ModDest::Vco2Pitch, 0.5f)(panel);
          })) == Approx(440.0).epsilon(0.002));
}

TEST_CASE("the wave oscillator rests at no level, keeps its pitch and folds nothing back", "[voice][modern]") {
    const auto play = [](int note, const std::function<void(Panel&)>& set) {
        auto synth = plainSynth();
        set(synth.panel);
        render(synth, 0.01);
        synth.noteOn(note);
        return render(synth, 0.5);
    };
    const auto plain = play(57, [](Panel&) {});
    CHECK(play(57, [](Panel& panel) {
              panel.waveSet = WaveSet::Digital;
              panel.wavePosition = 0.7f;
              panel.waveOctave = 2;
              panel.matrix[0] = {ModSource::Lfo, ModDest::WavePosition, 1.0f};
          }) == plain);

    const auto alone = [&](WaveSet set, float position, int octave) {
        return play(57, [=](Panel& panel) {
            panel.sawLevel = 0.0f;
            panel.waveLevel = 1.0f;
            panel.waveSet = set;
            panel.wavePosition = position;
            panel.waveOctave = octave;
        });
    };
    for (const auto set : {WaveSet::Harmonic, WaveSet::Formant, WaveSet::Hollow, WaveSet::Digital})
        for (const float position : {0.0f, 0.5f, 1.0f}) {
            INFO("set " << static_cast<int>(set) << " at " << position);
            const auto out = alone(set, position, 0);
            CHECK(rms(out) > 0.3f * rms(plain));
            CHECK(rms(out) < 1.5f * rms(plain));
            CHECK(peak(out) < 2.0f * peak(plain));
        }
    // The first waveform of the first set is all but a sine: its pitch can be counted.
    CHECK(frequency(alone(WaveSet::Harmonic, 0.0f, 0)) == Approx(220.0).epsilon(0.002));
    CHECK(frequency(alone(WaveSet::Harmonic, 0.0f, 1)) == Approx(440.0).epsilon(0.002));
    CHECK(frequency(alone(WaveSet::Harmonic, 0.0f, -2)) == Approx(55.0).epsilon(0.002));
    CHECK(alone(WaveSet::Harmonic, 0.0f, 0) != alone(WaveSet::Harmonic, 1.0f, 0)); // the position is heard
    {   // and a row of the matrix moves it as the knob does
        const auto moved = play(57, [](Panel& panel) {
            panel.sawLevel = 0.0f;
            panel.waveLevel = 1.0f;
            panel.env3Sustain = 1.0f;
            panel.matrix[0] = {ModSource::Env3, ModDest::WavePosition, 1.0f};
        });
        CHECK(rms(moved) == Approx(rms(alone(WaveSet::Harmonic, 1.0f, 0))).epsilon(0.05));
    }

    // The oscillator by itself, with the richest waveform and high up: a period of 37.3 samples.
    // Whatever is not a harmonic of it would be folded back; the tables leave nothing of that kind.
    WaveOscillator wave;
    const double increment = 1.0 / 37.3;
    const int length = 37300; // a thousand periods exactly
    std::vector<double> out;
    for (int i = 0; i < length; ++i) out.push_back(wave.process(increment, WaveSet::Harmonic, 1.0f));
    double total = 0.0, harmonic = 0.0;
    for (const double v : out) total += v * v;
    for (int n = 1; n * increment < 0.5; ++n) {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < length; ++i) {
            const double angle = 6.283185307179586 * n * increment * i;
            re += out[static_cast<size_t>(i)] * std::cos(angle);
            im += out[static_cast<size_t>(i)] * std::sin(angle);
        }
        harmonic += 2.0 * (re * re + im * im) / length;
    }
    CHECK(total > 100.0);
    CHECK((total - harmonic) / total < 1.0e-4); // 40 dB below the sound and less
}

TEST_CASE("the filter's other outputs pass what their names say", "[filter][modern]") {
    // A sine through the filter at 1 kHz, without resonance: the level that comes out.
    const auto level = [](FilterType type, double hz) {
        Vcf vcf;
        const float g = static_cast<float>(std::tan(3.141592653589793 * 1000.0 / 96000.0));
        double sum = 0.0;
        for (int i = 0; i < 96000; ++i) {
            const float out = vcf.process(0.1f * static_cast<float>(std::sin(6.283185307179586 * hz * i / 96000.0)), g, 0.0f, false, type);
            if (i >= 48000) sum += static_cast<double>(out) * out;
        }
        return 20.0 * std::log10(std::sqrt(sum / 48000.0) / (0.1 / std::sqrt(2.0)));
    };
    CHECK(level(FilterType::LowPass, 100.0) == Approx(0.0).margin(0.5));
    CHECK(level(FilterType::LowPass, 8000.0) < -50.0);
    CHECK(level(FilterType::BandPass, 1000.0) == Approx(0.0).margin(0.5));
    CHECK(level(FilterType::BandPass, 62.5) == Approx(-18.1).margin(1.0)); // four octaves off, 6 dB each
    CHECK(level(FilterType::BandPass, 16000.0) == Approx(-18.1).margin(1.0));
    CHECK(level(FilterType::HighPass, 16000.0) == Approx(0.0).margin(0.5));
    CHECK(level(FilterType::HighPass, 62.5) < -40.0); // 12 dB an octave
    CHECK(level(FilterType::Notch, 62.5) == Approx(0.0).margin(0.5));
    CHECK(level(FilterType::Notch, 16000.0) == Approx(0.0).margin(0.5));
    CHECK(level(FilterType::Notch, 1000.0) < -40.0);

    // With the feedback up each of them stays within bounds and sings at the cutoff.
    for (const auto type : {FilterType::BandPass, FilterType::HighPass, FilterType::Notch}) {
        INFO("type " << static_cast<int>(type));
        Vcf vcf;
        const float g = static_cast<float>(std::tan(3.141592653589793 * 1000.0 / 96000.0));
        float top = 0.0f;
        for (int i = 0; i < 96000; ++i) top = std::max(top, std::abs(vcf.process(i == 0 ? 1.0f : 0.0f, g, 4.5f, false, type)));
        CHECK(top > 0.1f);
        CHECK(top <= 2.0f);
    }
}

TEST_CASE("a step sounds as often as its ratchet says, and as its chance allows", "[sequencer][modern]") {
    // Four steps at four a second; the notes of two rounds are counted by the gate's rises.
    const auto triggers = [](int ratchet, int chance, int milliseconds = 2000) {
        auto synth = plainSynth();
        Cpu::Step steps[4];
        for (auto& step : steps) step.note = 57;
        steps[1].ratchet = static_cast<uint8_t>(ratchet);
        steps[1].chance = static_cast<uint8_t>(chance);
        synth.cpu().setSequence(steps, 4);
        synth.setExternalClock(true, 4.0); // a step is 250 ms
        synth.panel.seq = Cpu::Seq::Play;
        int count = 0;
        bool gate = false;
        for (int ms = 0; ms < milliseconds; ++ms) {
            render(synth, 0.001);
            const bool now = synth.cpu().gate();
            if (now && !gate) ++count;
            gate = now;
        }
        return count;
    };
    const int plain = triggers(1, 100);
    CHECK(plain == 8);
    CHECK(triggers(2, 100) == plain + 2);
    CHECK(triggers(4, 100) == plain + 6);
    CHECK(triggers(1, 0) == plain - 2);
    CHECK(triggers(4, 0) == plain - 2); // a step that does not sound does not repeat either
    const int half = triggers(1, 50, 100000); // 100 passes
    CHECK(half > 300 + 30);
    CHECK(half < 300 + 70);
}

namespace {

// How much of a tone is in a signal: the magnitude of one frequency (Goertzel), against a sine of level 1.
float tone(const std::vector<float>& x, double hz) {
    const double w = 2.0 * 3.14159265358979323846 * hz / kRate;
    const double coefficient = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * static_cast<double>(i) / static_cast<double>(x.size() - 1));
        const double s0 = static_cast<double>(x[i]) * window + coefficient * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return static_cast<float>(std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coefficient * s1 * s2)) / (0.25 * static_cast<double>(x.size())));
}

// The external clock's first step begins a step's time after the start.
constexpr double kLeadIn = 0.249;

double hertz(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }

// A sawtooth that rings out for a while after its gate, and a sequencer at four steps a second.
Synth ringingSynth(Assign assign) {
    Synth synth;
    synth.panel = Panel{};
    synth.panel.cutoff = 1.0f;
    synth.panel.vcaMode = VcaMode::Env;
    synth.panel.release = 0.6f;
    synth.panel.assign = assign;
    synth.prepare(kRate);
    synth.setExternalClock(true, 4.0); // a step is 250 ms, its note 125 ms
    return synth;
}

} // namespace

TEST_CASE("in poly mode every step of the sequencer has a voice of its own and rings out under the next", "[voice][poly][modern]") {
    // Two steps a fifth apart: how much of the first is left while the second sounds.
    const auto left = [](Assign assign) {
        auto synth = ringingSynth(assign);
        Cpu::Step steps[4];
        steps[0].note = 57;
        steps[1].note = 64;
        steps[2].rest = steps[3].rest = true;
        synth.cpu().setSequence(steps, 4);
        synth.panel.seq = Cpu::Seq::Play;
        render(synth, kLeadIn);
        render(synth, 0.26); // the first step, and the second has begun
        const auto second = render(synth, 0.1);
        CHECK(tone(second, hertz(64)) > 0.02f);
        return tone(second, hertz(57)) / tone(second, hertz(64));
    };
    CHECK(left(Assign::Mono) < 0.05f); // one voice: the first note is gone
    CHECK(left(Assign::Poly) > 0.3f);
}

TEST_CASE("in poly mode the arpeggio takes the keys and gives every note a voice", "[voice][poly][modern]") {
    auto synth = ringingSynth(Assign::Poly);
    synth.panel.arp = Cpu::Arp::Up;
    render(synth, 0.01);
    synth.noteOn(57);
    synth.noteOn(61);
    synth.noteOn(64);
    CHECK(synth.soundingVoices() <= 1); // not the chord
    render(synth, 0.24); // the clock's next step begins the arpeggio
    render(synth, 0.26);
    CHECK(synth.soundingVoices() == 1);
    const auto second = render(synth, 0.1); // the second note sounds, the first rings out
    CHECK(tone(second, hertz(61)) > 0.02f);
    CHECK(tone(second, hertz(57)) > 0.3f * tone(second, hertz(61)));
    CHECK(tone(second, hertz(64)) < 0.2f * tone(second, hertz(61))); // its turn has not come
    synth.noteOff(57);
    synth.noteOff(61);
    synth.noteOff(64);
    render(synth, 0.01);
    CHECK(synth.soundingVoices() == 0);
    // without the arpeggio the keys are the chord again
    synth.panel.arp = Cpu::Arp::Off;
    render(synth, 2.0);
    synth.noteOn(57);
    synth.noteOn(61);
    synth.noteOn(64);
    CHECK(synth.soundingVoices() == 3);
}

TEST_CASE("in poly mode the keys play over the sequence and keep their voices", "[voice][poly][modern]") {
    auto synth = ringingSynth(Assign::Poly);
    synth.panel.polyVoices = 3;
    Cpu::Step steps[4];
    for (auto& step : steps) step.note = 82; // no partial of the keys below comes near it
    synth.cpu().setSequence(steps, 4);
    synth.panel.seq = Cpu::Seq::Play;
    render(synth, kLeadIn);
    render(synth, 0.3);
    synth.noteOn(50);
    synth.noteOn(55);
    // Two of the three voices are the keys' for three rounds of the sequence: its notes take the one left.
    for (int i = 0; i < 30; ++i) {
        const auto block = render(synth, 0.1);
        INFO("block " << i);
        CHECK(tone(block, hertz(50)) > 0.02f);
        CHECK(tone(block, hertz(55)) > 0.02f);
    }
    const auto with = render(synth, 1.0);
    CHECK(tone(with, hertz(82)) > 0.005f); // and the sequence is still heard
    synth.noteOff(50);
    synth.noteOff(55);
    render(synth, 3.0);
    const auto without = render(synth, 1.0);
    CHECK(tone(without, hertz(50)) < 0.002f);
    CHECK(tone(without, hertz(82)) > 0.005f);
    // PLAY off: the sequence ends, the keys play on
    synth.panel.seq = Cpu::Seq::Off;
    render(synth, 3.0);
    CHECK(synth.soundingVoices() == 0);
    synth.noteOn(50);
    CHECK(synth.soundingVoices() == 1);
}

TEST_CASE("a step may hold a chord, which poly mode plays", "[sequencer][poly][modern]") {
    const auto play = [](Assign assign) {
        auto synth = ringingSynth(assign);
        Cpu::Step steps[2];
        steps[0].note = 57;
        steps[0].chord = {61, 64, 0};
        steps[1].rest = true;
        synth.cpu().setSequence(steps, 2);
        synth.panel.seq = Cpu::Seq::Play;
        render(synth, kLeadIn);
        render(synth, 0.02);
        const int voices = synth.soundingVoices();
        const auto first = render(synth, 0.1);
        return std::array<float, 4>{static_cast<float>(voices), tone(first, hertz(57)), tone(first, hertz(61)), tone(first, hertz(64))};
    };
    const auto poly = play(Assign::Poly);
    CHECK(poly[0] == 3.0f);
    CHECK(poly[1] > 0.02f);
    CHECK(poly[2] > 0.5f * poly[1]);
    CHECK(poly[3] > 0.5f * poly[1]);
    const auto mono = play(Assign::Mono); // one voice: the step's note
    CHECK(mono[0] == 1.0f);
    CHECK(mono[1] > 0.02f);
    CHECK(mono[2] < 0.1f * mono[1]);
    CHECK(mono[3] < 0.1f * mono[1]);
}

TEST_CASE("a chord that is slid into moves its voices, and one with more notes gets more", "[sequencer][poly][modern]") {
    auto synth = ringingSynth(Assign::Poly);
    Cpu::Step steps[4];
    steps[0].note = 57;
    steps[0].chord = {64, 0, 0};
    steps[1].note = 59;
    steps[1].chord = {66, 69, 0};
    steps[1].slide = true;
    steps[2].note = 60;
    steps[2].slide = true;
    steps[3].rest = true;
    synth.cpu().setSequence(steps, 4);
    synth.panel.seq = Cpu::Seq::Play;
    render(synth, kLeadIn);
    render(synth, 0.1);
    CHECK(synth.soundingVoices() == 2);
    render(synth, 0.25);
    CHECK(synth.soundingVoices() == 3);
    const auto second = render(synth, 0.1);
    CHECK(tone(second, hertz(59)) > 0.02f);
    CHECK(tone(second, hertz(57)) < 0.2f * tone(second, hertz(59))); // moved on, not ringing out
    render(synth, 0.15);
    CHECK(synth.soundingVoices() == 1);
    render(synth, 0.25);
    CHECK(synth.soundingVoices() == 0);
}

TEST_CASE("loading in poly mode: keys held together are one step", "[sequencer][poly][modern]") {
    const auto load = [](Assign assign) {
        auto synth = ringingSynth(assign);
        synth.panel.seq = Cpu::Seq::Load;
        render(synth, 0.01);
        synth.noteOn(60);
        synth.noteOn(64);
        synth.noteOn(67);
        synth.noteOn(64); // again: nothing
        synth.noteOff(60);
        synth.noteOff(64);
        synth.noteOff(67);
        synth.noteOn(62);
        synth.noteOff(62);
        synth.panel.keyTranspose = true; // REST
        render(synth, 0.01);
        synth.panel.keyTranspose = false;
        render(synth, 0.01);
        synth.noteOn(65);
        synth.noteOn(69);
        synth.noteOff(65);
        synth.noteOn(72); // 69 is still down: the same step
        synth.noteOn(76);
        synth.noteOn(79); // a fifth key: the step is full
        synth.allNotesOff();
        return synth;
    };
    auto poly = load(Assign::Poly);
    REQUIRE(poly.cpu().sequenceLength() == 4);
    CHECK(poly.cpu().step(0).note == 60);
    CHECK(poly.cpu().step(0).chord == std::array<uint8_t, 3>{64, 67, 0});
    CHECK(poly.cpu().step(1).note == 62);
    CHECK(poly.cpu().step(1).chord == std::array<uint8_t, 3>{0, 0, 0});
    CHECK(poly.cpu().step(2).rest);
    CHECK(poly.cpu().step(3).note == 65);
    CHECK(poly.cpu().step(3).chord == std::array<uint8_t, 3>{69, 72, 76});
    auto mono = load(Assign::Mono); // as in the SH-101: a key, a step
    CHECK(mono.cpu().sequenceLength() == 10);
    CHECK(mono.cpu().step(1).note == 64);
    CHECK(mono.cpu().step(1).chord == std::array<uint8_t, 3>{0, 0, 0});
}

// ---- Beyond the SH-101: drift ----------------------------------------------------

TEST_CASE("drift gives every voice of poly mode its own tuning, the same each time", "[voice][modern]") {
    // The same key on the voices one after another: poly mode takes the one silent longest.
    const auto pitches = [](float drift) {
        auto synth = plainSynth();
        synth.panel.assign = Assign::Poly;
        synth.panel.polyVoices = 4;
        synth.panel.drift = drift;
        render(synth, 0.01);
        std::vector<double> cents;
        for (int voice = 0; voice < 4; ++voice) {
            synth.noteOn(57);
            cents.push_back(100.0 * semitones(frequency(render(synth, 0.5)), 220.0));
            synth.noteOff(57);
            render(synth, 0.05);
        }
        return cents;
    };
    for (const double cents : pitches(0.0f)) CHECK(cents == Approx(0.0).margin(0.2));
    const auto drifting = pitches(1.0f);
    const auto [low, high] = std::minmax_element(drifting.begin(), drifting.end());
    CHECK(*high - *low > 2.0); // the voices are apart ...
    for (const double cents : drifting) CHECK(std::abs(cents) < cal::kDriftCents + cal::kDriftWanderCents + 0.5); // ... but not far
    CHECK(pitches(1.0f) == drifting); // and alike from one start to the next
}

TEST_CASE("drift lets the pitch of the first voice wander slowly about its place", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.drift = 1.0f;
    render(synth, 0.01);
    synth.noteOn(57);
    double low = 1.0e9, high = -1.0e9;
    for (int second = 0; second < 8; ++second) {
        const double cents = 100.0 * semitones(frequency(render(synth, 0.5)), 220.0);
        low = std::min(low, cents);
        high = std::max(high, cents);
    }
    CHECK(high - low > 0.5);                                // it moves ...
    CHECK(std::max(-low, high) < cal::kDriftWanderCents + 0.3); // ... within its reach, with no offset of its own
}

TEST_CASE("drift spreads the cutoff and the envelope times of the voices", "[voice][modern]") {
    // A filter closed half way, so that its cutoff shows in the level, and an envelope with a slow attack.
    const auto levels = [](float drift) {
        auto synth = plainSynth();
        synth.panel.assign = Assign::Poly;
        synth.panel.polyVoices = 4;
        synth.panel.cutoff = 0.5f;
        synth.panel.vcaMode = VcaMode::Env;
        synth.panel.attack = 0.5f;
        synth.panel.drift = drift;
        render(synth, 0.01);
        synth.noteOn(57); // the first note after a start meets the controls still settling: it is not counted
        render(synth, 0.5);
        synth.noteOff(57);
        render(synth, 3.0);
        std::vector<float> early, late;
        for (int voice = 0; voice < 4; ++voice) {
            synth.noteOn(57);
            early.push_back(rms(render(synth, 0.05)));
            render(synth, 2.0);
            late.push_back(rms(render(synth, 0.5)));
            synth.noteOff(57);
            render(synth, 3.0);
        }
        return std::pair{early, late};
    };
    const auto spread = [](const std::vector<float>& x) {
        const auto [low, high] = std::minmax_element(x.begin(), x.end());
        return 20.0 * std::log10(*high / *low);
    };
    const auto still = levels(0.0f), drifting = levels(1.0f);
    CHECK(spread(still.first) < 0.2); // what the phase of the oscillator makes of an attack
    CHECK(spread(still.second) < 0.05);
    CHECK(spread(drifting.first) > 0.6); // the attack is faster on some voices (1.1 dB) ...
    CHECK(spread(drifting.second) > 0.6); // ... and the cutoff stands higher on some (1.5 dB)
}

// ---- Beyond the SH-101: the filter's stages saturate -------------------------------

TEST_CASE("the filter's stages round off a hot input, more the hotter it is", "[filter][modern]") {
    // A sine well inside the pass band, without resonance: its third harmonic against the fundamental.
    const auto third = [](float amplitude, float saturation) {
        Vcf vcf;
        const float g = static_cast<float>(std::tan(3.141592653589793 * 4000.0 / 96000.0));
        std::vector<float> out(96000);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = vcf.process(amplitude * static_cast<float>(std::sin(6.283185307179586 * 250.0 * static_cast<double>(i) / 96000.0)), g, 0.0f, false,
                                 FilterType::LowPass, saturation);
        const std::vector<float> settled(out.begin() + 48000, out.end());
        // tone() counts at 48 kHz: at 96 kHz its frequencies are halved.
        return 20.0 * std::log10(tone(settled, 375.0) / tone(settled, 125.0));
    };
    // (At 0.4 the output's limiter alone makes a trace of it: -54 dB.)
    const double full = third(0.4f, cal::kVcfSaturation);
    CHECK(full > third(0.4f, 0.0f) + 20.0);                       // -28 dB, the knob at the top
    CHECK(third(0.06f, cal::kVcfSaturation) < full - 25.0);      // quiet, it stays clean
    CHECK(third(0.4f, 0.5f * cal::kVcfSaturation) < full - 5.0); // half way, half as rough (-38 dB)
}

TEST_CASE("saturated, the filter still sings at its cutoff and stays within bounds", "[voice][modern]") {
    const auto sing = [](float saturation) {
        auto synth = plainSynth();
        synth.panel.sawLevel = 0.0f;
        synth.panel.resonance = 1.0f;
        synth.panel.cutoff = 0.6f;
        synth.panel.filterSaturation = saturation;
        synth.noteOn(cal::kLowestC);
        render(synth, 2.0);
        return render(synth, 1.0);
    };
    const auto linear = sing(0.0f), saturated = sing(1.0f);
    CHECK(frequency(saturated) == Approx(frequency(linear)).epsilon(0.01)); // 0.6 % sharp
    CHECK(rms(saturated) > 0.35f * rms(linear));                               // 7 dB lower at the top
    CHECK(rms(sing(0.5f)) > 0.6f * rms(linear));

    // Everything into it at once: hot, but bounded.
    auto synth = plainSynth();
    synth.panel.pulseLevel = synth.panel.subLevel = synth.panel.noiseLevel = 1.0f;
    synth.panel.resonance = 1.0f;
    synth.panel.cutoff = 0.5f;
    synth.panel.filterSaturation = 1.0f;
    synth.panel.volume = 1.0f;
    synth.noteOn(45);
    const auto loud = render(synth, 2.0);
    CHECK(peak(loud) < 3.0f);
    CHECK(rms(loud) > 0.05f);
}

// ---- Beyond the SH-101: the HQ mode ---------------------------------------------

TEST_CASE("the HQ mode doubles the voices' rate again, also while notes sound", "[voice][modern]") {
    Synth synth;
    synth.panel = Panel{};
    synth.panel.vcaMode = VcaMode::Gate;
    synth.prepare(kRate);
    CHECK(synth.oversampling() == 2);
    synth.noteOn(57);
    render(synth, 0.3);
    const float before = rms(render(synth, 0.5));
    synth.setHighQuality(true);
    CHECK(synth.oversampling() == 4);
    const auto after = render(synth, 1.0);
    CHECK(frequency(after) == Approx(220.0).epsilon(0.001)); // the same pitch, the note goes on
    CHECK(rms(after) == Approx(before).epsilon(0.02));       // at the same level
    CHECK(peak(after) < 2.0f * peak(render(synth, 0.1)));    // and without a jump

    Synth fast;
    fast.setHighQuality(true); // before prepare(): it counts from there
    fast.prepare(96000.0);
    CHECK(fast.oversampling() == 2);
    fast.setHighQuality(false);
    CHECK(fast.oversampling() == 1);
}

TEST_CASE("the HQ mode folds back less of what the voices make above the band", "[voice][modern]") {
    // A pulse through the saturating filter, or through the drive: the strongest tone between the harmonics.
    const auto worstFold = [](bool high, int note, float saturation, float drive) {
        Synth synth;
        synth.panel = Panel{};
        synth.panel.vcaMode = VcaMode::Gate;
        synth.panel.pulseLevel = 1.0f;
        synth.panel.cutoff = note < 90 ? 0.6f : 0.85f;
        synth.panel.resonance = 0.5f;
        synth.panel.filterSaturation = saturation;
        synth.panel.drive = drive;
        synth.setHighQuality(high);
        synth.prepare(kRate);
        synth.noteOn(note);
        render(synth, 0.3);
        const auto x = render(synth, 0.5);
        const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0);
        float worst = 0.0f;
        for (double hz = 100.0; hz < 20000.0; hz += 13.0) {
            const double h = hz / f0;
            if (std::abs(h - std::round(h)) * f0 < 40.0) continue; // near a harmonic
            worst = std::max(worst, tone(x, hz));
        }
        return 20.0 * std::log10(worst / tone(x, f0));
    };
    // The saturating filter at C5: -65 dB, in HQ -92 dB.
    CHECK(worstFold(true, 72, 1.0f, 0.0f) < worstFold(false, 72, 1.0f, 0.0f) - 20.0);
    // The drive at E7: -51 dB, in HQ -84 dB.
    CHECK(worstFold(true, 100, 0.0f, 0.6f) < worstFold(false, 100, 0.0f, 0.6f) - 20.0);
}

// ---- Beyond the SH-101: modulation per note ---------------------------------------

TEST_CASE("modulation per note moves only the voices that play its key", "[voice][modern]") {
    // Two keys in poly mode; the saw of the upper one taken out for it alone: only the lower one is heard.
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    render(synth, 0.01);
    synth.noteOn(57);
    synth.noteOn(64);
    render(synth, 0.2);
    CHECK(frequency(render(synth, 0.5)) != Approx(220.0).epsilon(0.01)); // both together
    synth.setNoteModulation(64, NoteTarget::SawLevel, -1.0f);
    render(synth, 0.1);
    CHECK(frequency(render(synth, 0.5)) == Approx(220.0).epsilon(0.002));
    synth.clearNoteModulation(64);
    render(synth, 0.1);
    CHECK(frequency(render(synth, 0.5)) != Approx(220.0).epsilon(0.01));

    // In mono mode the one voice takes the modulation of the key that sounds: TUNE at its top is 50 cents.
    auto mono = plainSynth();
    mono.noteOn(57);
    mono.setNoteModulation(57, NoteTarget::Tune, 1.0f);
    mono.setNoteModulation(60, NoteTarget::Tune, -1.0f); // another key's: not heard
    render(mono, 0.2);
    CHECK(frequency(render(mono, 0.5)) == Approx(220.0 * std::exp2(0.5 / 12.0)).epsilon(0.002));
    mono.noteOn(60);
    render(mono, 0.2);
    CHECK(frequency(render(mono, 0.5)) == Approx(261.63 * std::exp2(-0.5 / 12.0)).epsilon(0.002));
}

TEST_CASE("modulation per note reaches the filter, and a key sounds until its release has ended", "[voice][modern]") {
    const auto level = [](float amount) {
        auto synth = plainSynth();
        synth.panel.cutoff = 0.7f;
        synth.setNoteModulation(57, NoteTarget::Cutoff, amount);
        synth.noteOn(57);
        render(synth, 0.3);
        return rms(render(synth, 0.5));
    };
    CHECK(level(-0.4f) < 0.5f * level(0.0f)); // closed further for this note

    auto synth = plainSynth();
    synth.panel.vcaMode = VcaMode::Env;
    synth.panel.release = 0.2f;
    synth.noteOn(57);
    render(synth, 0.2);
    CHECK(synth.keySounding(57));
    CHECK(!synth.keySounding(60));
    synth.noteOff(57);
    render(synth, 0.05);
    CHECK(synth.keySounding(57)); // ringing out
    for (int i = 0; i < 100 && synth.keySounding(57); ++i) render(synth, 0.1);
    CHECK(!synth.keySounding(57)); // within ten seconds
}

// ---- Beyond the SH-101: linear FM ---------------------------------------------------

TEST_CASE("the second oscillator moves the first one's frequency, by its knob and by the envelope", "[voice][modern]") {
    // A sine a fifth up modulating the saw at 220 Hz: sidebands appear at 220 + 329.6 Hz and beyond.
    const auto play = [](float fm, float fmEnv, int interval, double seconds) {
        auto synth = plainSynth();
        synth.panel.vco2Wave = Vco2Wave::Sine;
        synth.panel.vco2Interval = interval;
        synth.panel.vco2Fm = fm;
        synth.panel.vco2FmEnv = fmEnv;
        synth.panel.decay = 0.4f;
        synth.panel.sustain = 0.0f;
        synth.noteOn(57);
        render(synth, seconds);
        return render(synth, 0.5);
    };
    const double sideband = 220.0 + 220.0 * std::exp2(7.0 / 12.0);
    const auto plain = play(0.0f, 0.0f, 7, 0.2), moved = play(0.6f, 0.0f, 7, 0.2);
    CHECK(tone(plain, sideband) < 1.0e-3f * tone(plain, 220.0)); // none without it
    CHECK(tone(moved, sideband) > 0.05f * tone(moved, 220.0));
    CHECK(rms(moved) < 2.0f * rms(plain)); // within bounds

    // An octave up, at a depth below 1: the spectrum stays on the key's harmonics.
    const auto octave = play(0.55f, 0.0f, 12, 0.2); // a depth of 0.9: the frequency swings by 90 % of itself
    CHECK(tone(octave, 330.0) < 1.0e-3f * tone(octave, 220.0));
    const auto still = play(0.0f, 0.0f, 12, 0.2);
    std::vector<float> difference(octave.size());
    for (size_t i = 0; i < octave.size(); ++i) difference[i] = octave[i] - still[i];
    CHECK(rms(difference) > 0.1f * rms(still)); // but another sound

    // By the envelope: the sideband is there at the start and fades as the envelope falls.
    const auto early = play(0.0f, 0.8f, 7, 0.0), late = play(0.0f, 0.8f, 7, 3.0);
    CHECK(tone(early, sideband) > 0.05f * tone(early, 220.0));
    CHECK(tone(late, sideband) < 1.0e-2f * tone(late, 220.0));
}

// ---- Beyond the SH-101: the delay as an echo machine, the reverb setting in later -----------

TEST_CASE("ping pong sends the repeats from side to side", "[voice][modern]") {
    const double fs = 48000.0;
    Delay delay;
    delay.prepare(fs);
    std::vector<float> left(static_cast<size_t>(0.5 * fs)), right(left.size());
    left[0] = right[0] = 1.0f;
    delay.process(left.data(), right.data(), static_cast<int>(left.size()), 0.1, 0.5f, 1.0f, 0.0f, true);
    const auto peak = [&](const std::vector<float>& x, double at) {
        const auto from = static_cast<size_t>((at - 0.01) * fs), to = static_cast<size_t>((at + 0.01) * fs);
        float most = 0.0f;
        for (size_t i = from; i < to; ++i) most = std::max(most, std::abs(x[i]));
        return most;
    };
    CHECK(peak(left, 0.1) > 0.5f); // the first on the left ...
    CHECK(peak(right, 0.1) < 1.0e-6f);
    CHECK(peak(right, 0.2) > 0.2f); // ... the second on the right ...
    CHECK(peak(left, 0.2) < 1.0e-6f);
    CHECK(peak(left, 0.3) > 0.05f); // ... the third on the left again
    CHECK(peak(right, 0.3) < 1.0e-6f);
}

TEST_CASE("tape makes the repeats waver and lose their low end", "[voice][modern]") {
    const double fs = 48000.0;
    // A tone of 1 kHz for half a second, and its echo half a second later: the time between its zero crossings.
    const auto crossings = [&](float tape) {
        Delay delay;
        delay.prepare(fs);
        std::vector<float> left(static_cast<size_t>(1.0 * fs)), right(left.size());
        for (size_t i = 0; i < left.size() / 2; ++i)
            left[i] = right[i] = 0.3f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 1000.0 * static_cast<double>(i) / fs));
        delay.process(left.data(), right.data(), static_cast<int>(left.size()), 0.5, 0.0f, 1.0f, tape);
        double last = -1.0, shortest = 1.0e9, longest = 0.0;
        for (size_t i = left.size() / 2 + 2400; i + 1 < left.size(); ++i)
            if (left[i] <= 0.0f && left[i + 1] > 0.0f) {
                const double at = static_cast<double>(i) + left[i] / (left[i] - left[i + 1]);
                if (last >= 0.0) {
                    shortest = std::min(shortest, at - last);
                    longest = std::max(longest, at - last);
                }
                last = at;
            }
        return (longest - shortest) / 48.0; // as a part of the period
    };
    CHECK(crossings(0.0f) < 1.0e-3);
    CHECK(crossings(1.0f) > 3.0e-3);
    CHECK(crossings(1.0f) < 0.05); // a waver, no more

    // A low tone's repeats: the tape takes them down faster.
    const auto repeats = [&](float tape) {
        Delay delay;
        delay.prepare(fs);
        std::vector<float> left(static_cast<size_t>(1.0 * fs)), right(left.size());
        for (size_t i = 0; i < static_cast<size_t>(0.1 * fs); ++i)
            left[i] = right[i] = 0.3f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 60.0 * static_cast<double>(i) / fs));
        delay.process(left.data(), right.data(), static_cast<int>(left.size()), 0.2, 0.9f, 1.0f, tape);
        return rms(std::vector<float>(left.begin() + static_cast<long>(0.8 * fs), left.begin() + static_cast<long>(0.9 * fs)));
    };
    CHECK(repeats(1.0f) < 0.5f * repeats(0.0f));
    CHECK(repeats(0.0f) > 0.05f);
}

TEST_CASE("the reverb's pre-delay holds it back", "[voice][modern]") {
    const double fs = 48000.0;
    const auto wetBetween = [&](float preDelay, double from, double to) {
        Reverb reverb;
        reverb.prepare(fs);
        std::vector<float> left(static_cast<size_t>(0.5 * fs)), right(left.size());
        left[0] = right[0] = 1.0f;
        reverb.process(left.data(), right.data(), static_cast<int>(left.size()), 0.5f, 0.3f, 1.0f, preDelay);
        left[0] = 0.0f; // the dry impulse
        return rms(std::vector<float>(left.begin() + static_cast<long>(from * fs), left.begin() + static_cast<long>(to * fs)));
    };
    CHECK(wetBetween(0.0f, 0.04, 0.09) > 1.0e-3f);
    CHECK(wetBetween(0.5f, 0.0, 0.099) == 0.0f); // 100 ms of nothing
    CHECK(wetBetween(0.5f, 0.14, 0.19) > 1.0e-3f);
}

TEST_CASE("the filters' exp2 and tan are as exact as a float", "[voice]") {
    double worstExp = 0.0, worstTan = 0.0;
    for (double x = -40.0; x <= 40.0; x += 0.000731)
        worstExp = std::max(worstExp, std::abs(static_cast<double>(fastExp2f(static_cast<float>(x))) / std::exp2(static_cast<double>(static_cast<float>(x))) - 1.0));
    for (double x = 1.0e-6; x <= 1.45; x += 0.0000137)
        worstTan = std::max(worstTan, std::abs(static_cast<double>(fastTanf(static_cast<float>(x))) / std::tan(static_cast<double>(static_cast<float>(x))) - 1.0));
    CHECK(worstExp < 1.0e-6); // a few steps of a float
    CHECK(worstTan < 1.0e-6);
}

TEST_CASE("the voices' filters side by side are the filter, sample for sample", "[voice]") {
    constexpr size_t N = 8;
    for (const auto type : {FilterType::LowPass, FilterType::BandPass, FilterType::HighPass, FilterType::Notch})
        for (const bool twoPole : {false, true}) {
            INFO("type " << static_cast<int>(type) << ", two pole " << twoPole);
            std::array<Vcf, N> single;
            VcfBank<N> bank;
            VcfBank<N>::Lanes in, g, k, saturation, active, out;
            float worst = 0.0f;
            for (int n = 0; n < 20000; ++n) {
                for (size_t l = 0; l < N; ++l) {
                    // Each lane its own saw, cutoff, resonance (up to oscillation) and saturation; lane 7 rests a while.
                    const float phase = std::fmod(static_cast<float>(n) * (0.003f + 0.001f * static_cast<float>(l)), 1.0f);
                    in[l] = 0.8f * (2.0f * phase - 1.0f);
                    g[l] = 0.02f + 0.05f * static_cast<float>(l);
                    k[l] = 0.6f * static_cast<float>(l);
                    saturation[l] = l % 2 == 0 ? 0.0f : 1.0f;
                    active[l] = (l == 7 && n >= 5000 && n < 10000) ? 0.0f : 1.0f;
                }
                bank.process(in, g, k, saturation, active, twoPole, type, out);
                for (size_t l = 0; l < N; ++l) {
                    if (active[l] == 0.0f) continue; // the single filter of a voice at rest is not called
                    const float expected = single[l].process(in[l], g[l], k[l], twoPole, type, saturation[l]);
                    worst = std::max(worst, std::abs(out[l] - expected));
                }
            }
            CHECK(worst < 1.0e-4f);
        }
}

TEST_CASE("a modulation that is not a number leaves the voices sounding", "[voice][modern]") {
    auto synth = plainSynth();
    synth.panel.assign = Assign::Poly;
    render(synth, 0.01);
    synth.noteOn(57);
    synth.setNoteModulation(57, NoteTarget::Cutoff, std::numeric_limits<float>::quiet_NaN());
    synth.setNoteModulation(57, NoteTarget::Resonance, std::numeric_limits<float>::infinity());
    render(synth, 0.1);
    const auto sound = render(synth, 0.5);
    float peak = 0.0f;
    bool finite = true;
    for (const float v : sound) {
        finite = finite && std::isfinite(v);
        peak = std::max(peak, std::abs(v));
    }
    CHECK(finite);
    CHECK(peak > 0.01f);
    CHECK(frequency(sound) == Approx(220.0).epsilon(0.002));
}

TEST_CASE("a filter lane that is no longer a number starts afresh and leaves the others alone", "[voice]") {
    constexpr size_t N = 8;
    VcfBank<N> bank;
    VcfBank<N>::Lanes in{}, g{}, k{}, saturation{}, active{}, out{};
    for (size_t l = 0; l < N; ++l) {
        g[l] = 0.1f;
        k[l] = 1.0f;
        active[l] = 1.0f;
        in[l] = 0.5f;
    }
    in[3] = std::numeric_limits<float>::quiet_NaN();
    bank.process(in, g, k, saturation, active, false, FilterType::LowPass, out);
    in[3] = 0.5f;
    for (int n = 0; n < 1000; ++n) bank.process(in, g, k, saturation, active, false, FilterType::LowPass, out);
    for (size_t l = 0; l < N; ++l) {
        INFO("lane " << l);
        CHECK(std::isfinite(out[l]));
        CHECK(out[l] == Catch::Approx(out[0]).margin(1.0e-5));
    }
}
