#include "mouse_light.h"

#include <cmath>

extern bool needs_redraw;

namespace {

const float HEIGHT = 0.1f;          // above the board, in scene units; a button is 0.3 wide
const float REACH = 0.22f;          // how far it carries
const float FADE = 5.0f;            // full brightness takes 1/5 second

} // namespace

void MOUSE_LIGHT::update(int mouse_x, int mouse_y, bool on)
{
    Uint64 now = SDL_GetTicks();
    float seconds = glm::min((now - last_update) / 1000.0f, 0.1f);
    last_update = now;

    float before = fade, glow_before = glow;
    fade = glm::clamp(fade + (on ? FADE : -FADE) * seconds, 0.0f, 1.0f);
    glow = fade * brightness;
    if(glow != glow_before){
        needs_redraw = true;
    }
    if(!on){
        return;                     // fade out where it is
    }
    float dx = mouse_x - x, dy = mouse_y - y;
    if(dx == 0.0f && dy == 0.0f){
        return;
    }
    if(before == 0.0f || lag <= 0.0f || std::fabs(dx) + std::fabs(dy) < 0.5f){
        x = mouse_x;
        y = mouse_y;
    } else {
        float part = 1.0f - std::exp(-seconds / lag);
        x += dx * part;
        y += dy * part;
    }
    needs_redraw = true;
}

void MOUSE_LIGHT::apply(SHADER &shader) const
{
    // The camera is 1 unit from the board and sees 35 degrees up and down
    shader.set("light", glm::vec3((x / (SCREEN_WIDTH / 2.0f) - 1.0f) * SXTN_X_NINE * TAN_35DEG,
                                  (1.0f - y / (SCREEN_HEIGHT / 2.0f)) * TAN_35DEG, HEIGHT * size));
    shader.set("glow", glow);
    shader.set("reach", REACH * size);
}
