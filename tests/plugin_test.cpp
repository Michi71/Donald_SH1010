// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Plugin-level checks: the processor as a host would see it.
#include <algorithm>
#include <functional>
#include <cmath>
#include <limits>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <juce_audio_processors/juce_audio_processors.h>

#include "FactoryPresets.h"
#include "MidiExport.h"
#include "MidiImport.h"
#include "Parameters.h"
#include "PatchImport.h"
#include "PanelComponents.h"
#include "PluginEditor.h"
#include "StepEditor.h"
#include "PluginProcessor.h"

namespace {

void setChoice(DonaldSH1010Processor& p, const char* paramId, int index) {
    auto* parameter = p.apvts.getParameter(paramId);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
}

int choice(DonaldSH1010Processor& p, const char* paramId) { return juce::roundToInt(p.apvts.getRawParameterValue(paramId)->load()); }

// One block with a key pressed at its start and released in its middle.
void tapKey(DonaldSH1010Processor& p, int note) {
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, note), 128);
    p.processBlock(buffer, midi);
}

} // namespace

TEST_CASE("processor reports its name and stereo output", "[plugin]") {
    DonaldSH1010Processor p;
    CHECK(p.getName() == juce::String("Donald SH1010"));
    CHECK(p.getTotalNumOutputChannels() == 2);
    CHECK(p.acceptsMidi());
}

TEST_CASE("processor plays the init sound on both channels", "[plugin]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    p.processBlock(buffer, midi);
    CHECK(buffer.getMagnitude(0, 0, 512) > 0.01f);
    CHECK(buffer.getMagnitude(1, 0, 512) == buffer.getMagnitude(0, 0, 512));
    CHECK(p.gateLamp());
}

TEST_CASE("parameter IDs are unique and every one reaches the panel", "[plugin]") {
    DonaldSH1010Processor p;
    juce::StringArray ids;
    for (auto* parameter : p.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter)) ids.addIfNotAlreadyThere(withId->paramID);
    CHECK(ids.size() == p.getParameters().size());
    CHECK(ids.size() == 135);

    setChoice(p, sh1010plug::id::vcoRange, 5);
    setChoice(p, sh1010plug::id::transpose, 2);
    setChoice(p, sh1010plug::id::gateTrig, 2);
    sh1010::Panel panel;
    sh1010plug::PanelReader(p.apvts).read(panel);
    CHECK(panel.range == sh1010::Range::Feet2);
    CHECK(panel.transpose == 1);
    CHECK(panel.gateTrig == sh1010::Cpu::GateTrig::Lfo);
}

TEST_CASE("a loaded sequence and the key transposition survive a state round trip", "[plugin]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        a.prepareToPlay(48000.0, 256);
        setChoice(a, sh1010plug::id::seqMode, 1);
        for (const int note : {60, 63, 67}) tapKey(a, note);
        setChoice(a, sh1010plug::id::seqMode, 0);
        setChoice(a, sh1010plug::id::vcoRange, 0);
        a.engine().cpu().setKeyShift(5);
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        a.processBlock(buffer, midi);
        CHECK(a.sequenceLength() == 3);
        a.getStateInformation(saved);
    }
    DonaldSH1010Processor b;
    b.prepareToPlay(48000.0, 256);
    b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    b.processBlock(buffer, midi);
    CHECK(choice(b, sh1010plug::id::vcoRange) == 0);
    REQUIRE(b.engine().cpu().sequenceLength() == 3);
    CHECK(b.engine().cpu().step(1).note == 63);
    CHECK(b.engine().cpu().keyShift() == 5);

    // saved again before any audio ran: the sequence is not lost
    DonaldSH1010Processor c;
    c.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    juce::MemoryBlock again;
    c.getStateInformation(again);
    DonaldSH1010Processor d;
    d.prepareToPlay(48000.0, 256);
    d.setStateInformation(again.getData(), static_cast<int>(again.getSize()));
    d.processBlock(buffer, midi);
    CHECK(d.engine().cpu().sequenceLength() == 3);
}

TEST_CASE("the LOAD button goes out when the memory is full, and the data stays", "[plugin]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    setChoice(p, sh1010plug::id::seqMode, 1);
    for (int i = 0; i < sh1010::Cpu::kMaxSteps; ++i) tapKey(p, 60 + i % 12);
    p.syncSequencerButton();
    CHECK(choice(p, sh1010plug::id::seqMode) == 0);
    tapKey(p, 72); // normal playing: nothing is stored
    CHECK(p.sequenceLength() == sh1010::Cpu::kMaxSteps);
    CHECK(p.engine().cpu().step(0).note == 60);
}

TEST_CASE("the pitch wheel, the modulation wheel and the pedal reach the engine", "[plugin]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 1);
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 100);
    p.processBlock(buffer, midi);
    CHECK(p.gateLamp()); // held by the pedal
    midi.clear();
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
    p.processBlock(buffer, midi);
    CHECK_FALSE(p.gateLamp());
}

TEST_CASE("the editor opens with every control in place", "[plugin]") {
    DonaldSH1010Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() > 800);
    CHECK(editor->getHeight() > 400);
    auto& panel = dynamic_cast<DonaldSH1010Editor&>(*editor).panel();
    for (auto* child : panel.getChildren()) CHECK(panel.getLocalBounds().contains(child->getBounds()));
}

TEST_CASE("the window scales the panel as a whole, within its limits and in its proportions", "[plugin][resize]") {
    DonaldSH1010Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> made(p.createEditor());
    auto& editor = dynamic_cast<DonaldSH1010Editor&>(*made);
    auto& panel = editor.panel();
    const auto full = panel.getLocalBounds();

    for (const float scale : {1.0f, 0.5f, 0.75f, 1.5f, 2.0f}) {
        editor.setScale(scale);
        CHECK(editor.scale() == Catch::Approx(scale).margin(0.002));
        CHECK(panel.getLocalBounds() == full); // the layout is not touched
        const auto drawn = panel.getBoundsInParent();
        CHECK(std::abs(drawn.getWidth() - editor.getWidth()) <= 1);
        CHECK(std::abs(drawn.getHeight() - editor.getHeight()) <= 1);
        CHECK(static_cast<double>(editor.getWidth()) / editor.getHeight() == Catch::Approx(static_cast<double>(full.getWidth()) / full.getHeight()).epsilon(0.005));
    }
    editor.setScale(0.1f);
    CHECK(editor.scale() == Catch::Approx(0.5).margin(0.002));
    editor.setScale(9.0f);
    CHECK(editor.scale() == Catch::Approx(2.0).margin(0.002));

    // A host that drags the window: the panel follows the width.
    editor.setSize(full.getWidth() * 5 / 4, full.getHeight() * 5 / 4);
    CHECK(editor.scale() == Catch::Approx(1.25).margin(0.002));
    REQUIRE(editor.getConstrainer() != nullptr);
    CHECK(editor.getConstrainer()->getFixedAspectRatio() == Catch::Approx(static_cast<double>(full.getWidth()) / full.getHeight()));
}

// SH1010_SNAPSHOT=/path/ui.png ./Builds/Tests "[.snapshot]" writes a picture
// of the editor; SH1010_LAYER=0..8 picks the layer of its lower zone,
// SH1010_ABOUT=1 opens the about box, SH1010_LEARN=<parameter id> arms MIDI learn.
TEST_CASE("editor snapshot", "[.snapshot]") {
    DonaldSH1010Processor p;
    { // some steps for the step editor to show
        DonaldSH1010Processor::Sequence sequence;
        const int notes[] = {48, 48, 60, 55, 51, 48, 63, 60, 48, 46, 48, 58};
        sequence.length = 12;
        for (int i = 0; i < 12; ++i) sequence.steps[static_cast<size_t>(i)].note = static_cast<uint8_t>(notes[i]);
        sequence.steps[2].slide = true;
        sequence.steps[3].rest = true;
        sequence.steps[5].tie = true;
        sequence.steps[6].gate = 85;
        sequence.steps[7].velocity = 60;
        sequence.steps[0].chord = {55, 60, 0};
        sequence.steps[8].chord = {53, 58, 62};
        p.setSequence(sequence);
    }
    p.editorLayer.store(juce::SystemStats::getEnvironmentVariable("SH1010_LAYER", "0").getIntValue()); // which layer to show
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    REQUIRE(editor != nullptr);
    if (auto* window = dynamic_cast<DonaldSH1010Editor*>(editor.get())) // SH1010_SCALE=0.5..2 is the size of the window
        window->setScale(juce::SystemStats::getEnvironmentVariable("SH1010_SCALE", "1").getFloatValue());
    if (juce::SystemStats::getEnvironmentVariable("SH1010_ABOUT", "").isNotEmpty()) // with the about box open
        if (auto* panel = dynamic_cast<DonaldSH1010Editor*>(editor.get())) panel->showAbout();
    if (const auto learn = juce::SystemStats::getEnvironmentVariable("SH1010_LEARN", ""); learn.isNotEmpty()) { // with a parameter waiting
        p.midiLearn().learn(learn);
        for (int i = 0; i < 20; ++i) { // until the panel's timer has seen it
            juce::Thread::sleep(10);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
    }
    const juce::File file(juce::SystemStats::getEnvironmentVariable("SH1010_SNAPSHOT", "/tmp/sh1010_editor.png"));
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream stream(file);
    REQUIRE(stream.openedOk());
    CHECK(juce::PNGImageFormat().writeImageToStream(image, stream));
}

TEST_CASE("a patch file of the SH-01A sets the panel", "[plugin][patch]") {
    const juce::String text = "LfoRate\t= 51\nLfoMode\t= 0\nLfoWaveform\t= 3\nVcoModDepth\t= 0\nVcoRange\t= 1\n"
                              "VcoPulseWidth\t= 255\nVcoPwmSource\t= 2\nMixPwmLevel\t= 255\nMixSawLevel\t= 0\n"
                              "MixSubLevel\t= 102\nMixSubType\t= 2\nMixNoiseLevel\t= 0\nVcfCutoff\t= 153\n"
                              "VcfResonance\t= 0\nVcfEnvDepth\t= 0\nVcfModDepth\t= 0\nVcfKeyFollow\t= 0\n"
                              "VcaEnvMode\t= 1\nEnvTrgMode\t= 1\nEnvAttack\t= 0\nEnvDecay\t= 204\nEnvSustain\t= 0\n"
                              "EnvRelease\t= 0\nAsgnMode\t= 2\nBendDepthVco\t= 20\nBendDepthVcf\t= 0\nModDepth\t= 39\n"
                              "PortamentoMode\t= 1\nPortamentoTime\t= 73\nNoiseMode\t= 0\nAsgnChord 2\t= SW=1,SHIFT=-5\n";
    const auto patch = sh1010plug::parseSh01aPatch(text);
    REQUIRE(patch.valid());

    DonaldSH1010Processor processor;
    sh1010plug::applyPatch(patch, processor.apvts);
    const auto value = [&processor](const char* paramId) { return processor.apvts.getRawParameterValue(paramId)->load(); };
    CHECK(value(sh1010plug::id::lfoRate) == Catch::Approx(0.2f));
    CHECK(value(sh1010plug::id::vcfFreq) == Catch::Approx(0.6f));
    CHECK(value(sh1010plug::id::envD) == Catch::Approx(0.8f));
    CHECK(value(sh1010plug::id::mixSub) == Catch::Approx(0.4f));
    CHECK(choice(processor, sh1010plug::id::lfoWave) == 1);   // square
    CHECK(choice(processor, sh1010plug::id::vcoRange) == 1);   // 32'
    CHECK(choice(processor, sh1010plug::id::assignMode) == 2); // poly
    CHECK(choice(processor, sh1010plug::id::pwmMode) == 2);   // LFO
    CHECK(choice(processor, sh1010plug::id::subMode) == 0);   // 1 oct down
    CHECK(choice(processor, sh1010plug::id::vcaMode) == 0);   // ENV
    CHECK(choice(processor, sh1010plug::id::gateTrig) == 1);  // GATE
    CHECK(choice(processor, sh1010plug::id::portaMode) == 0); // 1 is ON
    CHECK(value(sh1010plug::id::chord2) == 1.0f);
    CHECK(value(sh1010plug::id::chordShift2) == -5.0f);

    // A pattern file is no patch, and the other way round.
    const juce::String steps = "END_STEP\t= 2\nSCALE\t= 2\nSTEP 1\t= REST=0 TIE=0 NOTE=38:96\nSTEP 2\t= REST=1 TIE=0\n"
                               "STEP 3\t= REST=0 TIE=1 NOTE=50:96\nSTEP 4\t= REST=0 TIE=0 NOTE=60:96\n";
    CHECK_FALSE(sh1010plug::parseSh01aPatch(steps).valid());
    CHECK_FALSE(sh1010plug::parseSh01aPattern(text).valid());
    const auto pattern = sh1010plug::parseSh01aPattern(steps);
    REQUIRE(pattern.steps.size() == 3); // END_STEP counts from 0
    CHECK(pattern.steps[0].note == 38);
    CHECK(pattern.steps[1].rest);
    CHECK(pattern.steps[2].tie);
    CHECK(pattern.steps[2].note == 50);
    CHECK_FALSE(sh1010plug::parseSh01aPatch("not a patch").valid());
}

TEST_CASE("the memory keeps 64 patches and patterns and travels with the state", "[plugin][memory]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        CHECK(a.getNumPrograms() == 64);
        CHECK(a.getProgramName(9) == "2-2 Square Lead"); // a factory patch
        CHECK(a.getProgramName(60) == "8-5");           // a free slot
        setChoice(a, sh1010plug::id::assignMode, 3);
        setChoice(a, sh1010plug::id::lfoWave, 4);
        a.writePatch(9);
        a.selectPatch(0); // an untouched slot: the defaults
        CHECK(choice(a, sh1010plug::id::assignMode) == 0);
        CHECK(choice(a, sh1010plug::id::lfoWave) == 0);

        DonaldSH1010Processor::Sequence sequence;
        sequence.length = 2;
        sequence.steps[0] = {62, false, false};
        sequence.steps[1] = {65, false, true};
        a.setSequence(sequence);
        a.writePattern(3);
        a.getStateInformation(saved);
    }
    DonaldSH1010Processor b;
    b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    b.setCurrentProgram(9);
    CHECK(b.getCurrentProgram() == 9);
    CHECK(choice(b, sh1010plug::id::assignMode) == 3);
    CHECK(choice(b, sh1010plug::id::lfoWave) == 4);
    b.setSequence({});
    b.selectPattern(3);
    b.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    b.processBlock(buffer, midi);
    CHECK(b.engine().cpu().sequenceLength() == 2);
    CHECK(b.engine().cpu().step(1).note == 65);
    CHECK(b.engine().cpu().step(1).tie);
}

