// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "Parameters.h"

#include <cstring>

namespace sh1010plug {

namespace {

using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

// A float parameter, modulatable by a CLAP host when it is one of kModulatable.
void floatParameter(Layout& layout, const char* paramId, const char* name, juce::NormalisableRange<float> range, float def,
                    const juce::AudioParameterFloatAttributes& attributes) {
    for (const auto& modulatable : kModulatable)
        if (std::strcmp(modulatable.id, paramId) == 0) {
            layout.add(std::make_unique<ModulatableParameter>(juce::ParameterID{paramId, 1}, name, range, def, attributes, modulatable.target));
            return;
        }
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{paramId, 1}, name, range, def, attributes));
}

// A slider or knob of the panel: 0..1, shown on the panel's scale of 0 to 10.
void slider(Layout& layout, const char* paramId, const char* name, float def) {
    floatParameter(layout, paramId, name, juce::NormalisableRange<float>(0.0f, 1.0f), def,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return juce::String(value * 10.0f, 1); }));
}

void choice(Layout& layout, const char* paramId, const char* name, const juce::StringArray& choices, int def) {
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{paramId, 1}, name, choices, def));
}

void button(Layout& layout, const char* paramId, const char* name) {
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{paramId, 1}, name, false));
}

int index(const std::atomic<float>* value) noexcept { return static_cast<int>(value->load() + 0.5f); }

} // namespace

