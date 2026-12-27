/*
    The two faders right of the buttons: the master, for everything the board
    plays, with a level meter for left and right, and the mic, with its own
    meter and a button that turns it on and off.

    Clicking the number under a fader asks for one to be typed: the caller
    opens the box for it.

    The faders and the meters share one scale in dB.  0 dB on a fader leaves
    the sound as it is; 0 dB on a meter is full scale.  A meter shows
    peaks, the master's measured after the fader and the limiter, and the
    mic's after its fader but before its button, to set its level by while
    it's muted.  It jumps up at once and falls slowly, with one segment that
    stays lit at the highest one for a moment.  The lamps above it light when
    the output goes over 0 dB, and stay lit until clicked.
    The lamp under the master's lights while the limiter (limiter.h) turns the
    sound down, and its name changes to how many dB.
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
        // The faders, in dB; the bottom of the scale is silent
        float value() const { return faders[MASTER]; }
        void set_fader(float db) { set(MASTER, db); }
        float mic_value() const { return faders[MIC]; }
        void set_mic_fader(float db) { set(MIC, db); }
        // The fader whose number was clicked since the last call, or -1
        int typing_wanted();
        std::string fader_name(int which) const;
        // Its value the way it's typed: "-6.0", or "Off" at the bottom
        std::string fader_text(int which) const;
        // Set it from something typed, like "-6", "+3.5 dB", "-4,5" or "off".
        // Past an end of the scale it goes to that end.  Returns false, and
        // leaves it alone, if it isn't a number.
        bool type_fader(int which, const std::string &typed);
        // What mic_value() multiplies the mic by
        float mic_gain() const;
        // Whether the mic is on
        bool mic_live() const { return live; }
        void mute_mic();
        bool has_mic = false;       // is there one to turn on
        // Was MIC clicked since the last call?  The caller opens the mic's box.
        bool mic_box_wanted();
        float fall_speed = 24.0f;   // the meter's, in dB a second
        bool limiter_on = true;
        void set_text_color(glm::vec3 color) { panel.text_color = color; }
        void draw(const MOUSE_LIGHT &light);
    private:
        enum { MASTER = 0, MIC = 1, FADERS = 2 };
        void set(int which, float db);
        struct Meter {
            float level;        // dB
            float hold;         // dB: the segment lit at the highest recent peak
            Uint64 hold_until;
            bool clipped;
        };
        PANEL panel;
        Meter meters[3];        // left, right, mic
        float limiting = 0.0f;  // dB the limiter turns it down by, falling like the meter
        float faders[FADERS] = { 0.0f, 0.0f };  // dB
        int dragging = -1;      // the fader being dragged
        bool live = false;
        bool box_wanted = false;
        int typing = -1;        // the fader whose number was clicked
        float grab = 0.0f;      // from the mouse to the middle of the knob
        float scrolled = 0.0f;      // part of a step of the mouse wheel
        Uint64 last_update = 0;
};

#endif // MASTER_STRIP_H