TEST_CASE("program changes and controllers move the panel", "[plugin][midi]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    setChoice(p, sh1010plug::id::subMode, 2);
    p.writePatch(5);
    setChoice(p, sh1010plug::id::subMode, 0);

    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::programChange(1, 5), 0);
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 127), 0); // VCF cutoff
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 80, 127), 0); // assign mode: the last of four
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 71, 64), 0);  // VCF resonance
    p.processBlock(buffer, midi);
    p.applyMidiControls(); // what the timer does
    CHECK(p.getCurrentProgram() == 5);
    CHECK(choice(p, sh1010plug::id::subMode) == 2);
    CHECK(p.apvts.getRawParameterValue(sh1010plug::id::vcfFreq)->load() == Catch::Approx(1.0f));
    CHECK(p.apvts.getRawParameterValue(sh1010plug::id::vcfRes)->load() == Catch::Approx(64.0f / 127.0f));
    CHECK(choice(p, sh1010plug::id::assignMode) == 3);
}

TEST_CASE("a state from before the lower ranges keeps its octave", "[plugin][state]") {
    DonaldSH1010Processor a;
    setChoice(a, sh1010plug::id::vcoRange, 1);
    juce::MemoryBlock saved;
    a.getStateInformation(saved);
    // Take the version mark away, as a state of the first version has none.
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    xml->removeAttribute("stateVersion");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    DonaldSH1010Processor b;
    b.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(choice(b, sh1010plug::id::vcoRange) == 3); // what was 8' is 8'
}

TEST_CASE("the sequencer keeps the velocity of its steps, also through the state", "[plugin][model82]") {
    juce::MemoryBlock saved;
    DonaldSH1010Processor a;
    a.prepareToPlay(48000.0, 256);
    setChoice(a, sh1010plug::id::seqMode, 1);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(40)), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 100);
    midi.addEvent(juce::MidiMessage::noteOn(1, 64, static_cast<juce::uint8>(110)), 150);
    midi.addEvent(juce::MidiMessage::noteOff(1, 64), 200);
    a.processBlock(buffer, midi);
    midi.clear();
    a.processBlock(buffer, midi);
    a.getStateInformation(saved);

    DonaldSH1010Processor b;
    b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    b.processBlock(buffer, midi);
    REQUIRE(b.engine().cpu().sequenceLength() == 2);
    CHECK(b.engine().cpu().step(0).velocity == 40);
    CHECK(b.engine().cpu().step(1).velocity == 110);

    // A state from before the steps had a velocity: four digits a step.
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* sequence = xml->getChildByName("Sequence");
    REQUIRE(sequence != nullptr);
    sequence->setAttribute("steps", "003c0240");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    DonaldSH1010Processor c;
    c.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    c.processBlock(buffer, midi);
    REQUIRE(c.engine().cpu().sequenceLength() == 2);
    CHECK(c.engine().cpu().step(1).note == 64);
    CHECK(c.engine().cpu().step(1).tie);
    CHECK(c.engine().cpu().step(1).velocity == 127);

    // Slide and gate length of a step: eight digits; and the six of the format before.
    for (const auto& [text, slide, gate] : {std::tuple<const char*, bool, int>{"W003c2800" "04407f50", true, 80}, {"V003c28" "02407f", false, 0}}) {
        sequence->setAttribute("steps", text);
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(*xml, block);
        DonaldSH1010Processor d;
        d.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        d.processBlock(buffer, midi);
        REQUIRE(d.engine().cpu().sequenceLength() == 2);
        CHECK(d.engine().cpu().step(0).velocity == 40);
        CHECK(d.engine().cpu().step(1).note == 64);
        CHECK(d.engine().cpu().step(1).slide == slide);
        CHECK(d.engine().cpu().step(1).gate == gate);
        juce::MemoryBlock again;
        d.getStateInformation(again);
        DonaldSH1010Processor e;
        e.setStateInformation(again.getData(), static_cast<int>(again.getSize()));
        e.processBlock(buffer, midi);
        CHECK(e.engine().cpu().step(1).slide == slide);
        CHECK(e.engine().cpu().step(1).gate == gate);
    }
}

TEST_CASE("aftertouch reaches the engine", "[plugin][model82]") {
    const auto level = [](int pressure) {
        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 512);
        p.apvts.getParameter(sh1010plug::id::atToVca)->setValueNotifyingHost(1.0f);
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
        midi.addEvent(juce::MidiMessage::channelPressureChange(1, pressure), 1);
        for (int i = 0; i < 8; ++i) {
            p.processBlock(buffer, midi);
            midi.clear();
        }
        return buffer.getRMSLevel(0, 0, 512);
    };
    CHECK(level(127) > 0.01f);
    CHECK(level(0) < 0.01f * level(127));
}

TEST_CASE("doubling spreads the voice over the two channels and sums for one", "[plugin][model82]") {
    const auto play = [](float doubling, int channels) {
        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 512);
        p.apvts.getParameter(sh1010plug::id::doubling)->setValueNotifyingHost(doubling);
        juce::AudioBuffer<float> buffer(channels, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
        for (int i = 0; i < 20; ++i) {
            p.processBlock(buffer, midi);
            midi.clear();
        }
        return buffer;
    };
    const auto difference = [](const juce::AudioBuffer<float>& buffer) {
        float sum = 0.0f;
        for (int i = 0; i < buffer.getNumSamples(); ++i) sum += std::abs(buffer.getSample(0, i) - buffer.getSample(1, i));
        return sum / static_cast<float>(buffer.getNumSamples());
    };
    CHECK(difference(play(0.0f, 2)) == 0.0f);
    CHECK(difference(play(0.5f, 2)) < 1.0e-6f); // the second voice in the centre
    CHECK(difference(play(1.0f, 2)) > 0.01f);
    const auto mono = play(1.0f, 1);
    CHECK(mono.getRMSLevel(0, 0, 512) > 0.01f);
}

TEST_CASE("the step editor changes the steps while the sequence runs on", "[plugin][modern]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    sh1010plug::StepEditor editor(p);
    CHECK(editor.sequence().length == 0);
    editor.setLength(4);
    editor.setNote(1, 67);
    editor.toggle(1, sh1010plug::StepEditor::Zone::Slide);
    editor.toggle(2, sh1010plug::StepEditor::Zone::Rest);
    editor.setGate(3, 80);
    editor.setVelocity(3, 50);
    editor.setNote(9, 72); // not a step: ignored
    p.processBlock(buffer, midi);
    const auto& cpu = p.engine().cpu();
    REQUIRE(cpu.sequenceLength() == 4);
    CHECK(cpu.step(0).note == 60);
    CHECK(cpu.step(1).note == 67);
    CHECK(cpu.step(1).slide);
    CHECK(cpu.step(2).rest);
    CHECK(cpu.step(3).gate == 80);
    CHECK(cpu.step(3).velocity == 50);
    CHECK(p.playPosition() == -1);

    // Playing: an edit does not send the sequence back to its head.
    setChoice(p, sh1010plug::id::seqMode, 2);
    if (auto* rate = p.apvts.getParameter(sh1010plug::id::lfoRate)) rate->setValueNotifyingHost(0.9f); // a quick clock
    int position = -1;
    for (int block = 0; block < 400 && position < 2; ++block) {
        p.processBlock(buffer, midi);
        position = p.playPosition();
    }
    REQUIRE(position == 2);
    editor.setNote(0, 62);
    p.processBlock(buffer, midi);
    CHECK(cpu.step(0).note == 62);
    CHECK(p.playPosition() == 2);
    editor.refresh();
    CHECK(editor.sequence().steps[0].note == 62);

    editor.setLength(0);
    p.processBlock(buffer, midi);
    CHECK(cpu.sequenceLength() == 0);
}

TEST_CASE("the TEMPO clock steps the sequencer, whatever the LFO does", "[plugin][modern]") {
    const auto stepsInTwoSeconds = [](int source, float tempo, float lfoRate) {
        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 64);
        juce::AudioBuffer<float> buffer(2, 64);
        juce::MidiBuffer midi;
        sh1010plug::StepEditor editor(p);
        editor.setLength(4);
        setChoice(p, sh1010plug::id::clockSource, source);
        setChoice(p, sh1010plug::id::clockDivision, 3); // sixteenths
        if (auto* parameter = p.apvts.getParameter(sh1010plug::id::tempo)) parameter->setValueNotifyingHost(parameter->convertTo0to1(tempo));
        if (auto* parameter = p.apvts.getParameter(sh1010plug::id::lfoRate)) parameter->setValueNotifyingHost(lfoRate);
        setChoice(p, sh1010plug::id::seqMode, 2);
        int steps = 0, last = -1;
        for (int block = 0; block < 1500; ++block) { // two seconds
            p.processBlock(buffer, midi);
            if (const int now = p.playPosition(); now != last) {
                ++steps;
                last = now;
            }
        }
        return steps;
    };
    CHECK(std::abs(stepsInTwoSeconds(2, 150.0f, 0.2f) - 20) <= 1); // ten sixteenths a second
    CHECK(std::abs(stepsInTwoSeconds(2, 150.0f, 0.9f) - 20) <= 1);
    CHECK(std::abs(stepsInTwoSeconds(2, 75.0f, 0.9f) - 10) <= 1);
    CHECK(stepsInTwoSeconds(0, 150.0f, 0.9f) > 30); // the SH-101's way: the LFO is the clock

    DonaldSH1010Processor fresh; // a new instance starts with its own tempo
    CHECK(fresh.apvts.getRawParameterValue(sh1010plug::id::clockSource)->load() == 2.0f);
}

TEST_CASE("a tuning is kept with the state, and the effects make two channels", "[plugin][modern]") {
    DonaldSH1010Processor a;
    CHECK(a.tuningName().isEmpty());
    CHECK_FALSE(a.loadTuning("nothing of the kind", "x"));
    REQUIRE(a.loadTuning("five\n5\n240.\n480.\n720.\n960.\n2/1\n", "five"));
    CHECK(a.tuningName() == "five");
    juce::MemoryBlock saved;
    a.getStateInformation(saved);
    DonaldSH1010Processor b;
    b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(b.tuningName() == "five");
    b.clearTuning();
    b.getStateInformation(saved);
    DonaldSH1010Processor c;
    c.loadTuning("five\n5\n240.\n480.\n720.\n960.\n2/1\n", "five");
    c.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(c.tuningName().isEmpty());

    const auto difference = [](int chorus) {
        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 512);
        setChoice(p, sh1010plug::id::chorus, chorus);
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 57, 1.0f), 0);
        float sum = 0.0f;
        for (int block = 0; block < 60; ++block) {
            p.processBlock(buffer, midi);
            midi.clear();
            for (int i = 0; i < 512; ++i) sum += std::abs(buffer.getSample(0, i) - buffer.getSample(1, i));
        }
        return sum;
    };
    CHECK(difference(0) == 0.0f);
    CHECK(difference(2) > 1.0f);
}

TEST_CASE("every factory patch names parameters of a patch and sounds", "[plugin][memory][factory]") {
    const auto& factory = sh1010plug::factoryPresets();
    REQUIRE(factory.size() == 60);
    for (size_t slot = 0; slot < factory.size(); ++slot) {
        INFO(factory[slot].name);
        for (const auto& [paramId, value] : factory[slot].values) {
            INFO(paramId);
            bool known = false;
            for (const char* patchId : sh1010plug::kPatchParameters) known = known || juce::String(patchId) == paramId;
            CHECK(known);
            DonaldSH1010Processor probe;
            const auto range = probe.apvts.getParameterRange(paramId);
            CHECK(value >= range.start);
            CHECK(value <= range.end);
        }

        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 512);
        p.selectPatch(static_cast<int>(slot));
        CHECK(p.getProgramName(static_cast<int>(slot)).endsWith(factory[slot].name));
        juce::AudioBuffer<float> buffer(2, 512);
        float peak = 0.0f, loudest = 0.0f;
        for (int block = 0; block < 94; ++block) { // a second, the key held: C2
            juce::MidiBuffer midi;
            if (block == 1) midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.8f), 0);
            buffer.clear();
            p.processBlock(buffer, midi);
            peak = juce::jmax(peak, buffer.getMagnitude(0, 512));
            loudest = juce::jmax(loudest, buffer.getRMSLevel(0, 0, 512));
        }
        CAPTURE(peak, loudest);
        if (std::getenv("SH1010_LEVELS") != nullptr) std::printf("%-20s peak %.2f rms %.2f\n", factory[slot].name, static_cast<double>(peak), static_cast<double>(loudest));
        CHECK(std::isfinite(peak));
        CHECK(loudest > 0.01f); // it is heard
        CHECK(peak < 1.0f);     // and stays below full scale

        // A chord of four, struck as hard as can be: below full scale without the limiter's help.
        DonaldSH1010Processor chord;
        chord.prepareToPlay(48000.0, 512);
        chord.selectPatch(static_cast<int>(slot));
        float chordPeak = 0.0f, limited = 1.0f;
        for (int block = 0; block < 150; ++block) {
            juce::MidiBuffer midi;
            if (block == 1)
                for (const int key : {48, 52, 55, 60}) midi.addEvent(juce::MidiMessage::noteOn(1, key, 1.0f), 0);
            buffer.clear();
            chord.processBlock(buffer, midi);
            chordPeak = juce::jmax(chordPeak, buffer.getMagnitude(0, 0, 512), buffer.getMagnitude(1, 0, 512));
            limited = juce::jmin(limited, chord.limiterGain());
        }
        CAPTURE(chordPeak, limited);
        CHECK(chordPeak < 1.0f);
        CHECK(limited > 0.97f); // at most a quarter of a decibel
    }
}

