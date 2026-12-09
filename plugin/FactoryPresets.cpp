// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "FactoryPresets.h"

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
    };
    return presets;
}

} // namespace sh1010plug
