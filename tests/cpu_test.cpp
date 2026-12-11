// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The processor model: key assignment, hold, key transpose, arpeggio and
// sequencer, each as the owner's manual describes it.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include <sh1010/cpu.h>

using sh1010::Cpu;

namespace {

// One clock period: the note that sounds in its high half.
int clockNote(Cpu& cpu) {
    cpu.clockRise();
    const int note = cpu.gate() ? cpu.note() : -1;
    cpu.clockFall();
    return note;
}

std::vector<int> clockNotes(Cpu& cpu, int count) {
    std::vector<int> notes;
    for (int i = 0; i < count; ++i) notes.push_back(clockNote(cpu));
    return notes;
}

} // namespace

TEST_CASE("GATE+TRIG plays the last key, GATE and LFO the lowest", "[cpu]") {
    Cpu cpu;
    cpu.setGateTrig(Cpu::GateTrig::GateTrig);
    cpu.keyDown(60);
    cpu.keyDown(64);
    cpu.keyDown(62);
    CHECK(cpu.note() == 62);
    cpu.keyUp(62);
    CHECK(cpu.note() == 64); // back to the key pressed before
    CHECK(cpu.gate());
    cpu.keyUp(64);
    cpu.keyUp(60);
    CHECK_FALSE(cpu.gate());

    for (const auto mode : {Cpu::GateTrig::Gate, Cpu::GateTrig::Lfo}) {
        Cpu low;
        low.setGateTrig(mode);
        low.keyDown(64);
        low.keyDown(67);
        CHECK(low.note() == 64);
        low.keyDown(60);
        CHECK(low.note() == 60);
        low.keyUp(60);
        CHECK(low.note() == 64);
    }
}

TEST_CASE("every new key counts as a trigger", "[cpu]") {
    Cpu cpu;
    const auto before = cpu.triggerCount();
    cpu.keyDown(60);
    cpu.keyDown(64);
    CHECK(cpu.triggerCount() == before + 2);
    cpu.keyUp(64); // falling back to a held key starts no new note
    CHECK(cpu.triggerCount() == before + 2);
}

TEST_CASE("the transpose switch moves the keyboard by octaves", "[cpu]") {
    Cpu cpu;
    cpu.keyDown(60);
    cpu.setTranspose(-1);
    CHECK(cpu.note() == 48);
    cpu.setTranspose(1);
    CHECK(cpu.note() == 72);
}

TEST_CASE("portamento: ON always, AUTO only for legato playing", "[cpu]") {
    Cpu cpu;
    cpu.setPortamento(Cpu::Portamento::Auto);
    cpu.keyDown(60);
    CHECK_FALSE(cpu.glide());
    cpu.keyDown(64); // legato
    CHECK(cpu.glide());
    cpu.keyUp(60);
    cpu.keyUp(64);
    cpu.keyDown(67); // detached
    CHECK_FALSE(cpu.glide());

    cpu.setPortamento(Cpu::Portamento::On);
    cpu.keyUp(67);
    cpu.keyDown(60);
    CHECK(cpu.glide());
    cpu.setPortamento(Cpu::Portamento::Off);
    cpu.keyDown(62);
    CHECK_FALSE(cpu.glide());
}

TEST_CASE("HOLD keeps the note until a new one is played", "[cpu]") {
    Cpu cpu;
    cpu.setHold(true);
    cpu.keyDown(60);
    cpu.keyUp(60);
    CHECK(cpu.gate());
    CHECK(cpu.note() == 60);
    cpu.keyDown(65);
    cpu.keyUp(65);
    CHECK(cpu.note() == 65);
    cpu.setHold(false);
    CHECK_FALSE(cpu.gate());
}

TEST_CASE("KEY TRANSPOSE: the interval to the lowest C", "[cpu]") {
    Cpu cpu;
    const auto shiftFor = [&cpu](int key) {
        cpu.setKeyTransposeButton(true);
        cpu.keyDown(key);
        cpu.keyUp(key);
        cpu.setKeyTransposeButton(false);
        return cpu.keyShift();
    };
    CHECK(shiftFor(53) == -7); // the lowest F: a fifth down
    CHECK(shiftFor(67) == 7);  // G: a fifth up
    CHECK(shiftFor(72) == 12); // the C keys above: an octave up
    CHECK(shiftFor(84) == 12);
    CHECK(shiftFor(60) == 0); // the lowest C: back to normal
    CHECK_FALSE(cpu.gate());  // the keys were not played
}