TEST_CASE("a state from before the factory patches gets them in its untouched slots", "[plugin][memory][factory]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        setChoice(a, sh1010plug::id::lfoWave, 4);
        a.writePatch(3); // one slot of the user's own
        a.changeProgramName(3, "");
        a.getStateInformation(saved);
    }
    // Make it an old state: no marker, no names, the other slots at the defaults.
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* memory = xml->getChildByName("Memory");
    REQUIRE(memory != nullptr);
    DonaldSH1010Processor fresh;
    juce::MemoryBlock plain;
    const juce::String initPatch = memory->getStringAttribute("patch0");
    memory->removeAttribute("factory");
    for (int slot = 0; slot < 64; ++slot) {
        memory->removeAttribute("name" + juce::String(slot));
        if (slot != 3) memory->setAttribute("patch" + juce::String(slot), initPatch);
    }
    juce::AudioProcessor::copyXmlToBinary(*xml, plain);

    DonaldSH1010Processor b;
    b.setStateInformation(plain.getData(), static_cast<int>(plain.getSize()));
    CHECK(b.getProgramName(9) == "2-2 Square Lead");
    CHECK(b.getProgramName(3) == "1-4"); // the user's slot is left alone
    b.selectPatch(3);
    CHECK(choice(b, sh1010plug::id::lfoWave) == 4);
    b.selectPatch(1);
    CHECK(choice(b, sh1010plug::id::vcoRange) == 2); // Round Bass
}

TEST_CASE("the editor's wheels reach the synth", "[plugin][modern]") {
    const auto play = [](float bend, float mod) {
        DonaldSH1010Processor p;
        p.prepareToPlay(48000.0, 512);
        p.wheelBend.store(bend);
        p.wheelMod.store(mod);
        juce::AudioBuffer<float> buffer(2, 512);
        std::vector<float> out;
        for (int block = 0; block < 40; ++block) {
            juce::MidiBuffer midi;
            if (block == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
            buffer.clear();
            p.processBlock(buffer, midi);
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + 512);
        }
        return out;
    };
    const auto plain = play(0.0f, 0.0f);
    CHECK(play(0.0f, 0.0f) == plain);
    CHECK(play(1.0f, 0.0f) != plain); // the pitch is bent
    CHECK(play(0.0f, 1.0f) != plain); // the LFO comes in
}

TEST_CASE("KEY TRANSPOSE stays down after a click and comes up once a key has set the transposition", "[plugin][modern]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(2, 512);
    const auto block = [&](int note = -1) {
        juce::MidiBuffer midi;
        if (note >= 0) midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
        buffer.clear();
        p.processBlock(buffer, midi);
        return buffer.getMagnitude(0, 512);
    };
    auto* button = p.apvts.getParameter(sh1010plug::id::keyTranspose);
    button->setValueNotifyingHost(1.0f); // the click
    block();
    block();
    CHECK(button->getValue() > 0.5f); // it waits for its key
    CHECK(block(64) == 0.0f);         // E above the lowest C: not played ...
    CHECK(p.keyShift() == 4);         // ... but taken as the transposition
    p.applyMidiControls();            // the timer
    CHECK(button->getValue() < 0.5f);

    p.clearKeyShift(); // what a click on the lit button does
    block();
    CHECK(p.keyShift() == 0);

    // while loading it is REST: one rest to a click
    setChoice(p, sh1010plug::id::seqMode, 1);
    block();
    button->setValueNotifyingHost(1.0f);
    block();
    p.applyMidiControls();
    CHECK(button->getValue() < 0.5f);
    CHECK(p.sequenceLength() == 1);
}

TEST_CASE("an edit of the steps leaves the key transposition alone", "[plugin][modern]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer none;
    auto* button = p.apvts.getParameter(sh1010plug::id::keyTranspose);
    button->setValueNotifyingHost(1.0f);
    p.processBlock(buffer, none);
    tapKey(p, 65); // F above the lowest C
    button->setValueNotifyingHost(0.0f);
    p.processBlock(buffer, none);
    REQUIRE(p.keyShift() == 5);

    // What the step editor does: it still holds the sequence as it was before the keys set the transposition.
    DonaldSH1010Processor::Sequence edited;
    edited.length = 2;
    edited.steps[0].note = 60;
    edited.steps[1].note = 62;
    edited.keyShift = 0;
    p.editSequence(edited);
    p.processBlock(buffer, none);
    CHECK(p.sequenceLength() == 2);
    CHECK(p.keyShift() == 5);

    // A pattern or a state brings its own transposition, also when an edit follows before the next block.
    edited.keyShift = -3;
    p.setSequence(edited);
    edited.keyShift = 0;
    p.editSequence(edited);
    p.processBlock(buffer, none);
    CHECK(p.keyShift() == -3);
}

TEST_CASE("a state with values that are not numbers leaves the panel and the sound whole", "[plugin][state]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        a.getStateInformation(saved);
    }
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* memory = xml->getChildByName("Memory");
    REQUIRE(memory != nullptr);
    juce::StringArray bad;
    for (int i = 0; i < 200; ++i) bad.add(i % 2 == 0 ? "nan" : "inf");
    memory->setAttribute("patch5", bad.joinIntoString(" "));
    int spoiled = 0;
    for (auto* child : xml->getChildIterator())
        if (child->hasAttribute("id") && child->hasAttribute("value")) {
            child->setAttribute("value", spoiled % 2 == 0 ? "nan" : "-inf");
            ++spoiled;
        }
    REQUIRE(spoiled > 20);
    juce::MemoryBlock broken;
    juce::AudioProcessor::copyXmlToBinary(*xml, broken);

    DonaldSH1010Processor b;
    b.prepareToPlay(48000.0, 512);
    b.setStateInformation(broken.getData(), static_cast<int>(broken.getSize()));
    const auto whole = [&] {
        for (auto* parameter : b.getParameters())
            if (!std::isfinite(parameter->getValue())) return false;
        return true;
    };
    CHECK(whole());
    b.selectPatch(5);
    CHECK(whole());
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.8f), 0);
    float peak = 0.0f;
    bool finite = true;
    for (int block = 0; block < 20; ++block) {
        buffer.clear();
        b.processBlock(buffer, midi);
        midi.clear();
        for (int i = 0; i < 512; ++i) finite = finite && std::isfinite(buffer.getSample(0, i)) && std::isfinite(buffer.getSample(1, i));
        peak = std::max(peak, buffer.getMagnitude(0, 512));
    }
    CHECK(finite);
    CHECK(peak > 0.01f);
}

TEST_CASE("a block longer than the host announced sounds as one of the announced length", "[plugin][modern]") {
    const auto play = [](int announced) {
        DonaldSH1010Processor p;
        setChoice(p, sh1010plug::id::chorus, 1);
        p.apvts.getParameter(sh1010plug::id::delayMix)->setValueNotifyingHost(0.4f);
        p.prepareToPlay(48000.0, announced);
        juce::AudioBuffer<float> buffer(2, 5000);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.8f), 10);
        midi.addEvent(juce::MidiMessage::noteOff(1, 57), 1024); // at the seam of two parts
        midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.8f), 3000);
        midi.addEvent(juce::MidiMessage::noteOff(1, 64), 9000); // beyond the block: taken at its end
        buffer.clear();
        p.processBlock(buffer, midi);
        std::vector<float> out(buffer.getReadPointer(0), buffer.getReadPointer(0) + 5000);
        out.insert(out.end(), buffer.getReadPointer(1), buffer.getReadPointer(1) + 5000);
        juce::MidiBuffer none;
        buffer.clear();
        p.processBlock(buffer, none);
        out.push_back(buffer.getMagnitude(0, 4000, 1000)); // the last note has been let go
        return out;
    };
    const auto whole = play(8192), parts = play(64); // the second one renders in parts of 1024
    REQUIRE(whole.size() == parts.size());
    float most = 0.0f, apart = 0.0f;
    for (size_t i = 0; i < whole.size(); ++i) {
        most = std::max(most, std::abs(whole[i]));
        apart = std::max(apart, std::abs(whole[i] - parts[i]));
    }
    CHECK(most > 0.05f);
    CHECK(apart < 1.0e-3f * most);
}

TEST_CASE("a block without channels or without samples still takes its notes", "[plugin][modern]") {
    for (const bool noChannels : {true, false}) {
        DonaldSH1010Processor p;
        p.apvts.getParameter(sh1010plug::id::envR)->setValueNotifyingHost(0.0f);
        p.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> empty(noChannels ? 0 : 2, noChannels ? 512 : 0), buffer(2, 512);
        const auto level = [&] {
            juce::MidiBuffer none;
            float peak = 0.0f;
            for (int block = 0; block < 8; ++block) {
                buffer.clear();
                p.processBlock(buffer, none);
                peak = std::max(peak, buffer.getMagnitude(0, 512));
            }
            return peak;
        };
        INFO((noChannels ? "no channels" : "no samples"));
        juce::MidiBuffer on, off;
        on.addEvent(juce::MidiMessage::noteOn(1, 57, 0.8f), 0);
        p.processBlock(empty, on);
        CHECK(level() > 0.05f);
        off.addEvent(juce::MidiMessage::noteOff(1, 57), 0);
        p.processBlock(empty, off);
        for (int i = 0; i < 6; ++i) level(); // the release
        CHECK(level() < 1.0e-3f); // no note is left hanging
    }
}

TEST_CASE("a patch comes back from a saved state to the last digit", "[plugin][memory]") {
    const char* ids[] = {sh1010plug::id::vcfFreq, sh1010plug::id::vcfRes, sh1010plug::id::envA, sh1010plug::id::mixSaw, sh1010plug::id::lfoRate};
    const float set[] = {0.123456f, 0.33333334f, 1.0e-5f, 0.87654321f, 0.7071068f};
    juce::MemoryBlock saved;
    std::vector<float> written;
    {
        DonaldSH1010Processor a;
        for (size_t i = 0; i < 5; ++i) a.apvts.getParameter(ids[i])->setValueNotifyingHost(set[i]);
        for (const char* id : ids) written.push_back(a.apvts.getRawParameterValue(id)->load());
        a.writePatch(7);
        a.getStateInformation(saved);
    }
    CHECK(saved.getSize() < 200000); // and the state has not grown fat on digits
    DonaldSH1010Processor b;
    b.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    b.selectPatch(0);
    b.selectPatch(7);
    for (size_t i = 0; i < 5; ++i) {
        INFO(ids[i]);
        CHECK(b.apvts.getRawParameterValue(ids[i])->load() == written[i]);
    }
}

TEST_CASE("the bender springs back when its window closes, and the panel opens a second time", "[plugin][modern]") {
    std::atomic<float> bend{0.6f}, mod{0.6f}; // as held by the mouse
    {
        sh1010plug::Wheel bender(bend, true, "BEND"), wheel(mod, false, "MOD");
    }
    CHECK(bend.load() == 0.0f);
    CHECK(mod.load() == 0.6f); // the modulation wheel stays where it was put

    // The pictures and the typefaces go with the last panel and are there again for the next.
    DonaldSH1010Processor p;
    for (int time = 0; time < 2; ++time) {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
        REQUIRE(editor != nullptr);
        CHECK(sh1010plug::panelFont(12.0f).getTypefacePtr() != nullptr);
        juce::Image picture(juce::Image::ARGB, 200, 100, true, juce::SoftwareImageType()); // the native type on Windows wants a graphics device
        juce::Graphics g(picture);
        editor->paintEntireComponent(g, true);
        CHECK(picture.getPixelAt(100, 20).getAlpha() == 255);
    }
}

TEST_CASE("a pattern file with numbers too long to hold is read without harm", "[plugin][patch]") {
    const juce::String digits = juce::String::repeatedString("9", 40);
    const auto pattern = sh1010plug::parseSh01aPattern("END_STEP\t= " + digits + "\nSTEP 1\t= REST=0 TIE=0 NOTE=" + digits + ":96\nSTEP " + digits + "\t= REST=1 TIE=0\n");
    REQUIRE(pattern.steps.size() == static_cast<size_t>(sh1010::Cpu::kMaxSteps));
    CHECK(pattern.steps[0].note == 127);
    CHECK(pattern.steps[1].rest);
    CHECK_FALSE(sh1010plug::parseSh01aPatch("VCF FREQ\t= " + digits + "\n").valid());
}

