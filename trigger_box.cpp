#include "trigger_box.h"
#include "layout.h"
#include "viewport.h"

extern bool gRenderQuad;

namespace {

const Rect BOX       = { 350, 180, 580, 340 };
const Rect KEY_FIELD = { 540, 242, 246,  36 }, KEY_CLEAR = { 794, 242, 114, 36 };
const Rect PAD_FIELD = { 540, 284, 246,  36 }, PAD_CLEAR = { 794, 284, 114, 36 };
const Rect VELOCITY  = { 540, 336, 114,  36 };
const Rect DEFAULTS  = { 372, 462, 150,  42 };
const Rect CLOSE     = { 758, 462, 150,  42 };
const float LABEL_X = 372, SCALE = 0.17f, NOTE_Y = 446;
const glm::vec4 CHOSEN(0.0f, 0.35f, 0.55f, 1.0f), DARK(0.15f, 0.15f, 0.15f, 1.0f);

const char *const MODES[PRESS_MODES] = { "Stop it", "Start it over", "Carry on", "Hold to play" };

Rect mode_rect(int i)
{
    return { LABEL_X + i * 135.0f, 384, 131, 36 };
}

} // namespace

TRIGGER_BOX::TRIGGER_BOX(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
}

void TRIGGER_BOX::open(int slot, const std::string &box_title)
{
    for_slot = slot;
    title = box_title;
    note.clear();
    waiting = NOTHING;
    hover = 0;
    sure = false;
    opened = true;
    gRenderQuad = true;
}

void TRIGGER_BOX::close()
{
    opened = false;
    waiting = NOTHING;
    gRenderQuad = true;
}

void TRIGGER_BOX::taken(const std::string &what, int from)
{
    note = from < 0 ? "" : what + (from == STOP_ALL ? " stopped everything before" : " played button " + std::to_string(from + 1) + " before");
}

void TRIGGER_BOX::take_pad(int pad, TRIGGERS &triggers)
{
    waiting = NOTHING;
    taken(pad_shown(pad), triggers.set_pad(for_slot, pad));
    gRenderQuad = true;
}

bool TRIGGER_BOX::handleEvent(SDL_Event *e, int &x, int &y, TRIGGERS &triggers, PRESS_MODE &mode)
{
    const TRIGGERS before = triggers;
    const PRESS_MODE mode_before = mode;
    if(e->type == SDL_EVENT_KEY_DOWN){
        SDL_Keycode sym = e->key.key;
        int key = key_pressed(e->key);
        if(waiting != NOTHING && sym == SDLK_ESCAPE){
            waiting = NOTHING;
            gRenderQuad = true;
        } else if(waiting == KEY){
            if(key != 0 && !e->key.repeat){
                waiting = NOTHING;
                taken(utf8_to_latin1(key_shown(key)), triggers.set_key(for_slot, key));
            }
        } else if(sym == SDLK_ESCAPE || sym == SDLK_RETURN || sym == SDLK_KP_ENTER){
            close();
        }
    } else if(e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN){
        getLogicalMouseState(&x, &y);
        int over = PANEL::inside(DEFAULTS, x, y) ? 1 : PANEL::inside(CLOSE, x, y) ? 2 : 0;
        if(over != hover){
            hover = over;
            gRenderQuad = true;
        }
        if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT){
            bool board = for_slot == STOP_ALL, was_sure = sure;
            waiting = NOTHING;
            sure = false;
            if(PANEL::inside(KEY_FIELD, x, y)){
                waiting = KEY;
                note.clear();
            } else if(PANEL::inside(PAD_FIELD, x, y)){
                waiting = PAD;
                note.clear();
            } else if(PANEL::inside(KEY_CLEAR, x, y)){
                triggers.set_key(for_slot, 0);
            } else if(PANEL::inside(PAD_CLEAR, x, y)){
                triggers.set_pad(for_slot, -1);
            } else if(board && PANEL::inside(VELOCITY, x, y)){
                triggers.velocity = !triggers.velocity;
            } else if(over == 1 && board){
                // All 60: the first click only asks
                if(was_sure){
                    triggers = TRIGGERS();
                } else {
                    sure = true;
                }
            } else if(over == 1){
                const TRIGGERS defaults;
                int key_from = triggers.set_key(for_slot, defaults.keys[for_slot]);
                int pad_from = triggers.set_pad(for_slot, defaults.pads[for_slot]);
                taken("The key", key_from);
                if(key_from < 0){
                    taken("The pad", pad_from);
                }
                mode = PRESS_STOP;
            } else if(over == 2){
                close();
            }
            for(int i = 0; !board && i < PRESS_MODES; i++){
                if(PANEL::inside(mode_rect(i), x, y)){
                    mode = (PRESS_MODE)i;
                }
            }
            gRenderQuad = true;
        }
    }
    if(triggers == before && mode == mode_before){
        return false;
    }
    gRenderQuad = true;
    return true;
}

