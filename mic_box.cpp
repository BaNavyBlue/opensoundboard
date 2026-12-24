#include "mic_box.h"
#include "viewport.h"

#include <cmath>

extern bool gRenderQuad;

namespace {

const Rect BOX   = { 596,  60, 436, 262 };
const Rect INPUT = { 616, 134, 396,  36 };      // click for the next input
const Rect BOOST = { 700, 190, 226,  28 };
const Rect HEAR  = { 776, 236, 100,  36 };
const Rect CLOSE = { 892, 272, 120,  38 };
const float LABEL_X = 616, SCALE = 0.17f;
const float MOST_BOOST = 30.0f;                 // dB
const glm::vec4 CHOSEN(0.0f, 0.35f, 0.55f, 1.0f), DARK(0.15f, 0.15f, 0.15f, 1.0f);

} // namespace

MIC_BOX::MIC_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
}

void MIC_BOX::open(const std::vector<std::string> &names, const std::string &in_use)
{
    inputs = names;
    current = in_use;
    opened = true;
    dragging = hover = false;
    gRenderQuad = true;
}

void MIC_BOX::close()
{
    opened = false;
    gRenderQuad = true;
}

void MIC_BOX::handleEvent(SDL_Event *e, int &x, int &y, SETTINGS &settings)
{
    if(e->type == SDL_KEYDOWN){
        SDL_Keycode key = e->key.keysym.sym;
        if(key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER){
            close();
        }
        return;
    }
    if(e->type != SDL_MOUSEMOTION && e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP){
        return;
    }
    getLogicalMouseState(&x, &y);
    gRenderQuad = true;
    hover = PANEL::inside(CLOSE, x, y);
    if(e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT){
        if(hover){
            close();
        } else if(PANEL::inside(INPUT, x, y) && !inputs.empty()){
            std::size_t at = std::find(inputs.begin(), inputs.end(), current) - inputs.begin();
            current = inputs[at + 1 < inputs.size() ? at + 1 : 0];
            settings.mic_input = current;
        } else if(PANEL::inside(BOOST, x, y)){
            dragging = true;
        } else if(PANEL::inside(HEAR, x, y)){
            settings.mic_hear = !settings.mic_hear;
        }
    }
    if(dragging){
        settings.mic_boost = std::round(glm::clamp((x - BOOST.x) / BOOST.w, 0.0f, 1.0f) * MOST_BOOST);
    }
    if(e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT){
        dragging = false;
    }
}

void MIC_BOX::draw(const SETTINGS &settings)
{
    const glm::vec4 white(1.0f), black(0.0f, 0.0f, 0.0f, 1.0f);
    auto centered = [&](const std::string &s, const Rect &r){
        float scale = glm::min(SCALE, (r.w - 16) / glm::max(panel.width(s), 1u));
        panel.text(s, r.x + (r.w - panel.width(s) * scale) / 2, r.y + r.h / 2 + 41 * scale, scale);
    };
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.text("Mic", LABEL_X, 94, 0.22f);

    panel.text(inputs.size() > 1 ? "Input (click for the next one)" : "Input", LABEL_X, 124, 0.13f);
    panel.framed(INPUT, 2, PANEL_EDGE, DARK);
    centered(inputs.empty() ? "No inputs found" : current, INPUT);

    float along = settings.mic_boost / MOST_BOOST * BOOST.w;
    panel.text("Boost", LABEL_X, BOOST.y + 21, SCALE);
    panel.framed(BOOST, 1, PANEL_EDGE, black);
    panel.rect({ BOOST.x + 1, BOOST.y + 1, glm::max(along - 2, 0.0f), BOOST.h - 2 }, CHOSEN);
    panel.rect({ BOOST.x + along - 3, BOOST.y - 3, 6, BOOST.h + 6 }, white);
    panel.text("+" + std::to_string((int)std::lround(settings.mic_boost)) + " dB", 942, BOOST.y + 21, SCALE);

    panel.text("Hear yourself", LABEL_X, HEAR.y + 25, SCALE);
    panel.framed(HEAR, 2, PANEL_EDGE, settings.mic_hear ? CHOSEN : DARK);
    centered(settings.mic_hear ? "On" : "Off", HEAR);
    panel.text("Only with headphones:", LABEL_X, 292, 0.12f);
    panel.text("speakers would feed back into the mic", LABEL_X, 308, 0.12f);
    panel.button(CLOSE, "Close", hover);
    panel.draw();
}
