// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <utility>
#include <vector>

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

} // namespace sh1010plug
