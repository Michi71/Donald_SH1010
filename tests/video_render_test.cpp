// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The feature video's sound and pictures, as in Kong M100: a MIDI file played
// through the plugin, the editor drawn once per video frame. Rendered
// offline, so sound and pictures are in step by construction. Hidden; run it as
//
//   SH1010_VIDEO_MIDI=video/score.mid SH1010_VIDEO_AUTOMATION=video/score.automation.txt \
//       SH1010_VIDEO_DIR=video/frames Builds/Tests "[.video]"
//
// It writes into SH1010_VIDEO_DIR:
//   f00000.png ...   the editor, one picture per frame
//   audio.wav        the sound, 48 kHz, 24 bit
//   controls.txt     where every control is ("id x y w h", in picture pixels;
//                    "editor" is the whole picture, "graph:steps" the step editor)
//
// The automation file has lines "seconds id value" ('#' starts a comment):
//   patch <name>     a factory patch          pattern <slot>   a pattern slot into the sequencer
//   layer <0..8>     the layer of the panel's lower zone
//   gain <dB>        the level of what follows (to balance the scenes)
//   <parameter id> <value in the parameter's own unit>
// tools/video/make_video_midi.py writes both files, tools/video/make_video.py
// makes the video of the result. SH1010_VIDEO_FPS (30), SH1010_VIDEO_SCALE
// (1.15) and SH1010_VIDEO_PICTURES=0 (sound only) are optional.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "FactoryPresets.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "StepEditor.h"

namespace {

struct Point {
    double seconds;
    juce::String id;
    juce::String value;
};

std::vector<Point> readAutomation(const juce::File& file) {
    std::vector<Point> points;
    juce::StringArray lines;
    file.readLines(lines);
    for (auto line : lines) {
        line = line.upToFirstOccurrenceOf("#", false, false).trim();
        if (line.isEmpty()) continue;
        const auto seconds = line.upToFirstOccurrenceOf(" ", false, false);
        const auto rest = line.fromFirstOccurrenceOf(" ", false, false).trim();
        const auto id = rest.upToFirstOccurrenceOf(" ", false, false);
        const auto value = rest.fromFirstOccurrenceOf(" ", false, false).trim();
        REQUIRE(value.isNotEmpty());
        points.push_back({seconds.getDoubleValue(), id, value});
    }
    std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.seconds < b.seconds; });
    return points;
}

// The controls that are shown: every component that names a parameter (as the MIDI learn menu finds them), and the step editor.
void collect(juce::Component& component, juce::Component& editor, juce::AudioProcessorValueTreeState& state, std::map<juce::String, juce::Rectangle<int>>& out) {
    for (auto* child : component.getChildren()) {
        if (!child->isVisible()) continue; // (isShowing needs a window on screen)
        if (const auto id = child->getComponentID(); id.isNotEmpty() && state.getParameter(id) != nullptr)
            out[id] = editor.getLocalArea(child, child->getLocalBounds());
        else if (dynamic_cast<sh1010plug::StepEditor*>(child) != nullptr)
            out["graph:steps"] = editor.getLocalArea(child, child->getLocalBounds());
        collect(*child, editor, state, out);
    }
}

} // namespace

