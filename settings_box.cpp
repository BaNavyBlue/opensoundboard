#include "settings_box.h"
#include "background.h"
#include "layout.h"
#include "viewport.h"

#include <cmath>

extern bool needs_redraw;

namespace {

// Right of the first two columns, where the glow shows what it looks like,
// and left of the master strip
const Rect BOX      = { 420,   8, 600, 680 };
const Rect DEFAULTS = { 440, 634, 150,  42 };
const Rect CLOSE    = { 850, 634, 150,  42 };
const float LABEL_X = 442, CONTROL_X = 690, CONTROL_W = 226, VALUE_X = 930;
const glm::vec4 CHOSEN(0.0f, 0.35f, 0.55f, 1.0f);

float row_y(int row)
{
    return 64.0f + row * 40;
}

// Row 0: latency
struct Latency { int frames; const char *name; };
const Latency LATENCIES[] = { { 128, "128" }, { 256, "256" }, { 512, "512" }, { 0, "Auto" } };
const int LATENCY_COUNT = 4;

Rect latency_rect(int i)
{
    return { CONTROL_X + i * 78, row_y(0), 72, 36 };
}

// Rows 1 to 7: sliders
struct Slider {
    const char *name;
    float SETTINGS::*value;
    float low, high, step;
    float shown;                // what the value is multiplied by to show it
    const char *unit;
};
const Slider SLIDERS[] = {
    { "Mouse glow",       &SETTINGS::glow,       0.0f, 1.5f,  0.05f,  100.0f, "%" },
    { "Glow size",        &SETTINGS::glow_size,  0.5f, 2.0f,  0.05f,  100.0f, "%" },
    { "Glow lag",         &SETTINGS::glow_lag,   0.0f, 0.2f,  0.01f, 1000.0f, " ms" },
    { "Meter fall speed", &SETTINGS::meter_fall, 6.0f, 60.0f, 1.0f,     1.0f, " dB/s" },
    { "Limiter ceiling",  &SETTINGS::ceiling,  -12.0f, 0.0f, 1.0f,     1.0f, " dB" },
    { "Background light", &SETTINGS::background_light, 0.0f, 1.0f, 0.05f, 100.0f, "%" },
    { "Button opacity",   &SETTINGS::button_solid, 0.0f, 1.0f, 0.05f, 100.0f, "%" },
};
const int SLIDER_COUNT = 7;

Rect slider_rect(int i)
{
    return { CONTROL_X, row_y(1 + i) + 4, CONTROL_W, 28 };
}

// Row 8: the background
const char *const BACKGROUNDS[] = { "Pipes", "Picture", "None" };
const int BACKGROUND_COUNT = 3;

Rect background_rect(int i)
{
    return { CONTROL_X + i * 104, row_y(8), 98, 36 };
}

int background_chosen(const SETTINGS &settings)
{
    return settings.background == BACKGROUND_PIPES ? 0 : settings.background == BACKGROUND_NONE ? 2 : 1;
}

// Row 9: the button theme, from a file or matched to the picture, and saving the board's
// colors as one
const Rect THEME_FILE  = { CONTROL_X,       row_y(9), 140, 36 };
const Rect THEME_MATCH = { CONTROL_X + 146, row_y(9),  76, 36 };
const Rect THEME_STORE = { CONTROL_X + 228, row_y(9),  78, 36 };

// Row 10: the text colors
const struct { const char *name; COLOR_USE use; glm::vec3 SETTINGS::*value; } TEXTS[] = {
    { "Buttons", LABEL_COLOR,      &SETTINGS::label_color },
    { "Board",   BOARD_TEXT_COLOR, &SETTINGS::text_color },
};
const int TEXT_COUNT = 2;

Rect text_rect(int i)
{
    return { CONTROL_X + i * 156, row_y(10), 150, 36 };
}

// Rows 11 to 13: on or off
struct Switch { const char *name; bool SETTINGS::*value; };
const Switch SWITCHES[] = {
    { "Limiter",            &SETTINGS::limiter },
    { "Reopen last layout", &SETTINGS::reopen_layout },
    { "Position and timer", &SETTINGS::show_info },
};
const int SWITCH_COUNT = 3;

Rect switch_rect(int i)
{
    return { CONTROL_X, row_y(11 + i), 100, 36 };
}

} // namespace

