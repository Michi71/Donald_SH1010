// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "Skin.h"

#include <map>

#if SH1010_HAS_SKIN
#include "SkinData.h"
#endif

namespace sh1010plug::skin {

namespace {

juce::Image load(const juce::String& name) {
    if (const auto folder = juce::SystemStats::getEnvironmentVariable("SH1010_SKIN_DIR", {}); folder.isNotEmpty()) {
        const auto file = juce::File(folder).getChildFile(name + ".png");
        return file.existsAsFile() ? juce::ImageFileFormat::loadFrom(file) : juce::Image();
    }
#if SH1010_HAS_SKIN
    int size = 0;
    if (const char* data = SkinData::getNamedResource((name + "_png").toRawUTF8(), size)) return juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
#endif
    return {};
}

} // namespace

const juce::Image& image(const juce::String& name) {
    static std::map<juce::String, juce::Image> cache; // message thread only
    const auto found = cache.find(name);
    if (found != cache.end()) return found->second;
    return cache.emplace(name, load(name)).first->second;
}

bool draw(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area) {
    const auto& picture = image(name);
    if (!picture.isValid()) return false;
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(1.0f); // a picture is drawn with the opacity of the colour set last
    g.drawImage(picture, area, juce::RectanglePlacement::centred);
    return true;
}

} // namespace sh1010plug::skin