TEST_CASE("the arpeggio needs a chord and walks it by key number", "[cpu]") {
    Cpu cpu;
    cpu.setArp(Cpu::Arp::Up);
    cpu.keyDown(64);
    CHECK(cpu.note() == 64); // one key: played as usual
    CHECK(cpu.takeClockReset());
    cpu.keyDown(60);
    cpu.keyDown(67);
    CHECK(clockNotes(cpu, 5) == std::vector<int>{60, 64, 67, 60, 64});

    cpu.setArp(Cpu::Arp::Down);
    CHECK(clockNotes(cpu, 4) == std::vector<int>{67, 64, 60, 67});

    cpu.setArp(Cpu::Arp::UpDown); // without repeating the outer notes
    CHECK(clockNotes(cpu, 7) == std::vector<int>{60, 64, 67, 64, 60, 64, 67});

    cpu.keyUp(64);
    cpu.keyUp(60);
    CHECK(cpu.note() == 67); // one key left: normal playing again
    cpu.keyUp(67);
    CHECK_FALSE(cpu.gate());
}

TEST_CASE("arpeggio with HOLD goes on, and a new chord replaces it", "[cpu]") {
    Cpu cpu;
    cpu.setArp(Cpu::Arp::Up);
    cpu.setHold(true);
    for (const int key : {60, 64, 67}) cpu.keyDown(key);
    for (const int key : {60, 64, 67}) cpu.keyUp(key);
    CHECK(clockNotes(cpu, 4) == std::vector<int>{60, 64, 67, 60});
    for (const int key : {62, 65}) cpu.keyDown(key);
    for (const int key : {62, 65}) cpu.keyUp(key);
    const auto notes = clockNotes(cpu, 4);
    for (const int note : notes) CHECK((note == 62 || note == 65));
}

TEST_CASE("the sequencer loads notes, rests and ties, and plays them in a loop", "[cpu]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    cpu.keyDown(60);
    cpu.keyUp(60);
    cpu.setKeyTransposeButton(true); // REST
    cpu.setKeyTransposeButton(false);
    cpu.keyDown(64);
    cpu.keyUp(64);
    cpu.setHold(true); // LEGATO: the next note is tied
    cpu.keyDown(67);
    cpu.keyUp(67);
    cpu.setHold(false);
    cpu.setSeq(Cpu::Seq::Off);
    REQUIRE(cpu.sequenceLength() == 4);
    CHECK(cpu.step(1).rest);
    CHECK(cpu.step(3).tie);

    cpu.setSeq(Cpu::Seq::Play);
    CHECK(cpu.takeClockReset());
    cpu.clockRise();
    CHECK(cpu.note() == 60);
    CHECK(cpu.gate());
    cpu.clockFall();
    CHECK_FALSE(cpu.gate()); // notes are detached
    cpu.clockRise();         // the rest
    CHECK_FALSE(cpu.gate());
    cpu.clockFall();
    cpu.clockRise();
    CHECK(cpu.note() == 64);
    cpu.clockFall();
    CHECK(cpu.gate()); // tied to the next step
    cpu.clockRise();
    CHECK(cpu.note() == 67);
    cpu.clockFall();
    CHECK_FALSE(cpu.gate());
    cpu.clockRise(); // and round again
    CHECK(cpu.note() == 60);
}

TEST_CASE("loading from the start cancels the old sequence; from play it continues", "[cpu]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    for (const int key : {60, 62, 64, 65}) {
        cpu.keyDown(key);
        cpu.keyUp(key);
    }
    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise(); // step 1
    cpu.clockFall();
    cpu.clockRise(); // step 2 is sounding
    cpu.setSeq(Cpu::Seq::Load);
    cpu.keyDown(72); // replaces step 3
    cpu.keyUp(72);
    cpu.setSeq(Cpu::Seq::Off);
    REQUIRE(cpu.sequenceLength() == 4); // the rest of the old data stays
    CHECK(cpu.step(1).note == 62);
    CHECK(cpu.step(2).note == 72);
    CHECK(cpu.step(3).note == 65);

    cpu.setSeq(Cpu::Seq::Load);
    cpu.keyDown(55);
    cpu.keyUp(55);
    cpu.setSeq(Cpu::Seq::Off);
    CHECK(cpu.sequenceLength() == 1);
}

