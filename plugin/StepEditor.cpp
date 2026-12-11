// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "StepEditor.h"

#include <algorithm>
#include <utility>

#include "MidiExport.h"
#include "MidiImport.h"
#include "PanelComponents.h"
#include "Skin.h"

namespace sh1010plug {

namespace {

constexpr int kLegendWidth = 150;
constexpr int kMaxSteps = sh1010::Cpu::kMaxSteps;

bool same(const sh1010::Cpu::Step& a, const sh1010::Cpu::Step& b) {
    return a.note == b.note && a.rest == b.rest && a.tie == b.tie && a.velocity == b.velocity && a.slide == b.slide && a.gate == b.gate && a.ratchet == b.ratchet && a.chance == b.chance && a.chord == b.chord;
}

bool same(const DonaldSH1010Processor::Sequence& a, const DonaldSH1010Processor::Sequence& b) {
    if (a.length != b.length) return false;
    for (int i = 0; i < a.length; ++i)
        if (!same(a.steps[static_cast<size_t>(i)], b.steps[static_cast<size_t>(i)])) return false;
    return true;
}

} // namespace

void DragOutButton::mouseDrag(const juce::MouseEvent& event) {
    if (!draggedOut_ && event.getDistanceFromDragStart() > 6) {
        draggedOut_ = true; // the mouse is the host's from here on: no click when it comes back up
        setState(buttonNormal);
        if (onDragOut) onDragOut();
    }
    if (!draggedOut_) juce::TextButton::mouseDrag(event);
}

void DragOutButton::mouseUp(const juce::MouseEvent& event) {
    if (!draggedOut_) {
        juce::TextButton::mouseUp(event);
        return;
    }
    draggedOut_ = false;
    setState(buttonNormal);
}

StepEditor::StepEditor(DonaldSH1010Processor& processor) : processor_(processor) {
    for (auto* button : {&shorter_, &longer_, &previous_, &next_, &clear_}) addAndMakeVisible(*button);
    addAndMakeVisible(midi_);
    midi_.setTooltip("Drag into the host: the sequence as a MIDI file. A click saves the file. A MIDI file dropped on the steps is loaded");
    midi_.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    midi_.onDragOut = [this] { dragMidiOut(); };
    midi_.onClick = [this] { saveMidi(); };
    shorter_.setTooltip("One step less");
    longer_.setTooltip("One step more: a copy of the last");
    previous_.setTooltip("The page before");
    next_.setTooltip("The next page");
    clear_.setTooltip("Empties the sequencer");
    shorter_.onClick = [this] { setLength(sequence_.length - 1); };
    longer_.onClick = [this] { setLength(sequence_.length + 1); };
    previous_.onClick = [this] { setPage(page_ - 1); };
    next_.onClick = [this] { setPage(page_ + 1); };
    clear_.onClick = [this] { setLength(0); };
    refresh();
    startTimerHz(25);
}

void StepEditor::resized() {
    shorter_.setBounds(8, 30, 28, 22);
    longer_.setBounds(40, 30, 28, 22);
    clear_.setBounds(74, 30, 62, 22);
    midi_.setBounds(88, 4, 48, 22);
    previous_.setBounds(8, 86, 28, 22);
    next_.setBounds(40, 86, 28, 22);
}

juce::File StepEditor::writeTemporaryMidiFile() {
    const auto settings = midiExportSettings(processor_);
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Donald SH1010");
    if (!folder.createDirectory()) return {};
    const auto file = folder.getChildFile(juce::File::createLegalFileName(settings.name.trim()) + ".mid");
    return writeSequenceMidiFile(sequence_, settings, file) ? file : juce::File();
}

void StepEditor::dragMidiOut() {
    // The host takes a file: it is written first and stays where it is, for the host may read it later.
    if (const auto file = writeTemporaryMidiFile(); file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, this);
}

void StepEditor::saveMidi() {
    if (sequence_.length <= 0) return;
    const auto settings = midiExportSettings(processor_);
    const auto suggested = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                               .getChildFile(juce::File::createLegalFileName(settings.name.trim()) + ".mid");
    midiChooser_ = std::make_unique<juce::FileChooser>("Save the sequence as a MIDI file", suggested, "*.mid");
    midiChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::Component::SafePointer<StepEditor>(this), settings](const juce::FileChooser& chooser) {
                                  const auto file = chooser.getResult();
                                  if (safe == nullptr || file == juce::File()) return;
                                  if (!writeSequenceMidiFile(safe->sequence_, settings, file.withFileExtension("mid")))
                                      juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "MIDI file",
                                                                             "The file could not be written.");
                              });
}

