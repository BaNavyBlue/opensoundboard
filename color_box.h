/*
    A box for picking a button's color: ready-made colors, sliders for red,
    green and blue, and Confirm and Cancel.

    It sits in the empty strip right of the buttons, so the button can show
    the color while it's being picked.  While it is open it takes all keyboard
    and mouse input.  Enter confirms and Esc cancels.
*/

#ifndef COLOR_BOX_H
#define COLOR_BOX_H

#include "panel.h"

enum COLOR_BOX_RESULT{
    COLOR_PICKING = 0,
    COLOR_CHANGED,      // still open: show value() on the button
    COLOR_CONFIRMED,
    COLOR_CANCELLED     // put original() back
};

class COLOR_BOX{
    public:
        COLOR_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        void open(const std::string &title, glm::vec3 start);
        void close();
        bool is_open() const { return opened; }
        glm::vec3 value() const { return color; }
        glm::vec3 original() const { return start_color; }
        // Give every key and mouse event here while the box is open.  The
        // box has closed when this returns COLOR_CONFIRMED or COLOR_CANCELLED.
        COLOR_BOX_RESULT handleEvent(SDL_Event *e, int &x, int &y);
        void draw();
    private:
        PANEL panel;
        bool opened = false;
        std::string title;
        glm::vec3 color;
        glm::vec3 start_color;
        int hover = 0;          // 0 nothing, 1 Confirm, 2 Cancel
        int dragging = -1;      // the slider being dragged: 0 red, 1 green, 2 blue
        bool slide(int x);
};

#endif // COLOR_BOX_H