Layout createLayout() {
    Layout layout;
    slider(layout, id::lfoRate, "LFO Rate", 0.6f);
    choice(layout, id::lfoWave, "LFO Waveform", {"Triangle", "Square", "Random", "Noise", "Saw", "Reverse Saw"}, 0);

    slider(layout, id::vcoMod, "VCO Mod", 0.0f);
    choice(layout, id::vcoRange, "VCO Range", {"64'", "32'", "16'", "8'", "4'", "2'"}, 3);
    slider(layout, id::pulseWidth, "Pulse Width", 0.0f);
    choice(layout, id::pwmMode, "PWM Mode", {"ENV", "MAN", "LFO"}, 1);

    slider(layout, id::mixPulse, "Pulse Level", 0.0f);
    slider(layout, id::mixSaw, "Saw Level", 1.0f);
    slider(layout, id::mixSub, "Sub Osc Level", 0.0f);
    choice(layout, id::subMode, "Sub Osc Type", {"1 Oct Down", "2 Oct Down", "2 Oct Down Pulse"}, 0);
    slider(layout, id::mixNoise, "Noise Level", 0.0f);

    slider(layout, id::vcfFreq, "VCF Freq", 0.7f);
    slider(layout, id::vcfRes, "VCF Res", 0.0f);
    slider(layout, id::vcfEnv, "VCF Env", 0.3f);
    slider(layout, id::vcfMod, "VCF Mod", 0.0f);
    slider(layout, id::vcfKybd, "VCF Kybd", 0.5f);

    choice(layout, id::vcaMode, "VCA Mode", {"ENV", "GATE"}, 0);

    choice(layout, id::gateTrig, "Gate/Trig", {"GATE+TRIG", "GATE", "LFO"}, 0);
    slider(layout, id::envA, "Attack", 0.0f);
    slider(layout, id::envD, "Decay", 0.5f);
    slider(layout, id::envS, "Sustain", 0.7f);
    slider(layout, id::envR, "Release", 0.3f);

    slider(layout, id::volume, "Volume", 0.8f);
    slider(layout, id::portaTime, "Portamento Time", 0.0f);
    choice(layout, id::portaMode, "Portamento Mode", {"ON", "OFF", "AUTO"}, 1);
    choice(layout, id::transpose, "Transpose", {"L", "M", "H"}, 1);
    slider(layout, id::bendVco, "Bender VCO", 0.17f);
    slider(layout, id::bendVcf, "Bender VCF", 0.0f);
    slider(layout, id::lfoMod, "Bender LFO Mod", 0.3f);
    floatParameter(layout, id::tune, "Tune", juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                       [](float value, int) { return juce::String(juce::roundToInt(value * sh1010::cal::kTuneCents)) + " ct"; }));

    button(layout, id::hold, "Hold");
    button(layout, id::keyTranspose, "Key Transpose");
    choice(layout, id::arpMode, "Arpeggio", {"Off", "Up", "U&D", "Down", "Random", "As Played"}, 0);
    choice(layout, id::seqMode, "Sequencer", {"Off", "Load", "Play"}, 0);

    choice(layout, id::clockSource, "Clock Source", {"LFO", "Host", "Tempo"}, 2);
    choice(layout, id::clockDivision, "Clock Division", {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, 3);

    // Beyond the SH-101, after Roland's SH-01A.
    button(layout, id::lfoAdvanced, "LFO Advanced");
    button(layout, id::noiseVariation, "Noise Variation");
    choice(layout, id::assignMode, "Assign Mode", {"Mono", "Unison", "Poly", "Chord"}, 0);
    button(layout, id::chord2, "Chord Voice 2");
    button(layout, id::chord3, "Chord Voice 3");
    button(layout, id::chord4, "Chord Voice 4");
    const auto shift = [&layout](const char* paramId, const char* name, int def) {
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{paramId, 1}, name, -12, 12, def));
    };
    shift(id::chordShift2, "Chord Shift 2", 4);
    shift(id::chordShift3, "Chord Shift 3", 7);
    shift(id::chordShift4, "Chord Shift 4", 12);
    choice(layout, id::velocityCurve, "Key Velocity", {"Fixed", "Light", "Medium", "Heavy"}, 0);
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{id::masterTune, 1}, "Master Tune",
        juce::NormalisableRange<float>(sh1010::cal::kMasterTuneMinHz, sh1010::cal::kMasterTuneMaxHz, 0.1f), 440.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " Hz"; })));

    // Beyond the SH-101, after Softube's Model 82.
    choice(layout, id::lfoSync, "LFO Sync", {"Off", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16"}, 0);
    choice(layout, id::triggerMode, "Trigger Mode", {"Original", "Continuous"}, 0);
    slider(layout, id::velToVcf, "Velocity to VCF", 0.0f);
    slider(layout, id::velToVca, "Velocity to VCA", 0.0f);
    slider(layout, id::atToVcf, "Aftertouch to VCF", 0.0f);
    slider(layout, id::atToVca, "Aftertouch to VCA", 0.0f);
    slider(layout, id::drive, "Drive", 0.0f);
    slider(layout, id::doubling, "Doubling", 0.0f);

    // Beyond the SH-101, after the TAL BassLine 101.
    button(layout, id::fmPulse, "Filter FM Pulse");
    button(layout, id::fmSaw, "Filter FM Saw");
    button(layout, id::fmSub, "Filter FM Sub Osc");
    button(layout, id::fmNoise, "Filter FM Noise");
    slider(layout, id::fmAmount, "Filter FM Amount", 0.0f);
    button(layout, id::filter12, "12 dB Filter");
    button(layout, id::lfoInvert, "LFO Invert");
    button(layout, id::lfoKeyTrigger, "LFO Key Trigger");
    button(layout, id::vcoModSnap, "VCO Mod Snap");
    button(layout, id::envFull, "VCF Env Full Range");
    slider(layout, id::velToEnv, "Velocity > VCF Env", 0.0f);

    // Beyond the SH-101: voices, arpeggio and sequencer.
    choice(layout, id::polyVoices, "Poly Voices", {"1", "2", "3", "4", "5", "6", "7", "8"}, 3);
    choice(layout, id::unisonVoices, "Unison Voices", {"2", "3", "4", "5", "6", "7", "8"}, 2);
    slider(layout, id::unisonDetune, "Unison Detune", 0.5f);
    choice(layout, id::arpOctaves, "Arpeggio Octaves", {"1", "2", "3", "4"}, 0);
    slider(layout, id::shuffle, "Shuffle", 0.0f);
    slider(layout, id::gateLength, "Gate Length", 0.5f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{id::tempo, 1}, "Tempo", juce::NormalisableRange<float>(40.0f, 240.0f, 0.1f), 120.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " BPM"; })));

    // Beyond the SH-101: more to shape the sound with.
    button(layout, id::filterEnv, "Filter Envelope");
    slider(layout, id::filterAttack, "Filter Attack", 0.0f);
    slider(layout, id::filterDecay, "Filter Decay", 0.5f);
    slider(layout, id::filterSustain, "Filter Sustain", 0.5f);
    slider(layout, id::filterRelease, "Filter Release", 0.3f);
    slider(layout, id::lfo2Rate, "LFO 2 Rate", 0.5f);
    choice(layout, id::lfo2Wave, "LFO 2 Wave", {"Triangle", "Square", "Saw", "Random"}, 0);
    slider(layout, id::lfo2Vco, "LFO 2 > VCO", 0.0f);
    slider(layout, id::lfo2Vcf, "LFO 2 > VCF", 0.0f);
    slider(layout, id::lfo2Pw, "LFO 2 > Pulse Width", 0.0f);
    slider(layout, id::highPass, "High Pass", 0.0f);
    slider(layout, id::unisonWidth, "Unison Width", 0.0f);
    choice(layout, id::chorus, "Chorus", {"Off", "I", "II", "I+II", "Ensemble"}, 0);
    slider(layout, id::delayTime, "Delay Time", 0.5f);
    choice(layout, id::delaySync, "Delay Sync", {"Off", "1/4", "1/8.", "1/8", "1/8T", "1/16"}, 0);
    slider(layout, id::delayFeedback, "Delay Feedback", 0.3f);
    slider(layout, id::delayMix, "Delay Mix", 0.0f);
    button(layout, id::mpe, "MPE");
    choice(layout, id::modFx, "Phaser / Flanger", {"Off", "Phaser", "Flanger"}, 0);
    slider(layout, id::modFxRate, "Phaser / Flanger Rate", 0.35f);
    slider(layout, id::modFxDepth, "Phaser / Flanger Depth", 0.7f);
    slider(layout, id::modFxFeedback, "Phaser / Flanger Feedback", 0.4f);
    slider(layout, id::reverbDecay, "Reverb Decay", 0.5f);
    slider(layout, id::reverbDamp, "Reverb Damp", 0.4f);
    slider(layout, id::reverbMix, "Reverb Mix", 0.0f);

    // A value either way of nothing, shown in percent.
    const auto bipolar = [&layout](const char* paramId, const char* name) {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{paramId, 1}, name, juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return juce::String(juce::roundToInt(value * 100.0f)); })));
    };
    slider(layout, id::vco2Level, "VCO 2 Level", 0.0f);
    choice(layout, id::vco2Wave, "VCO 2 Waveform", {"Saw", "Square", "Sine"}, 0);
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id::vco2Interval, 1}, "VCO 2 Interval", -24, 24, 0));
    bipolar(id::vco2Fine, "VCO 2 Fine");
    button(layout, id::vco2Sync, "VCO 2 Sync");
    slider(layout, id::ringLevel, "Ring Modulator Level", 0.0f);
    slider(layout, id::env3Attack, "Envelope 3 Attack", 0.0f);
    slider(layout, id::env3Decay, "Envelope 3 Decay", 0.5f);
    slider(layout, id::env3Sustain, "Envelope 3 Sustain", 0.0f);
    slider(layout, id::env3Release, "Envelope 3 Release", 0.3f);
    static constexpr const char* rows[4][3] = {{id::mod1Source, id::mod1Dest, id::mod1Amount}, {id::mod2Source, id::mod2Dest, id::mod2Amount},
                                               {id::mod3Source, id::mod3Dest, id::mod3Amount}, {id::mod4Source, id::mod4Dest, id::mod4Amount}};
    for (int row = 0; row < 4; ++row) {
        const auto name = "Matrix " + juce::String(row + 1);
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{rows[row][0], 1}, name + " Source",
                                                                juce::StringArray{"Off", "Envelope 3", "Envelope", "LFO", "LFO 2", "Velocity", "Aftertouch", "Mod Wheel", "Key"}, 0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{rows[row][1], 1}, name + " Destination",
                                                                juce::StringArray{"Pitch", "VCO 2 Pitch", "Pulse Width", "VCO 2 Level", "Cutoff", "Filter FM", "Level", "Wave Position"}, 0));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{rows[row][2], 1}, name + " Amount", juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return juce::String(juce::roundToInt(value * 100.0f)); })));
    }
    slider(layout, id::waveLevel, "Wave Oscillator Level", 0.0f);
    choice(layout, id::waveSet, "Wave Set", {"Harmonic", "Formant", "Hollow", "Digital"}, 0);
    slider(layout, id::wavePosition, "Wave Position", 0.0f);
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id::waveOctave, 1}, "Wave Oscillator Octave", -2, 2, 0));
    choice(layout, id::filterType, "Filter Type", {"Low Pass", "Band Pass", "High Pass", "Notch"}, 0);
    button(layout, id::seqRecord, "Sequencer Record");
    button(layout, id::midiOut, "MIDI Out");
    slider(layout, id::drift, "Drift", 0.0f);
    slider(layout, id::vcfSaturation, "VCF Saturation", 0.0f);
    choice(layout, id::quality, "Quality", {"Normal", "HQ", "HQ Offline"}, 2);
    slider(layout, id::vco2Fm, "VCO 2 > VCO 1 FM", 0.0f);
    slider(layout, id::vco2FmEnv, "VCO 2 > VCO 1 FM Env", 0.0f);
    slider(layout, id::delayTape, "Delay Tape", 0.0f);
    button(layout, id::delayPingPong, "Delay Ping Pong");
    slider(layout, id::reverbPreDelay, "Reverb Pre-Delay", 0.0f);
    return layout;
}