bool StepEditor::importMidiFile(const juce::File& file) {
    const auto read = readSequenceMidiFile(file, midiImportSettings(processor_));
    if (!read) return false;
    processor_.setSequence(*read);
    sequence_ = *read;
    setPage(0);
    repaint();
    return true;
}

bool StepEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& path : files)
        if (isMidiFileName(juce::File(path))) return true;
    return false;
}

void StepEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& path : files)
        if (const juce::File file(path); isMidiFileName(file)) {
            if (!importMidiFile(file))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "MIDI file",
                                                       file.getFileName() + " has no notes the sequencer could take.");
            return; // the first of them
        }
}

void StepEditor::refresh() {
    sequence_ = processor_.sequence();
    repaint();
}

void StepEditor::timerCallback() {
    const int position = processor_.playPosition();
    if (position != playPosition_) {
        playPosition_ = position;
        repaint();
    }
    if (dragZone_ != Zone::None) return; // the hand has the steps
    const auto now = processor_.sequence();
    if (!same(now, sequence_)) {
        sequence_ = now;
        repaint();
    }
}

void StepEditor::commit() {
    processor_.editSequence(sequence_);
    repaint();
}

void StepEditor::setPage(int page) {
    page_ = juce::jlimit(0, (kMaxSteps - 1) / perPage(), page);
    repaint();
}

void StepEditor::setLength(int length) {
    length = juce::jlimit(0, kMaxSteps, length);
    for (int i = sequence_.length; i < length; ++i) { // new steps repeat the last one's note
        sh1010::Cpu::Step step;
        if (i > 0) step.note = sequence_.steps[static_cast<size_t>(i - 1)].note;
        sequence_.steps[static_cast<size_t>(i)] = step;
    }
    sequence_.length = length;
    commit();
}

void StepEditor::toggle(int index, Zone zone) {
    if (index < 0 || index >= sequence_.length) return;
    auto& step = sequence_.steps[static_cast<size_t>(index)];
    if (zone == Zone::Rest) step.rest = !step.rest;
    if (zone == Zone::Tie) step.tie = !step.tie;
    if (zone == Zone::Slide) step.slide = !step.slide;
    commit();
}

void StepEditor::setNote(int index, int note) {
    if (index < 0 || index >= sequence_.length) return;
    auto& step = sequence_.steps[static_cast<size_t>(index)];
    const int to = juce::jlimit(0, 127, note);
    for (auto& more : step.chord) // the chord keeps its intervals
        if (more != 0) more = static_cast<uint8_t>(juce::jlimit(1, 127, more + to - step.note));
    step.note = static_cast<uint8_t>(to);
    commit();
}

void StepEditor::addChordNote(int index, int note) {
    if (index < 0 || index >= sequence_.length || note < 1 || note > 127) return;
    auto& step = sequence_.steps[static_cast<size_t>(index)];
    if (note == step.note) return;
    for (auto& more : step.chord) {
        if (more == note) return;
        if (more == 0) {
            more = static_cast<uint8_t>(note);
            commit();
            return;
        }
    }
}

void StepEditor::removeChordNote(int index, int note) {
    if (index < 0 || index >= sequence_.length) return;
    auto& chord = sequence_.steps[static_cast<size_t>(index)].chord;
    size_t kept = 0;
    for (const uint8_t more : chord)
        if (more != 0 && more != note) chord[kept++] = more;
    while (kept < chord.size()) chord[kept++] = 0; // no gaps
    commit();
}

void StepEditor::clearChord(int index) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].chord = {};
    commit();
}

