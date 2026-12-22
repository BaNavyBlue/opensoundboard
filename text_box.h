/*
    A small box for editing one line of text, with Confirm and Cancel.

    While it is open it takes all keyboard and mouse input.  Enter confirms
    and Esc cancels.  It opens with the whole text selected, so typing
    replaces it; the arrow keys, Home, End or a click keep it and move the
    caret.  Ctrl+A selects everything and Ctrl+V pastes.
*/

#ifndef TEXT_BOX_H
#define TEXT_BOX_H

#include "My_Headers.h"

enum TEXT_BOX_RESULT{
    BOX_EDITING = 0,
    BOX_CONFIRMED,
    BOX_CANCELLED
};

class TEXT_BOX{
    public:
        // win_shader draws the box, text draws its text (in screen pixels)
        TEXT_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        // start and the edited text are Latin-1, like the button labels.
        // Typing stops at max_width, in font pixels.
        void open(const std::string &title, const std::string &start, unsigned int max_width);
        bool is_open() const { return opened; }
        const std::string &value() const { return text; }
        // Give every key and mouse event here while the box is open.  The
        // box has closed when this returns anything but BOX_EDITING.
        TEXT_BOX_RESULT handleEvent(SDL_Event *e, int &x, int &y);
        void draw();
    private:
        Shader *shader;
        Shader *text_shader;
        std::map<char, Character> *Characters;
        unsigned int VAO = 0, VBO = 0; // made on first use
        bool opened = false;
        std::string title;
        std::string text;
        std::size_t caret = 0;         // the character it is in front of
        bool all_selected = false;
        unsigned int max_width = 0;
        int hover = 0;                 // 0 nothing, 1 Confirm, 2 Cancel
        Uint32 caret_time = 0;         // when the caret last moved: it blinks from there

        unsigned int width(const std::string &s) const;
        void insert(const std::string &latin1);
        void erase(std::size_t at);
        void edited();
};

#endif // TEXT_BOX_H
