// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "FactoryPresets.h"

#include <array>
#include <cstdint>
#include <cstring>

#include "Parameters.h"

namespace sh1010plug {

const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> presets = {
        // bank 1: bass
        {"Init", {}},
        {"Round Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.8f}, {id::mixSub, 0.6f}, {id::vcfFreq, 0.35f}, {id::vcfRes, 0.15f}, {id::vcfEnv, 0.45f}, {id::envD, 0.35f}, {id::envS, 0.2f}, {id::envR, 0.15f}, {id::vcfKybd, 0.3f}}},
        {"Acid Line", {{id::vcoRange, 2.0f}, {id::vcfFreq, 0.25f}, {id::vcfRes, 0.75f}, {id::vcfEnv, 0.65f}, {id::envD, 0.3f}, {id::envS, 0.0f}, {id::envR, 0.1f}, {id::portaMode, 2.0f}, {id::portaTime, 0.25f}}},
        {"Sub Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.0f}, {id::mixSub, 1.0f}, {id::mixPulse, 0.3f}, {id::vcfFreq, 0.3f}, {id::vcfEnv, 0.2f}, {id::envD, 0.4f}, {id::envS, 0.6f}, {id::envR, 0.2f}}},
        {"Pulse Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::pulseWidth, 0.5f}, {id::mixSub, 0.4f}, {id::vcfFreq, 0.4f}, {id::vcfRes, 0.25f}, {id::vcfEnv, 0.5f}, {id::envD, 0.3f}, {id::envS, 0.1f}, {id::envR, 0.12f}}},
        {"Rubber Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.7f}, {id::mixPulse, 0.5f}, {id::pwmMode, 0.0f}, {id::pulseWidth, 0.6f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.45f}, {id::vcfEnv, 0.55f}, {id::envD, 0.45f}, {id::envS, 0.0f}, {id::envR, 0.2f}}},
        {"Drive Bass", {{id::vcoRange, 2.0f}, {id::mixSub, 0.7f}, {id::subMode, 1.0f}, {id::vcfFreq, 0.45f}, {id::vcfRes, 0.3f}, {id::vcfEnv, 0.4f}, {id::envD, 0.4f}, {id::envS, 0.3f}, {id::drive, 0.6f}}},
        {"FM Growl", {{id::vcoRange, 2.0f}, {id::fmSaw, 1.0f}, {id::fmAmount, 0.45f}, {id::vcfFreq, 0.4f}, {id::vcfRes, 0.5f}, {id::vcfEnv, 0.4f}, {id::envD, 0.5f}, {id::envS, 0.3f}}},
        // bank 2: lead
        {"Saw Lead", {{id::vcfFreq, 0.6f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.35f}, {id::envS, 0.6f}, {id::portaMode, 0.0f}, {id::portaTime, 0.2f}, {id::lfoRate, 0.62f}}},
        {"Square Lead", {{id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::vcfFreq, 0.65f}, {id::vcfRes, 0.15f}, {id::lfoRate, 0.65f}}},
        {"PWM Lead", {{id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::pwmMode, 2.0f}, {id::pulseWidth, 0.7f}, {id::lfoRate, 0.45f}, {id::vcfEnv, 0.2f}, {id::chorus, 1.0f}}},
        {"Resonant Lead", {{id::vcfFreq, 0.45f}, {id::vcfRes, 0.8f}, {id::vcfEnv, 0.5f}, {id::envA, 0.05f}, {id::envD, 0.6f}, {id::envS, 0.4f}, {id::vcfKybd, 1.0f}, {id::delaySync, 3.0f}, {id::delayMix, 0.25f}}},
        {"Unison Lead", {{id::assignMode, 1.0f}, {id::unisonVoices, 2.0f}, {id::unisonDetune, 0.5f}, {id::unisonWidth, 0.7f}, {id::mixSaw, 0.55f}, {id::mixPulse, 0.3f}, {id::vcfEnv, 0.25f}, {id::envR, 0.35f}}},
        {"Glide Lead", {{id::vcoRange, 4.0f}, {id::mixSaw, 0.8f}, {id::mixSub, 0.5f}, {id::portaMode, 0.0f}, {id::portaTime, 0.35f}, {id::vcfFreq, 0.55f}, {id::vcfRes, 0.3f}, {id::vcfEnv, 0.4f}, {id::delayTime, 0.55f}, {id::delayMix, 0.3f}}},
        {"Octave Lead", {{id::mixSub, 1.0f}, {id::mixPulse, 0.6f}, {id::vcfFreq, 0.6f}, {id::vcfRes, 0.25f}, {id::vcfEnv, 0.35f}}},
        {"Hollow Lead", {{id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::mixNoise, 0.08f}, {id::vcfFreq, 0.45f}, {id::vcfRes, 0.1f}, {id::vcfEnv, 0.15f}, {id::vcfKybd, 0.8f}, {id::envA, 0.25f}, {id::envS, 0.8f}, {id::envR, 0.35f}, {id::vcoMod, 0.04f}, {id::lfoRate, 0.68f}}},
        // bank 3: several voices
        {"Poly Saw", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::vcfFreq, 0.6f}, {id::envA, 0.02f}, {id::envD, 0.55f}, {id::envS, 0.6f}, {id::envR, 0.45f}, {id::chorus, 1.0f}}},
        {"Soft Pad", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.7f}, {id::mixPulse, 0.6f}, {id::pwmMode, 2.0f}, {id::pulseWidth, 0.6f}, {id::lfoRate, 0.4f}, {id::vcfFreq, 0.45f}, {id::vcfRes, 0.1f}, {id::vcfEnv, 0.25f}, {id::envA, 0.55f}, {id::envD, 0.6f}, {id::envS, 0.8f}, {id::envR, 0.65f}, {id::chorus, 3.0f}, {id::highPass, 0.15f}}},
        {"String Ensemble", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::vcfFreq, 0.58f}, {id::vcfEnv, 0.1f}, {id::envA, 0.4f}, {id::envS, 0.9f}, {id::envR, 0.55f}, {id::chorus, 4.0f}, {id::highPass, 0.2f}}},
        {"Pluck Keys", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.4f}, {id::mixPulse, 0.8f}, {id::pulseWidth, 0.4f}, {id::vcfFreq, 0.35f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.6f}, {id::envD, 0.3f}, {id::envS, 0.0f}, {id::envR, 0.3f}, {id::delaySync, 2.0f}, {id::delayMix, 0.25f}}},
        {"Organ", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::mixSub, 0.8f}, {id::vcfFreq, 0.6f}, {id::vcfEnv, 0.0f}, {id::vcaMode, 1.0f}, {id::chorus, 2.0f}}},
        {"Brass", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::vcfFreq, 0.35f}, {id::vcfRes, 0.1f}, {id::vcfEnv, 0.5f}, {id::envA, 0.18f}, {id::envS, 0.6f}}},
        {"Glass Bells", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 0.6f}, {id::fmPulse, 1.0f}, {id::fmAmount, 0.5f}, {id::filter12, 1.0f}, {id::vcfFreq, 0.55f}, {id::vcfRes, 0.6f}, {id::envD, 0.6f}, {id::envS, 0.0f}, {id::envR, 0.6f}, {id::delayMix, 0.3f}}},
        {"Wide Unison Pad", {{id::assignMode, 1.0f}, {id::unisonVoices, 6.0f}, {id::unisonDetune, 0.7f}, {id::unisonWidth, 1.0f}, {id::vcfFreq, 0.5f}, {id::vcfEnv, 0.2f}, {id::envA, 0.5f}, {id::envR, 0.6f}, {id::chorus, 4.0f}}},
        // bank 4: for arpeggio and sequencer, and effects
        {"Sequence Pluck", {{id::vcfFreq, 0.3f}, {id::vcfRes, 0.35f}, {id::vcfEnv, 0.6f}, {id::envD, 0.22f}, {id::envS, 0.0f}, {id::envR, 0.12f}, {id::delaySync, 2.0f}, {id::delayFeedback, 0.4f}, {id::delayMix, 0.3f}}},
        {"Sequence Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::pulseWidth, 0.3f}, {id::mixSub, 0.5f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.4f}, {id::vcfEnv, 0.5f}, {id::envD, 0.2f}, {id::envS, 0.0f}, {id::envR, 0.08f}, {id::gateLength, 0.35f}}},
        {"Arpeggio Glass", {{id::vcoRange, 4.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::pulseWidth, 0.5f}, {id::vcfFreq, 0.5f}, {id::vcfRes, 0.5f}, {id::vcfEnv, 0.4f}, {id::envD, 0.25f}, {id::envS, 0.1f}, {id::arpOctaves, 1.0f}, {id::delaySync, 2.0f}, {id::delayMix, 0.35f}, {id::chorus, 1.0f}}},
        {"Noise Hat", {{id::mixSaw, 0.0f}, {id::mixNoise, 0.6f}, {id::vcfFreq, 0.85f}, {id::vcfRes, 0.2f}, {id::envD, 0.12f}, {id::envS, 0.0f}, {id::envR, 0.1f}, {id::highPass, 0.6f}}},
        {"Laser Zap", {{id::vcfFreq, 0.15f}, {id::vcfRes, 0.9f}, {id::vcfEnv, 1.0f}, {id::envFull, 1.0f}, {id::envD, 0.25f}, {id::envS, 0.0f}, {id::envR, 0.15f}}},
        {"Wind", {{id::mixSaw, 0.0f}, {id::mixNoise, 1.0f}, {id::vcfFreq, 0.4f}, {id::vcfRes, 0.7f}, {id::vcfEnv, 0.0f}, {id::vcfMod, 0.5f}, {id::lfoRate, 0.2f}, {id::envA, 0.5f}, {id::envS, 1.0f}, {id::envR, 0.6f}}},
        {"Random Burble", {{id::mixSaw, 0.0f}, {id::mixPulse, 1.0f}, {id::pulseWidth, 0.5f}, {id::vcfFreq, 0.35f}, {id::vcfRes, 0.7f}, {id::vcfEnv, 0.0f}, {id::vcfMod, 0.6f}, {id::lfoWave, 2.0f}, {id::lfoRate, 0.7f}, {id::envS, 1.0f}, {id::delayMix, 0.3f}}},
        {"Wobble Bass", {{id::vcoRange, 2.0f}, {id::mixSub, 0.6f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.5f}, {id::vcfEnv, 0.1f}, {id::vcfMod, 0.55f}, {id::lfoSync, 7.0f}, {id::envS, 1.0f}, {id::drive, 0.3f}}},
        // bank 5: the second oscillator, in sync and through the ring modulator
        {"Sync Lead", {{id::mixSaw, 0.0f}, {id::vco2Level, 1.0f}, {id::vco2Sync, 1.0f}, {id::vco2Interval, 7.0f}, {id::mod1Source, 1.0f}, {id::mod1Dest, 1.0f}, {id::mod1Amount, 0.6f}, {id::env3Decay, 0.55f}, {id::env3Sustain, 0.2f}, {id::vcfFreq, 0.85f}, {id::vcfEnv, 0.0f}, {id::delayMix, 0.2f}, {id::reverbMix, 0.15f}}},
        {"Sync Sweep", {{id::mixSaw, 0.0f}, {id::vco2Level, 1.0f}, {id::vco2Sync, 1.0f}, {id::vco2Interval, 12.0f}, {id::mod1Source, 3.0f}, {id::mod1Dest, 1.0f}, {id::mod1Amount, 0.35f}, {id::mod2Source, 7.0f}, {id::mod2Dest, 1.0f}, {id::mod2Amount, 0.5f}, {id::lfoRate, 0.25f}, {id::vcfFreq, 0.8f}, {id::vcfEnv, 0.0f}, {id::envS, 1.0f}, {id::reverbMix, 0.2f}}},
        {"Fifth Lead", {{id::mixSaw, 0.8f}, {id::vco2Level, 0.7f}, {id::vco2Interval, 7.0f}, {id::vcfFreq, 0.5f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.4f}, {id::portaMode, 2.0f}, {id::portaTime, 0.3f}, {id::delaySync, 2.0f}, {id::delayMix, 0.2f}}},
        {"Detuned Saws", {{id::mixSaw, 0.8f}, {id::vco2Level, 0.8f}, {id::vco2Fine, 0.12f}, {id::vcfFreq, 0.6f}, {id::vcfEnv, 0.2f}, {id::envR, 0.4f}, {id::chorus, 1.0f}}},
        {"Octave Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.8f}, {id::vco2Level, 0.7f}, {id::vco2Wave, 1.0f}, {id::vco2Interval, -12.0f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.3f}, {id::vcfEnv, 0.5f}, {id::envD, 0.3f}, {id::envS, 0.2f}, {id::envR, 0.15f}}},
        {"Ring Bell", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::ringLevel, 1.0f}, {id::vco2Wave, 2.0f}, {id::vco2Interval, 7.0f}, {id::vcfFreq, 0.8f}, {id::vcfEnv, 0.0f}, {id::envD, 0.6f}, {id::envS, 0.0f}, {id::envR, 0.6f}, {id::reverbDecay, 0.6f}, {id::reverbMix, 0.3f}}},
        {"Ring Drone", {{id::mixSaw, 0.4f}, {id::ringLevel, 0.8f}, {id::vco2Interval, 5.0f}, {id::vco2Fine, 0.3f}, {id::mod1Source, 4.0f}, {id::mod1Dest, 1.0f}, {id::mod1Amount, 0.04f}, {id::lfo2Rate, 0.15f}, {id::vcfFreq, 0.5f}, {id::vcfRes, 0.3f}, {id::envA, 0.45f}, {id::envS, 1.0f}, {id::envR, 0.6f}, {id::reverbDecay, 0.8f}, {id::reverbMix, 0.35f}}},
        {"Sine Sub Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.6f}, {id::vco2Level, 0.8f}, {id::vco2Wave, 2.0f}, {id::vco2Interval, -12.0f}, {id::vcfFreq, 0.35f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.4f}, {id::envD, 0.35f}, {id::envS, 0.4f}, {id::envR, 0.15f}}},
        // bank 6: the wave oscillator
        {"Wave Sweep Pad", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::wavePosition, 0.4f}, {id::mod1Source, 4.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.4f}, {id::lfo2Rate, 0.2f}, {id::vcfFreq, 0.7f}, {id::vcfEnv, 0.0f}, {id::envA, 0.5f}, {id::envS, 0.9f}, {id::envR, 0.6f}, {id::chorus, 3.0f}, {id::reverbMix, 0.3f}}},
        {"Formant Voice", {{id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::waveSet, 1.0f}, {id::wavePosition, 0.15f}, {id::mod1Source, 1.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.7f}, {id::env3Attack, 0.35f}, {id::env3Decay, 0.6f}, {id::env3Sustain, 0.3f}, {id::vcfFreq, 0.8f}, {id::vcfEnv, 0.0f}, {id::envA, 0.1f}, {id::envS, 0.9f}, {id::portaMode, 2.0f}, {id::portaTime, 0.25f}, {id::reverbMix, 0.2f}}},
        {"Hollow Keys", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::waveSet, 2.0f}, {id::wavePosition, 0.2f}, {id::mod1Source, 5.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.6f}, {id::vcfFreq, 0.65f}, {id::vcfEnv, 0.2f}, {id::envD, 0.45f}, {id::envS, 0.2f}, {id::envR, 0.35f}, {id::delaySync, 2.0f}, {id::delayMix, 0.2f}}},
        {"Digital Bells", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::waveSet, 3.0f}, {id::wavePosition, 0.7f}, {id::waveOctave, 1.0f}, {id::mod1Source, 1.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, -0.5f}, {id::env3Sustain, 1.0f}, {id::env3Attack, 0.5f}, {id::vcfFreq, 0.85f}, {id::vcfEnv, 0.0f}, {id::envD, 0.6f}, {id::envS, 0.0f}, {id::envR, 0.6f}, {id::reverbDecay, 0.65f}, {id::reverbMix, 0.35f}}},
        {"Wave Bass", {{id::vcoRange, 2.0f}, {id::mixSaw, 0.0f}, {id::mixSub, 0.5f}, {id::waveLevel, 1.0f}, {id::mod1Source, 1.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.8f}, {id::env3Decay, 0.3f}, {id::vcfFreq, 0.55f}, {id::vcfEnv, 0.2f}, {id::envD, 0.4f}, {id::envS, 0.5f}, {id::envR, 0.15f}}},
        {"Glass Pad", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.3f}, {id::waveLevel, 0.9f}, {id::waveSet, 3.0f}, {id::wavePosition, 0.2f}, {id::mod1Source, 3.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.25f}, {id::lfoRate, 0.3f}, {id::vcfFreq, 0.6f}, {id::vcfEnv, 0.1f}, {id::envA, 0.4f}, {id::envS, 0.8f}, {id::envR, 0.6f}, {id::modFx, 1.0f}, {id::modFxRate, 0.2f}, {id::reverbMix, 0.3f}}},
        {"Wheel Morph", {{id::assignMode, 1.0f}, {id::unisonVoices, 2.0f}, {id::unisonDetune, 0.4f}, {id::unisonWidth, 0.7f}, {id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::waveSet, 1.0f}, {id::mod1Source, 7.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 1.0f}, {id::mod2Source, 6.0f}, {id::mod2Dest, 7.0f}, {id::mod2Amount, 0.5f}, {id::vcfFreq, 0.75f}, {id::vcfEnv, 0.1f}, {id::envS, 0.9f}, {id::delayMix, 0.2f}}},
        {"Wave Sequence", {{id::mixSaw, 0.0f}, {id::waveLevel, 1.0f}, {id::waveSet, 3.0f}, {id::wavePosition, 0.3f}, {id::mod1Source, 8.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, 0.6f}, {id::mod2Source, 1.0f}, {id::mod2Dest, 7.0f}, {id::mod2Amount, 0.4f}, {id::env3Decay, 0.2f}, {id::vcfFreq, 0.6f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.3f}, {id::envD, 0.22f}, {id::envS, 0.0f}, {id::envR, 0.12f}, {id::delaySync, 2.0f}, {id::delayFeedback, 0.4f}, {id::delayMix, 0.3f}}},
        // bank 7: the filter's other outputs, the matrix and the newer effects
        {"Band Pass Sweep", {{id::mixSaw, 0.25f}, {id::mixPulse, 0.25f}, {id::pulseWidth, 0.4f}, {id::filterType, 1.0f}, {id::vcfFreq, 0.45f}, {id::vcfRes, 0.5f}, {id::vcfEnv, 0.0f}, {id::vcfMod, 0.5f}, {id::lfoRate, 0.25f}, {id::envS, 1.0f}, {id::reverbMix, 0.2f}}},
        {"High Pass Strings", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.6f}, {id::filterType, 2.0f}, {id::vcfFreq, 0.35f}, {id::vcfEnv, 0.0f}, {id::vcfKybd, 0.3f}, {id::envA, 0.4f}, {id::envS, 0.9f}, {id::envR, 0.55f}, {id::chorus, 4.0f}, {id::reverbMix, 0.3f}}},
        {"Notch Phase Pad", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.5f}, {id::mixPulse, 0.32f}, {id::pulseWidth, 0.5f}, {id::filterType, 3.0f}, {id::vcfFreq, 0.5f}, {id::vcfEnv, 0.0f}, {id::mod1Source, 4.0f}, {id::mod1Dest, 4.0f}, {id::mod1Amount, 0.3f}, {id::lfo2Rate, 0.12f}, {id::envA, 0.5f}, {id::envS, 0.9f}, {id::envR, 0.6f}, {id::modFx, 1.0f}, {id::modFxRate, 0.15f}, {id::reverbMix, 0.3f}}},
        {"Phaser Clav", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::mixSaw, 0.0f}, {id::mixPulse, 0.85f}, {id::pulseWidth, 0.6f}, {id::vcfFreq, 0.45f}, {id::vcfRes, 0.3f}, {id::vcfEnv, 0.5f}, {id::envD, 0.3f}, {id::envS, 0.0f}, {id::envR, 0.2f}, {id::modFx, 1.0f}, {id::modFxRate, 0.4f}, {id::modFxFeedback, 0.6f}}},
        {"Flanger Jet", {{id::assignMode, 1.0f}, {id::unisonVoices, 1.0f}, {id::unisonDetune, 0.3f}, {id::mixSaw, 0.45f}, {id::mixNoise, 0.15f}, {id::vcfFreq, 0.8f}, {id::vcfEnv, 0.0f}, {id::envS, 1.0f}, {id::envR, 0.4f}, {id::modFx, 2.0f}, {id::modFxRate, 0.12f}, {id::modFxDepth, 0.9f}, {id::modFxFeedback, 0.7f}}},
        {"Cathedral", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.42f}, {id::mixPulse, 0.42f}, {id::pulseWidth, 0.5f}, {id::vcfFreq, 0.45f}, {id::vcfEnv, 0.15f}, {id::envA, 0.4f}, {id::envS, 0.8f}, {id::envR, 0.6f}, {id::highPass, 0.15f}, {id::reverbDecay, 0.9f}, {id::reverbDamp, 0.3f}, {id::reverbMix, 0.5f}}},
        {"Velocity Brass", {{id::assignMode, 2.0f}, {id::polyVoices, 5.0f}, {id::vcfFreq, 0.25f}, {id::vcfRes, 0.1f}, {id::vcfEnv, 0.4f}, {id::mod1Source, 5.0f}, {id::mod1Dest, 4.0f}, {id::mod1Amount, 0.5f}, {id::mod2Source, 1.0f}, {id::mod2Dest, 0.0f}, {id::mod2Amount, -0.03f}, {id::env3Decay, 0.2f}, {id::envA, 0.15f}, {id::envS, 0.6f}, {id::reverbMix, 0.15f}}},
        {"Aftertouch Lead", {{id::mixSaw, 0.8f}, {id::vco2Interval, 12.0f}, {id::vco2Sync, 1.0f}, {id::mod1Source, 6.0f}, {id::mod1Dest, 4.0f}, {id::mod1Amount, 0.4f}, {id::mod2Source, 7.0f}, {id::mod2Dest, 3.0f}, {id::mod2Amount, 1.0f}, {id::mod3Source, 7.0f}, {id::mod3Dest, 1.0f}, {id::mod3Amount, 0.3f}, {id::vcfFreq, 0.5f}, {id::vcfRes, 0.3f}, {id::vcfEnv, 0.3f}, {id::portaMode, 2.0f}, {id::portaTime, 0.2f}, {id::delaySync, 2.0f}, {id::delayMix, 0.25f}}},
        // bank 8: for the sequencer in poly mode, each with the pattern of its slot (select both, then PLAY)
        {"Chord Stream", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.26f}, {id::mixPulse, 0.33f}, {id::pulseWidth, 0.4f}, {id::vcfFreq, 0.32f}, {id::vcfRes, 0.2f}, {id::vcfEnv, 0.55f}, {id::envD, 0.42f}, {id::envS, 0.0f}, {id::envR, 0.5f}, {id::chorus, 1.0f}, {id::delaySync, 2.0f}, {id::delayFeedback, 0.4f}, {id::delayMix, 0.28f}, {id::reverbMix, 0.2f}}},
        {"Broken Glass", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.0f}, {id::waveLevel, 0.48f}, {id::waveSet, 3.0f}, {id::wavePosition, 0.6f}, {id::waveOctave, 1.0f}, {id::mod1Source, 1.0f}, {id::mod1Dest, 7.0f}, {id::mod1Amount, -0.4f}, {id::env3Sustain, 1.0f}, {id::env3Attack, 0.4f}, {id::vcfFreq, 0.8f}, {id::vcfEnv, 0.0f}, {id::envD, 0.6f}, {id::envS, 0.0f}, {id::envR, 0.7f}, {id::delaySync, 2.0f}, {id::delayMix, 0.2f}, {id::reverbDecay, 0.7f}, {id::reverbMix, 0.35f}}},
        {"Slide Brass", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.7f}, {id::mixPulse, 0.3f}, {id::pulseWidth, 0.3f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.12f}, {id::vcfEnv, 0.4f}, {id::envA, 0.2f}, {id::envD, 0.5f}, {id::envS, 0.65f}, {id::envR, 0.4f}, {id::portaTime, 0.3f}, {id::chorus, 3.0f}, {id::reverbMix, 0.2f}}},
        {"Stab Machine", {{id::assignMode, 2.0f}, {id::polyVoices, 7.0f}, {id::mixSaw, 0.24f}, {id::mixPulse, 0.24f}, {id::pulseWidth, 0.5f}, {id::mixSub, 0.12f}, {id::vcfFreq, 0.3f}, {id::vcfRes, 0.35f}, {id::vcfEnv, 0.6f}, {id::envD, 0.28f}, {id::envS, 0.0f}, {id::envR, 0.22f}, {id::delaySync, 2.0f}, {id::delayMix, 0.2f}}},
    };
    return presets;
}

