// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Every number that ties the model to the instrument, in one place.
//
// "Specified" values come from the service notes (first edition, Nov. 1st
// 1982) and the owner's manual in doc/. "Chosen" values are not given by any
// document in doc/: they are placeholders set by reasoning about the circuit
// and are meant to be replaced by measurements of a real unit.
#pragma once

namespace sh1010::cal {

// ---- Specified ------------------------------------------------------------

// Service notes, SPECIFICATIONS.
inline constexpr float kLfoMinHz = 0.1f;
inline constexpr float kLfoMaxHz = 30.0f;
inline constexpr float kAttackMinSec = 0.0015f;
inline constexpr float kAttackMaxSec = 4.0f;
inline constexpr float kDecayMinSec = 0.002f; // decay and release share the range
inline constexpr float kDecayMaxSec = 10.0f;
inline constexpr float kCutoffMinHz = 10.0f;
inline constexpr float kCutoffMaxHz = 20000.0f;
inline constexpr float kPortamentoMaxSec = 5.0f;
inline constexpr float kTuneCents = 50.0f;

// Owner's manual p. 31: "VCO Bend Sens ... (Max.: 1200 cents)".
inline constexpr float kBendVcoSemis = 12.0f;

// Owner's manual p. 30: with the range at 8' and the transpose switch in the
// middle, the lowest C of the keyboard is middle C. The keyboard has 32 keys
// from F to C, so in MIDI terms it spans 53 (F3) to 84 (C6).
inline constexpr int kLowestKey = 53;
inline constexpr int kLowestC = 60;
inline constexpr int kKeyCount = 32;

// Service notes, CPU PROGRAM: the sequencer holds 100 steps.
inline constexpr int kSequencerSteps = 100;

// ---- Chosen ---------------------------------------------------------------

// Concert pitch. The adjustment procedure tunes A to 442 Hz; the plugin uses
// today's 440 Hz and leaves the rest to the TUNE knob.
inline constexpr double kA4Hz = 440.0;

// Depth of the MOD slider of the VCO at its top, in semitones each way.
inline constexpr float kVcoModSemis = 12.0f;
// Depth of the MOD slider of the VCF at its top, in octaves each way.
inline constexpr float kVcfModOctaves = 5.0f;
// Sweep of the ENV slider of the VCF at its top, in octaves.
inline constexpr float kVcfEnvOctaves = 10.0f;
// Bender to VCF with the sensitivity slider at its top, in octaves each way.
inline constexpr float kBendVcfOctaves = 4.0f;
// LFO MOD (bender lever pushed away): depth at the knob's top.
inline constexpr float kLeverVcoSemis = 3.0f;
inline constexpr float kLeverVcfOctaves = 2.0f;

// Pulse width at the top of the slider (the specification says "50% ~ 0%";
// a pulse of zero width would be silent, so the model stops short of it).
inline constexpr float kMinPulseWidth = 0.05f;

// The envelope is an RC design: the attack charges towards a voltage above
// the peak, decay and release are exponential. The times of the
// specification are read as "from start to peak" for the attack and as four
// time constants for decay and release.
inline constexpr float kAttackTarget = 1.25f;
inline constexpr float kDecayTimeConstants = 4.0f;

// Feedback gain of the filter with RES at its top. The four-pole loop starts
// to oscillate at 4, so the oscillation sets in near the top of the slider,
// as the manual describes.
inline constexpr float kResonanceMax = 4.8f;

// Level of one source at the top of its mixer slider, at the filter input.
// The filter's input stage saturates softly around 1.
inline constexpr float kMixerGain = 0.35f;
// Make-up gain after the VCA.
inline constexpr float kOutputGain = 1.0f;

// The VCA in GATE mode follows the gate through a short RC.
inline constexpr float kGateAttackSec = 0.001f;
inline constexpr float kGateReleaseSec = 0.004f;

} // namespace sh1010::cal
