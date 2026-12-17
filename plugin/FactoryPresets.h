// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <utility>
#include <vector>

#include <sh1010/cpu.h>

namespace sh1010plug {

// A factory patch: its name and what it sets differently from the panel's
// defaults, as parameter id and value (a choice as its index).
struct FactoryPreset {
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

// The patches a new instance has in its first slots. They were written for
// this instrument; none is taken from another one's sound bank.
const std::vector<FactoryPreset>& factoryPresets();

// The categories a patch may have (besides none), as the memory and the patch files keep them.
inline constexpr const char* kPatchCategories[] = {"Bass", "Lead", "Pad", "Keys", "Pluck", "Brass", "Bells", "Sequence", "Effect"};
// The category of a factory patch, by its name; empty for none (Init, and every name that is not a factory patch's).
const char* factoryCategory(const char* name);

// A factory pattern: the sequencer's steps for the patch in the slot of the same number.
struct FactoryPattern {
    int slot;
    std::vector<sh1010::Cpu::Step> steps;
};

// The patterns a new instance has: chords to a step, for the patches of bank 8 in poly mode.
const std::vector<FactoryPattern>& factoryPatterns();

} // namespace sh1010plug