void StepEditor::showChordMenu(int index) {
    if (index < 0 || index >= sequence_.length) return;
    const auto& step = sequence_.steps[static_cast<size_t>(index)];
    const auto name = [](int note) { return juce::MidiMessage::getMidiNoteName(note, true, true, 4); };
    juce::String notes = name(step.note);
    int count = 0;
    for (const uint8_t more : step.chord)
        if (more != 0) {
            notes << " + " << name(more);
            ++count;
        }
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addSectionHeader("Step " + juce::String(index + 1) + ":  " + notes);
    // What is added: an interval from the step's note. Ids: 1000 + the note added, 2000 + the note removed, 1 clears.
    static constexpr std::pair<int, const char*> kIntervals[] = {{3, "Minor third"}, {4, "Major third"}, {5, "Fourth"}, {7, "Fifth"},
                                                                {8, "Minor sixth"}, {9, "Major sixth"}, {10, "Minor seventh"}, {11, "Major seventh"},
                                                                {12, "Octave"}, {14, "Ninth"}, {-12, "Octave below"}, {-5, "Fourth below"}};
    juce::PopupMenu add;
    for (const auto& [interval, text] : kIntervals) {
        const int note = step.note + interval;
        const bool there = std::find(step.chord.begin(), step.chord.end(), static_cast<uint8_t>(note)) != step.chord.end();
        add.addItem(1000 + note, juce::String(text) + "  (" + name(note) + ")", note >= 1 && note <= 127 && !there);
    }
    menu.addSubMenu("Add a note", add, count < static_cast<int>(step.chord.size()));
    for (const uint8_t more : step.chord)
        if (more != 0) menu.addItem(2000 + more, "Remove " + name(more));
    menu.addSeparator();
    menu.addItem(1, "Clear the chord", count > 0);
    const auto at = zoneArea(index - page_ * perPage(), Zone::Note);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(at)),
                       [safe = juce::Component::SafePointer<StepEditor>(this), index](int result) {
                           if (safe == nullptr) return;
                           if (result == 1)
                               safe->clearChord(index);
                           else if (result >= 2000)
                               safe->removeChordNote(index, result - 2000);
                           else if (result >= 1000)
                               safe->addChordNote(index, result - 1000);
                       });
}

void StepEditor::setGate(int index, int percent) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].gate = static_cast<uint8_t>(juce::jlimit(0, 100, percent));
    commit();
}

void StepEditor::setRatchet(int index, int count) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].ratchet = static_cast<uint8_t>(juce::jlimit(1, 4, count));
    commit();
}

void StepEditor::setChance(int index, int percent) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].chance = static_cast<uint8_t>(juce::jlimit(0, 100, percent));
    commit();
}

void StepEditor::setVelocity(int index, int velocity) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].velocity = static_cast<uint8_t>(juce::jlimit(1, 127, velocity));
    commit();
}

juce::Rectangle<int> StepEditor::cell(int column) const {
    // inside the display window's frame
    constexpr int kFrame = 11;
    const int origin = kLegendWidth - 2 + kFrame + 2;
    const float width = static_cast<float>(getWidth() - origin - kFrame) / static_cast<float>(perPage());
    const int left = origin + juce::roundToInt(static_cast<float>(column) * width);
    const int right = origin + juce::roundToInt(static_cast<float>(column + 1) * width);
    return {left, kFrame, right - left - 2, getHeight() - 2 * kFrame};
}

juce::Rectangle<int> StepEditor::zoneArea(int column, Zone zone) const {
    const auto area = cell(column);
    const int third = area.getWidth() / 3;
    const int half = area.getWidth() / 2;
    switch (zone) {
    case Zone::Note: return {area.getX(), area.getY() + 14, area.getWidth(), 22};
    case Zone::Rest: return {area.getX(), area.getY() + 40, third, 16};
    case Zone::Tie: return {area.getX() + third, area.getY() + 40, third, 16};
    case Zone::Slide: return {area.getX() + 2 * third, area.getY() + 40, area.getWidth() - 2 * third, 16};
    case Zone::Ratchet: return {area.getX(), area.getY() + 58, half, 14};
    case Zone::Chance: return {area.getX() + half, area.getY() + 58, area.getWidth() - half, 14};
    case Zone::Gate: return {area.getX(), area.getY() + 76, half - 1, area.getHeight() - 76};
    case Zone::Velocity: return {area.getX() + half + 1, area.getY() + 76, area.getWidth() - half - 1, area.getHeight() - 76};
    case Zone::None: break;
    }
    return {};
}

