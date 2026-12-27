/*
    The board's settings, kept between runs in
    ~/.config/opensoundboard/settings.json (or under $XDG_CONFIG_HOME).

    They belong to the board, not to a layout.  A setting the file leaves out
    gets its default, and one that's out of range is brought into it.
*/

#ifndef SETTINGS_H
#define SETTINGS_H

#include "audio.h"
#include "themes.h"
#include "triggers.h"

#include <glm/glm.hpp>
#include <string>

struct SETTINGS{
    int latency = 128;          // frames of sound at a time; 0 lets the system choose
    float glow = 1.0f;          // the mouse's light: brightness, 0 off to 1.5
    float glow_size = 1.0f;     // how far it carries, 0.5 to 2
    float glow_lag = 0.03f;     // seconds it trails the mouse by, 0 to 0.2
    float meter_fall = 24.0f;   // dB a second, 6 to 60
    bool reopen_layout = true;  // start with last_layout
    bool show_info = true;      // the mouse's position and the timer
    float master = 0.0f;        // the master fader, in dB
    std::string theme = THEME_DEFAULT;  // the file with the buttons' colors, or THEME_PICTURE (themes.h)
    std::string background;     // a picture's full path, or see background.h
    float background_light = 0.5f;  // its brightness, 0 to 1
    float button_solid = 1.0f;  // the buttons' opacity, 0 clear to 1
    bool limiter = true;        // hold the output under the ceiling
    float ceiling = -1.0f;      // in dB, -12 to 0
    float mic_level = 0.0f;     // the mic's fader, in dB
    float mic_boost = 0.0f;     // dB, 0 to 30, before the fader
    bool mic_hear = false;      // play it on the speakers too, not only the stream
    std::string mic_input;      // its JACK port, or "" for the first one there is
    VOICE voice;                // the mic's effects
    ECHO_SETTINGS echo;         // the echo and reverb everything shares
    // Whether the mic is on isn't kept: the board always starts with it muted
    glm::vec3 label_color = glm::vec3(0.0f);    // the names on the buttons
    glm::vec3 text_color = glm::vec3(1.0f);     // the text on the background
    TRIGGERS triggers;          // the keys and MIDI pads that play the buttons
    std::string last_layout;    // the full path of the last one saved or loaded
};

bool operator==(const SETTINGS &a, const SETTINGS &b);

// Read the settings file.  Defaults if there isn't one, or if it can't be
// read; then it's renamed to settings.json.bad, not lost.
SETTINGS load_settings();
bool save_settings(const SETTINGS &settings);

#endif // SETTINGS_H
