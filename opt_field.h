/* This is the option field handeling code.*/

#ifndef OPT_FIELD_H
#define OPT_FIELD_H
#include "My_Headers.h"
#include "opt_window.h"
#include "font.h"
#include "triangles.h"

extern bool needs_redraw;
extern bool quit;
// Set when NEW, SAVE, LOAD, SETTINGS, EFFECTS or KEYS & MIDI on the Esc menu, or the name, Sample Select,
// Color, Trigger or Remove in a button's window, is clicked, for the main loop to carry out (it sets it back to NONE).
extern FIELD_TYPE menu_request;

class OPT_FIELD{
    public:
        // Bounding boxes for mouse over events
        OPT_FIELD();
        OPT_FIELD(SHADER *field_shader, FONT *Font, int ID);
        std::string label = "gMy Penjs q!";
        int FIELD_ID = 0;
        FIELD_TYPE TYPE = NONE;
        SHADER *shader;
        FONT *font;
        float y_off = 0.2375f;  // how tall the row is
        glm::mat4 model;
        glm::mat4 projection;
        float MOE = 0.0f; // Mouse over Event To change back ground "brightness"
        // VOLUME, PITCH, ECHO_SEND and REVERB_SEND rows are sliders: how far along
        // it is, 0 to 1.  Pitch has a step for each semitone, and the others 0.01.
        float level = 0.0f;
        bool dragging = false;
        void set_level(float value);   // also updates the label; redraw with init_field()
        bool slider() const { return TYPE == VOLUME || TYPE == PITCH || TYPE == ECHO_SEND || TYPE == REVERB_SEND; }
        // A PITCH row's level in semitones, -12 to 12
        void set_semitones(int semitones);
        int semitones() const;
        TRIANGLES body;
        glm::vec4 TL;
        glm::vec4 BR;
        point TL_CORNER;
        point BR_CORNER;
        bool prev_visit = false;
        void draw_field();
        void draw_text(float x, float y);
        void init_field();
        void handleEvent(SDL_Event *e, int &x, int &y);
    private:
        void bounding_box();
        void slide(int x);
        void click(int x, int clicks);
        
        

};

#endif