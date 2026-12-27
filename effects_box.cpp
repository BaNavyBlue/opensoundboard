#include "effects_box.h"
#include "viewport.h"

#include <cmath>

extern bool gRenderQuad;

namespace {

// Where the mic's box has its edge, left of the faders
const Rect BOX      = { 596, 180, 436, 330 };
const Rect DEFAULTS = { 616, 452, 130,  38 };
const Rect CLOSE    = { 882, 452, 130,  38 };
const float LABEL_X = 616, SCALE = 0.17f;

struct Slider {
    const char *name;
    float y;
    float ECHO_SETTINGS::*value;
    float low, high, step;
};
const Slider SLIDERS[] = {
    { "Echo time",     248, &ECHO_SETTINGS::echo_time,    0.05f, ECHO_LONGEST, 0.01f },
    { "Echo repeats",  288, &ECHO_SETTINGS::echo_repeats, 0.0f,  0.85f,        0.05f },
    { "Reverb length", 328, &ECHO_SETTINGS::reverb_time,  0.3f,  6.0f,         0.1f },
};
const int SLIDER_COUNT = sizeof(SLIDERS) / sizeof(SLIDERS[0]);
enum { TIME, REPEATS, LENGTH };

Rect slider_rect(int i)
{
    return { 746, SLIDERS[i].y, 180, 24 };
}

std::string value_text(int i, float value)
{
    char text[32];
    if(i == TIME){
        snprintf(text, sizeof(text), "%.0f ms", value * 1000);
    } else if(i == REPEATS){
        snprintf(text, sizeof(text), "%.0f%%", value * 100);
    } else {
        snprintf(text, sizeof(text), "%.1f s", value);
    }
    return text;
}

} // namespace

EFFECTS_BOX::EFFECTS_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
}

void EFFECTS_BOX::open()
{
    opened = true;
    hover = 0;
    dragging = -1;
    gRenderQuad = true;
}

bool EFFECTS_BOX::handleEvent(SDL_Event *e, int &x, int &y, ECHO_SETTINGS &settings)
{
    bool close = false;
    if(e->type == SDL_EVENT_KEY_DOWN){
        SDL_Keycode key = e->key.key;
        close = key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER;
    } else if(e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP){
        getLogicalMouseState(&x, &y);
        gRenderQuad = true;
        bool left = e->type != SDL_EVENT_MOUSE_MOTION && e->button.button == SDL_BUTTON_LEFT;
        hover = PANEL::inside(DEFAULTS, x, y) ? 1 : PANEL::inside(CLOSE, x, y) ? 2 : 0;
        if(dragging < 0 && !PANEL::inside(BOX, x, y)){
            // A right click would open a button's window on top of this
            return e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && !left;
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && left){
            if(hover == 1){
                settings = ECHO_SETTINGS();
            }
            close = hover == 2;
            for(int i = 0; i < SLIDER_COUNT; i++){
                if(PANEL::inside(slider_rect(i), x, y)){
                    if(e->button.clicks == 2){
                        settings.*SLIDERS[i].value = ECHO_SETTINGS().*SLIDERS[i].value;
                    } else {
                        dragging = i;
                    }
                }
            }
        }
        if(dragging >= 0){
            const Slider &s = SLIDERS[dragging];
            Rect r = slider_rect(dragging);
            float value = s.low + glm::clamp((x - r.x) / r.w, 0.0f, 1.0f) * (s.high - s.low);
            settings.*s.value = glm::clamp(std::round(value / s.step) * s.step, s.low, s.high);
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_UP && left){
            dragging = -1;
        }
    }
    if(close){
        opened = false;
        gRenderQuad = true;
    }
    return true;
}

void EFFECTS_BOX::draw(const ECHO_SETTINGS &settings)
{
    const glm::vec4 white(1.0f), black(0.0f, 0.0f, 0.0f, 1.0f), filled(0.0f, 0.35f, 0.55f, 1.0f);
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.text("Effects", LABEL_X, BOX.y + 36, 0.22f);
    for(int i = 0; i < SLIDER_COUNT; i++){
        const Slider &s = SLIDERS[i];
        Rect r = slider_rect(i);
        float value = settings.*s.value;
        float at = r.x + (value - s.low) / (s.high - s.low) * r.w;
        panel.text(s.name, LABEL_X, r.y + 19, 0.15f);
        panel.framed(r, 1, PANEL_EDGE, black);
        panel.rect({ r.x + 1, r.y + 1, glm::max(at - r.x - 2, 0.0f), r.h - 2 }, filled);
        panel.rect({ at - 3, r.y - 3, 6, r.h + 6 }, white);
        panel.text(value_text(i, value), 942, r.y + 19, SCALE);
    }
    panel.text("Right click a button to set how much echo and reverb it", LABEL_X, 384, 0.12f);
    panel.text("gets.  The mic's are in the Mic... box.", LABEL_X, 402, 0.12f);
    panel.text("The buttons still play, so you can hear the changes.", LABEL_X, 428, 0.12f);
    panel.button(DEFAULTS, "Defaults", hover == 1);
    panel.button(CLOSE, "Close", hover == 2);
    panel.draw();
}
