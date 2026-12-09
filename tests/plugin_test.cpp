// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Plugin-level checks: the processor as a host would see it.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Parameters.h"
#include "PatchImport.h"
#include "PluginEditor.h"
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
    CHECK(p.getName() == juce::String("Donald SH-1010"));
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
    CHECK(ids.size() == 36);

    setChoice(p, sh1010plug::id::vcoRange, 3);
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
    for (auto* child : editor->getChildren()) CHECK(editor->getLocalBounds().contains(child->getBounds()));
}

// SH1010_SNAPSHOT=/path/ui.png ./Builds/Tests "[.snapshot]" writes a picture
// of the editor.
TEST_CASE("editor snapshot", "[.snapshot]") {
    DonaldSH1010Processor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    REQUIRE(editor != nullptr);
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
                              "PortamentoMode\t= 1\nPortamentoTime\t= 73\nNoiseMode\t= 0\nAsgnChord 2\t= SW=0,SHIFT=0\n";
    const auto patch = sh1010plug::parseSh01aPatch(text);
    REQUIRE(patch.valid());
    CHECK(patch.notes.size() == 1); // polyphony does not carry over

    DonaldSH1010Processor processor;
    sh1010plug::applyPatch(patch, processor.apvts);
    const auto value = [&processor](const char* paramId) { return processor.apvts.getRawParameterValue(paramId)->load(); };
    CHECK(value(sh1010plug::id::lfoRate) == Catch::Approx(0.2f));
    CHECK(value(sh1010plug::id::vcfFreq) == Catch::Approx(0.6f));
    CHECK(value(sh1010plug::id::envD) == Catch::Approx(0.8f));
    CHECK(value(sh1010plug::id::mixSub) == Catch::Approx(0.4f));
    CHECK(choice(processor, sh1010plug::id::lfoWave) == 1);   // square
    CHECK(choice(processor, sh1010plug::id::vcoRange) == 0);  // 32' is 16' ...
    CHECK(choice(processor, sh1010plug::id::transpose) == 0); // ... with the transpose switch at L
    CHECK(choice(processor, sh1010plug::id::pwmMode) == 2);   // LFO
    CHECK(choice(processor, sh1010plug::id::subMode) == 0);   // 1 oct down
    CHECK(choice(processor, sh1010plug::id::vcaMode) == 0);   // ENV
    CHECK(choice(processor, sh1010plug::id::gateTrig) == 1);  // GATE
    CHECK(choice(processor, sh1010plug::id::portaMode) == 2); // AUTO

    CHECK_FALSE(sh1010plug::parseSh01aPatch("END_STEP\t= 63\nSCALE\t= 2\nSTEP 1\t= REST=0 TIE=0 NOTE=38:96\n").valid());
    CHECK_FALSE(sh1010plug::parseSh01aPatch("not a patch").valid());
}
