// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <memory>

#include "PluginProcessor.h"

namespace sh1010plug {

// A button that can also be dragged out of the window: a click is a click, a drag calls onDragOut once.
class DragOutButton final : public juce::TextButton {
  public:
    using juce::TextButton::TextButton;
    std::function<void()> onDragOut;

    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

  private:
    bool draggedOut_ = false;
};

// The sequencer's steps laid out for editing, 24 or 32 to a page: the note of each
// step (drag up and down), rest, tie and slide, its gate length and its
// velocity, and the chord it holds for poly mode (a right click on the note).
// A MIDI file dropped on it becomes the steps.
// Not in the SH-101, where the steps can only be played in.
class StepEditor final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
  public:
    // Steps to a page: 32 over the full width, 24 when it shares the row.
    int perPage() const noexcept { return getWidth() >= 1200 ? 32 : 24; }
    static constexpr int kHeight = 124;

    explicit StepEditor(DonaldSH1010Processor&);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

    // What a click or drag does, also for tests.
    enum class Zone { None, Note, Rest, Tie, Slide, Gate, Velocity, Ratchet, Chance };
    void setLength(int length);
    void toggle(int step, Zone zone);
    void setNote(int step, int note); // its chord moves with it
    // The chord of a step: up to three notes that sound with it in poly mode.
    void addChordNote(int step, int note);
    void removeChordNote(int step, int note);
    void clearChord(int step);
    void showChordMenu(int step);
    void setGate(int step, int percent);  // 0: the panel's GATE
    void setRatchet(int step, int count);  // 1..4 notes within the step
    void setChance(int step, int percent); // in how many of a hundred passes it sounds
    void setVelocity(int step, int velocity);
    const DonaldSH1010Processor::Sequence& sequence() const noexcept { return sequence_; }
    void refresh(); // takes the sequencer's steps anew

    // The sequence as a MIDI file (see MidiExport.h): MIDI is dragged into the host, or clicked to save the file.
    // Writes it to the temporary folder; no file when the sequencer is empty or it could not be written.
    juce::File writeTemporaryMidiFile();
    void dragMidiOut();
    void saveMidi();
    // A MIDI file laid on the steps (see MidiImport.h): dropped on the step editor, or by LOAD FILE. False, with
    // the sequencer as it was, when the file has no notes to take.
    bool importMidiFile(const juce::File& file);
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

  private:
    void timerCallback() override;
    void commit();
    juce::Rectangle<int> cell(int column) const;
    juce::Rectangle<int> zoneArea(int column, Zone zone) const;
    Zone zoneAt(juce::Point<int> point, int& step) const;
    void setPage(int page);

    DonaldSH1010Processor& processor_;
    DonaldSH1010Processor::Sequence sequence_;
    int playPosition_ = -1;
    int page_ = 0;
    Zone dragZone_ = Zone::None;
    int dragStep_ = -1, dragStart_ = 0;
    juce::TextButton shorter_{"-"}, longer_{"+"}, previous_{"<"}, next_{">"}, clear_{"CLEAR"};
    DragOutButton midi_{"MIDI"};
    std::unique_ptr<juce::FileChooser> midiChooser_;
};

} // namespace sh1010plug
