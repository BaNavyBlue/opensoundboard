/*
    The picture behind the board.  All of it shows, as big as fits, with black
    beside it (or above and below) if it isn't 16:9, and the mouse's light
    (mouse_light.h) falls on it.
*/

#ifndef BACKGROUND_H
#define BACKGROUND_H

#include "mouse_light.h"

#include <string>
#include <vector>

// What SETTINGS::background can be, besides a picture's full path
const char *const BACKGROUND_PIPES = "";        // the board's own picture
const char *const BACKGROUND_NONE = "none";     // black

class BACKGROUND{
    public:
        BACKGROUND(SHADER *background_shader);
        // Change the picture.  If it can't be loaded this returns false, with
        // the reason in message, and the old one stays.
        bool set(const std::string &choice, std::string &message);
        // brightness goes from 0, black, to 1, as the picture is
        void draw(const MOUSE_LIGHT &light, float brightness);
        // Colors for the buttons that go with it (picture_theme.h), or none
        // if there's no picture
        std::vector<glm::vec3> button_colors() const;
    private:
        SHADER *shader;
        unsigned int texture = 0;   // 0 for no picture
        unsigned int VAO = 0;       // made on first use
        float shape = 1.0f;         // width / height
        std::vector<glm::vec3> small;   // a small copy, to take colors from
};

#endif // BACKGROUND_H