TEST_CASE("phaser, flanger and reverb change the sound only when they are switched on", "[plugin][modern]") {
    const auto play = [](int modFx, float reverbMix) {
        DonaldSH1010Processor p;
        setChoice(p, sh1010plug::id::modFx, modFx);
        p.apvts.getParameter(sh1010plug::id::reverbMix)->setValueNotifyingHost(reverbMix);
        p.apvts.getParameter(sh1010plug::id::envR)->setValueNotifyingHost(0.0f);
        p.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buffer(2, 512);
        std::vector<float> out;
        for (int block = 0; block < 120; ++block) {
            juce::MidiBuffer midi;
            if (block == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.8f), 0);
            if (block == 40) midi.addEvent(juce::MidiMessage::noteOff(1, 57), 0);
            buffer.clear();
            p.processBlock(buffer, midi);
            for (int channel = 0; channel < 2; ++channel) out.insert(out.end(), buffer.getReadPointer(channel), buffer.getReadPointer(channel) + 512);
        }
        return out;
    };
    const auto level = [](const std::vector<float>& out, size_t fromBlock) {
        float peak = 0.0f;
        for (size_t i = fromBlock * 1024; i < out.size(); ++i) peak = std::max(peak, std::abs(out[i]));
        return peak;
    };
    const auto plain = play(0, 0.0f);
    CHECK(play(0, 0.0f) == plain);
    CHECK(level(plain, 100) < 1.0e-3f); // the key is up, the voice has died away
    const auto phaser = play(1, 0.0f), flanger = play(2, 0.0f), reverb = play(0, 0.5f);
    CHECK(phaser != plain);
    CHECK(flanger != plain);
    CHECK(flanger != phaser);
    CHECK(level(reverb, 100) > 0.002f); // the room rings on
    for (const auto* out : {&phaser, &flanger, &reverb}) CHECK(level(*out, 0) < 1.0f);
}

TEST_CASE("a patch is renamed, saved as a file, loaded into another slot and set back to the factory's", "[plugin][memory]") {
    DonaldSH1010Processor a;
    a.selectPatch(9);
    a.changeProgramName(9, "  My Lead  ");
    CHECK(a.getProgramName(9) == "2-2 My Lead");
    a.apvts.getParameter(sh1010plug::id::vcfFreq)->setValueNotifyingHost(0.123456f);
    setChoice(a, sh1010plug::id::modFx, 2);
    const float cutoff = a.apvts.getRawParameterValue(sh1010plug::id::vcfFreq)->load();
    const auto text = a.patchFileText(); // the panel, not what the slot holds

    DonaldSH1010Processor b;
    const int revision = b.memoryRevision();
    CHECK_FALSE(b.loadPatchFileText("not a patch", 20));
    CHECK_FALSE(b.loadPatchFileText("<SH1010Patch name=\"x\"><P id=\"nothing\" v=\"1\"/></SH1010Patch>", 20));
    CHECK_FALSE(b.loadPatchFileText(text, 64));
    CHECK(b.memoryRevision() == revision);
    REQUIRE(b.loadPatchFileText(text, 20));
    CHECK(b.currentPatch() == 20);
    CHECK(b.getProgramName(20) == "3-5 My Lead");
    CHECK(b.apvts.getRawParameterValue(sh1010plug::id::vcfFreq)->load() == cutoff);
    CHECK(choice(b, sh1010plug::id::modFx) == 2);
    b.selectPatch(0);
    b.selectPatch(20); // it is in the slot, not only on the panel
    CHECK(choice(b, sh1010plug::id::modFx) == 2);

    // A file with values that are no numbers or out of range leaves the panel whole.
    REQUIRE(b.loadPatchFileText("<SH1010Patch name=\"odd\"><P id=\"vcfFreq\" v=\"nan\"/><P id=\"vcfRes\" v=\"1e9\"/><P id=\"modFx\" v=\"77\"/></SH1010Patch>", 21));
    for (auto* parameter : b.getParameters()) CHECK(std::isfinite(parameter->getValue()));
    CHECK(b.apvts.getRawParameterValue(sh1010plug::id::vcfRes)->load() <= 1.0f);
    CHECK(choice(b, sh1010plug::id::modFx) == 2);

    // Back to the factory: a slot with a factory patch gets its patch and name, another one the defaults.
    a.writePatch(9);
    a.restoreFactoryPatch(9);
    CHECK(a.getProgramName(9) == "2-2 Square Lead");
    CHECK(choice(a, sh1010plug::id::modFx) == 0); // the selected slot sets the panel
    b.restoreFactoryPatches();
    CHECK(b.getProgramName(20) == "3-5 " + juce::String(sh1010plug::factoryPresets()[20].name));
    CHECK(b.getProgramName(60) == "8-5");
}

TEST_CASE("the second oscillator and the matrix reach the engine and are kept with a patch", "[plugin][modern]") {
    DonaldSH1010Processor p;
    p.apvts.getParameter(sh1010plug::id::vco2Level)->setValueNotifyingHost(0.8f);
    setChoice(p, sh1010plug::id::vco2Wave, 2);
    auto* interval = p.apvts.getParameter(sh1010plug::id::vco2Interval);
    interval->setValueNotifyingHost(interval->convertTo0to1(-7.0f));
    auto* fine = p.apvts.getParameter(sh1010plug::id::vco2Fine);
    fine->setValueNotifyingHost(fine->convertTo0to1(-0.25f));
    p.apvts.getParameter(sh1010plug::id::vco2Sync)->setValueNotifyingHost(1.0f);
    setChoice(p, sh1010plug::id::mod3Source, 8);
    setChoice(p, sh1010plug::id::mod3Dest, 6);
    auto* amount = p.apvts.getParameter(sh1010plug::id::mod3Amount);
    amount->setValueNotifyingHost(amount->convertTo0to1(-0.5f));
    p.apvts.getParameter(sh1010plug::id::env3Sustain)->setValueNotifyingHost(0.7f);

    const auto check = [&] {
        sh1010::Panel panel;
        sh1010plug::PanelReader(p.apvts).read(panel);
        CHECK(panel.vco2Level == Catch::Approx(0.8f));
        CHECK(panel.vco2Wave == sh1010::Vco2Wave::Sine);
        CHECK(panel.vco2Interval == -7);
        CHECK(panel.vco2Fine == Catch::Approx(-0.25f).margin(1.0e-5));
        CHECK(panel.vco2Sync);
        CHECK(panel.env3Sustain == Catch::Approx(0.7f));
        CHECK(panel.matrix[2].source == sh1010::ModSource::Key);
        CHECK(panel.matrix[2].dest == sh1010::ModDest::Level);
        CHECK(panel.matrix[2].amount == Catch::Approx(-0.5f).margin(1.0e-5));
        CHECK(panel.matrix[0].source == sh1010::ModSource::Off);
    };
    check();
    p.writePatch(30);
    p.selectPatch(0);
    CHECK(p.apvts.getRawParameterValue(sh1010plug::id::vco2Level)->load() == 0.0f);
    p.selectPatch(30);
    check();
}

TEST_CASE("steps keep their ratchet and chance, and older steps load without them", "[plugin][modern]") {
    DonaldSH1010Processor::Sequence sequence;
    sequence.length = 2;
    sequence.steps[0] = {60, false, true, 100, false, 40, 3, 50};
    sequence.steps[1] = {72, true, false, 127, true, 0, 1, 100};
    const auto text = DonaldSH1010Processor::encodeSteps(sequence);
    const auto back = DonaldSH1010Processor::decodeSteps(text);
    REQUIRE(back.length == 2);
    CHECK(back.steps[0].note == 60);
    CHECK(back.steps[0].tie);
    CHECK(back.steps[0].velocity == 100);
    CHECK(back.steps[0].gate == 40);
    CHECK(back.steps[0].ratchet == 3);
    CHECK(back.steps[0].chance == 50);
    CHECK(back.steps[1].rest);
    CHECK(back.steps[1].slide);
    CHECK(back.steps[1].ratchet == 1);
    CHECK(back.steps[1].chance == 100);

    const auto old = DonaldSH1010Processor::decodeSteps("W023c6428"); // the format before: a tied C4, velocity 100, gate 40
    REQUIRE(old.length == 1);
    CHECK(old.steps[0].note == 60);
    CHECK(old.steps[0].tie);
    CHECK(old.steps[0].gate == 40);
    CHECK(old.steps[0].ratchet == 1);
    CHECK(old.steps[0].chance == 100);
    CHECK(DonaldSH1010Processor::decodeSteps("X003c7f0009ff").steps[0].ratchet == 4); // damaged values are brought into range
    CHECK(DonaldSH1010Processor::decodeSteps("X003c7f0009ff").steps[0].chance == 100);

    DonaldSH1010Processor p;
    setChoice(p, sh1010plug::id::filterType, 3);
    setChoice(p, sh1010plug::id::waveSet, 2);
    p.apvts.getParameter(sh1010plug::id::waveLevel)->setValueNotifyingHost(0.6f);
    auto* octave = p.apvts.getParameter(sh1010plug::id::waveOctave);
    octave->setValueNotifyingHost(octave->convertTo0to1(-2.0f));
    sh1010::Panel panel;
    sh1010plug::PanelReader(p.apvts).read(panel);
    CHECK(panel.filterType == sh1010::FilterType::Notch);
    CHECK(panel.waveSet == sh1010::WaveSet::Hollow);
    CHECK(panel.waveLevel == Catch::Approx(0.6f));
    CHECK(panel.waveOctave == -2);
}

TEST_CASE("a state with the first factory patches only gets the later ones in its untouched slots", "[plugin][memory][factory]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        setChoice(a, sh1010plug::id::lfoWave, 4);
        a.writePatch(40); // one slot of the user's own among the later ones
        a.changeProgramName(40, "");
        a.selectPatch(1);
        setChoice(a, sh1010plug::id::lfoWave, 5);
        a.writePatch(1); // and a factory patch of the first ones, changed
        a.getStateInformation(saved);
    }
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* memory = xml->getChildByName("Memory");
    REQUIRE(memory != nullptr);
    juce::String initPatch;
    {
        DonaldSH1010Processor fresh;
        juce::MemoryBlock block;
        fresh.getStateInformation(block);
        const auto other = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        initPatch = other->getChildByName("Memory")->getStringAttribute("patch63"); // a slot without a factory patch
    }
    memory->setAttribute("factory", 1);
    for (int slot = 32; slot < 64; ++slot) {
        memory->removeAttribute("name" + juce::String(slot));
        if (slot != 40) memory->setAttribute("patch" + juce::String(slot), initPatch);
    }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);

    DonaldSH1010Processor b;
    b.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(b.getProgramName(32) == "5-1 Sync Lead");
    CHECK(b.getProgramName(55) == "7-8 Aftertouch Lead");
    CHECK(b.getProgramName(40) == "6-1"); // the user's slot is left alone
    b.selectPatch(40);
    CHECK(choice(b, sh1010plug::id::lfoWave) == 4);
    b.selectPatch(1);
    CHECK(choice(b, sh1010plug::id::lfoWave) == 5); // and so is what they made of an earlier one
    b.selectPatch(32);
    CHECK(b.apvts.getRawParameterValue(sh1010plug::id::vco2Sync)->load() > 0.5f);
}

TEST_CASE("a state brings a switch back that a host left between its two positions", "[plugin][state]") {
    // A host may set any value from 0 to 1; a switch then reads as off while it holds, say, 0.36.
    DonaldSH1010Processor p;
    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    for (const char* paramId : {sh1010plug::id::vco2Sync, sh1010plug::id::filterEnv, sh1010plug::id::lfoInvert}) {
        auto* parameter = p.apvts.getParameter(paramId);
        parameter->setValueNotifyingHost(0.36f);
        CHECK(parameter->getValue() == Catch::Approx(0.36f));
    }
    p.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (const char* paramId : {sh1010plug::id::vco2Sync, sh1010plug::id::filterEnv, sh1010plug::id::lfoInvert}) CHECK(p.apvts.getParameter(paramId)->getValue() == 0.0f);
}

TEST_CASE("MIDI learn: the next controller moves the armed parameter, and the state keeps it", "[plugin][midilearn]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 512);
    auto& learn = p.midiLearn();
    const auto send = [&](int cc, int value) {
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, cc, value), 0);
        buffer.clear();
        p.processBlock(buffer, midi);
        learn.apply(); // what the processor's timer does
    };
    const auto cutoff = [&] { return p.apvts.getRawParameterValue(sh1010plug::id::vcfFreq)->load(); };
    const float before = cutoff();
    send(74, 127); // nothing armed, nothing assigned
    CHECK(cutoff() == before);
    CHECK_FALSE(learn.any());

    learn.learn(sh1010plug::id::vcfFreq);
    CHECK(learn.learning() == sh1010plug::id::vcfFreq);
    send(64, 127); // the sustain pedal cannot be learned
    CHECK(learn.learning() == sh1010plug::id::vcfFreq);
    send(74, 127);
    CHECK(learn.learning().isEmpty());
    CHECK(learn.controllerOf(sh1010plug::id::vcfFreq) == 74);
    send(74, 0);
    CHECK(cutoff() == Catch::Approx(0.0f));
    send(74, 127);
    CHECK(cutoff() == Catch::Approx(1.0f));

    // a switch is moved too: on from the middle of the controller's range
    learn.learn(sh1010plug::id::vco2Sync);
    send(20, 127);
    CHECK(p.apvts.getRawParameterValue(sh1010plug::id::vco2Sync)->load() > 0.5f);
    send(20, 0);
    CHECK(p.apvts.getRawParameterValue(sh1010plug::id::vco2Sync)->load() < 0.5f);

    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    DonaldSH1010Processor q;
    q.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(q.midiLearn().controllerOf(sh1010plug::id::vcfFreq) == 74);
    CHECK(q.midiLearn().controllerOf(sh1010plug::id::vco2Sync) == 20);

    learn.clearAll();
    CHECK_FALSE(learn.any());
    juce::MemoryBlock cleared;
    p.getStateInformation(cleared);
    q.setStateInformation(cleared.getData(), static_cast<int>(cleared.getSize()));
    CHECK_FALSE(q.midiLearn().any());
}

