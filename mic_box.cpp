#include "mic_box.h"
#include "viewport.h"

#include <algorithm>
#include <cmath>

extern bool gRenderQuad;

namespace {

const Rect BOX   = { 596,  20, 436, 660 };
const Rect INPUT = { 616,  94, 396,  36 };      // click for the next input
const Rect HEAR  = { 776, 196, 100,  36 };
const Rect CLOSE = { 892, 632, 120,  36 };
const Rect VOICE_ON = { 776, 290, 100, 34 };
const Rect ROBOT_ON = { 616, 592, 90, 28 };     // where its slider's name would be
const float LABEL_X = 616, SCALE = 0.17f;

struct Slider {
    const char *name;
    float y;
    float low, high, step;
    float &(*value)(SETTINGS &);
    float start;                                // double click for this
};
const VOICE START;
const Slider SLIDERS[] = {
    { "Boost",      150,   0,  30, 1,     [](SETTINGS &s) -> float & { return s.mic_boost; },     0 },
    { "Low cut",    338,  20, 300, 5,     [](SETTINGS &s) -> float & { return s.voice.low_cut; }, START.low_cut },
    { "Noise gate", 372, VOICE_GATE_OFF, -20, 1, [](SETTINGS &s) -> float & { return s.voice.gate; }, START.gate },
    { "Bass",       406, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.bass; },    0 },
    { "Mid",        440, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.mid; },     0 },
    { "Treble",     474, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.treble; },  0 },
    { "Compress",   508,   0,   1, 0.05f, [](SETTINGS &s) -> float & { return s.voice.squeeze; }, START.squeeze },
    { "Pitch",      556, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.pitch; },   0 },
    { "",           594,  50, 300, 5,     [](SETTINGS &s) -> float & { return s.voice.robot_note; }, START.robot_note },
};
const int SLIDER_COUNT = sizeof(SLIDERS) / sizeof(SLIDERS[0]);
enum { BOOST, LOW_CUT, GATE, BASS, MID, TREBLE, SQUEEZE, SEMITONES, ROBOT };

Rect slider_rect(int i)
{
    return { 716, SLIDERS[i].y, 210, 24 };
}

std::string value_text(int i, float value)
{
    char text[32];
    if(i == LOW_CUT || i == ROBOT){
        snprintf(text, sizeof(text), "%.0f Hz", value);
    } else if(i == SQUEEZE){
        snprintf(text, sizeof(text), "%.0f%%", value * 100);
    } else if(i == SEMITONES){
        snprintf(text, sizeof(text), value == 0.0f ? "0" : "%+.0f", value);
    } else if(i == GATE){
        snprintf(text, sizeof(text), value <= VOICE_GATE_OFF ? "Off" : "%.0f dB", value);
    } else {
        snprintf(text, sizeof(text), "%+.0f dB", value);
    }
    return text;
}