SETTINGS_BOX::SETTINGS_BOX(SHADER *win_shader, FONT *font)
    : panel(win_shader, font)
{
}

void SETTINGS_BOX::open()
{
    opened = true;
    hover = 0;
    dragging = -1;
    needs_redraw = true;
}

bool SETTINGS_BOX::picture_wanted()
{
    bool wanted = pick_picture;
    pick_picture = false;
    return wanted;
}

FIELD_TYPE SETTINGS_BOX::theme_wanted()
{
    FIELD_TYPE wanted = pick_theme;
    pick_theme = NONE;
    return wanted;
}

COLOR_USE SETTINGS_BOX::color_wanted()
{
    COLOR_USE wanted = pick_color;
    pick_color = BUTTON_COLOR;
    return wanted;
}

bool SETTINGS_BOX::handleEvent(SDL_Event *e, int &x, int &y, SETTINGS &settings)
{
    const SETTINGS before = settings;
    bool close = false;
    if(e->type == SDL_EVENT_KEY_DOWN){
        SDL_Keycode key = e->key.key;
        close = key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER;
    } else if(e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP){
        getLogicalMouseState(&x, &y);
        int over = PANEL::inside(DEFAULTS, x, y) ? 1 : PANEL::inside(CLOSE, x, y) ? 2 : 0;
        if(over != hover){
            hover = over;
            needs_redraw = true;
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT){
            if(over == 1){
                // Not these: they're where things were left, or chosen elsewhere
                SETTINGS defaults;
                defaults.master = settings.master;
                defaults.last_layout = settings.last_layout;
                defaults.mic_level = settings.mic_level;
                defaults.mic_boost = settings.mic_boost;
                defaults.mic_hear = settings.mic_hear;
                defaults.mic_input = settings.mic_input;
                defaults.voice = settings.voice;
                defaults.echo = settings.echo;
                defaults.triggers = settings.triggers;
                settings = defaults;
            }
            close = over == 2;
            for(int i = 0; i < LATENCY_COUNT; i++){
                if(PANEL::inside(latency_rect(i), x, y)){
                    settings.latency = LATENCIES[i].frames;
                }
            }
            for(int i = 0; i < SLIDER_COUNT; i++){
                if(PANEL::inside(slider_rect(i), x, y)){
                    dragging = i;
                }
            }
            for(int i = 0; i < BACKGROUND_COUNT; i++){
                if(PANEL::inside(background_rect(i), x, y)){
                    if(i == 1){
                        pick_picture = true;
                    } else {
                        settings.background = i == 0 ? BACKGROUND_PIPES : BACKGROUND_NONE;
                    }
                }
            }
            if(PANEL::inside(THEME_FILE, x, y)){
                pick_theme = THEME_LOAD;
            } else if(PANEL::inside(THEME_MATCH, x, y)){
                settings.theme = THEME_PICTURE;
            } else if(PANEL::inside(THEME_STORE, x, y)){
                pick_theme = THEME_SAVE;
            }
            for(int i = 0; i < TEXT_COUNT; i++){
                if(PANEL::inside(text_rect(i), x, y)){
                    pick_color = TEXTS[i].use;
                    close = true;       // to show the board; the caller opens this again
                }
            }
            for(int i = 0; i < SWITCH_COUNT; i++){
                if(PANEL::inside(switch_rect(i), x, y)){
                    settings.*SWITCHES[i].value = !(settings.*SWITCHES[i].value);
                }
            }
        }
        if(dragging >= 0){
            const Slider &s = SLIDERS[dragging];
            Rect r = slider_rect(dragging);
            float value = s.low + glm::clamp((x - r.x) / r.w, 0.0f, 1.0f) * (s.high - s.low);
            settings.*s.value = glm::clamp(std::round(value / s.step) * s.step, s.low, s.high);
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT){
            dragging = -1;
        }
    }
    if(close){
        opened = false;
        needs_redraw = true;
    }
    if(settings == before){
        return false;
    }
    needs_redraw = true;
    return true;
}