TEST_CASE("every control of the panel names a parameter for the MIDI learn menu, and the about box opens", "[plugin][midilearn]") {
    DonaldSH1010Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    auto* panel = dynamic_cast<DonaldSH1010Editor*>(editor.get());
    REQUIRE(panel != nullptr);
    int named = 0;
    const std::function<void(juce::Component&)> walk = [&](juce::Component& component) {
        if (const auto id = component.getComponentID(); id.isNotEmpty() && p.apvts.getParameter(id) != nullptr) ++named;
        for (auto* child : component.getChildren()) walk(*child);
    };
    walk(panel->panel());
    CHECK(named > 100);

    CHECK_FALSE(panel->aboutShowing());
    panel->showAbout();
    CHECK(panel->aboutShowing());
}

TEST_CASE("the chords of the steps are kept with the state, and a sequence without them is written as before", "[plugin][sequencer][poly]") {
    DonaldSH1010Processor::Sequence sequence;
    sequence.length = 3;
    sequence.steps[0] = {60, false, true, 100, false, 40, 3, 50};
    sequence.steps[1] = {72, true, false, 127, true, 0, 1, 100};
    sequence.steps[2].note = 48;
    const auto plain = DonaldSH1010Processor::encodeSteps(sequence);
    CHECK(plain.startsWithChar('X')); // what 0.2.0 and before read
    CHECK(plain.length() == 1 + 3 * 12);

    sequence.steps[0].chord = {64, 67, 0};
    sequence.steps[2].chord = {55, 60, 64};
    const auto text = DonaldSH1010Processor::encodeSteps(sequence);
    CHECK(text.startsWithChar('Y'));
    const auto back = DonaldSH1010Processor::decodeSteps(text);
    REQUIRE(back.length == 3);
    CHECK(back.steps[0].note == 60);
    CHECK(back.steps[0].tie);
    CHECK(back.steps[0].gate == 40);
    CHECK(back.steps[0].ratchet == 3);
    CHECK(back.steps[0].chance == 50);
    CHECK(back.steps[0].chord == std::array<uint8_t, 3>{64, 67, 0});
    CHECK(back.steps[1].rest);
    CHECK(back.steps[1].chord == std::array<uint8_t, 3>{0, 0, 0});
    CHECK(back.steps[2].chord == std::array<uint8_t, 3>{55, 60, 64});
    CHECK(DonaldSH1010Processor::decodeSteps(plain).steps[2].chord == std::array<uint8_t, 3>{0, 0, 0});

    // through a whole state
    DonaldSH1010Processor p;
    p.setSequence(sequence);
    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    DonaldSH1010Processor q;
    q.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(q.sequence().length == 3);
    CHECK(q.sequence().steps[0].chord == std::array<uint8_t, 3>{64, 67, 0});
    CHECK(q.sequence().steps[2].chord == std::array<uint8_t, 3>{55, 60, 64});
}

TEST_CASE("a pattern step with several notes is read as a chord", "[plugin][patch][poly]") {
    const auto pattern = sh1010plug::parseSh01aPattern("END_STEP\t= 1\nSTEP 1\t= REST=0 TIE=0 NOTE=48:96 NOTE=55:90 NOTE=60:80 NOTE=64:80 NOTE=67:80\n"
                                                       "STEP 2\t= REST=0 TIE=0 NOTE=50:96\n");
    REQUIRE(pattern.steps.size() == 2);
    CHECK(pattern.steps[0].note == 48);
    CHECK(pattern.steps[0].chord == std::array<uint8_t, 3>{55, 60, 64}); // four notes to a step
    CHECK(pattern.steps[1].note == 50);
    CHECK(pattern.steps[1].chord == std::array<uint8_t, 3>{0, 0, 0});
}

TEST_CASE("the step editor sets the chord of a step", "[plugin][sequencer][poly]") {
    DonaldSH1010Processor p;
    DonaldSH1010Processor::Sequence sequence;
    sequence.length = 2;
    sequence.steps[0].note = 60;
    sequence.steps[1].note = 62;
    p.setSequence(sequence);
    sh1010plug::StepEditor editor(p);
    editor.addChordNote(0, 64);
    editor.addChordNote(0, 67);
    editor.addChordNote(0, 64); // there already
    editor.addChordNote(0, 60); // the step's own note
    CHECK(p.sequence().steps[0].chord == std::array<uint8_t, 3>{64, 67, 0});
    editor.addChordNote(0, 72);
    editor.addChordNote(0, 76); // full
    CHECK(p.sequence().steps[0].chord == std::array<uint8_t, 3>{64, 67, 72});
    editor.setNote(0, 62); // the chord moves with its note
    CHECK(p.sequence().steps[0].note == 62);
    CHECK(p.sequence().steps[0].chord == std::array<uint8_t, 3>{66, 69, 74});
    editor.removeChordNote(0, 66);
    CHECK(p.sequence().steps[0].chord == std::array<uint8_t, 3>{69, 74, 0});
    editor.clearChord(0);
    CHECK(p.sequence().steps[0].chord == std::array<uint8_t, 3>{0, 0, 0});
    CHECK(p.sequence().steps[1].note == 62);
}

TEST_CASE("the plugin plays a chord step in poly mode and loads one from keys held together", "[plugin][sequencer][poly]") {
    DonaldSH1010Processor p;
    p.setPlayConfigDetails(0, 2, 48000.0, 256);
    p.prepareToPlay(48000.0, 256);
    const auto set = [&](const char* id, float value) {
        auto* parameter = p.apvts.getParameter(id);
        REQUIRE(parameter != nullptr);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    const auto run = [&](int blocks, const juce::MidiBuffer& first = {}) {
        float loudest = 0.0f;
        for (int i = 0; i < blocks; ++i) {
            juce::AudioBuffer<float> buffer(2, 256);
            buffer.clear();
            juce::MidiBuffer midi;
            if (i == 0) midi = first;
            p.processBlock(buffer, midi);
            loudest = std::max(loudest, buffer.getMagnitude(0, 256));
        }
        return loudest;
    };
    set(sh1010plug::id::assignMode, 2.0f); // poly
    run(4);
    // LOAD, three keys together, then one alone
    set(sh1010plug::id::seqMode, 1.0f);
    run(4);
    juce::MidiBuffer chord;
    for (const int note : {57, 61, 64}) chord.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
    run(8, chord);
    juce::MidiBuffer release;
    for (const int note : {57, 61, 64}) release.addEvent(juce::MidiMessage::noteOff(1, note), 0);
    run(8, release);
    juce::MidiBuffer single;
    single.addEvent(juce::MidiMessage::noteOn(1, 59, 0.8f), 0);
    single.addEvent(juce::MidiMessage::noteOff(1, 59), 100);
    run(8, single);
    set(sh1010plug::id::seqMode, 0.0f);
    run(8);
    const auto loaded = p.sequence();
    REQUIRE(loaded.length == 2);
    CHECK(loaded.steps[0].note == 57);
    CHECK(loaded.steps[0].chord == std::array<uint8_t, 3>{61, 64, 0});
    CHECK(loaded.steps[1].note == 59);
    run(800); // let it ring out
    CHECK(run(8) < 0.001f);
    set(sh1010plug::id::seqMode, 2.0f); // PLAY
    CHECK(run(800) > 0.01f); // more than four seconds: the sequence sounds in poly mode
}

TEST_CASE("the factory patterns play chords in their patches and stay below full scale", "[plugin][memory][factory][poly]") {
    const auto& patterns = sh1010plug::factoryPatterns();
    REQUIRE(patterns.size() == 4);
    for (const auto& pattern : patterns) {
        INFO("slot " << pattern.slot);
        REQUIRE(static_cast<size_t>(pattern.slot) < sh1010plug::factoryPresets().size());
        CHECK(pattern.steps.size() == 16);
        int chords = 0;
        for (const auto& step : pattern.steps) chords += step.chord[0] != 0 ? 1 : 0;
        CHECK(chords >= 4);

        DonaldSH1010Processor p;
        p.setPlayConfigDetails(0, 2, 48000.0, 512);
        p.prepareToPlay(48000.0, 512);
        p.selectPatch(pattern.slot);
        p.selectPattern(pattern.slot);
        CHECK(p.sequence().length == 16);
        CHECK(choice(p, sh1010plug::id::assignMode) == 2); // poly
        juce::AudioBuffer<float> buffer(2, 512);
        for (int block = 0; block < 10; ++block) { // the panel settles on the patch before PLAY is pressed
            juce::MidiBuffer midi;
            buffer.clear();
            p.processBlock(buffer, midi);
        }
        setChoice(p, sh1010plug::id::seqMode, 2); // PLAY
        float peak = 0.0f, loudest = 0.0f;
        for (int block = 0; block < 94 * 12; ++block) { // twelve seconds: the pattern more than once at any tempo
            juce::MidiBuffer midi;
            buffer.clear();
            p.processBlock(buffer, midi);
            peak = juce::jmax(peak, buffer.getMagnitude(0, 512));
            loudest = juce::jmax(loudest, buffer.getRMSLevel(0, 0, 512));
        }
        if (std::getenv("SH1010_LEVELS") != nullptr) std::printf("pattern %d peak %.2f rms %.2f\n", pattern.slot, static_cast<double>(peak), static_cast<double>(loudest));
        CHECK(std::isfinite(peak));
        CHECK(loudest > 0.01f);
        CHECK(peak < 1.0f);
    }
}

TEST_CASE("a state of 0.3.0 gets the patches and patterns of bank 8 in its untouched slots", "[plugin][memory][factory][poly]") {
    juce::MemoryBlock saved;
    {
        DonaldSH1010Processor a;
        setChoice(a, sh1010plug::id::lfoWave, 4);
        a.writePatch(57); // a slot of the user's own, and a pattern of theirs
        DonaldSH1010Processor::Sequence own;
        own.length = 1;
        own.steps[0].note = 71;
        a.setSequence(own);
        a.writePattern(58);
        a.getStateInformation(saved);
    }
    // Make it a state of 0.3.0: marker 2, the slots of bank 8 as they were then (defaults, no names, no patterns).
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* memory = xml->getChildByName("Memory");
    REQUIRE(memory != nullptr);
    memory->setAttribute("factory", 2);
    const juce::String empty = memory->getStringAttribute("patch60");
    for (const int slot : {56, 58, 59}) {
        memory->removeAttribute("name" + juce::String(slot));
        memory->setAttribute("patch" + juce::String(slot), empty);
    }
    for (const int slot : {56, 57, 59}) memory->removeAttribute("pattern" + juce::String(slot));
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);

    DonaldSH1010Processor b;
    b.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(b.getProgramName(56) == "8-1 Chord Stream");
    CHECK(b.getProgramName(59) == "8-4 Stab Machine");
    b.selectPatch(57); // the user's own stays
    CHECK(choice(b, sh1010plug::id::lfoWave) == 4);
    b.selectPattern(56);
    CHECK(b.sequence().length == 16);
    CHECK(b.sequence().steps[0].chord == std::array<uint8_t, 3>{57, 60, 65});
    b.selectPattern(58); // and their pattern
    CHECK(b.sequence().length == 1);
    CHECK(b.sequence().steps[0].note == 71);
    CHECK(b.getProgramName(9) == "2-2 Square Lead");
}

// ---- the sequence as a MIDI file

namespace {

struct ExportedNote {
    int key, on, off, velocity;
    bool operator==(const ExportedNote& other) const { return key == other.key && on == other.on && off == other.off && velocity == other.velocity; }
};

std::vector<ExportedNote> exportedNotes(const juce::MidiMessageSequence& midi) {
    std::vector<ExportedNote> notes;
    for (const auto* event : midi)
        if (event->message.isNoteOn()) {
            REQUIRE(event->noteOffObject != nullptr); // every note ends
            notes.push_back({event->message.getNoteNumber(), juce::roundToInt(event->message.getTimeStamp()),
                             juce::roundToInt(event->noteOffObject->message.getTimeStamp()), event->message.getVelocity()});
        }
    return notes;
}

DonaldSH1010Processor::Sequence sequenceOf(std::initializer_list<int> keys) {
    DonaldSH1010Processor::Sequence sequence;
    for (const int key : keys) sequence.steps[static_cast<size_t>(sequence.length++)].note = static_cast<uint8_t>(key);
    return sequence;
}

} // namespace

TEST_CASE("the sequence is written as MIDI notes: a step a sixteenth, the gate its length", "[plugin][midiexport]") {
    auto sequence = sequenceOf({60, 62, 64, 65});
    sequence.steps[1].velocity = 50;
    sequence.steps[2].gate = 100; // up to the next step
    sequence.steps[3].gate = 25;
    const sh1010plug::MidiExportSettings settings;
    CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) ==
          std::vector<ExportedNote>{{60, 0, 60, 127}, {62, 120, 180, 50}, {64, 240, 360, 127}, {65, 360, 390, 127}});

    SECTION("the clock's STEP and the panel's GATE set the grid and the length") {
        sh1010plug::MidiExportSettings eighths;
        eighths.stepsPerBeat = 2.0;
        eighths.gateLength = 0.75;
        const auto notes = exportedNotes(sh1010plug::sequenceToMidi(sequence, eighths));
        CHECK(notes[0] == ExportedNote{60, 0, 180, 127});
        CHECK(notes[1] == ExportedNote{62, 240, 420, 50});
        CHECK(notes[3] == ExportedNote{65, 720, 780, 127}); // its own gate
    }
    SECTION("the key transposition moves the notes") {
        sequence.keyShift = -5;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings))[0].key == 55);
    }
    SECTION("the shuffle delays every second step and shortens it") {
        sh1010plug::MidiExportSettings shuffled;
        shuffled.shuffle = 1.0;
        const auto notes = exportedNotes(sh1010plug::sequenceToMidi(sequence, shuffled));
        CHECK(notes[0] == ExportedNote{60, 0, 60, 127});
        CHECK(notes[1] == ExportedNote{62, 180, 210, 50});
        CHECK(notes[3] == ExportedNote{65, 420, 435, 127});
    }
    SECTION("an empty sequencer has no notes") {
        sequence.length = 0;
        CHECK(sh1010plug::sequenceToMidi(sequence, settings).getNumEvents() == 0);
    }
}

