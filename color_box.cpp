#include "color_box.h"
#include "viewport.h"

extern bool gRenderQuad;

namespace {

const Rect BOX     = { 1036,  60, 236, 372 };
const Rect CONFIRM = { 1050, 378, 100,  40 };
const Rect CANCEL  = { 1158, 378, 100,  40 };

// The brightest a slider goes.  A playing button is lit by adding 0.3, which
// wouldn't show on anything brighter.
const float BRIGHTEST = 0.7f;

const glm::vec3 PRESETS[] = {
    { 0.3f, 0.0f, 0.3f }, { 0.0f, 0.0f, 0.3f }, { 0.0f, 0.3f, 0.3f }, { 0.0f, 0.3f, 0.0f }, // the column colors
    { 0.3f, 0.3f, 0.0f }, { 0.3f, 0.0f, 0.0f }, { 0.6f, 0.25f, 0.0f }, { 0.7f, 0.2f, 0.4f }, // ...orange, pink
    { 0.2f, 0.4f, 0.7f }, { 0.4f, 0.7f, 0.1f }, { 0.3f, 0.3f, 0.3f }, { 0.7f, 0.7f, 0.7f }  // sky, lime, grays
};
const int PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);

Rect preset_rect(int i)
{
    return { 1050.0f + (i % 4) * 54, 104.0f + (i / 4) * 44, 46, 36 };
}

Rect slider_rect(int i)
{
    return { 1080, 250.0f + i * 40, 178, 24 };
}

} // namespace

COLOR_BOX::COLOR_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
}

void COLOR_BOX::open(const std::string &box_title, glm::vec3 start)
{
    title = box_title;
    color = start_color = start;
    hover = 0;
    dragging = -1;
    opened = true;
    gRenderQuad = true;
}

void COLOR_BOX::close()
{
    opened = false;
    gRenderQuad = true;
}

// Set the dragged slider from the mouse.  Did it change the color?
bool COLOR_BOX::slide(int x)
{
    Rect r = slider_rect(dragging);
    float value = glm::clamp((x - r.x) / r.w, 0.0f, 1.0f) * BRIGHTEST;
    if(value == color[dragging]){
        return false;
    }
    color[dragging] = value;
    return true;
}

COLOR_BOX_RESULT COLOR_BOX::handleEvent(SDL_Event *e, int &x, int &y)
{
    COLOR_BOX_RESULT result = COLOR_PICKING;
    if(e->type == SDL_KEYDOWN){
        if(e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER){
            result = COLOR_CONFIRMED;
        } else if(e->key.keysym.sym == SDLK_ESCAPE){
            result = COLOR_CANCELLED;
        }
    } else if(e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP){
        getLogicalMouseState(&x, &y);
        int over = PANEL::inside(CONFIRM, x, y) ? 1 : PANEL::inside(CANCEL, x, y) ? 2 : 0;
        if(over != hover){
            hover = over;
            gRenderQuad = true;
        }
        if(e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT){
            if(over == 1){
                result = COLOR_CONFIRMED;
            } else if(over == 2){
                result = COLOR_CANCELLED;
            }
            for(int i = 0; i < PRESET_COUNT; i++){
                if(PANEL::inside(preset_rect(i), x, y)){
                    color = PRESETS[i];
                    result = COLOR_CHANGED;
                }
            }
            for(int i = 0; i < 3; i++){
                if(PANEL::inside(slider_rect(i), x, y)){
                    dragging = i;
                }
            }
        }
        if(dragging >= 0 && slide(x)){
            result = COLOR_CHANGED;
        }
        if(e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT){
            dragging = -1;
        }
    }
    if(result == COLOR_CONFIRMED || result == COLOR_CANCELLED){
        close();
    }
    return result;
}

void COLOR_BOX::draw()
{
    const glm::vec4 white(1.0f);
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.text(title, 1050, 90, 0.17f);
    for(int i = 0; i < PRESET_COUNT; i++){
        bool chosen = PRESETS[i] == color;
        panel.framed(preset_rect(i), chosen ? 4 : 1, chosen ? white : glm::vec4(0.5f, 0.5f, 0.5f, 1.0f),
                     glm::vec4(PRESETS[i], 1.0f));
    }
    const char *names[] = { "R", "G", "B" };
    for(int i = 0; i < 3; i++){
        Rect r = slider_rect(i);
        float along = glm::clamp(color[i] / BRIGHTEST, 0.0f, 1.0f) * r.w;
        glm::vec4 fill(0.15f, 0.15f, 0.15f, 1.0f);
        fill[i] = 0.7f;
        panel.text(names[i], 1052, r.y + 19, 0.18f);
        panel.framed(r, 1, PANEL_EDGE, glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        panel.rect({ r.x + 1, r.y + 1, glm::max(along - 2, 0.0f), r.h - 2 }, fill);
        panel.rect({ r.x + along - 3, r.y - 3, 6, r.h + 6 }, white);
    }
    panel.button(CONFIRM, "Confirm", hover == 1);
    panel.button(CANCEL, "Cancel", hover == 2);
    panel.draw();
}