double stepsPerBeat(int divisionIndex) noexcept {
    static constexpr double table[] = {1.0, 2.0, 3.0, 4.0, 6.0, 8.0};
    return table[juce::jlimit(0, 5, divisionIndex)];
}

double lfoCyclesPerBeat(int syncIndex) noexcept {
    // Quarter notes a cycle: four bars down to a sixteenth.
    static constexpr double beats[] = {16.0, 8.0, 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25};
    return 1.0 / beats[juce::jlimit(1, 9, syncIndex) - 1];
}

PanelReader::PanelReader(juce::AudioProcessorValueTreeState& state)
    : lfoRate_(state.getRawParameterValue(id::lfoRate)), lfoWave_(state.getRawParameterValue(id::lfoWave)),
      vcoMod_(state.getRawParameterValue(id::vcoMod)), vcoRange_(state.getRawParameterValue(id::vcoRange)),
      pulseWidth_(state.getRawParameterValue(id::pulseWidth)), pwmMode_(state.getRawParameterValue(id::pwmMode)),
      mixPulse_(state.getRawParameterValue(id::mixPulse)), mixSaw_(state.getRawParameterValue(id::mixSaw)),
      mixSub_(state.getRawParameterValue(id::mixSub)), subMode_(state.getRawParameterValue(id::subMode)),
      mixNoise_(state.getRawParameterValue(id::mixNoise)), vcfFreq_(state.getRawParameterValue(id::vcfFreq)),
      vcfRes_(state.getRawParameterValue(id::vcfRes)), vcfEnv_(state.getRawParameterValue(id::vcfEnv)),
      vcfMod_(state.getRawParameterValue(id::vcfMod)), vcfKybd_(state.getRawParameterValue(id::vcfKybd)),
      vcaMode_(state.getRawParameterValue(id::vcaMode)), gateTrig_(state.getRawParameterValue(id::gateTrig)),
      envA_(state.getRawParameterValue(id::envA)), envD_(state.getRawParameterValue(id::envD)),
      envS_(state.getRawParameterValue(id::envS)), envR_(state.getRawParameterValue(id::envR)),
      volume_(state.getRawParameterValue(id::volume)), portaTime_(state.getRawParameterValue(id::portaTime)),
      portaMode_(state.getRawParameterValue(id::portaMode)), transpose_(state.getRawParameterValue(id::transpose)),
      bendVco_(state.getRawParameterValue(id::bendVco)), bendVcf_(state.getRawParameterValue(id::bendVcf)),
      lfoMod_(state.getRawParameterValue(id::lfoMod)), tune_(state.getRawParameterValue(id::tune)),
      hold_(state.getRawParameterValue(id::hold)), keyTranspose_(state.getRawParameterValue(id::keyTranspose)),
      seqRecord_(state.getRawParameterValue(id::seqRecord)), midiOut_(state.getRawParameterValue(id::midiOut)),
      arpMode_(state.getRawParameterValue(id::arpMode)), seqMode_(state.getRawParameterValue(id::seqMode)),
      clockSource_(state.getRawParameterValue(id::clockSource)), clockDivision_(state.getRawParameterValue(id::clockDivision)),
      lfoAdvanced_(state.getRawParameterValue(id::lfoAdvanced)), noiseVariation_(state.getRawParameterValue(id::noiseVariation)),
      assignMode_(state.getRawParameterValue(id::assignMode)),
      chord_{state.getRawParameterValue(id::chord2), state.getRawParameterValue(id::chord3), state.getRawParameterValue(id::chord4)},
      chordShift_{state.getRawParameterValue(id::chordShift2), state.getRawParameterValue(id::chordShift3),
                  state.getRawParameterValue(id::chordShift4)},
      velocityCurve_(state.getRawParameterValue(id::velocityCurve)), masterTune_(state.getRawParameterValue(id::masterTune)),
      lfoSync_(state.getRawParameterValue(id::lfoSync)), triggerMode_(state.getRawParameterValue(id::triggerMode)),
      velToVcf_(state.getRawParameterValue(id::velToVcf)), velToVca_(state.getRawParameterValue(id::velToVca)),
      atToVcf_(state.getRawParameterValue(id::atToVcf)), atToVca_(state.getRawParameterValue(id::atToVca)),
      drive_(state.getRawParameterValue(id::drive)), doubling_(state.getRawParameterValue(id::doubling)),
      fm_{state.getRawParameterValue(id::fmPulse), state.getRawParameterValue(id::fmSaw), state.getRawParameterValue(id::fmSub),
          state.getRawParameterValue(id::fmNoise)},
      fmAmount_(state.getRawParameterValue(id::fmAmount)), filter12_(state.getRawParameterValue(id::filter12)),
      lfoInvert_(state.getRawParameterValue(id::lfoInvert)), lfoKeyTrigger_(state.getRawParameterValue(id::lfoKeyTrigger)),
      vcoModSnap_(state.getRawParameterValue(id::vcoModSnap)), envFull_(state.getRawParameterValue(id::envFull)),
      velToEnv_(state.getRawParameterValue(id::velToEnv)), polyVoices_(state.getRawParameterValue(id::polyVoices)),
      unisonVoices_(state.getRawParameterValue(id::unisonVoices)), unisonDetune_(state.getRawParameterValue(id::unisonDetune)),
      arpOctaves_(state.getRawParameterValue(id::arpOctaves)), shuffle_(state.getRawParameterValue(id::shuffle)),
      gateLength_(state.getRawParameterValue(id::gateLength)), tempo_(state.getRawParameterValue(id::tempo)),
      drift_(state.getRawParameterValue(id::drift)), vcfSaturation_(state.getRawParameterValue(id::vcfSaturation)),
      quality_(state.getRawParameterValue(id::quality)), vco2Fm_(state.getRawParameterValue(id::vco2Fm)),
      vco2FmEnv_(state.getRawParameterValue(id::vco2FmEnv)), delayTape_(state.getRawParameterValue(id::delayTape)),
      delayPingPong_(state.getRawParameterValue(id::delayPingPong)), reverbPreDelay_(state.getRawParameterValue(id::reverbPreDelay)) {
    static constexpr const char* ids[25] = {id::filterEnv, id::filterAttack, id::filterDecay, id::filterSustain, id::filterRelease, id::lfo2Rate,
                                            id::lfo2Wave,  id::lfo2Vco,      id::lfo2Vcf,     id::lfo2Pw,        id::highPass,      id::unisonWidth,
                                            id::chorus,    id::delayTime,    id::delaySync,   id::delayFeedback, id::delayMix,      id::mpe,
                                            id::modFx,     id::modFxRate,    id::modFxDepth,  id::modFxFeedback, id::reverbDecay,   id::reverbDamp,
                                            id::reverbMix};
    for (size_t i = 0; i < 25; ++i) more_[i] = state.getRawParameterValue(ids[i]);
    static constexpr const char* oscIds[27] = {id::vco2Level,  id::vco2Wave,   id::vco2Interval, id::vco2Fine,   id::vco2Sync,   id::ringLevel,  id::env3Attack, id::env3Decay,
                                               id::env3Sustain, id::env3Release, id::mod1Source,   id::mod1Dest,   id::mod1Amount, id::mod2Source, id::mod2Dest,   id::mod2Amount,
                                               id::mod3Source,  id::mod3Dest,    id::mod3Amount,   id::mod4Source, id::mod4Dest,   id::mod4Amount,
                                               id::waveLevel,   id::waveSet,     id::wavePosition, id::waveOctave, id::filterType};
    for (size_t i = 0; i < 27; ++i) osc_[i] = state.getRawParameterValue(oscIds[i]);
    for (const auto& modulatable : kModulatable)
        modulatable_[static_cast<size_t>(modulatable.target)] = dynamic_cast<const ModulatableParameter*>(state.getParameter(modulatable.id));
}