StepEditor::Zone StepEditor::zoneAt(juce::Point<int> point, int& step) const {
    step = -1;
    for (int column = 0; column < perPage(); ++column) {
        if (!cell(column).contains(point)) continue;
        step = page_ * perPage() + column;
        for (const Zone zone : {Zone::Note, Zone::Rest, Zone::Tie, Zone::Slide, Zone::Ratchet, Zone::Chance, Zone::Gate, Zone::Velocity})
            if (zoneArea(column, zone).contains(point)) return zone;
        return Zone::None;
    }
    return Zone::None;
}

void StepEditor::mouseDown(const juce::MouseEvent& event) {
    int step = -1;
    const Zone zone = zoneAt(event.getPosition(), step);
    if (step < 0 || step >= kMaxSteps) return;
    if (step >= sequence_.length) { // a click behind the end makes the sequence that long
        setLength(step + 1);
        return;
    }
    if (event.mods.isPopupMenu()) { // the chord of the step
        if (zone == Zone::Note) showChordMenu(step);
        return;
    }
    const auto& now = sequence_.steps[static_cast<size_t>(step)];
    dragStep_ = step;
    dragZone_ = zone;
    switch (zone) {
    case Zone::Rest:
    case Zone::Tie:
    case Zone::Slide:
        toggle(step, zone);
        dragZone_ = Zone::None;
        break;
    case Zone::Ratchet: // a click goes round: 1, 2, 3, 4
        setRatchet(step, now.ratchet % 4 + 1);
        dragZone_ = Zone::None;
        break;
    case Zone::Chance: // and here: 100, 75, 50, 25
        setChance(step, now.chance <= 25 ? 100 : (now.chance <= 50 ? 25 : (now.chance <= 75 ? 50 : 75)));
        dragZone_ = Zone::None;
        break;
    case Zone::Note: dragStart_ = now.note; break;
    case Zone::Gate:
    case Zone::Velocity: mouseDrag(event); break;
    case Zone::None: break;
    }
}

void StepEditor::mouseDrag(const juce::MouseEvent& event) {
    if (dragStep_ < 0) return;
    const int column = dragStep_ - page_ * perPage();
    if (dragZone_ == Zone::Note) {
        setNote(dragStep_, dragStart_ - event.getDistanceFromDragStartY() / 5);
    } else if (dragZone_ == Zone::Gate || dragZone_ == Zone::Velocity) {
        const auto area = zoneArea(column, dragZone_);
        const float part = juce::jlimit(0.0f, 1.0f, static_cast<float>(area.getBottom() - event.y) / static_cast<float>(area.getHeight()));
        if (dragZone_ == Zone::Gate)
            setGate(dragStep_, juce::jmax(5, juce::roundToInt(part * 20.0f) * 5)); // in steps of five percent
        else
            setVelocity(dragStep_, juce::roundToInt(part * 127.0f));
    }
}

void StepEditor::mouseUp(const juce::MouseEvent&) {
    dragZone_ = Zone::None;
    dragStep_ = -1;
}

void StepEditor::mouseDoubleClick(const juce::MouseEvent& event) {
    int step = -1;
    if (zoneAt(event.getPosition(), step) == Zone::Gate) setGate(step, 0); // back to the panel's GATE
}