TEST_CASE("rests, ties, slides and repeats are written as they sound", "[plugin][midiexport]") {
    const sh1010plug::MidiExportSettings settings;

    SECTION("a rest is silent, and a tie on the same key is one long note") {
        auto sequence = sequenceOf({60, 60, 60, 62, 64});
        sequence.steps[1].tie = true;
        sequence.steps[2].rest = true;
        sequence.steps[4].rest = true;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) == std::vector<ExportedNote>{{60, 0, 180, 127}, {62, 360, 420, 127}});
    }
    SECTION("a slide to another key overlaps it: legato") {
        auto sequence = sequenceOf({60, 64, 67});
        sequence.steps[1].slide = true;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) ==
              std::vector<ExportedNote>{{60, 0, 135, 127}, {64, 120, 180, 127}, {67, 240, 300, 127}});
    }
    SECTION("a tie after a rest begins a note of its own") {
        auto sequence = sequenceOf({60, 62});
        sequence.steps[0].rest = true;
        sequence.steps[1].tie = true;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) == std::vector<ExportedNote>{{62, 120, 180, 127}});
    }
    SECTION("the last step tied to the first sounds to the end of the pass") {
        auto sequence = sequenceOf({60, 62});
        sequence.steps[0].tie = true;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) == std::vector<ExportedNote>{{60, 0, 60, 127}, {62, 120, 240, 127}});
    }
    SECTION("a step that repeats is as many notes, the last of them tied on") {
        auto sequence = sequenceOf({60, 60, 72});
        sequence.steps[0].ratchet = 3;
        sequence.steps[1].ratchet = 2;
        sequence.steps[2].tie = true;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) ==
              std::vector<ExportedNote>{{60, 0, 20, 127}, {60, 40, 60, 127}, {60, 80, 100, 127}, {60, 120, 150, 127}, {60, 180, 255, 127}, {72, 240, 300, 127}});
    }
    SECTION("a step with a chance sounds") {
        auto sequence = sequenceOf({60});
        sequence.steps[0].chance = 10;
        CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)).size() == 1);
    }
}

TEST_CASE("the chords of the steps are written in poly mode", "[plugin][midiexport][poly]") {
    auto sequence = sequenceOf({60, 60, 62});
    sequence.steps[0].chord = {64, 67, 0};
    sequence.steps[1].chord = {64, 69, 0};
    sequence.steps[1].tie = true;
    sh1010plug::MidiExportSettings settings;
    CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)).size() == 2); // mono: the notes alone

    settings.chords = true;
    // 60 and 64 go on through the tie, 67 gives way to 69.
    CHECK(exportedNotes(sh1010plug::sequenceToMidi(sequence, settings)) ==
          std::vector<ExportedNote>{{60, 0, 180, 127}, {64, 0, 180, 127}, {67, 0, 135, 127}, {69, 120, 180, 127}, {62, 240, 300, 127}});
}

TEST_CASE("the MIDI file is as long as the sequence and is read back as it was written", "[plugin][midiexport]") {
    auto sequence = sequenceOf({48, 60, 55});
    sh1010plug::MidiExportSettings settings;
    settings.tempo = 125.0;
    settings.name = "SH1010 1-1";
    const auto file = juce::File::createTempFile(".mid");
    REQUIRE(sh1010plug::writeSequenceMidiFile(sequence, settings, file));

    juce::MidiFile read;
    {
        juce::FileInputStream stream(file);
        REQUIRE(stream.openedOk());
        REQUIRE(read.readFrom(stream));
    }
    file.deleteFile();
    CHECK(read.getTimeFormat() == sh1010plug::kMidiExportTicksPerBeat);
    REQUIRE(read.getNumTracks() == 1);
    const auto& track = *read.getTrack(0);
    CHECK(exportedNotes(track) == std::vector<ExportedNote>{{48, 0, 60, 127}, {60, 120, 180, 127}, {55, 240, 300, 127}});
    CHECK(track.getEndTime() == 360.0); // the last step's rest belongs to it
    juce::MidiMessageSequence tempos;
    read.findAllTempoEvents(tempos);
    REQUIRE(tempos.getNumEvents() == 1);
    CHECK(60.0 / tempos.getEventPointer(0)->message.getTempoSecondsPerQuarterNote() == Catch::Approx(125.0));
    bool named = false;
    for (const auto* event : track) named = named || (event->message.isTrackNameEvent() && event->message.getTextFromTextMetaEvent() == "SH1010 1-1");
    CHECK(named);

    sequence.length = 0;
    CHECK_FALSE(sh1010plug::writeSequenceMidiFile(sequence, settings, file));
    CHECK_FALSE(file.existsAsFile());
}

TEST_CASE("the step editor writes the file the host is given, as the panel stands", "[plugin][midiexport]") {
    DonaldSH1010Processor p;
    sh1010plug::StepEditor editor(p);
    CHECK(editor.writeTemporaryMidiFile() == juce::File()); // nothing to drag

    editor.setLength(2);
    editor.setNote(0, 60);
    editor.addChordNote(0, 67);
    editor.setNote(1, 62);
    setChoice(p, sh1010plug::id::clockSource, 1); // the host's clock
    setChoice(p, sh1010plug::id::clockDivision, 1); // eighths
    auto settings = sh1010plug::midiExportSettings(p);
    CHECK(settings.stepsPerBeat == 2.0);
    CHECK(settings.gateLength == Catch::Approx(0.5));
    CHECK(settings.tempo == 0.0); // the host's own
    CHECK_FALSE(settings.chords);
    CHECK(settings.name.startsWith("SH1010 "));

    setChoice(p, sh1010plug::id::assignMode, 2); // poly
    setChoice(p, sh1010plug::id::clockSource, 2);
    settings = sh1010plug::midiExportSettings(p);
    CHECK(settings.chords);
    CHECK(settings.tempo == Catch::Approx(120.0));
    setChoice(p, sh1010plug::id::clockSource, 0); // by the LFO: sixteenths
    CHECK(sh1010plug::midiExportSettings(p).stepsPerBeat == 4.0);

    const auto file = editor.writeTemporaryMidiFile();
    REQUIRE(file.existsAsFile());
    CHECK(file.hasFileExtension("mid"));
    juce::MidiFile read;
    juce::FileInputStream stream(file);
    REQUIRE(read.readFrom(stream));
    CHECK(exportedNotes(*read.getTrack(0)).size() == 3);
    file.deleteFile();
}

// ---- a MIDI file laid on the steps

namespace {

// The steps as a text, for a failed comparison to show them.
std::string stepsText(const DonaldSH1010Processor::Sequence& sequence) {
    std::string text = std::to_string(sequence.length) + " steps, key " + std::to_string(sequence.keyShift) + ":";
    for (int i = 0; i < sequence.length; ++i) {
        const auto& step = sequence.steps[static_cast<size_t>(i)];
        if (step.rest) {
            text += " -";
            continue;
        }
        text += " " + std::to_string(step.note);
        for (const auto note : step.chord)
            if (note != 0) text += "+" + std::to_string(note);
        text += "v" + std::to_string(step.velocity) + "g" + std::to_string(step.gate);
        if (step.tie) text += "T";
        if (step.slide) text += "S";
        if (step.ratchet > 1) text += "x" + std::to_string(step.ratchet);
    }
    return text;
}

// Written and read again.
std::string roundTrip(const DonaldSH1010Processor::Sequence& sequence, const sh1010plug::MidiExportSettings& written) {
    sh1010plug::MidiImportSettings read;
    read.stepsPerBeat = written.stepsPerBeat;
    read.gateLength = written.gateLength;
    read.shuffle = written.shuffle;
    const auto back = sh1010plug::midiToSequence(sh1010plug::sequenceToMidiFile(sequence, written), read);
    REQUIRE(back.has_value());
    return stepsText(*back);
}

juce::MidiFile fileOf(std::initializer_list<ExportedNote> notes, int ticksPerBeat = 480, int end = 0) {
    juce::MidiMessageSequence conductor, track;
    conductor.addEvent(juce::MidiMessage::tempoMetaEvent(500000), 0.0);
    for (const auto& note : notes) {
        track.addEvent(juce::MidiMessage::noteOn(3, note.key, static_cast<juce::uint8>(note.velocity)), note.on);
        track.addEvent(juce::MidiMessage::noteOff(3, note.key), note.off);
    }
    if (end > 0) track.addEvent(juce::MidiMessage::endOfTrack(), end);
    track.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote(ticksPerBeat);
    file.addTrack(conductor); // a track without notes comes first, as the hosts write it
    file.addTrack(track);
    return file;
}

} // namespace

TEST_CASE("what the MIDI export writes is read back as the steps it came from", "[plugin][midiimport]") {
    sh1010plug::MidiExportSettings settings;

    SECTION("notes, velocities, gates and the rests at the end") {
        auto sequence = sequenceOf({60, 62, 64, 65, 60, 60});
        sequence.steps[1].velocity = 50;
        sequence.steps[2].gate = 100;
        sequence.steps[3].gate = 25;
        sequence.steps[4].rest = true;
        sequence.steps[5].rest = true;
        CHECK(roundTrip(sequence, settings) == stepsText(sequence));
    }
    SECTION("ties and slides") {
        auto sequence = sequenceOf({60, 60, 60, 64, 67, 67});
        sequence.steps[1].tie = true;
        sequence.steps[2].tie = true;
        sequence.steps[2].gate = 80;
        sequence.steps[4].slide = true;
        sequence.steps[5].rest = true;
        CHECK(roundTrip(sequence, settings) == stepsText(sequence));
    }
    SECTION("a tie to another key comes back as a slide") {
        auto sequence = sequenceOf({60, 64});
        sequence.steps[1].tie = true;
        auto slid = sequence;
        slid.steps[1].tie = false;
        slid.steps[1].slide = true;
        CHECK(roundTrip(sequence, settings) == stepsText(slid));
    }
    SECTION("steps that repeat") {
        auto sequence = sequenceOf({60, 62, 64, 65});
        sequence.steps[0].ratchet = 2;
        sequence.steps[1].ratchet = 3;
        sequence.steps[2].ratchet = 4;
        sequence.steps[2].gate = 80;
        CHECK(roundTrip(sequence, settings) == stepsText(sequence));
    }
    SECTION("chords, tied on") {
        auto sequence = sequenceOf({60, 60, 62});
        sequence.steps[0].chord = {64, 67, 0};
        sequence.steps[1].chord = {64, 69, 0};
        sequence.steps[1].tie = true;
        sequence.steps[2].chord = {65, 69, 72};
        settings.chords = true;
        CHECK(roundTrip(sequence, settings) == stepsText(sequence));
    }
    SECTION("another grid, another gate, shuffled") {
        auto sequence = sequenceOf({48, 60, 48, 63, 55});
        sequence.steps[3].gate = 30;
        settings.stepsPerBeat = 3.0;
        settings.gateLength = 0.7;
        settings.shuffle = 0.6;
        CHECK(roundTrip(sequence, settings) == stepsText(sequence));
    }
    SECTION("the key transposition is in the notes") {
        auto sequence = sequenceOf({60, 62});
        sequence.keyShift = 3;
        CHECK(roundTrip(sequence, settings) == stepsText(sequenceOf({63, 65})));
    }
}

TEST_CASE("a MIDI file of a host is laid on the steps", "[plugin][midiimport]") {
    const sh1010plug::MidiImportSettings settings;

    SECTION("notes a little off the grid, at another resolution, with a rest and a long note") {
        // 960 to the beat: a step is 240. The third step is empty, the fourth sounds for three.
        const auto read = sh1010plug::midiToSequence(fileOf({{60, 6, 120, 100}, {63, 232, 350, 90}, {67, 725, 1400, 80}}, 960, 1920), settings);
        REQUIRE(read.has_value());
        CHECK(stepsText(*read) == "8 steps, key 0: 60v100g0 63v90g46 - 67v80g0 67v80g0T 67v80g83T - -");
    }
    SECTION("without an end of its own the sequence ends with its last note") {
        const auto read = sh1010plug::midiToSequence(fileOf({{60, 0, 60, 100}, {62, 240, 300, 100}}), settings);
        REQUIRE(read.has_value());
        CHECK(read->length == 3);
    }
    SECTION("eighths on a grid of sixteenths leave every second step empty") {
        const auto read = sh1010plug::midiToSequence(fileOf({{60, 0, 240, 100}, {62, 240, 480, 100}}), settings);
        REQUIRE(read.has_value());
        CHECK(stepsText(*read) == "4 steps, key 0: 60v100g0 60v100g100T 62v100g0 62v100g100T");
    }
    SECTION("more keys than a step holds: the lowest four") {
        const auto read = sh1010plug::midiToSequence(fileOf({{72, 0, 60, 100}, {60, 0, 60, 90}, {64, 0, 60, 100}, {67, 0, 60, 100}, {76, 0, 60, 100}}), settings);
        REQUIRE(read.has_value());
        CHECK(stepsText(*read) == "1 steps, key 0: 60+64+67+72v90g0");
    }
    SECTION("more steps than the sequencer holds: the first hundred") {
        juce::MidiMessageSequence track;
        for (int i = 0; i < 150; ++i) {
            track.addEvent(juce::MidiMessage::noteOn(1, 48 + i % 12, static_cast<juce::uint8>(100)), i * 120.0);
            track.addEvent(juce::MidiMessage::noteOff(1, 48 + i % 12), i * 120.0 + 60.0);
        }
        track.updateMatchedPairs();
        juce::MidiFile file;
        file.setTicksPerQuarterNote(480);
        file.addTrack(track);
        const auto read = sh1010plug::midiToSequence(file, settings);
        REQUIRE(read.has_value());
        CHECK(read->length == sh1010::Cpu::kMaxSteps);
        CHECK(read->steps[99].note == 48 + 99 % 12);
    }
    SECTION("a file without notes, or with its time in frames, is none") {
        CHECK_FALSE(sh1010plug::midiToSequence(fileOf({}), settings).has_value());
        auto frames = fileOf({{60, 0, 60, 100}});
        frames.setSmpteTimeFormat(25, 40);
        CHECK_FALSE(sh1010plug::midiToSequence(frames, settings).has_value());
    }
}

