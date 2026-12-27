#include "triggers.h"

#include <cstdio>

TRIGGERS::TRIGGERS()
{
    const SDL_Scancode places[24] = {
        SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
        SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y,
        SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H,
        SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N
    };
    const int with[3] = { 0, KEY_SHIFT, KEY_CTRL };
    for(int i = 0; i < BUTTON_COUNT; i++){
        keys[i] = places[i % 24] + with[i / 24];
        pads[i] = 36 + i;
    }
    keys[STOP_ALL] = SDL_SCANCODE_SPACE;
    pads[STOP_ALL] = -1;
}

static int find(const std::array<int, BUTTON_COUNT + 1> &list, int value)
{
    for(std::size_t i = 0; i < list.size(); i++){
        if(list[i] == value){
            return (int)i;
        }
    }
    return -1;
}

static int give(std::array<int, BUTTON_COUNT + 1> &list, int slot, int value, int none)
{
    int from = value == none ? -1 : find(list, value);
    if(from >= 0){
        list[from] = none;
    }
    list[slot] = value;
    return from == slot ? -1 : from;
}

int TRIGGERS::slot_of_key(int key) const { return key == 0 ? -1 : find(keys, key); }
int TRIGGERS::slot_of_pad(int pad) const { return pad < 0 ? -1 : find(pads, pad); }
int TRIGGERS::set_key(int slot, int key) { return give(keys, slot, key, 0); }
int TRIGGERS::set_pad(int slot, int pad) { return give(pads, slot, pad, -1); }

int key_pressed(const SDL_KeyboardEvent &pressed)
{
    int code = pressed.scancode;
    if(code == SDL_SCANCODE_UNKNOWN || (code >= SDL_SCANCODE_LCTRL && code <= SDL_SCANCODE_RGUI) ||
       code == SDL_SCANCODE_CAPSLOCK || code == SDL_SCANCODE_NUMLOCKCLEAR || code == SDL_SCANCODE_MODE ||
       code == SDL_SCANCODE_ESCAPE || (pressed.mod & SDL_KMOD_GUI)){
        return 0;       // Escape is the menu's, and the Windows key the desktop's
    }
    return code + (pressed.mod & SDL_KMOD_SHIFT ? KEY_SHIFT : 0) + (pressed.mod & SDL_KMOD_CTRL ? KEY_CTRL : 0) +
           (pressed.mod & SDL_KMOD_ALT ? KEY_ALT : 0);
}

static std::string with_text(int key, const std::string &name)
{
    return std::string(key & KEY_CTRL ? "Ctrl+" : "") + (key & KEY_ALT ? "Alt+" : "") + (key & KEY_SHIFT ? "Shift+" : "") + name;
}

std::string key_shown(int key)
{
    if(key == 0){
        return "None";
    }
    std::string name = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)(key & 0xFFF), SDL_KMOD_NONE, true));
    return with_text(key, name.empty() ? "key " + std::to_string(key & 0xFFF) : name);
}

std::string pad_shown(int pad)
{
    return pad < 0 ? "None" : pad >= PAD_CONTROL ? "Control " + std::to_string(pad - PAD_CONTROL) : "Note " + std::to_string(pad);
}

std::string key_text(int key)
{
    if(key == 0){
        return "";
    }
    std::string name = SDL_GetScancodeName((SDL_Scancode)(key & 0xFFF));
    return with_text(key, name.empty() ? "#" + std::to_string(key & 0xFFF) : name);     // some have no name
}

std::string pad_text(int pad)
{
    return pad < 0 ? "" : pad >= PAD_CONTROL ? "CC " + std::to_string(pad - PAD_CONTROL) : std::to_string(pad);
}

bool read_key(const std::string &text, int &key)
{
    if(text.empty()){
        key = 0;
        return true;
    }
    std::string name = text;
    int with = 0;
    const struct { const char *name; int bit; } WITH[] = { { "Ctrl+", KEY_CTRL }, { "Alt+", KEY_ALT }, { "Shift+", KEY_SHIFT } };
    for(const auto &w : WITH){
        std::size_t length = std::string(w.name).size();
        if(name.size() > length && name.compare(0, length, w.name) == 0){
            with += w.bit;
            name = name.substr(length);
        }
    }
    int code = SDL_GetScancodeFromName(name.c_str());
    char extra;
    if(code == SDL_SCANCODE_UNKNOWN && (sscanf(name.c_str(), "#%3d%c", &code, &extra) != 1 || code <= 0 || code >= SDL_SCANCODE_COUNT)){
        return false;
    }
    key = code + with;
    return true;
}

bool read_pad(const std::string &text, int &pad)
{
    if(text.empty()){
        pad = -1;
        return true;
    }
    bool control = text.compare(0, 3, "CC ") == 0;
    int number;
    char extra;
    if(sscanf(text.c_str() + (control ? 3 : 0), "%3d%c", &number, &extra) != 1 || number < 0 || number > 127){
        return false;
    }
    pad = number + (control ? PAD_CONTROL : 0);
    return true;
}
