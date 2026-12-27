/*
    The sound board itself: everything on the screen, what's open, and what
    the mouse, the keys, the pads and the dialogs do to it.

    main() (sb.cpp) makes the window and the GL context and then one of these.
*/

#ifndef BOARD_H
#define BOARD_H

#include "opt_window.h"
#include "button.h"
#include "layout.h"
#include "file_dialog.h"
#include "text_box.h"
#include "color_box.h"
#include "audio.h"
#include "master_strip.h"
#include "settings_box.h"
#include "mic_box.h"
#include "effects_box.h"
#include "trigger_box.h"
#include "background.h"
#include "font.h"

class BOARD{
    public:
        // Needs the GL context, the font (font.h), and to be in the board's folder
        BOARD(SDL_Window *in_window, FONT &in_font);
        // Runs until someone quits
        void run();
    private:
        SDL_Window *window;

        // ---- Setting up, in this order ----
        void make_buttons();
        void place_esc_window();
        void start_sound();             // the settings, the picture, the theme, the output and the layout

        // ---- Events ----
        void handle_event(SDL_Event &e);
        // The boxes that take the input while they're open, and the faders.
        // Returns false if the event is left for the rest of the board.
        bool boxes_take(SDL_Event &e);
        void settings_box_event(SDL_Event &e);
        // Returns true if the window should close, but only once the buttons
        // have had the event: the click isn't for the one under the window
        bool button_window_event(SDL_Event &e);
        void close_button_window();     // and open what was picked in it
        void take_dialog_result(const FileDialogResult &result);
        void take_menu_request();       // a row of the Esc menu, or Sample Select
        void press_key(const SDL_Event &event);

        // ---- Every frame ----
        void listen_for_text();
        void update();
        void update_pads();
        void update_mic();
        void update_light();
        void update_settings();
        void draw();

        // ---- What the events do ----
        // The line at the bottom
        void show_status(const std::string &message, bool ok);
        bool use_theme(const std::string &path, std::string &message);
        // Change the picture, and the buttons' colors if they come from it
        bool use_background(const std::string &choice, std::string &message);
        void apply_settings();
        void color_button(glm::vec3 color);     // or the text the color box is for
        // Files under the board's folder get a relative path, so layouts and
        // settings still work if the folder moves
        std::string relative(const std::string &path) const;
        // Where the file dialogs start
        std::string dialog_start(bool save) const;
        std::string picture_start() const;
        std::string sample_start(const BUTTON &button) const;

        // The folder the board runs from, ending in '/'
        const std::string run_folder;

        SHADER button_shader{"button"};
        SHADER flat_shader{"flat"};             // the menus and the boxes
        SHADER background_shader{"background"};
        FONT &font;

        std::vector<BUTTON> button_vec;
        OPT_WINDOW esc_window{&flat_shader, &font, ESC_WIN};

        int x = 0, y = 0;               // the mouse
        bool mouse_here = false;        // over the window
        MOUSE_LIGHT mouse_light;        // the light that follows it
        BACKGROUND background{&background_shader};

        // The master fader and level meter, and the mic's, right of the buttons
        MASTER_STRIP master_strip{&flat_shader, &font};
        bool mic_was_live = false;

        // The name (top row) in a button's window
        TEXT_BOX name_box{&flat_shader, &font};
        int name_slot = -1;             // the button being renamed
        bool typing_on = false;         // so typed text comes in
        // The number under a fader, being typed
        TEXT_BOX fader_box{&flat_shader, &font};
        int typed_fader = 0;
        // Color in a button's window
        COLOR_BOX color_box{&flat_shader, &font};
        int color_slot = -1;            // the button being colored
        // SETTINGS on the Esc menu
        SETTINGS_BOX settings_box{&flat_shader, &font};
        // MIC over the mic's fader
        MIC_BOX mic_box{&flat_shader, &font};
        // EFFECTS on the Esc menu
        EFFECTS_BOX effects_box{&flat_shader, &font};
        // Trigger in a button's window, or KEYS & MIDI on the Esc menu
        TRIGGER_BOX trigger_box{&flat_shader, &font};
        int trigger_slot = -1;          // the button
        std::map<int, int> keys_down;   // the keys playing something, and its slot

        SETTINGS settings, saved_settings, last_settings;
        Uint64 settings_changed = 0;

        // How the sound's output is doing
        std::string audio_message;
        bool audio_ok = true;

        // Where the next layout dialog starts: the last layout saved or loaded
        std::string dialog_path;
        // Sample Select in a button's window
        int sample_slot = -1;           // the button whose sound is being picked
        std::string sample_folder;      // where the last sound was picked

        std::string status_text;        // Latin-1, ready to draw
        bool status_ok = true;
        Uint64 status_until = 0;

        Uint64 started = 0;             // for the timer in the corner
        Uint64 last_redraw = 0;
};

#endif // BOARD_H
