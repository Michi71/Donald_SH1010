// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Reads a scale file of the Scala format (.scl) into the tuning table of the
// synth. Without a keyboard mapping: middle C (note 60) is the first degree
// of the scale and keeps its pitch of equal temperament.
#pragma once

#include <array>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace sh1010 {

// offsets: for each MIDI note how far it lies from equal temperament, in
// semitones. Returns false, leaving the table alone, when the text is not a
// scale.
inline bool parseScala(const std::string& text, std::array<float, 128>& offsets) {
    std::istringstream stream(text);
    std::string line;
    std::vector<std::string> lines; // without the comments
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos && line[first] == '!') continue;
        lines.push_back(first == std::string::npos ? std::string() : line.substr(first));
    }
    if (lines.size() < 2) return false; // the description, then the number of notes
    char* end = nullptr;
    const long count = std::strtol(lines[1].c_str(), &end, 10);
    if (end == lines[1].c_str() || count < 1 || count > 1024 || lines.size() < static_cast<size_t>(count) + 2) return false;

    std::vector<double> cents; // of the degrees after the first; the last is the period
    for (long i = 0; i < count; ++i) {
        const std::string& entry = lines[static_cast<size_t>(i) + 2];
        const std::string token = entry.substr(0, entry.find_first_of(" \t"));
        if (token.empty()) return false;
        double value = 0.0;
        if (token.find('.') != std::string::npos) { // cents
            value = std::strtod(token.c_str(), &end);
            if (end == token.c_str()) return false;
        } else { // a ratio, or a whole number as n/1
            const size_t slash = token.find('/');
            const double numerator = std::strtod(token.substr(0, slash).c_str(), &end);
            const double denominator = slash == std::string::npos ? 1.0 : std::strtod(token.substr(slash + 1).c_str(), nullptr);
            if (!(numerator > 0.0) || !(denominator > 0.0)) return false; // not a number fails here as well
            value = 1200.0 * std::log2(numerator / denominator);
        }
        // "nan", "inf" and "1e400" are numbers to strtod: a degree lies within ten octaves or the text is no scale.
        if (!std::isfinite(value) || std::abs(value) > 12000.0) return false;
        cents.push_back(value);
    }
    const double period = cents.back();
    for (int note = 0; note < 128; ++note) {
        const int steps = note - 60;
        const long size = count;
        const long octave = steps >= 0 ? steps / size : -((-steps + size - 1) / size);
        const long degree = steps - octave * size;
        const double pitch = static_cast<double>(octave) * period + (degree == 0 ? 0.0 : cents[static_cast<size_t>(degree) - 1]);
        offsets[static_cast<size_t>(note)] = static_cast<float>(pitch / 100.0 - steps);
    }
    return true;
}

} // namespace sh1010
