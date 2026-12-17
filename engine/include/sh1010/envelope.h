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

    // The four sliders, 0..1, and the rate the envelope runs at. timeScale
    // stretches all three times (not in the SH-101: the spread of the parts
    // from one voice to the next, see Panel::drift).
    void set(float attack, float decay, float sustain, float release, double sampleRate, double timeScale = 1.0) {
        // Time constant of the capacitor through the slider and its series
        // resistor (see calibration.h).
        const auto tau = [timeScale](float travel, double seriesOhms) {
            return (seriesOhms + cal::kEnvPotOhms * cal::taperA(travel)) * cal::kEnvCapFarad * timeScale;
        };
        attack_ = 1.0 - std::exp(-1.0 / (tau(attack, cal::kAttackSeriesOhms) * sampleRate));
        decay_ = 1.0 - std::exp(-1.0 / (tau(decay, cal::kDecaySeriesOhms) * sampleRate));
        release_ = 1.0 - std::exp(-1.0 / (tau(release, cal::kReleaseSeriesOhms) * sampleRate));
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
