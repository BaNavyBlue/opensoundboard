/* This is the option field handeling code.*/

#ifndef OPT_FIELD_H
#define OPT_FIELD_H
#include "My_Headers.h"
#include "opt_window.h"

extern bool gRenderQuad;
extern bool quit;
// Set when NEW, SAVE, LOAD, SETTINGS, EFFECTS or KEYS & MIDI on the Esc menu, or the name, Sample Select,
// Color, Trigger or Remove in a button's window, is clicked, for the main loop to carry out (it sets it back to NONE).
extern FIELD_TYPE menu_request;

class OPT_FIELD{
    public:
        // Bounding boxes for mouse over events
        OPT_FIELD();
        OPT_FIELD(Shader *field_shader, Shader *text, float xoff, float yoff, int ID, std::map<char, Character> *Chars, WINDOW_TYPE W_TYPE);
        std::map<char, Character> *Characters;
        std::string label = "gMy Penjs q!";
        int FIELD_ID = 0;
        FIELD_TYPE TYPE = NONE;
        Shader *shader;
        Shader *text_shader;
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
        glm::vec3 color_text;
        //glm::mat4 view = glm::mat4(1.0f);
        // GL objects, made on first use (0 = not made yet) and reused after that
        unsigned int VAO = 0, VBO = 0, VAOTxt = 0, VBOTxt = 0;
        glm::vec4 TL;
        glm::vec4 BR;
        point TL_CORNER;
        point BR_CORNER;
        bool prev_visit = false;
        void draw_field();
        void draw_text(float x, float y, float z, glm::vec3 color);   
        void init_field();
        void handleEvent( SDL_Event* e, int &x, int &y );
    private:
        void bounding_box();
        void slide(int x);
        void init_text(float x, float y, float z, glm::vec3 color); 
        
        

};

#endif