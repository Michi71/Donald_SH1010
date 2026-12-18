// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The host parameters: one per control of the front panel, plus the clock
// source that stands in for the EXT CLK IN jack.
//
// The IDs are part of saved projects: never rename one, and add new
// parameters at the end of the layout.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <clap-juce-extensions/clap-juce-extensions.h>

#include <sh1010/synth.h>

namespace sh1010plug {

namespace id {
// MODULATOR
inline constexpr const char* lfoRate = "lfoRate";
inline constexpr const char* lfoWave = "lfoWave";
// VCO
inline constexpr const char* vcoMod = "vcoMod";
inline constexpr const char* vcoRange = "vcoRange";
inline constexpr const char* pulseWidth = "pulseWidth";
inline constexpr const char* pwmMode = "pwmMode";
// SOURCE MIXER
inline constexpr const char* mixPulse = "mixPulse";
inline constexpr const char* mixSaw = "mixSaw";
inline constexpr const char* mixSub = "mixSub";
inline constexpr const char* subMode = "subMode";
inline constexpr const char* mixNoise = "mixNoise";
// VCF
inline constexpr const char* vcfFreq = "vcfFreq";
inline constexpr const char* vcfRes = "vcfRes";
inline constexpr const char* vcfEnv = "vcfEnv";
inline constexpr const char* vcfMod = "vcfMod";
inline constexpr const char* vcfKybd = "vcfKybd";
// VCA
inline constexpr const char* vcaMode = "vcaMode";
// ENV
inline constexpr const char* gateTrig = "gateTrig";
inline constexpr const char* envA = "envA";
inline constexpr const char* envD = "envD";
inline constexpr const char* envS = "envS";
inline constexpr const char* envR = "envR";
// Controllers
inline constexpr const char* volume = "volume";
inline constexpr const char* portaTime = "portaTime";
inline constexpr const char* portaMode = "portaMode";
inline constexpr const char* transpose = "transpose";
inline constexpr const char* bendVco = "bendVco";
inline constexpr const char* bendVcf = "bendVcf";
inline constexpr const char* lfoMod = "lfoMod";
inline constexpr const char* tune = "tune";
// Function buttons
inline constexpr const char* hold = "hold";
inline constexpr const char* keyTranspose = "keyTranspose";
inline constexpr const char* seqRecord = "seqRecord";
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* arpMode = "arpMode";
inline constexpr const char* seqMode = "seqMode";
// EXT CLK IN
inline constexpr const char* clockSource = "clockSource";
inline constexpr const char* clockDivision = "clockDivision";
// Beyond the SH-101 (after the SH-01A)
inline constexpr const char* lfoAdvanced = "lfoAdvanced";
inline constexpr const char* noiseVariation = "noiseVariation";
inline constexpr const char* assignMode = "assignMode";
inline constexpr const char* chord2 = "chord2";
inline constexpr const char* chord3 = "chord3";
inline constexpr const char* chord4 = "chord4";
inline constexpr const char* chordShift2 = "chordShift2";
inline constexpr const char* chordShift3 = "chordShift3";
inline constexpr const char* chordShift4 = "chordShift4";
inline constexpr const char* velocityCurve = "velocityCurve";
inline constexpr const char* masterTune = "masterTune";
// Beyond the SH-101 (after Softube's Model 82)
inline constexpr const char* lfoSync = "lfoSync";
inline constexpr const char* triggerMode = "triggerMode";
inline constexpr const char* velToVcf = "velToVcf";
inline constexpr const char* velToVca = "velToVca";
inline constexpr const char* atToVcf = "atToVcf";
inline constexpr const char* atToVca = "atToVca";
inline constexpr const char* drive = "drive";
inline constexpr const char* doubling = "doubling";
// Beyond the SH-101 (after the TAL BassLine 101)
inline constexpr const char* fmPulse = "fmPulse";
inline constexpr const char* fmSaw = "fmSaw";
inline constexpr const char* fmSub = "fmSub";
inline constexpr const char* fmNoise = "fmNoise";
inline constexpr const char* fmAmount = "fmAmount";
inline constexpr const char* filter12 = "filter12";
inline constexpr const char* lfoInvert = "lfoInvert";
inline constexpr const char* lfoKeyTrigger = "lfoKeyTrigger";
inline constexpr const char* vcoModSnap = "vcoModSnap";
inline constexpr const char* envFull = "envFull";
inline constexpr const char* velToEnv = "velToEnv";
// Beyond the SH-101: voices, arpeggio and sequencer
inline constexpr const char* polyVoices = "polyVoices";
inline constexpr const char* unisonVoices = "unisonVoices";
inline constexpr const char* unisonDetune = "unisonDetune";
inline constexpr const char* arpOctaves = "arpOctaves";
inline constexpr const char* shuffle = "shuffle";
inline constexpr const char* gateLength = "gateLength";
inline constexpr const char* tempo = "tempo";
// Beyond the SH-101: more to shape the sound with
inline constexpr const char* filterEnv = "filterEnv";
inline constexpr const char* filterAttack = "filterAttack";
inline constexpr const char* filterDecay = "filterDecay";
inline constexpr const char* filterSustain = "filterSustain";
inline constexpr const char* filterRelease = "filterRelease";
inline constexpr const char* lfo2Rate = "lfo2Rate";
inline constexpr const char* lfo2Wave = "lfo2Wave";
inline constexpr const char* lfo2Vco = "lfo2Vco";
inline constexpr const char* lfo2Vcf = "lfo2Vcf";
inline constexpr const char* lfo2Pw = "lfo2Pw";
inline constexpr const char* highPass = "highPass";
inline constexpr const char* unisonWidth = "unisonWidth";
inline constexpr const char* chorus = "chorus";
inline constexpr const char* delayTime = "delayTime";
inline constexpr const char* delaySync = "delaySync";
inline constexpr const char* delayFeedback = "delayFeedback";
inline constexpr const char* delayMix = "delayMix";
inline constexpr const char* mpe = "mpe";
// Not in the SH-101: a phaser or flanger before the chorus, a reverb behind the delay
inline constexpr const char* modFx = "modFx";
inline constexpr const char* modFxRate = "modFxRate";
inline constexpr const char* modFxDepth = "modFxDepth";
inline constexpr const char* modFxFeedback = "modFxFeedback";
inline constexpr const char* reverbDecay = "reverbDecay";
inline constexpr const char* reverbDamp = "reverbDamp";
inline constexpr const char* reverbMix = "reverbMix";
// Not in the SH-101: a second oscillator, a third envelope and four rows of a modulation matrix
inline constexpr const char* vco2Level = "vco2Level";
inline constexpr const char* vco2Wave = "vco2Wave";
inline constexpr const char* vco2Interval = "vco2Interval";
inline constexpr const char* vco2Fine = "vco2Fine";
inline constexpr const char* vco2Sync = "vco2Sync";
inline constexpr const char* ringLevel = "ringLevel";
inline constexpr const char* env3Attack = "env3Attack";
inline constexpr const char* env3Decay = "env3Decay";
inline constexpr const char* env3Sustain = "env3Sustain";
inline constexpr const char* env3Release = "env3Release";
inline constexpr const char* mod1Source = "mod1Source";
inline constexpr const char* mod1Dest = "mod1Dest";
inline constexpr const char* mod1Amount = "mod1Amount";
inline constexpr const char* mod2Source = "mod2Source";
inline constexpr const char* mod2Dest = "mod2Dest";
inline constexpr const char* mod2Amount = "mod2Amount";
inline constexpr const char* mod3Source = "mod3Source";
inline constexpr const char* mod3Dest = "mod3Dest";
inline constexpr const char* mod3Amount = "mod3Amount";
inline constexpr const char* mod4Source = "mod4Source";
inline constexpr const char* mod4Dest = "mod4Dest";
inline constexpr const char* mod4Amount = "mod4Amount";
// Not in the SH-101: an oscillator that reads tables, and more outputs of the filter
inline constexpr const char* waveLevel = "waveLevel";
inline constexpr const char* waveSet = "waveSet";
inline constexpr const char* wavePosition = "wavePosition";
inline constexpr const char* waveOctave = "waveOctave";
inline constexpr const char* filterType = "filterType";
// Not in the SH-101: the voices a little unlike each other
inline constexpr const char* drift = "drift";
// Not in the SH-101: the filter's stages saturate
inline constexpr const char* vcfSaturation = "vcfSaturation";
// Not in the SH-101: the voices at twice the rate again (not part of a patch)
inline constexpr const char* quality = "quality";
// Not in the SH-101: linear FM of the first oscillator by the second
inline constexpr const char* vco2Fm = "vco2Fm";
inline constexpr const char* vco2FmEnv = "vco2FmEnv";
// Not in the SH-101: the delay as an echo machine, crossing sides; the reverb setting in later
inline constexpr const char* delayTape = "delayTape";
inline constexpr const char* delayPingPong = "delayPingPong";
inline constexpr const char* reverbPreDelay = "reverbPreDelay";
} // namespace id

// The parameters a patch holds: the sound, without what belongs to the
// performance (volume, tune, hold, arpeggio, sequencer, clock, velocity curve,
// trigger mode). Saved patches go by position: add new ones at the end.
inline constexpr const char* kPatchParameters[] = {
    id::lfoRate,  id::lfoWave,  id::vcoMod,      id::vcoRange,       id::pulseWidth, id::pwmMode,   id::mixPulse,    id::mixSaw,
    id::mixSub,   id::subMode,  id::mixNoise,    id::vcfFreq,        id::vcfRes,     id::vcfEnv,    id::vcfMod,      id::vcfKybd,
    id::vcaMode,  id::gateTrig, id::envA,        id::envD,           id::envS,       id::envR,      id::portaTime,   id::portaMode,
    id::transpose, id::bendVco, id::bendVcf,     id::lfoMod,         id::lfoAdvanced, id::noiseVariation, id::assignMode, id::chord2,
    id::chord3,   id::chord4,   id::chordShift2, id::chordShift3,    id::chordShift4,
    id::lfoSync,  id::velToVcf, id::velToVca,    id::atToVcf,        id::atToVca,    id::drive,     id::doubling,
    id::fmPulse,  id::fmSaw,    id::fmSub,       id::fmNoise,        id::fmAmount,   id::filter12,  id::lfoInvert,   id::lfoKeyTrigger,
    id::vcoModSnap, id::envFull, id::velToEnv,
    id::polyVoices, id::unisonVoices, id::unisonDetune, id::arpOctaves, id::shuffle, id::gateLength,
    id::filterEnv, id::filterAttack, id::filterDecay, id::filterSustain, id::filterRelease,
    id::lfo2Rate, id::lfo2Wave, id::lfo2Vco, id::lfo2Vcf, id::lfo2Pw, id::highPass, id::unisonWidth,
    id::chorus, id::delayTime, id::delaySync, id::delayFeedback, id::delayMix,
    id::modFx, id::modFxRate, id::modFxDepth, id::modFxFeedback, id::reverbDecay, id::reverbDamp, id::reverbMix,
    id::vco2Level, id::vco2Wave, id::vco2Interval, id::vco2Fine, id::vco2Sync, id::ringLevel,
    id::env3Attack, id::env3Decay, id::env3Sustain, id::env3Release,
    id::mod1Source, id::mod1Dest, id::mod1Amount, id::mod2Source, id::mod2Dest, id::mod2Amount,
    id::mod3Source, id::mod3Dest, id::mod3Amount, id::mod4Source, id::mod4Dest, id::mod4Amount,
    id::waveLevel, id::waveSet, id::wavePosition, id::waveOctave, id::filterType,
    id::drift, id::vcfSaturation, id::vco2Fm, id::vco2FmEnv, id::delayTape, id::delayPingPong, id::reverbPreDelay,
};
inline constexpr int kPatchParameterCount = static_cast<int>(sizeof(kPatchParameters) / sizeof(kPatchParameters[0]));

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Not in the SH-101: the parameters a CLAP host may modulate, as a whole (monophonic) or for one note alone
// (polyphonic), with the engine's target of each. The modulation is added to the value and never stored.
struct Modulatable {
    const char* id;
    sh1010::NoteTarget target;
};
inline constexpr Modulatable kModulatable[] = {
    {id::vcfFreq, sh1010::NoteTarget::Cutoff},          {id::vcfRes, sh1010::NoteTarget::Resonance},
    {id::vcfEnv, sh1010::NoteTarget::VcfEnv},           {id::pulseWidth, sh1010::NoteTarget::PulseWidth},
    {id::mixPulse, sh1010::NoteTarget::PulseLevel},     {id::mixSaw, sh1010::NoteTarget::SawLevel},
    {id::mixSub, sh1010::NoteTarget::SubLevel},         {id::mixNoise, sh1010::NoteTarget::NoiseLevel},
    {id::vco2Level, sh1010::NoteTarget::Vco2Level},     {id::waveLevel, sh1010::NoteTarget::WaveLevel},
    {id::wavePosition, sh1010::NoteTarget::WavePosition}, {id::tune, sh1010::NoteTarget::Tune},
    {id::vcfSaturation, sh1010::NoteTarget::Saturation},
};
static_assert(std::size(kModulatable) == sh1010::kNoteTargets);

// Where the modulation of one note goes: the processor, on the audio thread.
struct NoteModulationSink {
    virtual ~NoteModulationSink() = default;
    virtual void noteModulation(int32_t noteId, int16_t channel, int16_t key, sh1010::NoteTarget target, float amount) noexcept = 0;
};

class ModulatableParameter final : public juce::AudioParameterFloat, public clap_juce_extensions::clap_juce_parameter_capabilities {
  public:
    ModulatableParameter(const juce::ParameterID& parameterId, const juce::String& parameterName, juce::NormalisableRange<float> values,
                         float def, const juce::AudioParameterFloatAttributes& attributes, sh1010::NoteTarget target)
        : juce::AudioParameterFloat(parameterId, parameterName, values, def, attributes), target_(target) {}

