/*
    The box SETTINGS on the Esc menu opens.  Changes take effect right away.
    While it is open it takes all keyboard and mouse input; Close, Enter or
    Esc closes it.
*/

#ifndef SETTINGS_BOX_H
#define SETTINGS_BOX_H

#include "color_box.h"
#include "panel.h"
#include "settings.h"

class SETTINGS_BOX{
    public:
        SETTINGS_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        void open();
        bool is_open() const { return opened; }
        // Give every key and mouse event here while the box is open.
        // Returns true if it changed the settings.
        bool handleEvent(SDL_Event *e, int &x, int &y, SETTINGS &settings);
        // Was Picture clicked since the last call?  The caller opens the dialog.
        bool picture_wanted();
        // THEME_LOAD or THEME_SAVE if one was clicked since the last call, or NONE
        FIELD_TYPE theme_wanted();
        // The text color clicked since the last call, or BUTTON_COLOR for neither.
        // The caller opens the color box.
        COLOR_USE color_wanted();
        void draw(const SETTINGS &settings);
    private:
        PANEL panel;
        bool pick_picture = false;
        FIELD_TYPE pick_theme = NONE;
        COLOR_USE pick_color = BUTTON_COLOR;
        bool opened = false;
        int hover = 0;          // 0 nothing, 1 Defaults, 2 Close
        int dragging = -1;      // the slider being dragged
};

#endif // SETTINGS_BOX_H
