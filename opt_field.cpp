#include "opt_field.h"
#include "viewport.h"

OPT_FIELD::OPT_FIELD()
{

}

OPT_FIELD::OPT_FIELD(SHADER *field_shader, FONT *Font, int ID)
{
    shader = field_shader;
    font = Font;
    FIELD_ID = ID;
}

void OPT_FIELD::init_field()
{
    // Defines the Back of the Button Must be drawn first
    //printf("Enter_INIT\n");
    float z = 0.0f;
    float transparency = 0.75f;
    float bx_upr = (float)FIELD_ID*y_off;
    float bx_lwr = y_off*(FIELD_ID + 1) - 0.02f;
    //printf("%s: ID: %d bx_upr: %f bx_lwr: %f\n", label.c_str(), FIELD_ID, bx_upr, bx_lwr);
    float fill = -0.46f + 0.92f * level;            // right end of a slider's filled part
    float from = TYPE == PITCH ? 0.0f : -0.46f;     // where that starts: pitch fills from the middle
    float knob = glm::clamp(fill, -0.455f, 0.455f); // middle of its handle
    float field_body[168] = {
        -0.46f,  0.97f - bx_lwr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency, // Main Window Body
         0.46f,  0.97f - bx_lwr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency,
         0.46f,  0.97f - bx_upr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency,
         0.46f,  0.97f - bx_upr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency,
        -0.46f,  0.97f - bx_upr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency,
        -0.46f,  0.97f - bx_lwr, z,  0.1f + MOE, 0.1f + MOE, 0.1f + MOE, transparency,

        -0.46f, 0.97f - y_off * (FIELD_ID + 1),  z,  1.0f, 1.0f, 1.0f, 1.0f, // Bottom Side
         0.46f, 0.97f - y_off * (FIELD_ID + 1),  z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.46f, 0.97f - bx_lwr, z,  0.5f, 0.5f, 0.5f, 1.0f,
         0.46f, 0.97f - bx_lwr, z,  0.5f, 0.5f, 0.5f, 1.0f,
        -0.46f, 0.97f - bx_lwr, z,  1.0f, 1.0f, 1.0f, 1.0f,
        -0.46f, 0.97f - y_off * (FIELD_ID + 1),  z,  1.0f, 1.0f, 1.0f, 1.0f,

        // The rest is only drawn on a slider (see draw_field)
         from,  0.97f - bx_lwr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f, // Filled part
         fill,  0.97f - bx_lwr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f,
         fill,  0.97f - bx_upr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f,
         fill,  0.97f - bx_upr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f,
         from,  0.97f - bx_upr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f,
         from,  0.97f - bx_lwr, z,  0.0f, 0.25f + MOE, 0.4f + MOE, 1.0f,

        knob - 0.005f, 0.97f - bx_lwr, z,  1.0f, 1.0f, 1.0f, 1.0f, // Handle
        knob + 0.005f, 0.97f - bx_lwr, z,  1.0f, 1.0f, 1.0f, 1.0f,
        knob + 0.005f, 0.97f - bx_upr, z,  1.0f, 1.0f, 1.0f, 1.0f,
        knob + 0.005f, 0.97f - bx_upr, z,  1.0f, 1.0f, 1.0f, 1.0f,
        knob - 0.005f, 0.97f - bx_upr, z,  1.0f, 1.0f, 1.0f, 1.0f,
        knob - 0.005f, 0.97f - bx_lwr, z,  1.0f, 1.0f, 1.0f, 1.0f
    };
    TL = projection * model * glm::vec4(field_body[0], field_body[15], z, 1.0f);
    BR = projection * model * glm::vec4(field_body[7], field_body[43], z, 1.0f);
    bounding_box();

    body.load(field_body, std::size(field_body));
}

void OPT_FIELD::draw_field()
{
    shader->set("place", projection * model);
    body.draw(slider() ? 24 : 12);
}

void OPT_FIELD::set_semitones(int semitones)
{
    set_level((semitones + 12) / 24.0f);
}

int OPT_FIELD::semitones() const
{
    return (int)std::lround(level * 24.0f) - 12;
}

void OPT_FIELD::set_level(float value)
{
    if(TYPE == PITCH){
        level = std::round(glm::clamp(value, 0.0f, 1.0f) * 24.0f) / 24.0f;
        int pitch = semitones();
        label = std::string("Pitch ") + (pitch > 0 ? "+" : "") + std::to_string(pitch);
        return;
    }
    int percent = (int)(glm::clamp(value, 0.0f, 1.0f) * 100.0f + 0.5f);
    level = percent / 100.0f;
    label = (TYPE == ECHO_SEND ? "Echo " : TYPE == REVERB_SEND ? "Reverb " : "Volume ") + std::to_string(percent) + "%";
}

void OPT_FIELD::draw_text(float x, float y)
{
    // The letters are half the font's size
    const glm::vec2 PIXEL(1.0f / SCREEN_WIDTH, 1.0f / SCREEN_HEIGHT);

    glm::vec2 size = font->pictures(label);
    // Placement appears off center Adding an extra Character
    size.x += font->glyph('D').width;
    const glm::vec3 pen(x - size.x / 2.0f * PIXEL.x, y - size.y * PIXEL.y, 0.0f);
    font->draw(label, pen, PIXEL, projection * model, glm::vec3(1.0f));
}

// Move a slider to the mouse
void OPT_FIELD::slide(int x)
{
    float before = level;
    set_level((float)(x - TL_CORNER.x) / (BR_CORNER.x - TL_CORNER.x));
    if(level != before){
        init_field();
        needs_redraw = true;
    }
}

void OPT_FIELD::bounding_box()
{
    TL_CORNER.x = (TL.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    TL_CORNER.y = (-TL.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    BR_CORNER.x = (BR.x + 1.0f) * (SCREEN_WIDTH / 2.0f);
    BR_CORNER.y = (-BR.y + 1.0f) * (SCREEN_HEIGHT / 2.0f);
    //printf("TL_C.x: %d TL_C.y: %d BR_C.x: %d BR_C.y: %d\n", TL_CORNER.x, TL_CORNER.y, BR_CORNER.x, BR_CORNER.y);
}

void OPT_FIELD::handleEvent(SDL_Event *e, int &x, int &y)
{
    const bool moved = e->type == SDL_EVENT_MOUSE_MOTION;
    const bool pressed = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    const bool released = e->type == SDL_EVENT_MOUSE_BUTTON_UP;
    if(!moved && !pressed && !released){
        return;
    }
    getLogicalMouseState(&x, &y);

    // The row lights up under the mouse.  A slider keeps the mouse until it's
    // let go, even off the row.
    const bool lit = dragging || in_box(x, y, TL_CORNER, BR_CORNER);
    MOE = lit ? 0.25f : 0.0f;
    if(lit != prev_visit){
        prev_visit = lit;
        init_field();
        needs_redraw = true;
    }

    if(moved && dragging){
        slide(x);
    } else if(lit && pressed && e->button.button == SDL_BUTTON_LEFT){
        click(x, e->button.clicks);
    } else if(released && e->button.button == SDL_BUTTON_LEFT){
        dragging = false;
    }
}

void OPT_FIELD::click(int x, int clicks)
{
    if(TYPE == EXIT){
        quit = true;
    } else if(!slider()){
        menu_request = TYPE;
    } else if(clicks == 2 && TYPE != VOLUME){
        // Back to how it was recorded
        if(TYPE == PITCH){
            set_semitones(0);
        } else {
            set_level(0.0f);
        }
        init_field();
        needs_redraw = true;
    } else {
        dragging = true;
        slide(x);
    }
}