    bool supportsMonophonicModulation() override { return true; }
    bool supportsPolyphonicModulation() override { return true; }
    // A host's amount that is not a number (NaN, infinite) is taken as none: it would stick in the filters.
    void applyMonophonicModulation(double amount) override {
        monophonic_.store(std::isfinite(amount) ? static_cast<float>(amount) : 0.0f, std::memory_order_relaxed);
    }
    void applyPolyphonicModulation(int32_t noteId, int16_t /*port*/, int16_t channel, int16_t key, double amount) override {
        if (!std::isfinite(amount)) amount = 0.0;
        if (auto* sink = sink_.load(std::memory_order_acquire)) sink->noteModulation(noteId, channel, key, target_, static_cast<float>(amount));
    }

    float monophonic() const noexcept { return monophonic_.load(std::memory_order_relaxed); }
    void setSink(NoteModulationSink* sink) noexcept { sink_.store(sink, std::memory_order_release); }

  private:
    sh1010::NoteTarget target_;
    std::atomic<float> monophonic_{0.0f};
    std::atomic<NoteModulationSink*> sink_{nullptr};
};

// Steps per quarter note for an index of the clock division parameter.
double stepsPerBeat(int divisionIndex) noexcept;

// Cycles of the LFO per quarter note for an index of the LFO sync parameter
// (index 0 is "off").
double lfoCyclesPerBeat(int syncIndex) noexcept;

// Raw-value pointers resolved once; read() fills the panel on the audio
// thread without allocating.
class PanelReader {
  public:
    explicit PanelReader(juce::AudioProcessorValueTreeState& state);
    void read(sh1010::Panel& panel) const noexcept;
    int clockSource() const noexcept { return static_cast<int>(clockSource_->load() + 0.5f); } // 0 LFO, 1 host, 2 own tempo
    int quality() const noexcept { return static_cast<int>(quality_->load() + 0.5f); } // 0 normal, 1 HQ, 2 HQ when rendered offline
    double tempo() const noexcept { return static_cast<double>(tempo_->load()); }
    bool mpe() const noexcept { return more_[17]->load() > 0.5f; }
    bool midiOut() const noexcept { return midiOut_->load() > 0.5f; } // the sequencer's and the arpeggio's notes go to the host
    int chorus() const noexcept { return static_cast<int>(more_[12]->load() + 0.5f); }
    float delayTime() const noexcept { return more_[13]->load(); }
    int delaySync() const noexcept { return static_cast<int>(more_[14]->load() + 0.5f); }
    float delayFeedback() const noexcept { return more_[15]->load(); }
    float delayMix() const noexcept { return more_[16]->load(); }
    int modFx() const noexcept { return static_cast<int>(more_[18]->load() + 0.5f); }
    float modFxRate() const noexcept { return more_[19]->load(); }
    float modFxDepth() const noexcept { return more_[20]->load(); }
    float modFxFeedback() const noexcept { return more_[21]->load(); }
    float reverbDecay() const noexcept { return more_[22]->load(); }
    float reverbDamp() const noexcept { return more_[23]->load(); }
    float reverbMix() const noexcept { return more_[24]->load(); }
    float delayTape() const noexcept { return delayTape_->load(); }
    bool delayPingPong() const noexcept { return delayPingPong_->load() > 0.5f; }
    float reverbPreDelay() const noexcept { return reverbPreDelay_->load(); }
    int clockDivision() const noexcept { return static_cast<int>(clockDivision_->load() + 0.5f); }
    int lfoSync() const noexcept { return static_cast<int>(lfoSync_->load() + 0.5f); }
    float doubling() const noexcept { return doubling_->load(); }

