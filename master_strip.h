/*
    The master strip, right of the buttons: a fader for the whole board, and
    a level meter for the left and right outputs.

    The fader and the meter share one scale in dB.  0 dB on the fader leaves
    the sound as it is; 0 dB on the meter is full scale.  The meter shows
    peaks, measured after the fader and the limiter: it jumps up at once and falls slowly,
    with one segment that stays lit at the highest one for a moment.  The lamps above
    it light when the output goes over 0 dB, and stay lit until clicked.
    The lamp under it lights while the limiter (limiter.h) turns the sound
    down, with how many dB beside its name.
*/

#ifndef MASTER_STRIP_H
#define MASTER_STRIP_H

#include "panel.h"
#include "mouse_light.h"

class MASTER_STRIP{
    public:
        MASTER_STRIP(Shader *win_shader, Shader *text, std::map<char, Character> *Chars);
        // Returns true if the event was for the strip, and nothing else
        // should get it.
        bool handleEvent(SDL_Event *e, int &x, int &y);
        // Move the meter.  Call it once a frame.
        void update();
        // The fader, in dB; the bottom of the scale is silent
        float value() const { return fader; }
        void set_fader(float db);
        float fall_speed = 24.0f;   // the meter's, in dB a second
        bool limiter_on = true;
        void set_text_color(glm::vec3 color) { panel.text_color = color; }
        void draw(const MOUSE_LIGHT &light);
    private:
        struct Meter {
            float level;        // dB
            float hold;         // dB: the segment lit at the highest recent peak
            Uint32 hold_until;
            bool clipped;
        };
        PANEL panel;
        Meter meters[2];        // left, right
        float limiting = 0.0f;  // dB the limiter turns it down by, falling like the meter
        float fader = 0.0f;     // dB; the bottom of the scale is silent
        bool dragging = false;
        float grab = 0.0f;      // from the mouse to the middle of the knob
        Uint32 last_update = 0;
};

#endif // MASTER_STRIP_H
