// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The ADSR. A capacitor is charged towards a voltage above the peak (attack),
// then discharged towards the sustain level (decay) and, once the gate is
// gone, towards zero (release). A trigger while the gate is on starts the
// attack again from wherever the voltage stands.
#pragma once

#include <cmath>

#include "calibration.h"

namespace sh1010 {

class Envelope {
  public:
    void reset() {
        level_ = 0.0;
        stage_ = Stage::Release;
        gate_ = false;
    }

    // The four sliders, 0..1, and the rate the envelope runs at.
    void set(float attack, float decay, float sustain, float release, double sampleRate) {
        const double attackSec = cal::kAttackMinSec * std::pow(static_cast<double>(cal::kAttackMaxSec / cal::kAttackMinSec), attack);
        const double decaySec = cal::kDecayMinSec * std::pow(static_cast<double>(cal::kDecayMaxSec / cal::kDecayMinSec), decay);
        const double releaseSec = cal::kDecayMinSec * std::pow(static_cast<double>(cal::kDecayMaxSec / cal::kDecayMinSec), release);
        // The attack reaches 1 on its way to kAttackTarget after attackSec.
        const double attackTau = attackSec / std::log(kTarget / (kTarget - 1.0));
        attack_ = 1.0 - std::exp(-1.0 / (attackTau * sampleRate));
        decay_ = 1.0 - std::exp(-static_cast<double>(cal::kDecayTimeConstants) / (decaySec * sampleRate));
        release_ = 1.0 - std::exp(-static_cast<double>(cal::kDecayTimeConstants) / (releaseSec * sampleRate));
        sustain_ = sustain;
    }

    void retrigger() {
        if (gate_) stage_ = Stage::Attack;
    }

    float process(bool gate) {
        if (gate != gate_) {
            gate_ = gate;
            stage_ = gate ? Stage::Attack : Stage::Release;
        }
        switch (stage_) {
        case Stage::Attack:
            level_ += (kTarget - level_) * attack_;
            if (level_ >= 1.0) {
                level_ = 1.0;
                stage_ = Stage::Decay;
            }
            break;
        case Stage::Decay:
            level_ += (sustain_ - level_) * decay_;
            break;
        case Stage::Release:
            level_ -= level_ * release_;
            if (level_ < 1.0e-6) level_ = 0.0;
            break;
        }
        return static_cast<float>(level_);
    }

    float level() const { return static_cast<float>(level_); }

  private:
    enum class Stage { Attack, Decay, Release };

    static constexpr double kTarget = cal::kAttackTarget;

    // In double: with the long times a step is smaller than a float resolves.
    double level_ = 0.0;
    Stage stage_ = Stage::Release;
    bool gate_ = false;
    double attack_ = 1.0, decay_ = 1.0, release_ = 1.0, sustain_ = 1.0;
};

} // namespace sh1010