// As much of s as fits, with "..." if that isn't all
std::string TRIGGER_BOX::fit(std::string s, float width, float scale) const
{
    if(panel.width(s) * scale <= width){
        return s;
    }
    while(!s.empty() && panel.width(s + "...") * scale > width){
        s.pop_back();
    }
    return s + "...";
}

void TRIGGER_BOX::draw(const TRIGGERS &triggers, PRESS_MODE mode, const std::string &devices, bool has_midi)
{
    const bool board = for_slot == STOP_ALL;
    auto centered = [&](const std::string &s, const Rect &r){
        panel.text(s, r.x + (r.w - panel.width(s) * SCALE) / 2, r.y + r.h / 2 + 41 * SCALE, SCALE);
    };
    panel.framed(BOX, 4, PANEL_EDGE, PANEL_BACK);
    panel.text(fit(title, BOX.w - 44, 0.22f), LABEL_X, 224, 0.22f);

    panel.text(board ? "Stop all: key" : "Key", LABEL_X, KEY_FIELD.y + 25, SCALE);
    panel.framed(KEY_FIELD, 2, PANEL_EDGE, waiting == KEY ? CHOSEN : DARK);
    centered(waiting == KEY ? "Press a key..." : fit(utf8_to_latin1(key_shown(triggers.keys[for_slot])), KEY_FIELD.w - 16, SCALE), KEY_FIELD);
    panel.framed(KEY_CLEAR, 2, PANEL_EDGE, DARK);
    centered("None", KEY_CLEAR);

    panel.text(board ? "Stop all: pad" : "MIDI pad", LABEL_X, PAD_FIELD.y + 25, SCALE);
    panel.framed(PAD_FIELD, 2, PANEL_EDGE, waiting == PAD ? CHOSEN : DARK);
    centered(waiting == PAD ? "Hit a pad..." : pad_shown(triggers.pads[for_slot]), PAD_FIELD);
    panel.framed(PAD_CLEAR, 2, PANEL_EDGE, DARK);
    centered("None", PAD_CLEAR);

    std::string midi = !has_midi ? "MIDI needs JACK, which isn't running" : devices.empty() ? "No MIDI device is connected" : "MIDI: " + utf8_to_latin1(devices);
    if(board){
        panel.text("Harder is louder", LABEL_X, VELOCITY.y + 25, SCALE);
        panel.framed(VELOCITY, 2, PANEL_EDGE, triggers.velocity ? CHOSEN : DARK);
        centered(triggers.velocity ? "On" : "Off", VELOCITY);
        panel.text(fit(midi, BOX.w - 44, SCALE), LABEL_X, 409, SCALE);
    } else {
        panel.text("Pressing it while it's playing:", LABEL_X, 370, SCALE);
        for(int i = 0; i < PRESS_MODES; i++){
            panel.framed(mode_rect(i), 2, PANEL_EDGE, mode == i ? CHOSEN : DARK);
            centered(MODES[i], mode_rect(i));
        }
    }
    // What just happened, or why no pad will
    std::string line = !note.empty() ? note : waiting == PAD && (!has_midi || devices.empty()) ? midi : "";
    panel.text(fit(line, BOX.w - 44, SCALE), LABEL_X, NOTE_Y, SCALE);
    panel.button(DEFAULTS, !board ? "Defaults" : sure ? "Sure?" : "Reset all", hover == 1);
    panel.button(CLOSE, "Close", hover == 2);
    panel.draw();
}
