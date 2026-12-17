// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Every number that ties the model to the instrument, in one place.
//
// "Specified" values come from the service notes (first edition, Nov. 1st
// 1982) and the owner's manual. "Schematic" values follow from the parts of
// the circuit diagram (the corrected one of the Open Music Labs wiki).
// "Measured on Softube's Model 82" values are what another model of the
// instrument does. "Chosen" values are given by none: they are placeholders set by
// reasoning about the circuit and are meant to be replaced by measurements of
// a real unit.
#pragma once

#include <cmath>

namespace sh1010::cal {

// ---- Specified ------------------------------------------------------------

// Service notes, SPECIFICATIONS. The envelope times are kept for reference:
// the model takes them from the parts below, which give 0.9 ms to 4 s for
// the attack and 3 ms to 10.8 s (to a tenth) for the decay. The cutoff range
// is kept for reference too: the model takes the FREQ slider from the
// measurement further down, which reaches beyond both ends.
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

// ---- Schematic ------------------------------------------------------------

// The sliders are 100k "B" (linear) parts except RATE (VR10), the two MOD
// depths (VR11, VR20) and attack, decay and release (VR22, VR23, VR25), which
// are "A" (audio taper) parts. An A taper reaches 15 % of its resistance at
// half travel; base^x runs through that point with a base of 32.
inline constexpr double kTaperBase = 32.0;
inline double taperA(double travel) { return (std::pow(kTaperBase, travel) - 1.0) / (kTaperBase - 1.0); }

// The envelope: C59 (4.7 uF) is charged and discharged through a 1M slider
// wired as a variable resistor, in series with R148 (attack), R141 (decay)
// and R164 (release). The time constant therefore follows the taper of the
// slider linearly. At the top that is 4.7 s, which reaches a tenth after
// 10.8 s: the "10 s" of the specification.
inline constexpr double kEnvCapFarad = 4.7e-6;
inline constexpr double kEnvPotOhms = 1.0e6;
inline constexpr double kAttackSeriesOhms = 220.0;
inline constexpr double kDecaySeriesOhms = 270.0;
inline constexpr double kReleaseSeriesOhms = 150.0;

// The source mixer: each slider feeds the filter's summing point through its
// own resistor, R112 820k (pulse), R111 470k (saw), R110 680k (sub) and
// R109 150k (noise). Pulse against saw follows from these and the CEM3340's
// output swings (supply less 1.5 V against two thirds of the supply). For
// the sub oscillator the same reasoning (the 4013's full swing, through 47k
// into the 100k slider) gives 0.68, but both models measured put it at 0.53
// to 0.54: see below. The level of the noise is not known from the diagram.
inline constexpr float kPulseLevel = 0.77f;
inline constexpr float kSawLevel = 1.0f;

// The filter's control voltage is summed by IC18b (feedback R192 33k): FREQ
// through R186 200k from a slider across the 15 V supply, ENV through R189
// 100k and MOD through R191 100k.
//
// A slider that feeds such a resistor is loaded by it and gives less than
// its travel in the middle: with the slider's resistance r times the load's,
// x / (1 + r x (1 - x)).
inline double loaded(double fraction, double potOverLoad) { return fraction / (1.0 + potOverLoad * fraction * (1.0 - fraction)); }
inline constexpr double kVcfModLoad = 1.0; // 100k slider into 100k
inline constexpr double kVcfEnvLoad = 1.0; // likewise; the TAL BassLine 101 shows this very curve

// ---- Measured on Softube's Model 82 ----------------------------------------
// What the documents do not give, taken from another model of the instrument
// (version 2.6.48, rendered offline) rather than guessed. These are that
// model's figures, not measurements of an SH-101.

// The LFO reaches the VCO and the VCF through 100k each; the depths stand for
// its amplitude. They are given for the triangle; the square wave is smaller
// and the random voltage a little larger.
// Depth of the MOD slider of the VCO at its top, in semitones each way.
inline constexpr float kVcoModSemis = 26.5f;
// Depth of the MOD slider of the VCF at its top, in octaves each way.
inline constexpr float kVcfModOctaves = 5.3f;
inline constexpr float kLfoSquareLevel = 0.75f;
inline constexpr float kLfoRandomLevel = 1.08f;
// Bender to VCF with the sensitivity slider at its top, in octaves each way.
inline constexpr float kBendVcfOctaves = 1.0f;
// LFO MOD (bender lever pushed away): depth at the knob's top; the knob
// works in proportion.
inline constexpr float kLeverVcoSemis = 10.75f;
inline constexpr float kLeverVcfOctaves = 0.97f;
// The noise at the top of its slider against the saw at the top of its own,
// set so that the two compare at the output as they do there (4.5 to 1 in
// effective value while the slider is low): at its top the noise runs well
// into the filter's ceiling.
inline constexpr float kNoiseLevel = 5.5f;

// Feedback gain of the filter with RES at its top, and the curve of the
// slider (the gain is the travel to this power). The four-pole loop
// oscillates from a gain of 4: that is reached just below 8 on the slider,
// and the height of the resonance below it follows the measurement within
// a decibel up to 6. (The filter also makes up half of the level the pass
// band loses to the feedback, in decibels, and limits at its output: see
// vcf.h.)
inline constexpr float kResonanceMax = 5.75f;
inline constexpr float kResonanceCurve = 1.5f;
// Level of the saw at the top of its mixer slider against the filter's
// ceiling of 1: the saw alone passes all but straight, two sources begin to
// be limited.
inline constexpr float kMixerGain = 0.67f;
// Make-up gain after the VCA: the saw alone at each plugin's default volume
// is as loud here as there.
inline constexpr float kOutputGain = 1.1f;
// Pulse width at the top of the slider (the specification says "50% ~ 0%").
inline constexpr float kMinPulseWidth = 0.007f;

// The FREQ slider: the oscillating filter's pitch was read at eight places
// of the slider. A loaded slider fits them within a twentieth of an octave,
// with a load close to the diagram's 100k into 200k (0.5). The span is wider
// than the specified 10 Hz to 20 kHz: 3.3 Hz at the bottom and, on paper,
// 38 kHz at the top, where the filter itself sets the limit.
inline constexpr double kVcfFreqLoad = 0.6;
inline constexpr float kVcfFreqOctaves = 13.5f;
inline constexpr float kVcfFreqZeroHz = 3.3f;
// Sweep of the ENV slider of the VCF at its top, in octaves: 8.4 there, 7.8
// in the TAL BassLine 101. (The diagram, by way of the attack time, had
// pointed to 12.5 octaves, give or take two.)
inline constexpr float kVcfEnvOctaves = 8.0f;
// The sub oscillator against the saw at the top of their sliders: 0.53
// there, 0.54 in the TAL BassLine 101.
inline constexpr float kSubLevel = 0.54f;
// The key at which the KYBD slider leaves the cutoff where it is, as a MIDI
// note: two octaves below the keyboard's lowest C.
inline constexpr int kKeyFollowZero = 36;

// ---- Chosen ---------------------------------------------------------------

// Concert pitch. The adjustment procedure tunes A to 442 Hz; the plugin uses
// today's 440 Hz and leaves the rest to the TUNE knob.
inline constexpr double kA4Hz = 440.0;

// The attack charges the capacitor towards a voltage above the peak. With
// the 4.7 s time constant above, the specified 4 s to the peak put that
// voltage at 1.75 times the peak.
inline constexpr float kAttackTarget = 1.75f;

// A trace of noise at the filter's input, 80 dB below a source at the top of
// its slider: what lets the filter start to oscillate with the mixer closed.
inline constexpr float kFilterHiss = 1.0e-4f;

// ---- Beyond the SH-101 (after Roland's SH-01A) -------------------------------
// None of these is in the SH-101; the SH-01A's documents name the functions
// but give no figures, so all of them are chosen.

// Top of the RATE slider with the LFO in its "advanced" mode.
inline constexpr float kLfoAdvancedMaxHz = 1000.0f;
// Voices of the unison, poly and chord modes: four in the SH-01A, here up
// to eight for unison and poly.
inline constexpr int kVoices = 8;
// Unison: detune of four voices in cents with the DETUNE slider in the
// middle (the top is twice that), and the level that keeps a stack of four
// about as loud as one voice. Other numbers of voices are spread evenly.
inline constexpr float kUnisonCents[4] = {-11.0f, -4.0f, 4.0f, 11.0f};
inline constexpr float kUnisonGain = 0.5f;
// Poly and chord: the voices add up, so the sum is taken down by the root of
// how many may sound at once. Up to two keep the level of one voice; a chord
// that still goes over full scale is caught by the limiter at the output.
inline constexpr float kPolyGain = 1.5f;
// Range of the master tune, in Hz for A4.
inline constexpr float kMasterTuneMinHz = 430.0f;
inline constexpr float kMasterTuneMaxHz = 450.0f;
// Key velocity: level at the softest touch for the light, medium and heavy
// curves (the SH-101's keyboard has no velocity: "fixed" plays every note at
// full level).
inline constexpr float kVelocityFloor[3] = {0.5f, 0.25f, 0.1f};

// ---- Beyond the SH-101 (after Softube's Model 82) ----------------------------
// Its manual names the functions without figures: all of these are chosen.

// Key velocity and aftertouch to the VCF with their sliders at the top, in
// octaves at the hardest touch.
inline constexpr float kVelocityVcfOctaves = 4.0f;
inline constexpr float kPressureVcfOctaves = 4.0f;
// DRIVE at its top: gain into the limiter, how far the limiter sits off
// centre, and the level taken back afterwards.
inline constexpr float kDriveGain = 30.0f;
inline constexpr float kDriveBias = 0.4f;
inline constexpr float kDriveMakeup = 1.4f;
// DOUBLING: the second voice comes this much later, and the delay sways by
// this much at this rate.
inline constexpr float kDoublingDelaySec = 0.018f;
inline constexpr float kDoublingSwaySec = 0.003f;
inline constexpr float kDoublingRateHz = 0.43f;

// ---- Beyond the SH-101 (after the TAL BassLine 101) ---------------------------

// Filter FM: a source of the VCO on the cutoff, in octaves each way with the
// amount at its top; the amount works by its square. As measured there.
inline constexpr float kFilterFmOctaves = 2.0f;
// ENV FULL widens the ENV slider's sweep 1.6 times there: 12.5 octaves at
// the top, which is also what the diagram had pointed to.
inline constexpr float kVcfEnvFullOctaves = 12.5f;
// Velocity into the depth of the filter's envelope, in octaves at the top
// of the slider and the hardest touch. There a middling touch adds 4.8
// octaves; the slider's curve there is not followed.
inline constexpr float kVelocityEnvOctaves = 9.5f;

// ---- Beyond the SH-101: chosen -------------------------------------------------

// The second LFO at the top of its sliders: an octave each way on the pitch
// (by the slider's square), four octaves each way on the cutoff.
inline constexpr float kLfo2VcoSemis = 12.0f;
inline constexpr float kLfo2VcfOctaves = 4.0f;
// MPE: the timbre controller (74) moves the cutoff this far each way.
inline constexpr float kMpeTimbreOctaves = 3.0f;
// MPE: the reach of a note's own pitch bend, in semitones (the usual 48).
inline constexpr float kMpeBendSemis = 48.0f;

// The VCA in GATE mode follows the gate through a short RC.
inline constexpr float kGateAttackSec = 0.001f;
inline constexpr float kGateReleaseSec = 0.004f;

// The filter's SATURATION at its top: the inverse of the difference at which
// a stage's OTA begins to bend. A saw alone at the top of its slider steps by
// about 1.3 at each period; at this figure such a step is already slewed.
inline constexpr float kVcfSaturation = 1.0f;

// Linear FM of the first oscillator by the second at the top of its knob: the
// modulation index, by which the second oscillator's swing of 1 multiplies
// the frequency. The knob works by its square.
inline constexpr float kVcoFmIndex = 3.0f;

// DRIFT at its top: how far the parts of one voice may stand from those of
// the next (each voice keeps its own offsets, drawn once), and how far the
// pitch of every voice wanders slowly about its place. The first voice is
// the reference: it keeps no offsets, it only wanders.
inline constexpr float kDriftCents = 6.0f;         // tuning, each way
inline constexpr float kDriftWanderCents = 3.0f;   // the slow wander of the pitch, each way
inline constexpr float kDriftWanderSec = 0.8f;     // its time constant ...
inline constexpr float kDriftWanderStepSec = 0.9f; // ... and how often, on average, it takes a new direction
inline constexpr float kDriftCutoffOctaves = 0.15f; // the cutoff, each way
inline constexpr float kDriftEnvTime = 0.12f;      // the envelopes' times, as a part, each way
inline constexpr float kDriftWidth = 0.06f;        // the pulse width's depth, each way

} // namespace sh1010::cal