TEST_CASE("the sequencer stores the transpose switch and stops at 100 steps", "[cpu]") {
    Cpu cpu;
    cpu.setTranspose(1);
    cpu.setSeq(Cpu::Seq::Load);
    for (int i = 0; i < Cpu::kMaxSteps; ++i) {
        CHECK(cpu.seq() == Cpu::Seq::Load);
        cpu.keyDown(60);
        cpu.keyUp(60);
    }
    CHECK(cpu.seq() == Cpu::Seq::Off); // memory full: normal playing
    CHECK(cpu.sequenceLength() == Cpu::kMaxSteps);
    CHECK(cpu.step(0).note == 72);

    cpu.setTranspose(-1); // has no effect on what is played back
    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise();
    CHECK(cpu.note() == 72);
}

TEST_CASE("KEY TRANSPOSE shifts a playing sequence", "[cpu]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    cpu.keyDown(60);
    cpu.keyUp(60);
    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise();
    cpu.setKeyTransposeButton(true);
    cpu.keyDown(65);
    cpu.keyUp(65);
    cpu.setKeyTransposeButton(false);
    CHECK(cpu.note() == 60);
    CHECK(cpu.keyShift() == 5);
}

TEST_CASE("the random data changes with every clock and stays within six bits", "[cpu]") {
    Cpu cpu;
    int changes = 0;
    uint8_t last = cpu.random();
    for (int i = 0; i < 200; ++i) {
        cpu.clockRise();
        CHECK(cpu.random() < 64);
        if (cpu.random() != last) ++changes;
        last = cpu.random();
    }
    CHECK(changes > 150);
}

TEST_CASE("the sequencer keeps how hard each key was struck", "[cpu][model82]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    cpu.keyDown(60, 40);
    cpu.keyUp(60);
    cpu.keyDown(64, 110);
    cpu.keyUp(64);
    cpu.setSeq(Cpu::Seq::Off);
    REQUIRE(cpu.sequenceLength() == 2);
    CHECK(cpu.step(0).velocity == 40);
    CHECK(cpu.step(1).velocity == 110);

    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise();
    CHECK(cpu.velocity() == 40);
    cpu.clockFall();
    cpu.clockRise();
    CHECK(cpu.velocity() == 110);

    cpu.setSeq(Cpu::Seq::Off);
    cpu.keyDown(67, 90); // a key of the keyboard has its own
    CHECK(cpu.velocity() == 90);
}

// ---- Beyond the SH-101 ------------------------------------------------------

TEST_CASE("the arpeggio walks several octaves, at random, or in the order played", "[cpu][modern]") {
    Cpu cpu;
    cpu.setArp(Cpu::Arp::Up);
    cpu.setArpOctaves(2);
    for (const int key : {64, 60, 67}) cpu.keyDown(key);
    CHECK(clockNotes(cpu, 8) == std::vector<int>{60, 64, 67, 72, 76, 79, 60, 64});
    cpu.allKeysUp();

    cpu.setArp(Cpu::Arp::UpDown);
    for (const int key : {60, 64}) cpu.keyDown(key);
    CHECK(clockNotes(cpu, 7) == std::vector<int>{60, 64, 72, 76, 72, 64, 60});
    cpu.allKeysUp();

    cpu.setArpOctaves(1);
    cpu.setArp(Cpu::Arp::Played);
    for (const int key : {64, 60, 67}) cpu.keyDown(key);
    CHECK(clockNotes(cpu, 5) == std::vector<int>{64, 60, 67, 64, 60});
    cpu.allKeysUp();

    cpu.setArp(Cpu::Arp::Random);
    for (const int key : {60, 64, 67}) cpu.keyDown(key);
    const auto notes = clockNotes(cpu, 40);
    for (const int key : {60, 64, 67}) CHECK(std::count(notes.begin(), notes.end(), key) > 3);
    CHECK(std::count_if(notes.begin(), notes.end(), [](int n) { return n != 60 && n != 64 && n != 67; }) == 0);
}