void StepEditor::paint(juce::Graphics& g) {
    // The legend is printed on the panel; the steps show in a display window.
    g.setColour(colour::ink);
    g.setFont(panelFont(11.5f, true));
    g.drawText("STEPS  " + juce::String(sequence_.length), 8, 6, 78, 18, juce::Justification::centredLeft);
    const int first = page_ * perPage() + 1;
    g.drawText(juce::String(first) + " - " + juce::String(juce::jmin(kMaxSteps, first + perPage() - 1)), 74, 86, 66, 22,
               juce::Justification::centredLeft);
    g.setFont(panelFont(8.5f));
    g.drawText("R rest  T tie  S slide", 8, 53, 136, 9, juce::Justification::centredLeft);
    g.drawText("x repeats  % chance", 8, 61, 136, 9, juce::Justification::centredLeft);
    g.drawText("bars: gate, velocity", 8, 69, 136, 9, juce::Justification::centredLeft);
    g.drawText("right click a note: chord", 8, 77, 136, 9, juce::Justification::centredLeft);

    const auto window = getLocalBounds().withTrimmedLeft(kLegendWidth - 2).toFloat();
    if (!skin::drawSliced(g, "display", window, 28)) {
        g.setColour(juce::Colour(0xff121110));
        g.fillRoundedRectangle(window, 5.0f);
    }
    const juce::Colour lit(0xffff6a48); // what glows behind the glass
    const juce::Colour glass = juce::Colours::white.withAlpha(0.06f);

    for (int column = 0; column < perPage(); ++column) {
        const int index = page_ * perPage() + column;
        if (index >= kMaxSteps) break;
        const auto area = cell(column);
        const bool used = index < sequence_.length;
        const bool playing = used && index == playPosition_;
        const auto& step = sequence_.steps[static_cast<size_t>(index)];

        g.setColour(playing ? juce::Colours::white : lit.withAlpha(used ? 0.7f : 0.22f));
        g.setFont(panelFont(9.5f, playing));
        g.drawText(juce::String(index + 1), area.getX(), area.getY(), area.getWidth(), 12, juce::Justification::centred);
        if (!used) continue;

        const auto note = zoneArea(column, Zone::Note).toFloat();
        g.setColour(playing ? lit : glass);
        g.fillRoundedRectangle(note, 2.0f);
        g.setColour(playing ? juce::Colour(0xff1a0806) : lit.withAlpha(step.rest ? 0.35f : 1.0f));
        g.setFont(panelFont(11.0f, true));
        g.drawText(step.rest ? "-" : juce::MidiMessage::getMidiNoteName(step.note, true, true, 4), note, juce::Justification::centred);
        // the notes of its chord: a mark each along the lower edge
        int marks = 0;
        for (const uint8_t more : step.chord) marks += more != 0 ? 1 : 0;
        for (int i = 0; i < marks; ++i)
            g.fillRect(note.getCentreX() - static_cast<float>(marks) * 3.0f + static_cast<float>(i) * 6.0f + 1.0f, note.getBottom() - 4.0f, 4.0f, 2.0f);

        const auto flag = [&](Zone zone, const char* letter, bool on) {
            const auto box = zoneArea(column, zone).reduced(1, 0).toFloat();
            g.setColour(on ? lit : glass);
            g.fillRoundedRectangle(box, 1.5f);
            g.setColour(on ? juce::Colour(0xff1a0806) : lit.withAlpha(0.45f));
            g.setFont(panelFont(9.0f, true));
            g.drawText(letter, box, juce::Justification::centred);
        };
        flag(Zone::Rest, "R", step.rest);
        flag(Zone::Tie, "T", step.tie);
        flag(Zone::Slide, "S", step.slide);
        // how often the step sounds within its time, and in how many of a hundred passes
        const auto ratchet = "x" + juce::String(static_cast<int>(step.ratchet));
        const auto chance = step.chance < 100 ? juce::String(static_cast<int>(step.chance)) : juce::String("%"); // a cell is too narrow for "100%"
        flag(Zone::Ratchet, ratchet.toRawUTF8(), step.ratchet > 1);
        flag(Zone::Chance, chance.toRawUTF8(), step.chance < 100);

        // gate and velocity as columns of lit segments
        const auto meter = [&](Zone zone, float part, bool own) {
            const auto box = zoneArea(column, zone);
            constexpr int kSegment = 4; // three lit, one dark
            const int segments = box.getHeight() / kSegment;
            const int filled = juce::jlimit(0, segments, juce::roundToInt(part * static_cast<float>(segments)));
            for (int i = 0; i < segments; ++i) {
                g.setColour(i < filled ? lit.withAlpha(own ? 1.0f : 0.4f) : glass);
                g.fillRect(box.getX() + 1, box.getBottom() - (i + 1) * kSegment, box.getWidth() - 2, kSegment - 1);
            }
        };
        // A step without a length of its own shows the half step of the panel's default, pale.
        meter(Zone::Gate, step.gate > 0 ? static_cast<float>(step.gate) * 0.01f : 0.5f, step.gate > 0);
        meter(Zone::Velocity, static_cast<float>(step.velocity) / 127.0f, true);
    }
}

} // namespace sh1010plug