void SETTINGS_BOX::draw(const SETTINGS &settings)
{
    const float SCALE = 0.17f;
    const glm::vec4 white(1.0f), dark(0.15f, 0.15f, 0.15f, 1.0f), black(0.0f, 0.0f, 0.0f, 1.0f);
    auto centered = [&](const std::string &s, const Rect &r){
        panel.text(s, r.x + (r.w - panel.width(s) * SCALE) / 2, r.y + r.h / 2 + 41 * SCALE, SCALE);
    };
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.text("Settings", LABEL_X, 50, 0.22f);

    panel.text("Sound delay (samples)", LABEL_X, row_y(0) + 25, SCALE);
    for(int i = 0; i < LATENCY_COUNT; i++){
        Rect r = latency_rect(i);
        panel.framed(r, 2, PANEL_EDGE, settings.latency == LATENCIES[i].frames ? CHOSEN : dark);
        centered(LATENCIES[i].name, r);
    }
    for(int i = 0; i < SLIDER_COUNT; i++){
        const Slider &s = SLIDERS[i];
        Rect r = slider_rect(i);
        float value = settings.*s.value;
        float along = (value - s.low) / (s.high - s.low) * r.w;
        panel.text(s.name, LABEL_X, row_y(1 + i) + 25, SCALE);
        panel.framed(r, 1, PANEL_EDGE, black);
        panel.rect({ r.x + 1, r.y + 1, glm::max(along - 2, 0.0f), r.h - 2 }, CHOSEN);
        panel.rect({ r.x + along - 3, r.y - 3, 6, r.h + 6 }, white);
        bool off = s.value == &SETTINGS::glow && value == 0.0f;
        panel.text(off ? "Off" : std::to_string((int)std::lround(value * s.shown)) + s.unit,
                   VALUE_X, row_y(1 + i) + 25, SCALE);
    }
    panel.text("Background", LABEL_X, row_y(8) + 25, SCALE);
    for(int i = 0; i < BACKGROUND_COUNT; i++){
        Rect r = background_rect(i);
        panel.framed(r, 2, PANEL_EDGE, background_chosen(settings) == i ? CHOSEN : dark);
        centered(BACKGROUNDS[i], r);
    }
    panel.text("Button theme", LABEL_X, row_y(9) + 25, SCALE);
    bool match = settings.theme == THEME_PICTURE;
    std::string theme = match ? "File..." : utf8_to_latin1(theme_name(settings.theme)) + "...";
    while(theme.size() > 4 && panel.width(theme) * SCALE > THEME_FILE.w - 16){
        theme.erase(theme.size() - 4, 1);       // too long: the end of the name goes
    }
    panel.framed(THEME_FILE, 2, PANEL_EDGE, match ? dark : CHOSEN);
    centered(theme, THEME_FILE);
    panel.framed(THEME_MATCH, 2, PANEL_EDGE, match ? CHOSEN : dark);
    centered("Match", THEME_MATCH);
    panel.framed(THEME_STORE, 2, PANEL_EDGE, dark);
    centered("Save...", THEME_STORE);
    panel.text("Text color", LABEL_X, row_y(10) + 25, SCALE);
    for(int i = 0; i < TEXT_COUNT; i++){
        Rect r = text_rect(i);
        panel.framed(r, 2, PANEL_EDGE, dark);
        panel.framed({ r.x + 8, r.y + 8, 32, r.h - 16 }, 1, PANEL_EDGE, glm::vec4(settings.*TEXTS[i].value, 1.0f));
        centered(TEXTS[i].name, { r.x + 40, r.y, r.w - 40, r.h });
    }
    for(int i = 0; i < SWITCH_COUNT; i++){
        Rect r = switch_rect(i);
        bool on = settings.*SWITCHES[i].value;
        panel.text(SWITCHES[i].name, LABEL_X, row_y(11 + i) + 25, SCALE);
        panel.framed(r, 2, PANEL_EDGE, on ? CHOSEN : dark);
        centered(on ? "On" : "Off", r);
    }
    panel.button(DEFAULTS, "Defaults", hover == 1);
    panel.button(CLOSE, "Close", hover == 2);
    panel.draw();
}