namespace {

using Step = sh1010::Cpu::Step;

// A step: its note, the notes of its chord, how hard it is struck.
Step play(int note, std::array<uint8_t, 3> chord = {}, int velocity = 100) {
    Step step;
    step.note = static_cast<uint8_t>(note);
    step.chord = chord;
    step.velocity = static_cast<uint8_t>(velocity);
    return step;
}
Step rest() {
    Step step;
    step.rest = true;
    return step;
}
// Joined to the step before without a new trigger: its voices move on.
Step slide(Step step) {
    step.slide = true;
    return step;
}
Step with(Step step, int gate, int ratchet = 1, int chance = 100) {
    step.gate = static_cast<uint8_t>(gate);
    step.ratchet = static_cast<uint8_t>(ratchet);
    step.chance = static_cast<uint8_t>(chance);
    return step;
}

} // namespace

const std::vector<FactoryPattern>& factoryPatterns() {
    // The chords: D minor 7, B flat major 7, F major 7, C add 9, as a note and what sounds with it.
    static const std::vector<FactoryPattern> patterns = {
        // Chord Stream: plucked chords, three and three and two
        {56, {play(50, {57, 60, 65}), rest(), rest(), play(50, {57, 60, 65}, 78), rest(), rest(), play(50, {57, 60, 65}, 90), rest(),
              play(46, {53, 57, 62}), rest(), rest(), play(46, {53, 57, 62}, 78), rest(), play(48, {55, 60, 64}), rest(), play(48, {55, 62, 64}, 72)}},
        // Broken Glass: single notes and pairs, each ringing on under the next
        {57, {play(62), play(69, {}, 80), play(74, {77, 0, 0}), with(play(69, {}, 70), 0, 1, 70), play(65), play(72, {}, 80), play(76, {81, 0, 0}), play(72, {}, 70),
              play(58), play(65, {}, 80), play(70, {74, 0, 0}), with(play(65, {}, 70), 0, 1, 70), play(60), play(67, {}, 80), play(72, {76, 0, 0}), play(67, {}, 70)}},
        // Slide Brass: held chords that glide into the next
        {58, {play(50, {57, 60, 65}), slide(play(50, {57, 60, 65})), slide(play(50, {57, 60, 65})), slide(play(53, {57, 60, 64})), slide(play(53, {57, 60, 64})), slide(play(53, {57, 60, 64})), rest(), rest(),
              play(46, {53, 58, 62}), slide(play(46, {53, 58, 62})), slide(play(46, {53, 58, 62})), slide(play(48, {55, 60, 64})), slide(play(48, {55, 60, 64})), slide(play(48, {55, 60, 64})), rest(), with(play(48, {55, 60, 64}, 80), 40)}},
        // Stab Machine: a bass note and short chords off the beat, some repeated, one left to chance
        {59, {play(38, {}, 112), rest(), with(play(62, {65, 69, 72}), 30), rest(), play(38, {}, 104), with(play(62, {65, 69, 72}, 90), 40, 2), rest(), with(play(62, {65, 69, 72}, 80), 30, 1, 60),
              play(36, {}, 112), rest(), with(play(60, {64, 67, 71}), 30), rest(), play(36, {}, 104), with(play(60, {64, 67, 71}, 90), 30), with(play(60, {64, 67, 71}, 85), 50, 3), rest()}},
    };
    return patterns;
}

