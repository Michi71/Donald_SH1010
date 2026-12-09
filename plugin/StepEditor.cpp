// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "StepEditor.h"

#include "PanelComponents.h"

namespace sh1010plug {

namespace {

constexpr int kLegendWidth = 150;
constexpr int kMaxSteps = sh1010::Cpu::kMaxSteps;

bool same(const sh1010::Cpu::Step& a, const sh1010::Cpu::Step& b) {
    return a.note == b.note && a.rest == b.rest && a.tie == b.tie && a.velocity == b.velocity && a.slide == b.slide && a.gate == b.gate;
}

bool same(const DonaldSH1010Processor::Sequence& a, const DonaldSH1010Processor::Sequence& b) {
    if (a.length != b.length) return false;
    for (int i = 0; i < a.length; ++i)
        if (!same(a.steps[static_cast<size_t>(i)], b.steps[static_cast<size_t>(i)])) return false;
    return true;
}

} // namespace

StepEditor::StepEditor(DonaldSH1010Processor& processor) : processor_(processor) {
    for (auto* button : {&shorter_, &longer_, &previous_, &next_, &clear_}) addAndMakeVisible(*button);
    shorter_.setTooltip("One step less");
    longer_.setTooltip("One step more: a copy of the last");
    previous_.setTooltip("The 32 steps before");
    next_.setTooltip("The next 32 steps");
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
    previous_.setBounds(8, 86, 28, 22);
    next_.setBounds(40, 86, 28, 22);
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
    page_ = juce::jlimit(0, (kMaxSteps - 1) / kStepsPerPage, page);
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
    sequence_.steps[static_cast<size_t>(index)].note = static_cast<uint8_t>(juce::jlimit(0, 127, note));
    commit();
}

void StepEditor::setGate(int index, int percent) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].gate = static_cast<uint8_t>(juce::jlimit(0, 100, percent));
    commit();
}

void StepEditor::setVelocity(int index, int velocity) {
    if (index < 0 || index >= sequence_.length) return;
    sequence_.steps[static_cast<size_t>(index)].velocity = static_cast<uint8_t>(juce::jlimit(1, 127, velocity));
    commit();
}

juce::Rectangle<int> StepEditor::cell(int column) const {
    const float width = static_cast<float>(getWidth() - kLegendWidth - 4) / static_cast<float>(kStepsPerPage);
    const int left = kLegendWidth + juce::roundToInt(static_cast<float>(column) * width);
    const int right = kLegendWidth + juce::roundToInt(static_cast<float>(column + 1) * width);
    return {left, 4, right - left - 2, getHeight() - 8};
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
    case Zone::Gate: return {area.getX(), area.getY() + 60, half - 1, area.getHeight() - 60};
    case Zone::Velocity: return {area.getX() + half + 1, area.getY() + 60, area.getWidth() - half - 1, area.getHeight() - 60};
    case Zone::None: break;
    }
    return {};
}

StepEditor::Zone StepEditor::zoneAt(juce::Point<int> point, int& step) const {
    step = -1;
    for (int column = 0; column < kStepsPerPage; ++column) {
        if (!cell(column).contains(point)) continue;
        step = page_ * kStepsPerPage + column;
        for (const Zone zone : {Zone::Note, Zone::Rest, Zone::Tie, Zone::Slide, Zone::Gate, Zone::Velocity})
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
    case Zone::Note: dragStart_ = now.note; break;
    case Zone::Gate:
    case Zone::Velocity: mouseDrag(event); break;
    case Zone::None: break;
    }
}

void StepEditor::mouseDrag(const juce::MouseEvent& event) {
    if (dragStep_ < 0) return;
    const int column = dragStep_ - page_ * kStepsPerPage;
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
    g.setColour(colour::panelDark);
    g.fillRect(getLocalBounds());
    g.setColour(colour::header);
    g.fillRect(0, 0, kLegendWidth - 6, getHeight());

    g.setColour(colour::legend);
    g.setFont(panelFont(11.5f, true));
    g.drawText("STEPS  " + juce::String(sequence_.length), 8, 6, 130, 18, juce::Justification::centredLeft);
    const int first = page_ * kStepsPerPage + 1;
    g.drawText(juce::String(first) + " - " + juce::String(juce::jmin(kMaxSteps, first + kStepsPerPage - 1)), 74, 86, 66, 22,
               juce::Justification::centredLeft);
    g.setFont(panelFont(9.5f));
    g.drawText("R rest  T tie  S slide", 8, 56, 132, 12, juce::Justification::centredLeft);
    g.drawText("bars: gate, velocity", 8, 68, 132, 12, juce::Justification::centredLeft);

    for (int column = 0; column < kStepsPerPage; ++column) {
        const int index = page_ * kStepsPerPage + column;
        if (index >= kMaxSteps) break;
        const auto area = cell(column);
        const bool used = index < sequence_.length;
        const bool playing = used && index == playPosition_;
        const auto& step = sequence_.steps[static_cast<size_t>(index)];

        g.setColour(playing ? colour::accent : colour::ink.withAlpha(used ? 0.75f : 0.3f));
        g.setFont(panelFont(9.5f, playing));
        g.drawText(juce::String(index + 1), area.getX(), area.getY(), area.getWidth(), 12, juce::Justification::centred);
        if (!used) {
            g.setColour(colour::ink.withAlpha(0.08f));
            g.fillRect(area.withTrimmedTop(14));
            continue;
        }

        const auto note = zoneArea(column, Zone::Note);
        g.setColour(playing ? colour::accent : colour::header);
        g.fillRect(note);
        g.setColour(colour::legend.withAlpha(step.rest ? 0.35f : 1.0f));
        g.setFont(panelFont(11.0f, true));
        g.drawText(step.rest ? "-" : juce::MidiMessage::getMidiNoteName(step.note, true, true, 4), note, juce::Justification::centred);

        const auto flag = [&](Zone zone, const char* letter, bool on) {
            const auto box = zoneArea(column, zone).reduced(1, 0);
            g.setColour(on ? colour::accent : colour::slot.withAlpha(0.25f));
            g.fillRect(box);
            g.setColour(on ? colour::legend : colour::ink.withAlpha(0.7f));
            g.setFont(panelFont(9.0f, true));
            g.drawText(letter, box, juce::Justification::centred);
        };
        flag(Zone::Rest, "R", step.rest);
        flag(Zone::Tie, "T", step.tie);
        flag(Zone::Slide, "S", step.slide);

        const auto meter = [&](Zone zone, float part, bool own) {
            const auto box = zoneArea(column, zone);
            g.setColour(colour::slot);
            g.fillRect(box);
            const int filled = juce::roundToInt(part * static_cast<float>(box.getHeight() - 2));
            g.setColour(own ? colour::accent : colour::legend.withAlpha(0.35f));
            g.fillRect(box.getX() + 1, box.getBottom() - 1 - filled, box.getWidth() - 2, filled);
        };
        // A step without a length of its own shows the half step of the panel's default, pale.
        meter(Zone::Gate, step.gate > 0 ? static_cast<float>(step.gate) * 0.01f : 0.5f, step.gate > 0);
        meter(Zone::Velocity, static_cast<float>(step.velocity) / 127.0f, true);
    }
}

} // namespace sh1010plug