  private:
    std::atomic<float>* lfoRate_;
    std::atomic<float>* lfoWave_;
    std::atomic<float>* vcoMod_;
    std::atomic<float>* vcoRange_;
    std::atomic<float>* pulseWidth_;
    std::atomic<float>* pwmMode_;
    std::atomic<float>* mixPulse_;
    std::atomic<float>* mixSaw_;
    std::atomic<float>* mixSub_;
    std::atomic<float>* subMode_;
    std::atomic<float>* mixNoise_;
    std::atomic<float>* vcfFreq_;
    std::atomic<float>* vcfRes_;
    std::atomic<float>* vcfEnv_;
    std::atomic<float>* vcfMod_;
    std::atomic<float>* vcfKybd_;
    std::atomic<float>* vcaMode_;
    std::atomic<float>* gateTrig_;
    std::atomic<float>* envA_;
    std::atomic<float>* envD_;
    std::atomic<float>* envS_;
    std::atomic<float>* envR_;
    std::atomic<float>* volume_;
    std::atomic<float>* portaTime_;
    std::atomic<float>* portaMode_;
    std::atomic<float>* transpose_;
    std::atomic<float>* bendVco_;
    std::atomic<float>* bendVcf_;
    std::atomic<float>* lfoMod_;
    std::atomic<float>* tune_;
    std::atomic<float>* hold_;
    std::atomic<float>* keyTranspose_;
    std::atomic<float>* seqRecord_;
    std::atomic<float>* midiOut_;
    std::atomic<float>* arpMode_;
    std::atomic<float>* seqMode_;
    std::atomic<float>* clockSource_;
    std::atomic<float>* clockDivision_;
    std::atomic<float>* lfoAdvanced_;
    std::atomic<float>* noiseVariation_;
    std::atomic<float>* assignMode_;
    std::atomic<float>* chord_[3];
    std::atomic<float>* chordShift_[3];
    std::atomic<float>* velocityCurve_;
    std::atomic<float>* masterTune_;
    std::atomic<float>* lfoSync_;
    std::atomic<float>* triggerMode_;
    std::atomic<float>* velToVcf_;
    std::atomic<float>* velToVca_;
    std::atomic<float>* atToVcf_;
    std::atomic<float>* atToVca_;
    std::atomic<float>* drive_;
    std::atomic<float>* doubling_;
    std::atomic<float>* fm_[4];
    std::atomic<float>* fmAmount_;
    std::atomic<float>* filter12_;
    std::atomic<float>* lfoInvert_;
    std::atomic<float>* lfoKeyTrigger_;
    std::atomic<float>* vcoModSnap_;
    std::atomic<float>* envFull_;
    std::atomic<float>* velToEnv_;
    std::atomic<float>* polyVoices_;
    std::atomic<float>* unisonVoices_;
    std::atomic<float>* unisonDetune_;
    std::atomic<float>* arpOctaves_;
    std::atomic<float>* shuffle_;
    std::atomic<float>* gateLength_;
    std::atomic<float>* tempo_;
    std::atomic<float>* drift_;
    std::atomic<float>* vcfSaturation_;
    std::atomic<float>* quality_;
    std::atomic<float>* vco2Fm_;
    std::atomic<float>* vco2FmEnv_;
    std::atomic<float>* delayTape_;
    std::atomic<float>* delayPingPong_;
    std::atomic<float>* reverbPreDelay_;
    std::array<const ModulatableParameter*, sh1010::kNoteTargets> modulatable_{}; // their monophonic modulation
    std::atomic<float>* more_[25]; // filterEnv ... reverbMix, in the order of their ids
    std::atomic<float>* osc_[27];  // vco2Level ... filterType, likewise
};

} // namespace sh1010plug