const char* factoryCategory(const char* name) {
    static const std::pair<const char*, const char*> categories[] = {
        {"Round Bass", "Bass"},
        {"Acid Line", "Bass"},
        {"Sub Bass", "Bass"},
        {"Pulse Bass", "Bass"},
        {"Rubber Bass", "Bass"},
        {"Drive Bass", "Bass"},
        {"FM Growl", "Bass"},
        {"Wobble Bass", "Bass"},
        {"Octave Bass", "Bass"},
        {"Sine Sub Bass", "Bass"},
        {"Wave Bass", "Bass"},
        {"Saw Lead", "Lead"},
        {"Square Lead", "Lead"},
        {"PWM Lead", "Lead"},
        {"Resonant Lead", "Lead"},
        {"Unison Lead", "Lead"},
        {"Glide Lead", "Lead"},
        {"Octave Lead", "Lead"},
        {"Hollow Lead", "Lead"},
        {"Sync Lead", "Lead"},
        {"Sync Sweep", "Lead"},
        {"Fifth Lead", "Lead"},
        {"Detuned Saws", "Lead"},
        {"Formant Voice", "Lead"},
        {"Wheel Morph", "Lead"},
        {"Aftertouch Lead", "Lead"},
        {"Soft Pad", "Pad"},
        {"String Ensemble", "Pad"},
        {"Wide Unison Pad", "Pad"},
        {"Wave Sweep Pad", "Pad"},
        {"Glass Pad", "Pad"},
        {"High Pass Strings", "Pad"},
        {"Notch Phase Pad", "Pad"},
        {"Cathedral", "Pad"},
        {"Poly Saw", "Keys"},
        {"Organ", "Keys"},
        {"Hollow Keys", "Keys"},
        {"Phaser Clav", "Keys"},
        {"Stab Machine", "Keys"},
        {"Pluck Keys", "Pluck"},
        {"Brass", "Brass"},
        {"Velocity Brass", "Brass"},
        {"Slide Brass", "Brass"},
        {"Glass Bells", "Bells"},
        {"Ring Bell", "Bells"},
        {"Digital Bells", "Bells"},
        {"Broken Glass", "Bells"},
        {"Sequence Pluck", "Sequence"},
        {"Sequence Bass", "Sequence"},
        {"Arpeggio Glass", "Sequence"},
        {"Wave Sequence", "Sequence"},
        {"Chord Stream", "Sequence"},
        {"Noise Hat", "Effect"},
        {"Laser Zap", "Effect"},
        {"Wind", "Effect"},
        {"Random Burble", "Effect"},
        {"Ring Drone", "Effect"},
        {"Band Pass Sweep", "Effect"},
        {"Flanger Jet", "Effect"},
    };
    for (const auto& [patch, category] : categories)
        if (std::strcmp(patch, name) == 0) return category;
    return "";
}

} // namespace sh1010plug
