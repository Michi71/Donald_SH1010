// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Renders a song for the audio demo, as in Kong M100: a MIDI file is played
// through instances of the plugin, one per track, each written as its own
// stem. Hidden; run it as
//
//   SH1010_SONG_MIDI=clips/work/score.mid SH1010_SONG_TRACKS=clips/work/tracks.txt \
//       SH1010_SONG_DIR=clips/work Builds/Tests "[.song]"
//
// The tracks file has lines ('#' starts a comment):
//   tempo <bpm>                            what the plugin is told by its "host"
//   track <channel> <stem> patch <name>    a factory patch on a MIDI channel (1..16)
//   set <stem> <parameter id> <value>      a parameter, in its own unit, after the patch
//   learn <stem> <controller> <parameter id>   a controller of the MIDI file moves that parameter
//   steps <stem> <steps>                   the sequencer's steps, as a state holds them (see encodeSteps)
// Every stem is written as <stem>.wav into SH1010_SONG_DIR (48 kHz, 32 bit
// float, not normalised: the mix is made by tools/demo/make_demo.py, which
// writes both input files).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "FactoryPresets.h"
#include "PluginProcessor.h"

namespace {

struct Track {
    int channel = 1;
    juce::String stem, patch;
    std::vector<std::pair<juce::String, float>> sets;
    std::vector<std::pair<int, juce::String>> learns;
    juce::String steps;
};

// The host's transport, as far as the plugin reads it: tempo and song position.
struct Transport : juce::AudioPlayHead {
    double bpm = 120.0;
    double seconds = 0.0;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(bpm);
        info.setPpqPosition(seconds * bpm / 60.0);
        info.setTimeInSeconds(seconds);
        info.setIsPlaying(true);
        return info;
    }
};

} // namespace

TEST_CASE("Render a MIDI file as one stem per track", "[.song]") {
    const auto env = [](const char* name) { return juce::SystemStats::getEnvironmentVariable(name, {}); };
    if (env("SH1010_SONG_MIDI").isEmpty() || env("SH1010_SONG_TRACKS").isEmpty() || env("SH1010_SONG_DIR").isEmpty())
        SKIP("set SH1010_SONG_MIDI, SH1010_SONG_TRACKS and SH1010_SONG_DIR");
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File dir = cwd.getChildFile(env("SH1010_SONG_DIR"));
    REQUIRE(dir.createDirectory());

    double bpm = 120.0;
    std::vector<Track> tracks;
    {
        juce::StringArray lines;
        const auto file = cwd.getChildFile(env("SH1010_SONG_TRACKS"));
        REQUIRE(file.existsAsFile());
        file.readLines(lines);
        const auto find = [&](const juce::String& stem) { return std::find_if(tracks.begin(), tracks.end(), [&](const Track& t) { return t.stem == stem; }); };
        for (auto line : lines) {
            line = line.upToFirstOccurrenceOf("#", false, false).trim();
            if (line.isEmpty()) continue;
            INFO(line);
            const auto words = juce::StringArray::fromTokens(line, " ", "");
            if (words[0] == "tempo") {
                bpm = words[1].getDoubleValue();
                REQUIRE(bpm > 20.0);
            } else if (words[0] == "track") {
                REQUIRE(words.size() >= 5);
                REQUIRE(words[3] == "patch");
                Track track;
                track.channel = words[1].getIntValue();
                REQUIRE((track.channel >= 1 && track.channel <= 16));
                track.stem = words[2];
                track.patch = words.joinIntoString(" ", 4);
                tracks.push_back(track);
            } else if (words[0] == "set") {
                REQUIRE(words.size() == 4);
                const auto it = find(words[1]);
                REQUIRE(it != tracks.end());
                it->sets.emplace_back(words[2], words[3].getFloatValue());
            } else if (words[0] == "learn") {
                REQUIRE(words.size() == 4);
                const auto it = find(words[1]);
                REQUIRE(it != tracks.end());
                it->learns.emplace_back(words[2].getIntValue(), words[3]);
            } else if (words[0] == "steps") {
                REQUIRE(words.size() == 3);
                const auto it = find(words[1]);
                REQUIRE(it != tracks.end());
                it->steps = words[2];
            } else {
                FAIL("unknown line");
            }
        }
    }
    REQUIRE_FALSE(tracks.empty());

    juce::MidiFile file;
    {
        juce::FileInputStream in(cwd.getChildFile(env("SH1010_SONG_MIDI")));
        REQUIRE(in.openedOk());
        REQUIRE(file.readFrom(in));
    }
    file.convertTimestampTicksToSeconds();
    juce::MidiMessageSequence all;
    for (int t = 0; t < file.getNumTracks(); ++t) all.addSequence(*file.getTrack(t), 0.0);
    all.sort();

    constexpr double rate = 48000.0;
    constexpr int block = 256;
    const int samples = static_cast<int>(std::ceil((all.getEndTime() + 10.0) * rate / block)) * block;

    for (const auto& track : tracks) {
        INFO("track " << track.stem);
        DonaldSH1010Processor proc;
        Transport transport;
        transport.bpm = bpm;
        proc.setPlayHead(&transport);
        proc.setPlayConfigDetails(0, 2, rate, block);
        proc.prepareToPlay(rate, block);
        {
            const auto& list = sh1010plug::factoryPresets();
            const auto it = std::find_if(list.begin(), list.end(), [&](const auto& preset) { return track.patch == preset.name; });
            REQUIRE(it != list.end());
            proc.selectPatch(static_cast<int>(it - list.begin()));
        }
        for (const auto& [id, value] : track.sets) {
            INFO("set " << id);
            auto* parameter = proc.apvts.getParameter(id);
            REQUIRE(parameter != nullptr);
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        }
        if (track.steps.isNotEmpty()) {
            const auto sequence = DonaldSH1010Processor::decodeSteps(track.steps);
            REQUIRE(sequence.length > 0);
            proc.setSequence(sequence);
        }
        for (const auto& [controller, id] : track.learns) {
            INFO("learn " << id);
            REQUIRE(proc.apvts.getParameter(id) != nullptr);
            proc.midiLearn().assign(controller, id);
        }

        juce::AudioBuffer<float> audio(2, samples);
        audio.clear();
        int next = 0;
        for (int from = 0; from < samples; from += block) {
            const int to = from + block;
            transport.seconds = from / rate;
            juce::AudioBuffer<float> buffer(2, block);
            buffer.clear();
            juce::MidiBuffer midi;
            for (; next < all.getNumEvents(); ++next) {
                auto message = all.getEventPointer(next)->message;
                const int at = static_cast<int>(message.getTimeStamp() * rate);
                if (at >= to) break;
                if (message.isMetaEvent() || message.getChannel() != track.channel) continue;
                message.setChannel(1);
                midi.addEvent(message, std::max(0, at - from));
            }
            proc.processBlock(buffer, midi);
            proc.midiLearn().apply(); // what the processor's timer does in a host
            for (int channel = 0; channel < 2; ++channel) audio.copyFrom(channel, from, buffer, channel, 0, block);
        }
        proc.releaseResources();

        const auto out = dir.getChildFile(track.stem + ".wav");
        out.deleteFile();
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(out);
        auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                         .withSampleRate(rate)
                                                         .withNumChannels(2)
                                                         .withBitsPerSample(32)
                                                         .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        REQUIRE(writer != nullptr);
        CHECK(writer->writeFromAudioSampleBuffer(audio, 0, samples));
    }
}
