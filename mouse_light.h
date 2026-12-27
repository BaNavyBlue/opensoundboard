/*
    A light that floats over the mouse.  The buttons (shaders/button.fs) and
    the fader's cap shine where they would reflect it.

    It follows the mouse with a slight lag, and fades in and out instead of
    switching.
*/

#ifndef MOUSE_LIGHT_H
#define MOUSE_LIGHT_H

#include "My_Headers.h"
#include "shader.h"

class MOUSE_LIGHT{
    public:
        // Call once a frame with the mouse's place in logical screen
        // coordinates, and whether the light should be on.
        void update(int mouse_x, int mouse_y, bool on);
        // Set the lighting for everything drawn with the button shader
        void apply(SHADER &shader) const;
        float x = 0.0f, y = 0.0f;   // logical screen coordinates
        float glow = 0.0f;          // how bright it is now
        // Settings (settings.h)
        float brightness = 1.0f;
        float size = 1.0f;
        float lag = 0.03f;          // seconds
    private:
        float fade = 0.0f;          // 0 off to 1 on
        Uint64 last_update = 0;
};

#endif // MOUSE_LIGHT_H
