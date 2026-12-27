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
        BOARD(SDL_Window *in_window);
        // Runs until someone quits
        void run();
    private:
        SDL_Window *window;

        // ---- Setting up, in this order ----
        void make_buttons();
        void place_esc_window();
        void start_sound();             // the settings, the theme, the output and the layout
        void set_up_shaders();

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

        Shader ourShader{"shaders/shader.vs", "shaders/shader.fs"};     // the buttons
        Shader shader{"shaders/text.vs", "shaders/text.fs"};
        Shader myShader{"shaders/my_text.vs", "shaders/my_text.fs"};
        Shader window_shader{"shaders/window_shader.vs", "shaders/window_shader.fs"};
        Shader background_shader{"shaders/background.vs", "shaders/background.fs"};
        Shader fieldTextShader{"shaders/field_text.vs", "shaders/field_text.fs"};

        std::vector<BUTTON> button_vec;
        OPT_WINDOW esc_window{&window_shader, &fieldTextShader, &Characters, ESC_WIN};

        int x = 0, y = 0;               // the mouse
        bool mouse_here = false;        // over the window
        MOUSE_LIGHT mouse_light;        // the light that follows it
        BACKGROUND background{&background_shader};

        // The master fader and level meter, and the mic's, right of the buttons
        MASTER_STRIP master_strip{&window_shader, &shader, &Characters};
        bool mic_was_live = false;

        // The name (top row) in a button's window
        TEXT_BOX name_box{&window_shader, &shader, &Characters};
        int name_slot = -1;             // the button being renamed
        // The number under a fader, being typed
        TEXT_BOX fader_box{&window_shader, &shader, &Characters};
        int typed_fader = 0;
        // Color in a button's window
        COLOR_BOX color_box{&window_shader, &shader, &Characters};
        int color_slot = -1;            // the button being colored
        // SETTINGS on the Esc menu
        SETTINGS_BOX settings_box{&window_shader, &shader, &Characters};
        // MIC over the mic's fader
        MIC_BOX mic_box{&window_shader, &shader, &Characters};
        // EFFECTS on the Esc menu
        EFFECTS_BOX effects_box{&window_shader, &shader, &Characters};
        // Trigger in a button's window, or KEYS & MIDI on the Esc menu
        TRIGGER_BOX trigger_box{&window_shader, &shader, &Characters};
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
