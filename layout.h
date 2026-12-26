/*
    Board layouts: every button's label, sound file and color, saved to and
    loaded from a JSON file.

    The file looks like this, one button per line, slots numbered 1 to 60
    left to right and top to bottom (the same numbers as "Unused 13"):

    {
      "format": "opensoundboard-layout",
      "version": 2,
      "buttons": [
        {"slot":1,"label":"low.wav","sample":"samples/low.wav","color":[0.3,0.0,0.3],"volume":1.0,"pitch":0,"echo":0.0,"reverb":0.0,"press":"stop"},
        ...
      ]
    }

    A button in the theme's color (themes.h) has no "color": it takes the one
    of the theme the board has when it's loaded.  Version 1 files, from before
    there were themes, have a color for every button; the ones the board gave
    it then, rainbow_color(), count as the theme's.

    Labels are UTF-8 in the file and Latin-1 on the board (the font only has
    Latin-1 glyphs); a character Latin-1 doesn't have loads as '?'.  A sample
    path that isn't absolute is relative to the folder the board runs from.
    Volume goes from 0 (silent) to 1 (full), pitch from -12 to 12 semitones, and echo and
    reverb, how much of the sound goes to them, from 0 to 1.
    Press is what pressing the button does if it's playing already: "stop",
    "restart", "carry on" or "hold" (it plays while it's held).
    When loading, a slot the file leaves out comes up empty, and a missing
    label, sample, color, volume, pitch, echo, reverb or press gets the empty button's.  Unknown keys are ignored.
*/

#ifndef LAYOUT_H
#define LAYOUT_H

#include "button.h"

// The color a slot starts with: the board's theme's.
glm::vec3 default_button_color(int slot);

// Give the board a theme's colors (themes.h).  Buttons in the old theme's
// color get the new one's; a button with a color of its own keeps it.
void change_theme(std::vector<BUTTON> &buttons, const std::vector<glm::vec3> &colors);

// The theme's different colors, no more than most, starting with this slot's.
std::vector<glm::vec3> theme_palette(int slot, std::size_t most);

// The label an empty slot has: "Unused N".
std::string default_button_label(int slot);

// Empty one button: its default label and color, full volume, its own pitch, no echo or reverb, a press that stops it, and no sound.
void clear_button(BUTTON &button, int slot);

// Empty the board: every button gets its "Unused N" label, the theme's
// color and no sound.  Stops anything playing.
void clear_layout(std::vector<BUTTON> &buttons);

// Write the board to path.  Returns false if it couldn't; message says what
// happened either way, short enough for the status line.
bool save_layout(const std::vector<BUTTON> &buttons, const std::string &path, std::string &message);

// Replace the board with the layout in path.  If the file can't be read or
// isn't a layout, the board is left as it was and this returns false.
// Sounds that can't be loaded are counted in message; their buttons keep
// the path, so saving again doesn't lose it.
bool load_layout(std::vector<BUTTON> &buttons, const std::string &path, std::string &message);

// UTF-8 to the board's Latin-1: characters Latin-1 doesn't have become '?'.
std::string utf8_to_latin1(const std::string &text);

#endif // LAYOUT_H
