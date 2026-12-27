#include "opt_window.h"
//#include "opt_field.h"


OPT_WINDOW::OPT_WINDOW()
{

}

OPT_WINDOW::OPT_WINDOW(SHADER *win_shader, FONT *Font, WINDOW_TYPE TYPE)
{
    W_TYPE = TYPE;
    shader = win_shader;
    font = Font;
    projection = glm::mat4(1.0f);
    model = glm::mat4(1.0f);
    init_window_body();
    
}

void OPT_WINDOW::init_window_body()
{
        // Defines The Window Size
    float z = 0.0f;
    float transparency = 0.75f;
    float win_body[210] = {
        -0.48f, -0.98f, z,  0.1f, 0.1f, 0.1f, transparency, // Main Window Body
         0.48f, -0.98f, z,  0.1f, 0.1f, 0.1f, transparency,
         0.48f,  0.98f, z,  0.1f, 0.1f, 0.1f, transparency,
         0.48f,  0.98f, z,  0.1f, 0.1f, 0.1f, transparency,
        -0.48f,  0.98f, z,  0.1f, 0.1f, 0.1f, transparency,
        -0.48f, -0.98f, z,  0.1f, 0.1f, 0.1f, transparency,

        -0.5f, -1.0f,   z, 0.5f, 0.5f, 0.5f, 1.0f, // Left Side
        -0.48f,-0.98f,  z, 0.5f, 0.5f, 0.5f, 1.0f,
        -0.48f, 0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.48f, 0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.5f,  1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.5f, -1.0f,  z,  0.5f, 0.5f, 0.5f, 1.0f,
        
        -0.48f, 0.98f, z,  0.5f, 0.5f, 0.5f, 1.0f, // Top Side
         0.48f, 0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f,
         0.5f,  1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f,
         0.5f,  1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.5f,  1.0f,  z,  0.5f, 0.5f, 0.5f, 1.0f,
        -0.48f, 0.98f, z,  0.5f, 0.5f, 0.5f, 1.0f,
        
         0.48f,-0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f, // Right Side
         0.5f, -1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f,
         0.5f,  1.0f,  z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.5f,  1.0f,  z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.48f, 0.98f, z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.48f,-0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f,

        -0.5f, -1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f, // Bottom Side
         0.5f, -1.0f,  z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.48f,-0.98f, z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.48f,-0.98f, z,  0.5f, 0.5f, 0.5f, 1.0f,
        -0.48f,-0.98f, z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.5f, -1.0f,  z,  1.0f, 1.0f, 1.0f, 1.0f
    };
    body.load(win_body, std::size(win_body));
}

void OPT_WINDOW::draw_window_body()
{
    shader->set("place", projection * model);
    body.draw();
}

void OPT_WINDOW::draw_window()
{
    draw_window_body();
    for(int i = 0;i < fields.size();i++){
        fields[i].draw_field();
        //draw_window_body();
        //printf("%s\n", fields[i].label.c_str());
        // In the middle of the row, however tall that is
        float middle = 0.93f + (0.2375f - fields[i].y_off) / 2 - fields[i].y_off * fields[i].FIELD_ID;
        fields[i].draw_text(0.0f, middle);
    }
    //printf("fields.size(): %d\n", fields.size());
}

void OPT_WINDOW::init_fields()
{
    if(W_TYPE == ESC_WIN){
        for(int i = 0; i < 7; i++){
            OPT_FIELD field(shader, font, i);
            field.model = model;
            field.projection = projection;
            field.init_field();
            fields.push_back(field);
        }
        fields[0].label = "NEW";
        fields[0].TYPE = NEW;
        fields[1].label = "SAVE";
        fields[1].TYPE = SAVE;
        fields[2].label = "LOAD";
        fields[2].TYPE = LOAD;
        fields[3].label = "SETTINGS";
        fields[3].TYPE = SETTINGS_ROW;
        fields[4].label = "EFFECTS";
        fields[4].TYPE = EFFECTS_ROW;
        fields[5].label = "KEYS & MIDI";
        fields[5].TYPE = KEYS_ROW;
        fields[6].label = "EXIT";
        fields[6].TYPE = EXIT;
    } else if(W_TYPE == BUTTON_WIN){
        for(int i = 0; i < 9; i++){
            OPT_FIELD field(shader, font, i);
            field.y_off = 1.9f / 9;
            field.model = model;
            field.projection = projection;
            switch(i){
                case 0:
                    field.label = "Field" + std::to_string(i);
                    field.TYPE = LABEL;
                    break;
                case 1:
                    field.label = "Sample Select";
                    field.TYPE = SAMPLE;
                    break;
                case 2:
                    field.label = "Color";
                    field.TYPE = COLOR;
                    break;
                case 3:
                    field.label = "Trigger";
                    field.TYPE = TRIGGER;
                    break;
                case 4:
                    field.label = "Remove";
                    field.TYPE = REMOVE;
                    break;
                case 5:
                    field.TYPE = VOLUME;
                    field.set_level(1.0f);
                    break;
                case 6:
                    field.TYPE = PITCH;
                    field.set_semitones(0);
                    break;
                case 7:
                    field.TYPE = ECHO_SEND;
                    field.set_level(0.0f);
                    break;
                case 8:
                    field.TYPE = REVERB_SEND;
                    field.set_level(0.0f);
                    break;
                default:
                   field.label = "Field" + std::to_string(i); 
                   field.TYPE = NONE;
                   break;
            }
            field.init_field();
            fields.push_back(field);
        }
    } else {
        printf("you can't handle muh menu\n");
    }
}

void OPT_WINDOW::set_field_values()
{
    for(int i = 0; i < fields.size(); i++){
        fields[i].model = model;
        fields[i].projection = projection;
        fields[i].init_field();
    }
}

OPT_FIELD *OPT_WINDOW::row(FIELD_TYPE type)
{
    for(OPT_FIELD &field : fields){
        if(field.TYPE == type){
            return &field;
        }
    }
    return NULL;
}

OPT_FIELD *OPT_WINDOW::dragged()
{
    for(OPT_FIELD &field : fields){
        if(field.dragging){
            return &field;
        }
    }
    return NULL;
}

void OPT_WINDOW::clear_hover()
{
    for(std::size_t i = 0; i < fields.size(); i++){
        if(fields[i].prev_visit || fields[i].MOE != 0.0f){
            fields[i].MOE = 0.0f;
            fields[i].prev_visit = false;
            fields[i].init_field();
        }
    }
}

void OPT_WINDOW::calc_bound_box()
{
    glm::vec4 TL = projection * model * TL_Corner; 
    glm::vec4 BR = projection * model * BR_Corner;
    S_COORD_TL.x = (TL.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    S_COORD_TL.y = (-TL.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    S_COORD_BR.x = (BR.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    S_COORD_BR.y = (-BR.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
}

