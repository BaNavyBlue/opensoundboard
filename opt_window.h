#ifndef OPT_WINDOW_H
#define OPT_WINDOW_H

#include "My_Headers.h"
#include "opt_field.h"
#include "font.h"
#include "triangles.h"



class OPT_WINDOW{
    public:
        // Constructor
        OPT_WINDOW();
        OPT_WINDOW(SHADER *win_shader, FONT *Font, WINDOW_TYPE TYPE);
        //~OPT_WINDOW();
        WINDOW_TYPE W_TYPE;
        SHADER *shader;
        FONT *font;
        glm::mat4 model = glm::mat4(1.0f);
        glm::mat4 projection = glm::mat4(1.0f);
        glm::vec4 TL_Corner = glm::vec4(-0.5f,1.0f, 1.0f, 1.0f);// Base Value
        glm::vec4 BR_Corner = glm::vec4(0.5f,-1.0f, 1.0f, 1.0f);// Base Value
        point S_COORD_TL;
        point S_COORD_BR;
        std::vector<class OPT_FIELD> fields;
        void draw_window();
        //void init_window();
        TRIANGLES body;
        void init_fields();
        void handleEvent( SDL_Event* e, int &x, int &y );
        void set_field_values();
        // The row of this type, or NULL if this window has none
        OPT_FIELD *row(FIELD_TYPE type);
        // The slider that's being dragged, or NULL
        OPT_FIELD *dragged();
        void calc_bound_box();
        // Unlight any field the mouse was over, for when the window closes.
        void clear_hover();
    private:
        void init_window_body();
        void draw_window_body();
        void init_window_rows();
        void draw_window_rows();
};


#endif