const glm::vec4 CHOSEN(0.0f, 0.35f, 0.55f, 1.0f), DARK(0.15f, 0.15f, 0.15f, 1.0f), GRAY(0.3f, 0.3f, 0.3f, 1.0f),
                GREEN(0.2f, 0.9f, 0.3f, 1.0f), RED(0.9f, 0.25f, 0.2f, 1.0f), AMBER(1.0f, 0.7f, 0.1f, 1.0f);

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
    dragging = -1;
    hover = false;
    gate_level = -100.0f;
    squeezed = 0.0f;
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
        } else if(PANEL::inside(HEAR, x, y)){
            settings.mic_hear = !settings.mic_hear;
        } else if(PANEL::inside(VOICE_ON, x, y)){
            settings.voice.on = !settings.voice.on;
        } else if(PANEL::inside(ROBOT_ON, x, y)){
            settings.voice.robot = !settings.voice.robot;
        }
        for(int i = 0; i < SLIDER_COUNT; i++){
            if(PANEL::inside(slider_rect(i), x, y)){
                if(e->button.clicks == 2){
                    SLIDERS[i].value(settings) = SLIDERS[i].start;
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
        s.value(settings) = std::round(value / s.step) * s.step;
    }
    if(e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT){
        dragging = -1;
    }
}

void MIC_BOX::update()
{
    Uint32 now = SDL_GetTicks();
    float fall = 40.0f * (now - last_update) / 1000.0f;
    last_update = now;
    // Taken even while it's closed, so that it doesn't open with an old peak
    float level, down;
    audio_take_voice(level, gate_open, down);
    if(opened){
        gate_level = std::max(level > 0.0f ? 20.0f * std::log10(level) : -100.0f, std::max(gate_level - fall, -100.0f));
        squeezed = std::max(down, squeezed - fall);
        gRenderQuad = true;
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
    panel.text("Mic", LABEL_X, 54, 0.22f);

    panel.text(inputs.size() > 1 ? "Input (click for the next one)" : "Input", LABEL_X, 84, 0.13f);
    panel.framed(INPUT, 2, PANEL_EDGE, DARK);
    centered(inputs.empty() ? "No inputs found" : current, INPUT);

    SETTINGS shown = settings;
    for(int i = 0; i < SLIDER_COUNT; i++){
        const Slider &s = SLIDERS[i];
        Rect r = slider_rect(i);
        bool works = i == BOOST || i == SEMITONES || (i == ROBOT ? settings.voice.robot : settings.voice.on);
        float value = s.value(shown);
        auto place = [&](float v){ return r.x + glm::clamp((v - s.low) / (s.high - s.low), 0.0f, 1.0f) * r.w; };
        // Filled from the end that does nothing, or from the middle
        float at = place(value), from = place(s.low < 0 && s.high > 0 ? 0.0f : s.low);
        panel.text(s.name, LABEL_X, r.y + 19, 0.15f);
        panel.framed(r, 1, PANEL_EDGE, black);
        panel.rect({ glm::max(glm::min(at, from), r.x + 1), r.y + 1, glm::max(std::fabs(at - from) - 2, 0.0f), r.h - 2 }, works ? CHOSEN : GRAY);
        if(works && i == GATE){
            // The mic's level, on the slider's own scale: green gets through
            panel.rect({ r.x + 1, r.y + r.h - 8, glm::max(place(gate_level) - r.x - 2, 0.0f), 7 }, gate_open ? GREEN : RED);
        }
        if(works && i == SQUEEZE){
            // How much it's turned down, to 20 dB
            panel.rect({ r.x + 1, r.y + r.h - 8, glm::clamp(squeezed / 20.0f, 0.0f, 1.0f) * (r.w - 2), 7 }, AMBER);
        }
        panel.rect({ at - 3, r.y - 3, 6, r.h + 6 }, white);
        panel.text(value_text(i, value), 942, r.y + 19, SCALE);
    }

    panel.text("Hear yourself", LABEL_X, HEAR.y + 25, SCALE);
    panel.framed(HEAR, 2, PANEL_EDGE, settings.mic_hear ? CHOSEN : DARK);
    centered(settings.mic_hear ? "On" : "Off", HEAR);
    panel.text("Only with headphones:", LABEL_X, 252, 0.12f);
    panel.text("speakers would feed back into the mic", LABEL_X, 268, 0.12f);

    panel.text("Voice effects", LABEL_X, VOICE_ON.y + 24, SCALE);
    panel.framed(VOICE_ON, 2, PANEL_EDGE, settings.voice.on ? CHOSEN : DARK);
    centered(settings.voice.on ? "On" : "Off", VOICE_ON);
    panel.text("These two work with voice effects off too", LABEL_X, 548, 0.12f);
    panel.framed(ROBOT_ON, 2, PANEL_EDGE, settings.voice.robot ? CHOSEN : DARK);
    centered("Robot", ROBOT_ON);
    panel.text("Double click a slider to reset it", LABEL_X, 656, 0.12f);
    panel.button(CLOSE, "Close", hover);
    panel.draw();
}