TEST_CASE("the step editor takes a MIDI file that is dropped on it", "[plugin][midiimport]") {
    DonaldSH1010Processor p;
    sh1010plug::StepEditor editor(p);
    editor.setLength(3);
    editor.setNote(0, 55);
    editor.setNote(1, 58);
    editor.toggle(1, sh1010plug::StepEditor::Zone::Slide);
    editor.setNote(2, 62);
    editor.setGate(2, 30);
    const auto written = stepsText(editor.sequence());
    const auto file = editor.writeTemporaryMidiFile();
    REQUIRE(file.existsAsFile());

    CHECK(editor.isInterestedInFileDrag({file.getFullPathName()}));
    CHECK_FALSE(editor.isInterestedInFileDrag({"/tmp/patch.PRM", "/tmp/song.wav"}));

    editor.setLength(0);
    editor.filesDropped({"/tmp/song.wav", file.getFullPathName()}, 10, 10);
    CHECK(stepsText(editor.sequence()) == written);
    CHECK(stepsText(p.sequence()) == written); // and the sequencer has them

    // What is no MIDI file leaves the steps as they are.
    const auto other = juce::File::createTempFile(".mid");
    other.replaceWithText("not a MIDI file");
    CHECK_FALSE(editor.importMidiFile(other));
    CHECK(stepsText(editor.sequence()) == written);
    other.deleteFile();
    file.deleteFile();
}

// ---- recording into the sequence that plays

TEST_CASE("REC writes the keys into the steps of the sequence that plays", "[plugin][sequencer][record]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    auto sequence = sequenceOf({48, 48, 48, 48});
    p.setSequence(sequence);
    setChoice(p, sh1010plug::id::clockSource, 2); // its own tempo
    setChoice(p, sh1010plug::id::seqMode, 2);     // PLAY
    juce::AudioBuffer<float> buffer(2, 256);
    const auto run = [&](int blocks, int noteOn = -1, int noteOff = -1) {
        for (int i = 0; i < blocks; ++i) {
            juce::MidiBuffer midi;
            if (i == 0 && noteOn >= 0) midi.addEvent(juce::MidiMessage::noteOn(1, noteOn, 0.5f), 0);
            if (i == blocks - 1 && noteOff >= 0) midi.addEvent(juce::MidiMessage::noteOff(1, noteOff), 200);
            p.processBlock(buffer, midi);
        }
    };
    run(4);
    REQUIRE(p.playPosition() >= 0);

    run(2, 72, 72); // without REC
    CHECK(stepsText(p.sequence()) == stepsText(sequence));

    p.apvts.getParameter(sh1010plug::id::seqRecord)->setValueNotifyingHost(1.0f);
    run(2, 72, 72);
    const auto recorded = p.sequence();
    CHECK(recorded.length == 4);
    int taken = 0;
    for (int i = 0; i < 4; ++i)
        if (recorded.steps[static_cast<size_t>(i)].note == 72) {
            ++taken;
            CHECK(recorded.steps[static_cast<size_t>(i)].velocity == 64);
        }
    CHECK(taken == 1);

    SECTION("a project opens with REC off") {
        juce::MemoryBlock state;
        p.getStateInformation(state);
        DonaldSH1010Processor q;
        q.apvts.getParameter(sh1010plug::id::seqRecord)->setValueNotifyingHost(1.0f);
        q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        CHECK(q.apvts.getRawParameterValue(sh1010plug::id::seqRecord)->load() < 0.5f);
        CHECK(stepsText(q.sequence()) == stepsText(recorded)); // what was recorded is kept
    }
}

// ---- the notes of the sequencer and the arpeggio for the host

namespace {

struct SentNote {
    int key, sample;
    bool on;
};

// Runs blocks of 256 samples and gathers what goes out; `in` goes in with the first block.
std::vector<SentNote> runForMidi(DonaldSH1010Processor& p, int blocks, const juce::MidiBuffer& in = {}) {
    std::vector<SentNote> sent;
    juce::AudioBuffer<float> buffer(2, 256);
    for (int block = 0; block < blocks; ++block) {
        juce::MidiBuffer midi;
        if (block == 0) midi.addEvents(in, 0, 256, 0);
        p.processBlock(buffer, midi);
        for (const auto meta : midi) {
            const auto message = meta.getMessage();
            CHECK(meta.samplePosition >= 0);
            CHECK(meta.samplePosition < 256);
            CHECK(message.isNoteOnOrOff()); // nothing else goes out
            CHECK(message.getChannel() == 1);
            sent.push_back({message.getNoteNumber(), block * 256 + meta.samplePosition, message.isNoteOn()});
        }
    }
    return sent;
}

std::vector<int> keysBegun(const std::vector<SentNote>& sent) {
    std::vector<int> keys;
    for (const auto& note : sent)
        if (note.on) keys.push_back(note.key);
    return keys;
}

// A quick clock of the instrument's own: a step is 1500 samples.
void quickClock(DonaldSH1010Processor& p) {
    setChoice(p, sh1010plug::id::clockSource, 2);
    setChoice(p, sh1010plug::id::clockDivision, 5); // 1/32
    auto* tempo = p.apvts.getParameter(sh1010plug::id::tempo);
    tempo->setValueNotifyingHost(tempo->convertTo0to1(240.0f));
}

} // namespace

TEST_CASE("MIDI OUT sends the notes of the sequence that plays", "[plugin][sequencer][midiout]") {
    DonaldSH1010Processor p;
    CHECK(p.producesMidi());
    p.prepareToPlay(48000.0, 256);
    auto sequence = sequenceOf({60, 64, 60, 67});
    sequence.steps[1].slide = true;
    sequence.steps[2].rest = true;
    sequence.steps[3].velocity = 70;
    sequence.keyShift = 2;
    p.setSequence(sequence);
    quickClock(p);
    setChoice(p, sh1010plug::id::seqMode, 2);

    SECTION("not without it, and what comes in does not go out") {
        juce::MidiBuffer in;
        in.addEvent(juce::MidiMessage::noteOn(1, 72, 0.8f), 3);
        in.addEvent(juce::MidiMessage::controllerEvent(1, 74, 50), 5);
        CHECK(runForMidi(p, 30, in).empty());
        p.apvts.getParameter(sh1010plug::id::midiOut)->setValueNotifyingHost(1.0f);
        for (const auto& note : runForMidi(p, 30, in)) CHECK(note.key != 72);
    }
    SECTION("the steps as they sound, each note with its end") {
        p.apvts.getParameter(sh1010plug::id::midiOut)->setValueNotifyingHost(1.0f);
        const auto sent = runForMidi(p, 60); // 15360 samples: ten steps
        const auto begun = keysBegun(sent);
        REQUIRE(begun.size() >= 6);
        // With the key transposition; where it began in the sequence depends on the clock, so: a turn of it.
        const std::vector<int> pass{62, 66, 69};
        size_t offset = 0;
        while (offset < 3 && begun[0] != pass[offset]) ++offset;
        REQUIRE(offset < 3);
        for (size_t i = 0; i < begun.size(); ++i) CHECK(begun[i] == pass[(offset + i) % 3]);

        std::array<int, 128> sounding{};
        int most = 0;
        for (size_t i = 0; i < sent.size(); ++i) {
            const auto& note = sent[i];
            if (i > 0) CHECK(note.sample >= sent[i - 1].sample);
            sounding[static_cast<size_t>(note.key)] += note.on ? 1 : -1;
            CHECK(sounding[static_cast<size_t>(note.key)] >= 0); // no end without a beginning
            CHECK(sounding[static_cast<size_t>(note.key)] <= 1); // and none begun twice
            most = std::max(most, sounding[62] + sounding[66] + sounding[69]);
            // The slide: 66 begins before 62 ends, at the same moment.
            if (note.on && note.key == 66 && i + 1 < sent.size()) {
                CHECK(sent[i + 1].key == 62);
                CHECK_FALSE(sent[i + 1].on);
                CHECK(sent[i + 1].sample == note.sample);
            }
        }
        CHECK(most == 2); // legato, and never more

        // Stopped: what sounds ends.
        setChoice(p, sh1010plug::id::seqMode, 0);
        for (const auto& note : runForMidi(p, 4)) sounding[static_cast<size_t>(note.key)] += note.on ? 1 : -1;
        for (const int count : sounding) CHECK(count == 0);
        CHECK(runForMidi(p, 10).empty());
    }
    SECTION("switched off while a note sounds, the note ends") {
        auto held = sequenceOf({60, 60});
        held.steps[0].gate = 100;
        held.steps[1].gate = 100;
        held.steps[1].tie = true;
        p.setSequence(held);
        p.apvts.getParameter(sh1010plug::id::midiOut)->setValueNotifyingHost(1.0f);
        int sounding = 0;
        for (const auto& note : runForMidi(p, 12)) sounding += note.on ? 1 : -1;
        REQUIRE(sounding == 1);
        p.apvts.getParameter(sh1010plug::id::midiOut)->setValueNotifyingHost(0.0f);
        const auto after = runForMidi(p, 12);
        REQUIRE(after.size() == 1);
        CHECK_FALSE(after[0].on);
        CHECK(after[0].key == 60);
    }
}

TEST_CASE("MIDI OUT sends the chords of the steps in poly mode and the notes of the arpeggio", "[plugin][midiout][poly]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    quickClock(p);
    p.apvts.getParameter(sh1010plug::id::midiOut)->setValueNotifyingHost(1.0f);

    SECTION("chords") {
        auto sequence = sequenceOf({48, 50});
        sequence.steps[0].chord = {55, 60, 0};
        p.setSequence(sequence);
        setChoice(p, sh1010plug::id::seqMode, 2);
        auto begun = keysBegun(runForMidi(p, 30));
        CHECK(std::count(begun.begin(), begun.end(), 55) == 0); // mono: the notes alone
        CHECK(std::count(begun.begin(), begun.end(), 48) >= 2);

        setChoice(p, sh1010plug::id::assignMode, 2);
        runForMidi(p, 4); // the change of mode ends what sounds
        begun = keysBegun(runForMidi(p, 48));
        const auto chords = std::count(begun.begin(), begun.end(), 48);
        CHECK(chords >= 3);
        CHECK(std::count(begun.begin(), begun.end(), 55) == chords);
        CHECK(std::count(begun.begin(), begun.end(), 60) == chords);
    }
    SECTION("the arpeggio, and the keys alone are not sent") {
        juce::MidiBuffer keys;
        for (const int key : {60, 64, 67}) keys.addEvent(juce::MidiMessage::noteOn(1, key, 0.8f), 0);
        CHECK(runForMidi(p, 20, keys).empty()); // keys without an arpeggio
        juce::MidiBuffer up;
        for (const int key : {60, 64, 67}) up.addEvent(juce::MidiMessage::noteOff(1, key), 0);
        runForMidi(p, 2, up);

        setChoice(p, sh1010plug::id::arpMode, 1); // UP
        const auto begun = keysBegun(runForMidi(p, 60, keys));
        REQUIRE(begun.size() >= 6);
        for (size_t i = 0; i < 6; ++i) CHECK(begun[i] == std::vector<int>{60, 64, 67}[i % 3]);
    }
}

TEST_CASE("QUALITY runs the voices at four times the rate in HQ, and when rendered offline", "[plugin]") {
    DonaldSH1010Processor p;
    p.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    const auto rate = [&] {
        p.processBlock(buffer, midi);
        return p.oversampling();
    };
    CHECK(rate() == 2); // by default HQ only offline
    p.setNonRealtime(true);
    CHECK(rate() == 4);
    setChoice(p, sh1010plug::id::quality, 0);
    CHECK(rate() == 2);
    p.setNonRealtime(false);
    setChoice(p, sh1010plug::id::quality, 1);
    CHECK(rate() == 4);
}

namespace {

clap_event_note clapNote(uint16_t type, int32_t id, int16_t key, uint32_t time = 0) {
    clap_event_note note{};
    note.header.size = sizeof(clap_event_note);
    note.header.type = type;
    note.header.time = time;
    note.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    note.note_id = id;
    note.port_index = 0;
    note.channel = 0;
    note.key = key;
    note.velocity = 0.9;
    return note;
}

// The host's output queue: the ends of notes it is told of.
struct NoteEnds {
    std::vector<int32_t> ids;
    clap_output_events events{this, [](const clap_output_events* list, const clap_event_header_t* event) {
                                  if (event->type == CLAP_EVENT_NOTE_END)
                                      static_cast<NoteEnds*>(list->ctx)->ids.push_back(reinterpret_cast<const clap_event_note*>(event)->note_id);
                                  return true;
                              }};
};

} // namespace

