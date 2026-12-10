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

// message thread only
std::map<juce::String, juce::Image>& pictures() {
    static std::map<juce::String, juce::Image> cache;
    return cache;
}
int holders = 0;

} // namespace

Hold::Hold() { ++holders; }
Hold::~Hold() {
    if (--holders == 0) pictures().clear();
}

const juce::Image& image(const juce::String& name) {
    auto& cache = pictures();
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

bool drawSliced(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area, int cap) {
    const auto& picture = image(name);
    if (!picture.isValid()) return false;
    const int w = picture.getWidth(), h = picture.getHeight();
    cap = juce::jmin(cap, w / 2 - 1, h / 2 - 1);
    // the corners at half their size in pixels, smaller where the area is low
    const float edge = juce::jmin(0.5f * static_cast<float>(cap), 0.3f * area.getWidth(), 0.3f * area.getHeight());
    const int sx[] = {0, cap, w - cap, w}, sy[] = {0, cap, h - cap, h};
    const float dx[] = {area.getX(), area.getX() + edge, area.getRight() - edge, area.getRight()};
    const float dy[] = {area.getY(), area.getY() + edge, area.getBottom() - edge, area.getBottom()};
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(1.0f);
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column) {
            const auto from = juce::Rectangle<int>(sx[column], sy[row], sx[column + 1] - sx[column], sy[row + 1] - sy[row]);
            // a hair of overlap, so that no seam shows between the parts
            const auto to = juce::Rectangle<float>(dx[column], dy[row], dx[column + 1] - dx[column], dy[row + 1] - dy[row]).expanded(0.25f);
            if (from.isEmpty() || to.isEmpty()) continue;
            g.drawImage(picture.getClippedImage(from), to, juce::RectanglePlacement::stretchToFit);
        }
    return true;
}

bool fillTiled(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area, float cornerSize) {
    const auto& picture = image(name);
    if (!picture.isValid()) return false;
    g.setFillType(juce::FillType(picture, juce::AffineTransform::scale(0.5f)));
    g.setOpacity(1.0f);
    if (cornerSize > 0.0f)
        g.fillRoundedRectangle(area, cornerSize);
    else
        g.fillRect(area);
    return true;
}

} // namespace sh1010plug::skin