TEST_CASE("a step can slide from the one before, and have a length of its own", "[cpu][modern]") {
    Cpu cpu;
    const Cpu::Step steps[] = {{60, false, false, 127, false, 0}, {67, false, false, 127, true, 0}, {64, false, false, 127, false, 80}};
    cpu.setSequence(steps, 3);
    cpu.setGateLength(0.5f);
    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise();
    REQUIRE(cpu.note() == 60);
    const uint32_t first = cpu.triggerCount();
    CHECK(cpu.gateLength() == 0.5f);
    cpu.clockFall();
    CHECK(cpu.gate()); // held for the slide
    cpu.clockRise();
    CHECK(cpu.note() == 67);
    CHECK(cpu.glide());                      // with the portamento switched off
    CHECK(cpu.triggerCount() == first);      // and no new trigger
    cpu.clockFall();
    CHECK_FALSE(cpu.gate());
    cpu.clockRise();
    CHECK(cpu.triggerCount() == first + 1);
    CHECK_FALSE(cpu.glide());
    CHECK(std::abs(cpu.gateLength() - 0.8f) < 1.0e-4f);
}

TEST_CASE("a sequence given while loading is loaded on from its end, and its notes lie within the keys", "[cpu][modern]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    for (const int key : {60, 62, 64, 65, 67}) {
        cpu.keyDown(key);
        cpu.keyUp(key);
    }
    REQUIRE(cpu.sequenceLength() == 5);

    Cpu::Step given[2];
    given[0].note = 48;
    given[1].note = 200; // as a damaged state might hold
    cpu.setSequence(given, 2);
    CHECK(cpu.step(1).note == 127);
    cpu.keyDown(72);
    cpu.keyUp(72);
    CHECK(cpu.sequenceLength() == 3); // not six, with three of the old steps back
    CHECK(cpu.step(0).note == 48);
    CHECK(cpu.step(2).note == 72);
}

// ---- recording into the sequence that plays (not in the SH-101)

namespace {

// 60 62 64 65, playing, its first step sounding.
Cpu recordingCpu() {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Load);
    for (const int key : {60, 62, 64, 65}) {
        cpu.keyDown(key);
        cpu.keyUp(key);
    }
    cpu.setSeq(Cpu::Seq::Play);
    cpu.clockRise();
    cpu.setRecord(true);
    return cpu;
}

} // namespace

TEST_CASE("a key recorded while the sequence plays takes the place of the step that plays", "[cpu][modern][record]") {
    auto cpu = recordingCpu();
    REQUIRE(cpu.note() == 60);
    const uint32_t triggers = cpu.triggerCount();
    cpu.keyDown(72, 90);
    CHECK(cpu.step(0).note == 72);
    CHECK(cpu.step(0).velocity == 90);
    CHECK_FALSE(cpu.step(0).rest);
    CHECK_FALSE(cpu.step(0).tie);
    CHECK(cpu.note() == 72); // and is heard at once
    CHECK(cpu.velocity() == 90);
    CHECK(cpu.gate());
    CHECK(cpu.triggerCount() == triggers + 1);
    cpu.keyUp(72);
    cpu.clockFall();
    CHECK_FALSE(cpu.gate());
    CHECK(cpu.sequenceLength() == 4);
    CHECK(clockNotes(cpu, 4) == std::vector<int>{62, 64, 65, 72}); // the others are as they were
}

TEST_CASE("a key that comes late in a step is recorded into the next", "[cpu][modern][record]") {
    auto cpu = recordingCpu();
    cpu.keyDown(72, 100, true);
    cpu.keyUp(72);
    CHECK(cpu.step(0).note == 60);
    CHECK(cpu.step(1).note == 72);
    CHECK(cpu.note() == 60); // the step that plays is left alone
    cpu.clockFall();
    CHECK(clockNotes(cpu, 4) == std::vector<int>{72, 64, 65, 60});

    // Late in the last step: the first.
    cpu.clockRise();
    cpu.clockFall();
    cpu.clockRise();
    cpu.clockFall();
    cpu.clockRise();
    REQUIRE(cpu.playPosition() == 3);
    cpu.keyDown(48, 100, true);
    cpu.keyUp(48);
    CHECK(cpu.step(0).note == 48);
}