void PanelReader::read(sh1010::Panel& panel) const noexcept {
    using namespace sh1010;
    panel.lfoRate = lfoRate_->load();
    panel.lfoWave = static_cast<LfoWave>(index(lfoWave_));
    panel.vcoMod = vcoMod_->load();
    panel.range = static_cast<Range>(index(vcoRange_));
    panel.pulseWidth = pulseWidth_->load();
    panel.pwmMode = static_cast<PwmMode>(index(pwmMode_));
    panel.pulseLevel = mixPulse_->load();
    panel.sawLevel = mixSaw_->load();
    panel.subLevel = mixSub_->load();
    panel.subMode = static_cast<SubMode>(index(subMode_));
    panel.noiseLevel = mixNoise_->load();
    panel.cutoff = vcfFreq_->load();
    panel.resonance = vcfRes_->load();
    panel.vcfEnv = vcfEnv_->load();
    panel.vcfMod = vcfMod_->load();
    panel.vcfKybd = vcfKybd_->load();
    panel.vcaMode = static_cast<VcaMode>(index(vcaMode_));
    panel.gateTrig = static_cast<Cpu::GateTrig>(index(gateTrig_));
    panel.attack = envA_->load();
    panel.decay = envD_->load();
    panel.sustain = envS_->load();
    panel.release = envR_->load();
    panel.volume = volume_->load();
    panel.portamentoTime = portaTime_->load();
    panel.portamentoMode = static_cast<Cpu::Portamento>(index(portaMode_));
    panel.transpose = index(transpose_) - 1;
    panel.bendVco = bendVco_->load();
    panel.bendVcf = bendVcf_->load();
    panel.lfoMod = lfoMod_->load();
    panel.tune = tune_->load();
    panel.hold = hold_->load() > 0.5f;
    panel.keyTranspose = keyTranspose_->load() > 0.5f;
    panel.seqRecord = seqRecord_->load() > 0.5f;
    panel.arp = static_cast<Cpu::Arp>(index(arpMode_));
    panel.seq = static_cast<Cpu::Seq>(index(seqMode_));
    panel.lfoAdvanced = lfoAdvanced_->load() > 0.5f;
    panel.noiseVariation = noiseVariation_->load() > 0.5f;
    panel.assign = static_cast<Assign>(index(assignMode_));
    for (size_t i = 0; i < 3; ++i) {
        panel.chordOn[i] = chord_[i]->load() > 0.5f;
        panel.chordShift[i] = juce::roundToInt(chordShift_[i]->load());
    }
    panel.velocity = static_cast<VelocityCurve>(index(velocityCurve_));
    panel.masterTune = masterTune_->load();
    panel.leverSwitch = index(triggerMode_) == 0;
    panel.velToVcf = velToVcf_->load();
    panel.velToVca = velToVca_->load();
    panel.pressureToVcf = atToVcf_->load();
    panel.pressureToVca = atToVca_->load();
    panel.drive = drive_->load();
    panel.fmPulse = fm_[0]->load() > 0.5f;
    panel.fmSaw = fm_[1]->load() > 0.5f;
    panel.fmSub = fm_[2]->load() > 0.5f;
    panel.fmNoise = fm_[3]->load() > 0.5f;
    panel.fmAmount = fmAmount_->load();
    panel.filterTwoPole = filter12_->load() > 0.5f;
    panel.lfoInvert = lfoInvert_->load() > 0.5f;
    panel.lfoKeyTrigger = lfoKeyTrigger_->load() > 0.5f;
    panel.vcoModSnap = vcoModSnap_->load() > 0.5f;
    panel.envFull = envFull_->load() > 0.5f;
    panel.velToEnv = velToEnv_->load();
    panel.polyVoices = index(polyVoices_) + 1;
    panel.unisonVoices = index(unisonVoices_) + 2;
    panel.unisonDetune = unisonDetune_->load();
    panel.arpOctaves = index(arpOctaves_) + 1;
    panel.shuffle = shuffle_->load();
    panel.gateLength = std::max(0.05f, gateLength_->load()); // at the top the steps run into each other
    panel.filterEnv = more_[0]->load() > 0.5f;
    panel.filterAttack = more_[1]->load();
    panel.filterDecay = more_[2]->load();
    panel.filterSustain = more_[3]->load();
    panel.filterRelease = more_[4]->load();
    panel.lfo2Rate = more_[5]->load();
    panel.lfo2Wave = static_cast<sh1010::Lfo2Wave>(index(more_[6]));
    panel.lfo2Vco = more_[7]->load();
    panel.lfo2Vcf = more_[8]->load();
    panel.lfo2Pw = more_[9]->load();
    panel.highPass = more_[10]->load();
    panel.unisonWidth = more_[11]->load();
    panel.mpe = more_[17]->load() > 0.5f;
    panel.vco2Level = osc_[0]->load();
    panel.vco2Wave = static_cast<sh1010::Vco2Wave>(juce::jlimit(0, 2, index(osc_[1])));
    panel.vco2Interval = juce::roundToInt(osc_[2]->load());
    panel.vco2Fine = osc_[3]->load();
    panel.vco2Sync = osc_[4]->load() > 0.5f;
    panel.ringLevel = osc_[5]->load();
    panel.env3Attack = osc_[6]->load();
    panel.env3Decay = osc_[7]->load();
    panel.env3Sustain = osc_[8]->load();
    panel.env3Release = osc_[9]->load();
    for (size_t row = 0; row < 4; ++row) {
        panel.matrix[row].source = static_cast<sh1010::ModSource>(juce::jlimit(0, 8, index(osc_[10 + 3 * row])));
        panel.matrix[row].dest = static_cast<sh1010::ModDest>(juce::jlimit(0, 7, index(osc_[11 + 3 * row])));
        panel.matrix[row].amount = osc_[12 + 3 * row]->load();
    }
    panel.waveLevel = osc_[22]->load();
    panel.waveSet = static_cast<sh1010::WaveSet>(juce::jlimit(0, 3, index(osc_[23])));
    panel.wavePosition = osc_[24]->load();
    panel.waveOctave = juce::roundToInt(osc_[25]->load());
    panel.filterType = static_cast<sh1010::FilterType>(juce::jlimit(0, 3, index(osc_[26])));
    panel.drift = drift_->load();
    panel.filterSaturation = vcfSaturation_->load();
    panel.vco2Fm = vco2Fm_->load();
    panel.vco2FmEnv = vco2FmEnv_->load();

    // A CLAP host's monophonic modulation, on top of the values.
    const auto modulated = [this](sh1010::NoteTarget target, float& value, float low, float high) {
        if (const auto* parameter = modulatable_[static_cast<size_t>(target)])
            if (const float amount = parameter->monophonic(); amount != 0.0f) value = juce::jlimit(low, high, value + amount);
    };
    using T = sh1010::NoteTarget;
    modulated(T::Cutoff, panel.cutoff, 0.0f, 1.0f);
    modulated(T::Resonance, panel.resonance, 0.0f, 1.0f);
    modulated(T::VcfEnv, panel.vcfEnv, 0.0f, 1.0f);
    modulated(T::PulseWidth, panel.pulseWidth, 0.0f, 1.0f);
    modulated(T::PulseLevel, panel.pulseLevel, 0.0f, 1.0f);
    modulated(T::SawLevel, panel.sawLevel, 0.0f, 1.0f);
    modulated(T::SubLevel, panel.subLevel, 0.0f, 1.0f);
    modulated(T::NoiseLevel, panel.noiseLevel, 0.0f, 1.0f);
    modulated(T::Vco2Level, panel.vco2Level, 0.0f, 1.0f);
    modulated(T::WaveLevel, panel.waveLevel, 0.0f, 1.0f);
    modulated(T::WavePosition, panel.wavePosition, 0.0f, 1.0f);
    modulated(T::Tune, panel.tune, -1.0f, 1.0f);
    modulated(T::Saturation, panel.filterSaturation, 0.0f, 1.0f);
}

} // namespace sh1010plug
