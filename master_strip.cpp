#include "master_strip.h"
#include "audio.h"
#include "viewport.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

extern bool gRenderQuad;

namespace {

const Rect STRIP = { 1040,   8, 228, 664 };     // the mouse wheel works anywhere in it; not drawn
const float MIC_X = 1171;                       // where the mic's part of it starts
const Rect TRACK = { 1061,  96,   6, 510 };     // the master fader's slot
const float FADER_X[2] = { 1064, 1200 };        // the middles of the slots
const float GRIP_W = 48;                        // where a click takes hold of a fader
const float KNOB_W = 42, KNOB_H = 44;
const float METER_X[3] = { 1123, 1145, 1238 };
const float METER_W = 17;
const Rect LAMPS = { 1118,  60, 150,  26 };     // where a click puts the lamps out
const Rect MIC_TITLE = { 1178,  12,  88,  34 };
const Rect MIC_BUTTON = { 1178, 638,  88,  32 };

// The number under a fader, which can be clicked to type one
Rect readout(int which)
{
    return { FADER_X[which] - 29, 619, 58, 17 };
}

// The meter's segments, counted from the bottom.  30 puts an edge at 0 dB.
const int SEGMENTS = 30;
const int FIRST_YELLOW = 19;        // about -11 dB
const int FIRST_RED = 26;           // 0 dB
const float SEGMENT_GAP = 3;

const float TOP_DB = 6.0f;
const float BOTTOM_DB = -60.0f;
const Uint64 HOLD_MS = 1500;

// 0 at the bottom of the scale to 1 at the top.  The curve gives the loud
// end, where it matters, more room.
float db_to_place(float db)
{
    float along = (db - BOTTOM_DB) / (TOP_DB - BOTTOM_DB);
    return std::pow(glm::clamp(along, 0.0f, 1.0f), 1.5f);
}

float place_to_db(float place)
{
    return BOTTOM_DB + (TOP_DB - BOTTOM_DB) * std::pow(glm::clamp(place, 0.0f, 1.0f), 1.0f / 1.5f);
}

float db_to_y(float db)
{
    return TRACK.y + TRACK.h * (1.0f - db_to_place(db));
}

float gain_to_db(float gain)
{
    return gain > 0.0f ? glm::max(20.0f * std::log10(gain), BOTTOM_DB) : BOTTOM_DB;
}

glm::vec4 gray(float shade, float alpha = 1.0f)
{
    return glm::vec4(shade, shade, shade, alpha);
}

// A hole in the face, lit from above: its top edge is in shadow and its
// bottom edge catches the light
void draw_well(PANEL &panel, const Rect &r)
{
    panel.shaded({ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, gray(0.10f), gray(0.42f));
    panel.shaded(r, gray(0.0f), gray(0.06f));
}

// A colored plastic segment with a light behind it: lit from 0 to 1
void draw_segment(PANEL &panel, const Rect &r, glm::vec3 color, float lit)
{
    if(lit > 0.0f){
        // Light spilling around it
        panel.rect({ r.x - 3, r.y - 3, r.w + 6, r.h + 6 }, glm::vec4(color, 0.15f * lit));
        panel.rect({ r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, glm::vec4(color, 0.25f * lit));
    }
    float glow = 0.16f + 0.84f * lit;
    panel.shaded(r, glm::vec4(color * glow, 1.0f), glm::vec4(color * glow * 0.65f, 1.0f));
    // The light above shining on its top edge
    panel.rect({ r.x, r.y, r.w, 1 }, glm::vec4(glm::mix(color * glow, glm::vec3(1.0f), 0.12f + 0.38f * lit), 1.0f));
    if(lit > 0.0f){
        // Brightest in the middle
        panel.rect({ r.x + r.w * 0.2f, r.y + r.h * 0.3f, r.w * 0.6f, r.h * 0.35f }, glm::vec4(1.0f, 1.0f, 1.0f, 0.22f * lit));
    }
}

// The fader's cap: its middle is hollowed for a fingertip, with ridges for
// grip and a white line where it points
void draw_cap(PANEL &panel, float middle, float y, bool held, const MOUSE_LIGHT &lamp)
{
    const Rect cap = { middle - KNOB_W / 2, y - KNOB_H / 2, KNOB_W, KNOB_H };
    // Its shadow, closer while a finger presses it
    float drop = held ? 3 : 7;
    for(int i = 0; i < 4; i++){
        panel.rect({ cap.x - 3 + i, cap.y + drop - 3 + i, cap.w + 6 - 2 * i, cap.h + 6 - 2 * i }, gray(0.0f, 0.25f));
    }
    float light = held ? 1.25f : 1.0f;
    panel.rect(cap, gray(0.05f));
    // The top slope faces the light and the bottom one is in the shade
    const Rect face = { cap.x + 1, cap.y + 1, cap.w - 2, cap.h - 2 };
    const float slope = 8;
    panel.shaded({ face.x, face.y, face.w, slope }, gray(0.62f * light), gray(0.42f * light));
    panel.shaded({ face.x, face.y + slope, face.w, face.h - 2 * slope }, gray(0.16f * light), gray(0.36f * light));
    panel.shaded({ face.x, face.y + face.h - slope, face.w, slope }, gray(0.24f * light), gray(0.12f * light));
    panel.rect({ face.x, face.y, face.w, 1 }, gray(0.85f));
    for(int i : { -2, -1, 1, 2 }){
        float ridge = y + i * 5;
        panel.rect({ face.x + 3, ridge - 1, face.w - 6, 1 }, gray(0.06f));
        panel.rect({ face.x + 3, ridge, face.w - 6, 1 }, gray(0.5f * light));
    }
    panel.rect({ face.x, y - 1, face.w, 2 }, gray(1.0f));

    // The mouse's light: a streak down the brushed metal, and a gleam on the
    // slope that faces it
    float dx = (lamp.x - middle) / 90, dy = (lamp.y - y) / 90;
    float lit = lamp.glow / ((1 + dx * dx + dy * dy) * (1 + dx * dx + dy * dy));
    if(lit > 0.01f){
        float streak = glm::clamp(lamp.x, face.x, face.x + face.w);
        glm::vec4 bright(1.0f, 0.96f, 0.88f, 0.4f * lit), clear(1.0f, 0.96f, 0.88f, 0.0f);
        panel.shaded_across({ face.x, face.y, streak - face.x, face.h }, clear, bright);
        panel.shaded_across({ streak, face.y, face.x + face.w - streak, face.h }, bright, clear);
        float up = glm::clamp(-dy * 2, 0.0f, 1.0f), down = glm::clamp(dy * 2, 0.0f, 1.0f);
        panel.rect({ face.x, face.y, face.w, slope }, glm::vec4(1.0f, 0.96f, 0.88f, 0.6f * lit * up));
        panel.rect({ face.x, face.y + face.h - slope, face.w, slope }, glm::vec4(1.0f, 0.96f, 0.88f, 0.6f * lit * down));
    }
}

} // namespace

MASTER_STRIP::MASTER_STRIP(Shader *win_shader, Shader *text, std::map<char, Character> *Chars)
    : panel(win_shader, text, Chars)
{
    for(Meter &meter : meters){
        meter = { BOTTOM_DB, BOTTOM_DB, 0, false };
    }
    panel.outlined = true;
    set_fader(0.0f);
}

static float db_to_gain(float db)
{
    return db <= BOTTOM_DB ? 0.0f : std::pow(10.0f, db / 20.0f);
}

// The caller passes the mic's on to the mixer, with its other settings
void MASTER_STRIP::set(int which, float db)
{
    faders[which] = glm::clamp(db, BOTTOM_DB, TOP_DB);
    if(which == MASTER){
        audio_set_master(db_to_gain(faders[MASTER]));
    }
    gRenderQuad = true;
}

float MASTER_STRIP::mic_gain() const
{
    return db_to_gain(faders[MIC]);
}

void MASTER_STRIP::mute_mic()
{
    if(live){
        live = false;
        gRenderQuad = true;
    }
}

bool MASTER_STRIP::mic_box_wanted()
{
    bool wanted = box_wanted;
    box_wanted = false;
    return wanted;
}

int MASTER_STRIP::typing_wanted()
{
    int wanted = typing;
    typing = -1;
    return wanted;
}

std::string MASTER_STRIP::fader_name(int which) const
{
    return which == MIC ? "Mic" : "Master";
}

std::string MASTER_STRIP::fader_text(int which) const
{
    if(faders[which] <= BOTTOM_DB){
        return "Off";
    }
    char text[16];
    bool zero = std::fabs(faders[which]) < 0.05f;
    snprintf(text, sizeof(text), zero ? "0.0" : "%+.1f", faders[which]);
    return text;
}

bool MASTER_STRIP::type_fader(int which, const std::string &typed)
{
    std::string s;
    for(char c : typed){
        if(!std::isspace((unsigned char)c)){
            s += c == ',' ? '.' : (char)std::tolower((unsigned char)c);
        }
    }
    if(s.size() > 2 && s.compare(s.size() - 2, 2, "db") == 0){
        s.erase(s.size() - 2);
    }
    if(s == "off" || s == "-inf"){
        set(which, BOTTOM_DB);
        return true;
    }
    // Only plain numbers: strtof also takes "nan" and hexadecimal
    if(s.empty() || s.find_first_not_of("+-.0123456789") != std::string::npos){
        return false;
    }
    char *end;
    float db = std::strtof(s.c_str(), &end);
    if(end == s.c_str() || *end != '\0'){
        return false;
    }
    set(which, db);
    return true;
}

bool MASTER_STRIP::handleEvent(SDL_Event *e, int &x, int &y)
{
    if(e->type == SDL_EVENT_MOUSE_MOTION && dragging >= 0){
        getLogicalMouseState(&x, &y);
        set(dragging, place_to_db(1.0f - (y + grab - TRACK.y) / TRACK.h));
        return true;
    }
    if(e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT && dragging >= 0){
        dragging = -1;
        return true;
    }
    if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN){
        getLogicalMouseState(&x, &y);
        if(dragging >= 0){
            return true;        // another button: ignore it
        }
        if(!PANEL::inside(STRIP, x, y)){
            return false;
        }
        if(e->button.button != SDL_BUTTON_LEFT){
            return true;
        }
        if(PANEL::inside(LAMPS, x, y)){
            for(Meter &meter : meters){
                meter.clipped = false;
            }
            gRenderQuad = true;
            return true;
        }
        if(PANEL::inside(MIC_TITLE, x, y)){
            box_wanted = true;
            return true;
        }
        if(PANEL::inside(MIC_BUTTON, x, y)){
            live = has_mic && !live;
            gRenderQuad = true;
            return true;
        }
        // Before the faders, whose clickable part reaches down over it
        for(int i = 0; i < FADERS; i++){
            if(PANEL::inside(readout(i), x, y)){
                typing = i;
                return true;
            }
        }
        for(int i = 0; i < FADERS; i++){
            if(!PANEL::inside({ FADER_X[i] - GRIP_W / 2, TRACK.y - 24, GRIP_W, TRACK.h + 40 }, x, y)){
                continue;
            }
            if(e->button.clicks == 2){
                set(i, 0.0f);
                return true;
            }
            // Take the knob where it is; anywhere else, bring it to the mouse
            grab = db_to_y(faders[i]) - y;
            if(std::fabs(grab) > KNOB_H / 2){
                grab = 0.0f;
                set(i, place_to_db(1.0f - (y - TRACK.y) / TRACK.h));
            }
            dragging = i;
        }
        return true;
    }
    if(e->type == SDL_EVENT_MOUSE_WHEEL){
        getLogicalMouseState(&x, &y);
        if(!PANEL::inside(STRIP, x, y)){
            return false;
        }
        // Touchpads and smooth wheels send many small parts of a step
        if(scrolled * e->wheel.y < 0.0f){
            scrolled = 0.0f;        // it turned around
        }
        scrolled += e->wheel.y;
        if(std::fabs(scrolled) < 1.0f){
            return true;
        }
        if(dragging < 0){
            // To the next whole dB
            int which = x >= MIC_X ? MIC : MASTER;
            set(which, std::round(faders[which]) + (scrolled > 0 ? 1.0f : -1.0f));
        }
        scrolled -= std::trunc(scrolled);
        return true;
    }
    return false;
}

void MASTER_STRIP::update()
{
    Uint64 now = SDL_GetTicks();
    float fall = fall_speed * (now - last_update) / 1000.0f;
    last_update = now;

    float limited = -gain_to_db(audio_take_limiting());
    if(limited > 0.0f || limiting > 0.0f){
        gRenderQuad = true;
    }
    limiting = glm::max(limited, limiting - fall);

    float peaks[3];
    audio_take_peaks(peaks[0], peaks[1]);
    peaks[2] = audio_take_mic_peak();
    for(int i = 0; i < 3; i++){
        Meter &meter = meters[i];
        float db = gain_to_db(peaks[i]);
        // Redraw while it moves, and once more when it reaches the bottom
        if(db > BOTTOM_DB || meter.level > BOTTOM_DB || meter.hold > BOTTOM_DB){
            gRenderQuad = true;
        }
        meter.level = glm::max(db, meter.level - fall);
        if(db >= meter.hold){
            meter.hold = db;
            meter.hold_until = now + HOLD_MS;
        } else if(now >= meter.hold_until){
            meter.hold = glm::max(meter.level, meter.hold - fall);
        }
        if(peaks[i] > 1.0f){
            meter.clipped = true;
        }
    }
}

void MASTER_STRIP::draw(const MOUSE_LIGHT &light)
{
    auto centered = [&](const std::string &s, float at, float y, float scale){
        panel.text(s, at - panel.width(s) * scale / 2, y, scale);
    };
    centered("Master", (STRIP.x + MIC_X) / 2, 36, 0.2f);
    panel.framed(MIC_TITLE, 2, gray(0.6f), gray(0.12f, 0.85f));
    centered("Mic...", MIC_TITLE.x + MIC_TITLE.w / 2, 36, 0.18f);
    panel.rect({ MIC_X, 16, 1, STRIP.h - 16 }, gray(0.0f, 0.6f));
    panel.rect({ MIC_X + 1, 16, 1, STRIP.h - 16 }, gray(1.0f, 0.15f));

    // The scale, between the fader and the meter
    for(int db : { 6, 0, -6, -12, -18, -24, -30, -40, -60 }){
        float y = db_to_y(db);
        glm::vec4 color = gray(db == 0 ? 1.0f : 0.4f);
        for(float middle : FADER_X){
            panel.rect({ middle - 18, y - 1, 36, 2 }, color);
        }
        panel.rect({ METER_X[0] - 9, y - 1, 5, 2 }, color);
        panel.rect({ METER_X[2] - 9, y - 1, 5, 2 }, color);
        centered(db > 0 ? "+" + std::to_string(db) : std::to_string(db), 1099, y + 4, 0.11f);
    }

    // The meters
    const glm::vec3 green(0.15f, 0.9f, 0.25f), yellow(1.0f, 0.78f, 0.1f), red(1.0f, 0.15f, 0.1f);
    const float pitch = TRACK.h / SEGMENTS;
    for(int i = 0; i < 3; i++){
        const Meter &meter = meters[i];
        float x = METER_X[i];
        draw_well(panel, { x - 3, LAMPS.y + 4, METER_W + 6, 18 });
        draw_segment(panel, { x, LAMPS.y + 7, METER_W, 12 }, red, meter.clipped ? 1.0f : 0.0f);

        draw_well(panel, { x - 3, TRACK.y - 2, METER_W + 6, TRACK.h + 4 });
        float level = db_to_place(meter.level) * SEGMENTS;
        int held = (int)std::ceil(db_to_place(meter.hold) * SEGMENTS) - 1;
        for(int k = 0; k < SEGMENTS; k++){
            // The top one lights partly, so the meter moves smoothly
            float lit = k == held ? 1.0f : glm::clamp(level - k, 0.0f, 1.0f);
            draw_segment(panel, { x, TRACK.y + TRACK.h - (k + 1) * pitch + SEGMENT_GAP / 2, METER_W, pitch - SEGMENT_GAP },
                         k >= FIRST_RED ? red : k >= FIRST_YELLOW ? yellow : green, lit);
        }
        if(i < 2){
            centered(i == 0 ? "L" : "R", x + METER_W / 2, 632, 0.13f);
        }
    }

    // The limiter's lamp: fully lit at 3 dB
    const float meters_w = METER_X[1] + METER_W - METER_X[0];
    bool working = limiting > 0.05f;
    draw_well(panel, { METER_X[0] - 3, 641, meters_w + 6, 12 });
    draw_segment(panel, { METER_X[0], 643, meters_w, 8 }, glm::vec3(1.0f, 0.5f, 0.05f),
                 working ? glm::min(0.35f + limiting / 4.6f, 1.0f) : 0.0f);
    char limit_text[24] = "";
    if(working){
        snprintf(limit_text, sizeof(limit_text), "-%.1f dB", limiting);
    }
    centered(working ? limit_text : limiter_on ? "Limiter" : "Limiter off", METER_X[0] + meters_w / 2, 669, 0.11f);

    // The faders
    for(int i = 0; i < FADERS; i++){
        panel.framed(readout(i), 1, gray(0.45f), gray(0.08f, 0.85f));
        draw_well(panel, { FADER_X[i] - TRACK.w / 2, TRACK.y - 6, TRACK.w, TRACK.h + 12 });
        draw_cap(panel, FADER_X[i], db_to_y(faders[i]), dragging == i, light);
        centered(fader_text(i) + (faders[i] > BOTTOM_DB ? " dB" : ""), FADER_X[i], 632, 0.115f);
    }

    // The mic's button: red while it's on
    if(live){
        panel.rect({ MIC_BUTTON.x - 4, MIC_BUTTON.y - 4, MIC_BUTTON.w + 8, MIC_BUTTON.h + 8 }, glm::vec4(red, 0.35f));
    }
    panel.framed(MIC_BUTTON, 2, live ? glm::vec4(1.0f, 0.6f, 0.55f, 1.0f) : gray(0.6f),
                 live ? glm::vec4(0.75f, 0.05f, 0.03f, 1.0f) : gray(0.12f, 0.85f));
    centered(live ? "ON" : has_mic ? "Muted" : "No JACK", MIC_BUTTON.x + MIC_BUTTON.w / 2, MIC_BUTTON.y + 22, 0.15f);
    panel.draw();
}