TEST_CASE("a recorded key that is held is tied into the steps that follow", "[cpu][modern][record]") {
    auto cpu = recordingCpu();
    cpu.keyDown(70);
    cpu.clockFall();
    CHECK(cpu.gate()); // it sounds on
    cpu.clockRise();
    CHECK(cpu.step(1).note == 70);
    CHECK(cpu.step(1).tie);
    CHECK(cpu.gate());
    CHECK(cpu.joined());
    cpu.clockFall();
    cpu.clockRise();
    CHECK(cpu.step(2).note == 70);
    CHECK(cpu.step(2).tie);
    cpu.keyUp(70);
    cpu.clockFall();
    CHECK_FALSE(cpu.gate());
    cpu.clockRise();
    CHECK(cpu.step(3).note == 65); // released: the last step is as it was
    CHECK_FALSE(cpu.step(3).tie);
    CHECK(cpu.note() == 65);
    cpu.clockFall();
    cpu.setRecord(false);
    cpu.clockRise();
    CHECK(cpu.note() == 70);
    cpu.clockFall();
    CHECK(cpu.gate()); // played back: one note of three steps
}

TEST_CASE("recording into an empty sequencer makes a bar of rests to record into", "[cpu][modern][record]") {
    Cpu cpu;
    cpu.setSeq(Cpu::Seq::Play);
    cpu.setRecord(true);
    cpu.clockRise();
    cpu.clockFall();
    CHECK(cpu.sequenceLength() == 0);
    cpu.keyDown(60, 80);
    cpu.keyUp(60);
    REQUIRE(cpu.sequenceLength() == Cpu::kRecordSteps);
    CHECK(cpu.step(0).note == 60);
    CHECK_FALSE(cpu.step(0).rest);
    for (int i = 1; i < Cpu::kRecordSteps; ++i) CHECK(cpu.step(i).rest);
    CHECK(clockNote(cpu) == 60);
    CHECK(clockNote(cpu) == -1);
}

TEST_CASE("keys recorded together are a chord in poly mode, and one step each without it", "[cpu][modern][record][poly]") {
    SECTION("poly") {
        auto cpu = recordingCpu();
        cpu.setChordLoad(true);
        cpu.keyDown(60);
        cpu.keyDown(64);
        cpu.keyDown(67);
        cpu.keyDown(64); // again: once
        CHECK(cpu.step(0).note == 60);
        CHECK(cpu.step(0).chord == std::array<uint8_t, 3>{64, 67, 0});
        cpu.allKeysUp();
        cpu.keyDown(72); // the next key is a step of its own
        CHECK(cpu.step(0).note == 72);
        CHECK(cpu.step(0).chord == std::array<uint8_t, 3>{0, 0, 0});
    }
    SECTION("mono") {
        auto cpu = recordingCpu();
        cpu.keyDown(60);
        cpu.keyDown(64);
        CHECK(cpu.step(0).note == 64);
        CHECK(cpu.step(0).chord == std::array<uint8_t, 3>{0, 0, 0});
    }
}

TEST_CASE("a recorded step plays at the pitch of its key, whatever the key transposition", "[cpu][modern][record]") {
    auto cpu = recordingCpu();
    cpu.setKeyShift(5);
    cpu.keyDown(65);
    cpu.keyUp(65);
    CHECK(cpu.step(0).note == 60); // 65 with the 5 that playing adds
}

TEST_CASE("without REC the keys leave a playing sequence alone, and REC does nothing while it stands", "[cpu][modern][record]") {
    auto cpu = recordingCpu();
    cpu.setRecord(false);
    cpu.keyDown(72);
    cpu.keyUp(72);
    CHECK(cpu.step(0).note == 60);
    CHECK(cpu.note() == 60);

    Cpu standing;
    standing.setRecord(true);
    standing.keyDown(60);
    CHECK(standing.sequenceLength() == 0);
    CHECK(standing.gate()); // the key plays
    CHECK(standing.note() == 60);
}