TEST_CASE("CLAP: a note keeps its id, takes modulation of its own, and its end is told", "[plugin]") {
    DonaldSH1010Processor p;
    setChoice(p, sh1010plug::id::assignMode, 2); // poly
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    NoteEnds ends;
    const auto block = [&] {
        midi.clear();
        p.processBlock(buffer, midi);
        p.addOutboundEventsToQueue(&ends.events, midi, 0);
        return buffer.getRMSLevel(0, 0, 512);
    };
    auto* saw = dynamic_cast<sh1010plug::ModulatableParameter*>(p.apvts.getParameter(sh1010plug::id::mixSaw));
    REQUIRE(saw != nullptr);
    CHECK(saw->supportsPolyphonicModulation());
    CHECK(p.supportsDirectEvent(CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON));

    const auto on = clapNote(CLAP_EVENT_NOTE_ON, 7, 57);
    p.handleDirectEvent(&on.header, 0);
    for (int i = 0; i < 10; ++i) block();
    const float sounding = block();
    CHECK(sounding > 0.01f);
    CHECK(p.gateLamp());

    // The saw taken away for this note alone: by its id, with no key given.
    saw->applyPolyphonicModulation(7, 0, -1, -1, -1.0);
    for (int i = 0; i < 10; ++i) block();
    CHECK(block() < 0.05f * sounding);
    // A modulation of another note does not reach it; the whole parameter's (monophonic) does.
    saw->applyPolyphonicModulation(8, 0, 0, 60, 0.0);
    saw->applyPolyphonicModulation(7, 0, -1, -1, 0.0);
    for (int i = 0; i < 10; ++i) block();
    CHECK(block() == Catch::Approx(sounding).epsilon(0.1));
    saw->applyMonophonicModulation(-1.0);
    for (int i = 0; i < 10; ++i) block();
    CHECK(block() < 0.05f * sounding);
    saw->applyMonophonicModulation(0.0);

    // Let go: it ends once its release has run out, and the host hears of it once.
    const auto off = clapNote(CLAP_EVENT_NOTE_OFF, 7, 57);
    p.handleDirectEvent(&off.header, 0);
    block();
    CHECK(ends.ids.empty()); // still ringing
    for (int i = 0; i < 2000 && ends.ids.empty(); ++i) block();
    REQUIRE(ends.ids.size() == 1);
    CHECK(ends.ids[0] == 7);
    for (int i = 0; i < 10; ++i) block();
    CHECK(ends.ids.size() == 1);

    clap_voice_info info{};
    CHECK(p.voiceInfoGet(&info));
    CHECK(info.voice_capacity == 8);
}

TEST_CASE("CLAP: the quietest note sounds, a modulation that is not a number is none, and an ended note's stays away",
          "[plugin]") {
    DonaldSH1010Processor p;
    setChoice(p, sh1010plug::id::assignMode, 2); // poly
    p.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    const auto block = [&] {
        midi.clear();
        p.processBlock(buffer, midi);
        return buffer.getRMSLevel(0, 0, 512);
    };
    const auto blocks = [&](int n) {
        for (int i = 0; i < n; ++i) block();
        return block();
    };
    auto* saw = dynamic_cast<sh1010plug::ModulatableParameter*>(p.apvts.getParameter(sh1010plug::id::mixSaw));
    REQUIRE(saw != nullptr);

    // A velocity far below a MIDI step is still a note on.
    auto quiet = clapNote(CLAP_EVENT_NOTE_ON, 1, 57);
    quiet.velocity = 0.001;
    p.handleDirectEvent(&quiet.header, 0);
    blocks(10);
    CHECK(p.gateLamp());
    const auto quietOff = clapNote(CLAP_EVENT_NOTE_OFF, 1, 57);
    p.handleDirectEvent(&quietOff.header, 0);
    blocks(400);

    // Not a number, from the host: taken as no modulation, and the sound goes on.
    const auto on = clapNote(CLAP_EVENT_NOTE_ON, 2, 60);
    p.handleDirectEvent(&on.header, 0);
    const float sounding = blocks(10);
    REQUIRE(sounding > 0.01f);
    saw->applyPolyphonicModulation(2, 0, -1, -1, std::numeric_limits<double>::quiet_NaN());
    saw->applyMonophonicModulation(std::numeric_limits<double>::infinity());
    const float after = blocks(10);
    CHECK(std::isfinite(after));
    CHECK(after == Catch::Approx(sounding).epsilon(0.1));
    saw->applyMonophonicModulation(0.0);
    const auto off = clapNote(CLAP_EVENT_NOTE_OFF, 2, 60);
    p.handleDirectEvent(&off.header, 0);
    blocks(400);

    // The saw taken away for key 60 by its key alone, after its note has rung out: the next note on it, from
    // MIDI (a CLAP note clears its key's modulation anyway), is whole.
    saw->applyPolyphonicModulation(-1, 0, 0, 60, -1.0);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    p.processBlock(buffer, midi);
    CHECK(blocks(10) == Catch::Approx(sounding).epsilon(0.1));
}

TEST_CASE("undo and redo go through the changes of the sound, each once it has settled", "[plugin][history]") {
    DonaldSH1010Processor p;
    auto* cutoff = p.apvts.getParameter(sh1010plug::id::vcfFreq);
    const auto set = [&](float value) { cutoff->setValueNotifyingHost(value); };
    const auto settle = [&] {
        for (int i = 0; i <= DonaldSH1010Processor::kHistorySettle; ++i) p.recordHistory();
    };
    settle(); // where the history begins
    const float start = cutoff->getValue();
    CHECK_FALSE(p.canUndo());

    // A turn of the knob in many small moves: one step.
    for (float v = 0.2f; v <= 0.3f; v += 0.01f) {
        set(v);
        p.recordHistory();
    }
    settle();
    const float turned = cutoff->getValue();
    set(0.8f);
    settle();
    p.undo();
    CHECK(cutoff->getValue() == Catch::Approx(turned));
    p.undo();
    CHECK(cutoff->getValue() == Catch::Approx(start));
    CHECK_FALSE(p.canUndo());
    p.redo();
    p.redo();
    CHECK(cutoff->getValue() == Catch::Approx(0.8f));
    CHECK_FALSE(p.canRedo());

    // A change that has not settled yet is undone all the same, and can be redone.
    set(0.5f);
    p.recordHistory();
    p.undo();
    CHECK(cutoff->getValue() == Catch::Approx(0.8f));
    CHECK(p.canRedo());
    // A new change after an undo: what could be redone is gone.
    set(0.1f);
    settle();
    CHECK_FALSE(p.canRedo());

    // A patch selected is a step as well.
    p.selectPatch(5);
    settle();
    const float patch = cutoff->getValue();
    REQUIRE(patch != Catch::Approx(0.1f));
    p.undo();
    CHECK(cutoff->getValue() == Catch::Approx(0.1f));
    p.redo();
    CHECK(cutoff->getValue() == Catch::Approx(patch));
}

TEST_CASE("undo keeps what can be redone, whatever the values of the patch", "[plugin][history]") {
    // A value set back goes through the parameter's 0..1 and back: it must come out as it was, or the history
    // would take the undo for a new change and drop the redo.
    DonaldSH1010Processor p;
    const auto settle = [&] {
        for (int i = 0; i <= DonaldSH1010Processor::kHistorySettle; ++i) p.recordHistory();
    };
    juce::Random random(1010);
    auto& parameters = p.getParameters();
    for (int trial = 0; trial < 40; ++trial) {
        for (auto* parameter : parameters)
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter)) ranged->setValueNotifyingHost(random.nextFloat());
        settle();
        auto* moved = dynamic_cast<juce::RangedAudioParameter*>(parameters[random.nextInt(parameters.size())]);
        moved->setValueNotifyingHost(random.nextFloat());
        settle();
        if (!p.canUndo()) continue; // the parameter is not part of the patch, or did not move
        p.undo();
        settle();
        INFO("trial " << trial << ", " << moved->getName(40));
        CHECK(p.canRedo());
    }
}

TEST_CASE("A and B keep two versions of the patch to compare", "[plugin][history]") {
    DonaldSH1010Processor p;
    auto* cutoff = p.apvts.getParameter(sh1010plug::id::vcfFreq);
    cutoff->setValueNotifyingHost(0.3f);
    CHECK(p.compareSide() == 0);
    p.compare(1); // B begins as a copy of A
    CHECK(p.compareSide() == 1);
    CHECK(cutoff->getValue() == Catch::Approx(0.3f));
    cutoff->setValueNotifyingHost(0.7f);
    p.compare(0);
    CHECK(cutoff->getValue() == Catch::Approx(0.3f));
    p.compare(1);
    CHECK(cutoff->getValue() == Catch::Approx(0.7f));
    p.copyToOtherSide(); // B into A
    p.compare(0);
    CHECK(cutoff->getValue() == Catch::Approx(0.7f));
    // A patch selected begins anew with A, and B as a copy of it.
    p.compare(1);
    p.selectPatch(3);
    CHECK(p.compareSide() == 0);
    const float patch = cutoff->getValue();
    p.compare(1);
    CHECK(cutoff->getValue() == Catch::Approx(patch));

    // So does a state loaded: B, made before, does not come back over it.
    juce::MemoryBlock saved;
    cutoff->setValueNotifyingHost(0.25f);
    p.getStateInformation(saved);
    cutoff->setValueNotifyingHost(0.9f); // B, before the load
    p.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(p.compareSide() == 0);
    CHECK(cutoff->getValue() == Catch::Approx(0.25f));
    p.compare(1);
    CHECK(cutoff->getValue() == Catch::Approx(0.25f));
}

TEST_CASE("a patch has a category, which the memory, the state and the patch file keep", "[plugin][memory]") {
    DonaldSH1010Processor p;
    // The factory patches have theirs, Init has none.
    CHECK(p.patchCategory(0).isEmpty());
    CHECK(p.patchCategory(1) == "Bass"); // Round Bass
    for (size_t slot = 1; slot < sh1010plug::factoryPresets().size(); ++slot) {
        INFO(sh1010plug::factoryPresets()[slot].name);
        CHECK(p.patchCategory(static_cast<int>(slot)).isNotEmpty());
    }
    // Only those of the list; any case.
    p.setPatchCategory(0, "pad");
    CHECK(p.patchCategory(0) == "Pad");
    p.setPatchCategory(0, "Jazz");
    CHECK(p.patchCategory(0).isEmpty());

    // WRITE takes it along.
    p.selectPatch(1);
    p.writePatch(63);
    CHECK(p.patchCategory(63) == "Bass");

    // The state keeps it, none included.
    p.setPatchCategory(63, "Lead");
    p.setPatchCategory(1, {});
    juce::MemoryBlock state;
    p.getStateInformation(state);
    DonaldSH1010Processor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(q.patchCategory(63) == "Lead");
    CHECK(q.patchCategory(1).isEmpty());
    CHECK(q.patchCategory(2) == "Bass");

    // A state from before the categories: a factory patch's name tells it.
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(xml != nullptr);
    for (auto* memory : xml->getChildIterator())
        if (memory->hasAttribute("categories")) {
            memory->removeAttribute("categories");
            for (int slot = 0; slot < DonaldSH1010Processor::kMemorySlots; ++slot) memory->removeAttribute("category" + juce::String(slot));
        }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    DonaldSH1010Processor r;
    r.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(r.patchCategory(1) == "Bass");
    CHECK(r.patchCategory(63) == "Bass"); // Round Bass, written there

    // The patch file.
    p.selectPatch(63);
    const auto text = p.patchFileText();
    CHECK(text.contains("category=\"Lead\""));
    REQUIRE(q.loadPatchFileText(text, 40));
    CHECK(q.patchCategory(40) == "Lead");
    REQUIRE(q.loadPatchFileText(text.replace(" category=\"Lead\"", ""), 41)); // from before: by the name
    CHECK(q.patchCategory(41) == "Bass");
}

TEST_CASE("MTS SysEx tunes the keys, until a scale file is loaded or cleared", "[plugin][tuning]") {
    // How many times the output rises through zero in a second of a key held: its pitch, as the same patch plays it.
    const auto rises = [](DonaldSH1010Processor& p, int key, const juce::MidiBuffer& before) {
        p.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi = before;
        midi.addEvent(juce::MidiMessage::noteOn(1, key, 0.8f), 1);
        int count = 0;
        float last = 0.0f;
        for (int block = 0; block < 110; ++block) {
            buffer.clear();
            p.processBlock(buffer, midi);
            midi.clear();
            if (block < 16) continue; // the attack
            for (int i = 0; i < 512; ++i) {
                const float now = buffer.getSample(0, i);
                if (last <= 0.0f && now > 0.0f) ++count;
                last = now;
            }
        }
        midi.addEvent(juce::MidiMessage::noteOff(1, key), 0);
        p.processBlock(buffer, midi);
        return count;
    };
    // Single note tuning change, in real time: key 69 to the pitch of 70.
    const juce::uint8 retune[] = {0xf0, 0x7f, 0x7f, 0x08, 0x02, 0x00, 0x01, 69, 70, 0x00, 0x00, 0xf7};
    juce::MidiBuffer sysEx;
    sysEx.addEvent(juce::MidiMessage(retune, static_cast<int>(sizeof(retune))), 0);

    DonaldSH1010Processor plain, tuned;
    const int a = rises(plain, 69, {}), bFlat = rises(plain, 70, {});
    REQUIRE(bFlat > a);
    CHECK_FALSE(tuned.mtsConnected()); // no master in the tests
    const int retuned = rises(tuned, 69, sysEx);
    CHECK(std::abs(retuned - bFlat) <= bFlat / 200);
    CHECK(tuned.mtsSysExTuning());
    CHECK(tuned.tuningLabel() == "MTS SYSEX");
    CHECK(rises(tuned, 72, {}) == rises(plain, 72, {})); // the other keys stay
    // Equal temperament chosen: the SysEx tuning is gone.
    tuned.clearTuning();
    CHECK(std::abs(rises(tuned, 69, {}) - a) <= a / 200);
    CHECK(tuned.tuningLabel() == "EQUAL");
    // A SysEx that is not a tuning (an identity request) does not bring the old one back.
    const juce::uint8 inquiry[] = {0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7};
    juce::MidiBuffer other;
    other.addEvent(juce::MidiMessage(inquiry, static_cast<int>(sizeof(inquiry))), 0);
    CHECK(std::abs(rises(tuned, 69, other) - a) <= a / 200);
    CHECK(tuned.tuningLabel() == "EQUAL");
}
