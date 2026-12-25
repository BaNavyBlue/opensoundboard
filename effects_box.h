/*
    The box EFFECTS on the Esc menu opens: what the echo and the reverb that
    everything shares are like (echo_reverb.h).  How much of a sound goes to
    them is set in its button's window, and in the mic's box.

    The buttons beside the box still play while it's open, to hear what the
    sliders do.  Close, Enter or Esc closes it.
*/

#ifndef EFFECTS_BOX_H
#define EFFECTS_BOX_H

#include "panel.h"
#include "settings.h"

class EFFECTS_BOX{
    public:
        EFFECTS_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        void open();
        bool is_open() const { return opened; }
        // Give every key and mouse event here while the box is open.  Returns
        // false if it's a mouse event for the buttons beside the box.
        bool handleEvent(SDL_Event *e, int &x, int &y, ECHO_SETTINGS &settings);
        void draw(const ECHO_SETTINGS &settings);
    private:
        PANEL panel;
        bool opened = false;
        int hover = 0;          // 0 nothing, 1 Defaults, 2 Close
        int dragging = -1;      // which slider, or -1
};

#endif // EFFECTS_BOX_H
