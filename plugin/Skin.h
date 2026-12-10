// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The pictures the panel's parts can be drawn with. Each is optional: a part
// without its picture is drawn by hand as before. The pictures are PNG files
// in assets/skin, built into the plugin; while working on them, the folder
// named by the environment variable SH1010_SKIN_DIR is read instead.
//
//   knob.png         from above, the pointer at twelve o'clock; it is turned
//   knob_light.png   laid over the knob and not turned (sheen), optional
//   fader_cap.png    the cap of a fader, from above
//   switch_cap.png   the cap of a slide switch
//   button.png       a key, and button_down.png the same pressed
//   lamp_on.png      a lamp lit, and lamp_off.png dark
//   panel.png        the panel's surface, repeated over the window and,
//                    a shade darker, over its sections
//   header.png       the dark strip a section's title stands on, repeated
//   key_dark.png     a dark key: the buttons with a legend on them, the
//                    lists; key_dark_on.png the same lit
//   display.png      a blank display window: the steps, a number box
//   piano_white.png  a white key of the keyboard, piano_black.png a black one
//
// All but the panel have a transparent surround and are drawn at half their
// size in pixels or smaller, so that they stay sharp on a dense screen.
namespace sh1010plug::skin {

// The picture of that name (without ".png"), or an invalid image.
const juce::Image& image(const juce::String& name);

// Held by every panel that is open: the pictures are let go with the last
// one, and not when the library is unloaded, after JUCE has shut down.
struct Hold {
    Hold();
    ~Hold();
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
};

// Draws the picture into the area, keeping its proportions; false if there is none.
bool draw(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area);

// Draws the picture over the whole area: its corners keep their shape (cap is
// their size in the picture's pixels), what lies between is stretched.
bool drawSliced(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area, int cap);

// Fills the area with the repeated picture (at half its size in pixels).
bool fillTiled(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area, float cornerSize = 0.0f);

} // namespace sh1010plug::skin