TEST_CASE("Render a MIDI file as sound and pictures of the editor", "[.video]") {
    const auto env = [](const char* name) { return juce::SystemStats::getEnvironmentVariable(name, {}); };
    if (env("SH1010_VIDEO_MIDI").isEmpty() || env("SH1010_VIDEO_DIR").isEmpty()) SKIP("set SH1010_VIDEO_MIDI and SH1010_VIDEO_DIR");
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File dir = cwd.getChildFile(env("SH1010_VIDEO_DIR"));
    REQUIRE(dir.createDirectory());
    const int fps = juce::jlimit(1, 120, env("SH1010_VIDEO_FPS").isEmpty() ? 30 : env("SH1010_VIDEO_FPS").getIntValue());
    const float scale = juce::jlimit(0.25f, 4.0f, env("SH1010_VIDEO_SCALE").isEmpty() ? 1.15f : env("SH1010_VIDEO_SCALE").getFloatValue());
    const bool pictures = env("SH1010_VIDEO_PICTURES") != "0";

    juce::MidiFile file;
    {
        juce::FileInputStream in(cwd.getChildFile(env("SH1010_VIDEO_MIDI")));
        REQUIRE(in.openedOk());
        REQUIRE(file.readFrom(in));
    }
    file.convertTimestampTicksToSeconds();
    juce::MidiMessageSequence score;
    for (int t = 0; t < file.getNumTracks(); ++t) score.addSequence(*file.getTrack(t), 0.0);
    score.sort();
    std::vector<Point> automation;
    if (env("SH1010_VIDEO_AUTOMATION").isNotEmpty()) {
        const auto f = cwd.getChildFile(env("SH1010_VIDEO_AUTOMATION"));
        REQUIRE(f.existsAsFile());
        automation = readAutomation(f);
    }

    constexpr double rate = 48000.0;
    const int perFrame = static_cast<int>(rate) / fps;
    REQUIRE(perFrame * fps == static_cast<int>(rate));
    DonaldSH1010Processor proc;
    proc.setPlayConfigDetails(0, 2, rate, perFrame);
    proc.prepareToPlay(rate, perFrame);
    std::unique_ptr<juce::AudioProcessorEditor> base(proc.createEditorAndMakeActive());
    auto* editor = dynamic_cast<DonaldSH1010Editor*>(base.get());
    REQUIRE(editor != nullptr);
    editor->setScale(1.0f); // not the size the user keeps their windows at

    // Where every control sits, layer by layer; `shown` is what the layer that is up shows.
    std::map<juce::String, juce::Rectangle<int>> controls, shown;
    for (int layer = DonaldSH1010Editor::kLayers - 1; layer >= 0; --layer) {
        editor->showLayer(layer);
        collect(*editor, *editor, proc.apvts, controls);
    }
    collect(*editor, *editor, proc.apvts, shown);
    {
        const auto px = [scale](int v) { return juce::roundToInt(static_cast<float>(v) * scale); };
        juce::String text;
        for (const auto& [id, r] : controls) text << id << " " << px(r.getX()) << " " << px(r.getY()) << " " << px(r.getWidth()) << " " << px(r.getHeight()) << "\n";
        text << "editor 0 0 " << px(editor->getWidth()) << " " << px(editor->getHeight()) << "\n";
        REQUIRE(dir.getChildFile("controls.txt").replaceWithText(text));
    }

    float gain = 1.0f;
    const auto apply = [&](const Point& p) {
        INFO("automation " << p.id << " " << p.value);
        if (p.id == "gain") {
            gain = juce::Decibels::decibelsToGain(p.value.getFloatValue());
        } else if (p.id == "layer") {
            editor->showLayer(p.value.getIntValue());
            shown.clear();
            collect(*editor, *editor, proc.apvts, shown);
        } else if (p.id == "patch") {
            const auto& list = sh1010plug::factoryPresets();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& preset) { return p.value == preset.name; });
            REQUIRE(it != list.end());
            proc.selectPatch(static_cast<int>(it - list.begin()));
        } else if (p.id == "pattern") {
            proc.selectPattern(p.value.getIntValue());
        } else {
            auto* parameter = proc.apvts.getParameter(p.id);
            REQUIRE(parameter != nullptr);
            // a control that moves must be on the layer shown, or the video marks a place where nothing happens
            REQUIRE(shown.count(p.id) == 1);
            parameter->setValueNotifyingHost(parameter->convertTo0to1(p.value.getFloatValue()));
        }
    };

    const double length = score.getEndTime() + 3.0;
    const int frames = static_cast<int>(std::ceil(length * fps));
    juce::AudioBuffer<float> audio(2, frames * perFrame);
    audio.clear();
    int next = 0;
    std::size_t nextPoint = 0;
    for (int f = 0; f < frames; ++f) {
        const int from = f * perFrame, to = from + perFrame;
        // Automation up to the end of this frame, then the MIDI of the frame.
        while (nextPoint < automation.size() && automation[nextPoint].seconds * rate < to) apply(automation[nextPoint++]);
        juce::AudioBuffer<float> block(2, perFrame);
        block.clear();
        juce::MidiBuffer midi;
        for (; next < score.getNumEvents(); ++next) {
            const auto& message = score.getEventPointer(next)->message;
            const int at = static_cast<int>(message.getTimeStamp() * rate);
            if (at >= to) break;
            if (message.isMetaEvent()) continue;
            midi.addEvent(message, std::max(0, at - from));
        }
        proc.processBlock(block, midi);
        block.applyGain(gain);
        for (int channel = 0; channel < 2; ++channel) audio.copyFrom(channel, from, block, channel, 0, perFrame);

        if (pictures) {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(45); // the controls follow their parameters, the timers draw lamps, keys and steps
            const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, scale);
            juce::PNGImageFormat png;
            const auto out = dir.getChildFile(juce::String::formatted("f%05d.png", f));
            out.deleteFile();
            juce::FileOutputStream stream(out);
            REQUIRE(png.writeImageToStream(image, stream));
        }
    }

    float peak = 0.0f;
    for (int channel = 0; channel < 2; ++channel) peak = std::max(peak, audio.getMagnitude(channel, 0, audio.getNumSamples()));
    WARN(frames << " frames at " << fps << " fps, peak " << juce::Decibels::gainToDecibels(peak) << " dBFS");
    CHECK(std::isfinite(peak));
    CHECK(peak < 1.0f);

    const auto wav = dir.getChildFile("audio.wav");
    wav.deleteFile();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(wav);
    auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
    REQUIRE(writer != nullptr);
    writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}
