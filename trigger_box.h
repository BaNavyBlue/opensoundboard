/*
    The box for picking what plays a button (see triggers.h): Trigger in a
    button's window opens it for that button, with what a press does to a sound
    that's already playing, and KEYS & MIDI on the Esc menu opens it for the
    whole board.  Click a key or pad in it, and then press the new one.

    While it is open it takes all keyboard and mouse input.  Close, Enter or
    Esc closes it.
*/

#ifndef TRIGGER_BOX_H
#define TRIGGER_BOX_H

#include "audio.h"
#include "panel.h"
#include "triggers.h"

class TRIGGER_BOX{
    public:
        TRIGGER_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        // For a button, or for the board with STOP_ALL
        void open(int slot, const std::string &title);
        void close();
        bool is_open() const { return opened; }
        int slot() const { return for_slot; }
        // Give every key and mouse event here while the box is open.  mode is
        // the button's, and isn't used for the board.  Returns true if it changed something.
        bool handleEvent(SDL_Event *e, int &x, int &y, TRIGGERS &triggers, PRESS_MODE &mode);
        // Is it waiting for a pad?  Then give it the next one that's hit.
        bool wants_pad() const { return opened && waiting == PAD; }
        void take_pad(int pad, TRIGGERS &triggers);
        // devices are the names of the MIDI devices, and has_midi whether there can be any
        void draw(const TRIGGERS &triggers, PRESS_MODE mode, const std::string &devices, bool has_midi);
    private:
        enum { NOTHING, KEY, PAD };
        PANEL panel;
        bool opened = false;
        int for_slot = 0;
        std::string title, note;    // note says where a key or pad was taken from
        int waiting = NOTHING;
        int hover = 0;              // 0 nothing, 1 Defaults, 2 Close
        bool sure = false;          // Reset all was clicked once
        void taken(const std::string &what, int from);
        std::string fit(std::string s, float width, float scale) const;
};

#endif // TRIGGER_BOX_H
