#include "mic_box.h"
#include "viewport.h"

#include <algorithm>
#include <cmath>

extern bool gRenderQuad;

namespace {

// Two columns: the mic itself and who you sound like, then the voice effects
const Rect BOX   = { 164,  90, 868, 440 };
const Rect INPUT = { 184, 164, 396,  36 };      // click for the next input
const Rect HEAR  = { 344, 258, 100,  34 };
const Rect CLOSE = { 892, 478, 120,  36 };
const Rect VOICE_ON = { 776, 164, 100, 36 };
const Rect ROBOT_ON = { 184, 384, 90, 28 };     // where its slider's name would be
const float LEFT_X = 184, RIGHT_X = 616, SCALE = 0.17f;

struct Slider {
    const char *name;
    float x, y;
    float low, high, step;
    float &(*value)(SETTINGS &);
    float start;                                // double click for this
};
const VOICE START;
const Slider SLIDERS[] = {
    { "Boost",      LEFT_X,  218,   0,  30, 1,     [](SETTINGS &s) -> float & { return s.mic_boost; },     0 },
    { "Low cut",    RIGHT_X, 218,  20, 300, 5,     [](SETTINGS &s) -> float & { return s.voice.low_cut; }, START.low_cut },
    { "Noise gate", RIGHT_X, 256, VOICE_GATE_OFF, -20, 1, [](SETTINGS &s) -> float & { return s.voice.gate; }, START.gate },
    { "Bass",       RIGHT_X, 294, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.bass; },    0 },
    { "Mid",        RIGHT_X, 332, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.mid; },     0 },
    { "Treble",     RIGHT_X, 370, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.treble; },  0 },
    { "Compress",   RIGHT_X, 408,   0,   1, 0.05f, [](SETTINGS &s) -> float & { return s.voice.squeeze; }, START.squeeze },
    { "Pitch",      LEFT_X,  348, -12,  12, 1,     [](SETTINGS &s) -> float & { return s.voice.pitch; },   0 },
    { "",           LEFT_X,  386,  50, 300, 5,     [](SETTINGS &s) -> float & { return s.voice.robot_note; }, START.robot_note },
    { "Echo",       LEFT_X,  424,   0,   1, 0.05f, [](SETTINGS &s) -> float & { return s.voice.echo; },    0 },
    { "Reverb",     LEFT_X,  462,   0,   1, 0.05f, [](SETTINGS &s) -> float & { return s.voice.reverb; },  0 },
};
const int SLIDER_COUNT = sizeof(SLIDERS) / sizeof(SLIDERS[0]);
enum { BOOST, LOW_CUT, GATE, BASS, MID, TREBLE, SQUEEZE, SEMITONES, ROBOT, TO_ECHO, TO_REVERB };

Rect slider_rect(int i)
{
    return { SLIDERS[i].x + 100, SLIDERS[i].y, 210, 24 };
}

std::string value_text(int i, float value)
{
    char text[32];
    if(i == LOW_CUT || i == ROBOT){
        snprintf(text, sizeof(text), "%.0f Hz", value);
    } else if(i == SQUEEZE || i == TO_ECHO || i == TO_REVERB){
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
    if(e->type == SDL_EVENT_KEY_DOWN){
        SDL_Keycode key = e->key.key;
        if(key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER){
            close();
        }
        return;
    }
    if(e->type != SDL_EVENT_MOUSE_MOTION && e->type != SDL_EVENT_MOUSE_BUTTON_DOWN && e->type != SDL_EVENT_MOUSE_BUTTON_UP){
        return;
    }
    getLogicalMouseState(&x, &y);
    gRenderQuad = true;
    hover = PANEL::inside(CLOSE, x, y);
    if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT){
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
    if(e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT){
        dragging = -1;
    }
}

void MIC_BOX::update()
{
    Uint64 now = SDL_GetTicks();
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
    panel.text("Mic", LEFT_X, 124, 0.22f);

    panel.text(inputs.size() > 1 ? "Input (click for the next one)" : "Input", LEFT_X, 154, 0.13f);
    panel.framed(INPUT, 2, PANEL_EDGE, DARK);
    centered(inputs.empty() ? "No inputs found" : current, INPUT);

    SETTINGS shown = settings;
    for(int i = 0; i < SLIDER_COUNT; i++){
        const Slider &s = SLIDERS[i];
        Rect r = slider_rect(i);
        bool works = i == ROBOT ? settings.voice.robot : s.x == LEFT_X || settings.voice.on;
        float value = s.value(shown);
        auto place = [&](float v){ return r.x + glm::clamp((v - s.low) / (s.high - s.low), 0.0f, 1.0f) * r.w; };
        // Filled from the end that does nothing, or from the middle
        float at = place(value), from = place(s.low < 0 && s.high > 0 ? 0.0f : s.low);
        panel.text(s.name, s.x, r.y + 19, 0.15f);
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
        panel.text(value_text(i, value), s.x + 326, r.y + 19, SCALE);
    }

    panel.text("Hear yourself", LEFT_X, HEAR.y + 24, SCALE);
    panel.framed(HEAR, 2, PANEL_EDGE, settings.mic_hear ? CHOSEN : DARK);
    centered(settings.mic_hear ? "On" : "Off", HEAR);
    panel.text("Only with headphones:", LEFT_X, 308, 0.12f);
    panel.text("speakers would feed back into the mic", LEFT_X, 324, 0.12f);

    panel.text("Voice effects", RIGHT_X, VOICE_ON.y + 25, SCALE);
    panel.framed(VOICE_ON, 2, PANEL_EDGE, settings.voice.on ? CHOSEN : DARK);
    centered(settings.voice.on ? "On" : "Off", VOICE_ON);
    panel.framed(ROBOT_ON, 2, PANEL_EDGE, settings.voice.robot ? CHOSEN : DARK);
    centered("Robot", ROBOT_ON);
    panel.text("EFFECTS on the Esc menu shapes the echo and reverb", LEFT_X, 508, 0.12f);
    panel.text("Double click a slider to reset it", RIGHT_X, 460, 0.12f);
    panel.button(CLOSE, "Close", hover);
    panel.draw();
}
