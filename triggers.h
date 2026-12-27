/*
    What plays each button besides the mouse: a key, and a MIDI pad.  They
    belong to the board, not to a layout: a pad plays the same place on the
    board whatever sound is there.  What a press does to a sound that's
    already playing is the button's own, and is in the layout.

    To begin with, 1-6, Q-Y, A-H and Z-N play the top four rows, Shift with
    them the next four, and Ctrl with 1-6 and Q-Y the last two; and notes 36
    to 95 play buttons 1 to 60, since pads mostly start at 36.
*/

#ifndef TRIGGERS_H
#define TRIGGERS_H

#include <SDL3/SDL.h>
#include <array>
#include <string>

const int BUTTON_COUNT = 60;
const int STOP_ALL = BUTTON_COUNT;      // the slot after the buttons': stops everything

// A key is its SDL scancode, so it's a place on the keyboard whatever the
// language, plus these; 0 is none
const int KEY_SHIFT = 0x1000, KEY_CTRL = 0x2000, KEY_ALT = 0x4000;
// A pad is its MIDI note, on any channel, or a control number plus this (some
// pads' extra buttons send those); -1 is none
const int PAD_CONTROL = 128;

struct TRIGGERS{
    std::array<int, BUTTON_COUNT + 1> keys, pads;
    bool velocity = false;              // hitting a pad harder plays it louder
    TRIGGERS();
    bool operator==(const TRIGGERS &) const = default;
    // The slot a key or pad plays, or -1
    int slot_of_key(int key) const;
    int slot_of_pad(int pad) const;
    // Give a slot a key or pad, or none.  Returns the slot it was taken from, or -1.
    int set_key(int slot, int key);
    int set_pad(int slot, int pad);
};

// The key in a key press, or 0 if it can't be one: Shift and such alone
int key_pressed(const SDL_KeyboardEvent &pressed);

// To show: "Shift+Q", as the keyboard's language has it, and "Note 36" or "Control 20"
std::string key_shown(int key);
std::string pad_shown(int pad);
// For the settings file: "Shift+Q", as on a US keyboard, and "36" or "CC 20"; "" is none
std::string key_text(int key);
std::string pad_text(int pad);
// Those the other way.  Return false if the text isn't one.
bool read_key(const std::string &text, int &key);
bool read_pad(const std::string &text, int &pad);

#endif // TRIGGERS_H
