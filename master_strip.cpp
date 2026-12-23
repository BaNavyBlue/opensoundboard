#include "master_strip.h"
#include "audio.h"
#include "viewport.h"

#include <cmath>

extern bool gRenderQuad;

namespace {

const Rect STRIP = { 1040,   8, 228, 664 };     // the mouse wheel works anywhere in it; not drawn
const Rect TRACK = { 1083,  96,   6, 510 };     // the fader's slot
const Rect GRIP  = { 1056,  72,  60, 558 };     // where a click takes hold of the fader
const float KNOB_W = 50, KNOB_H = 44;
const float METER_X[2] = { 1180, 1216 };
const float METER_W = 28;
const Rect LAMPS = { 1174,  60,  76,  26 };     // where a click puts the lamps out

// The meter's segments, counted from the bottom.  30 puts an edge at 0 dB.
const int SEGMENTS = 30;
const int FIRST_YELLOW = 19;        // about -11 dB
const int FIRST_RED = 26;           // 0 dB
const float SEGMENT_GAP = 3;

const float TOP_DB = 6.0f;
const float BOTTOM_DB = -60.0f;
const Uint32 HOLD_MS = 1500;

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

void MASTER_STRIP::set_fader(float db)
{
    fader = glm::clamp(db, BOTTOM_DB, TOP_DB);
    audio_set_master(fader <= BOTTOM_DB ? 0.0f : std::pow(10.0f, fader / 20.0f));
    gRenderQuad = true;
}

bool MASTER_STRIP::handleEvent(SDL_Event *e, int &x, int &y)
{
    if(e->type == SDL_MOUSEMOTION && dragging){
        getLogicalMouseState(&x, &y);
        set_fader(place_to_db(1.0f - (y + grab - TRACK.y) / TRACK.h));
        return true;
    }
    if(e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT && dragging){
        dragging = false;
        return true;
    }
    if(e->type == SDL_MOUSEBUTTONDOWN){
        getLogicalMouseState(&x, &y);
        if(dragging){
            return true;        // another button: ignore it
        }
        if(!PANEL::inside(STRIP, x, y)){
            return false;
        }
        if(e->button.button != SDL_BUTTON_LEFT){
            return true;
        }
        if(PANEL::inside(LAMPS, x, y)){
            meters[0].clipped = meters[1].clipped = false;
            gRenderQuad = true;
        } else if(PANEL::inside(GRIP, x, y)){
            if(e->button.clicks == 2){
                set_fader(0.0f);
                return true;
            }
            // Take the knob where it is; anywhere else, bring it to the mouse
            grab = db_to_y(fader) - y;
            if(std::fabs(grab) > KNOB_H / 2){
                grab = 0.0f;
                set_fader(place_to_db(1.0f - (y - TRACK.y) / TRACK.h));
            }
            dragging = true;
        }
        return true;
    }
    if(e->type == SDL_MOUSEWHEEL){
        getLogicalMouseState(&x, &y);
        if(!PANEL::inside(STRIP, x, y)){
            return false;
        }
        if(!dragging && e->wheel.y != 0){
            // To the next whole dB
            set_fader(std::round(fader) + (e->wheel.y > 0 ? 1.0f : -1.0f));
        }
        return true;
    }
    return false;
}

void MASTER_STRIP::update()
{
    Uint32 now = SDL_GetTicks();
    float fall = fall_speed * (now - last_update) / 1000.0f;
    last_update = now;

    float limited = -gain_to_db(audio_take_limiting());
    if(limited > 0.0f || limiting > 0.0f){
        gRenderQuad = true;
    }
    limiting = glm::max(limited, limiting - fall);

    float peaks[2];
    audio_take_peaks(peaks[0], peaks[1]);
    for(int i = 0; i < 2; i++){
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
        } else if(SDL_TICKS_PASSED(now, meter.hold_until)){
            meter.hold = glm::max(meter.level, meter.hold - fall);
        }
        if(peaks[i] > 1.0f){
            meter.clipped = true;
        }
    }
}

void MASTER_STRIP::draw(const MOUSE_LIGHT &light)
{
    const float middle = TRACK.x + TRACK.w / 2;
    auto centered = [&](const std::string &s, float at, float y, float scale){
        panel.text(s, at - panel.width(s) * scale / 2, y, scale);
    };
    centered("Master", STRIP.x + STRIP.w / 2, 36, 0.2f);

    // The scale, between the fader and the meter
    for(int db : { 6, 0, -6, -12, -18, -24, -30, -40, -60 }){
        float y = db_to_y(db);
        glm::vec4 color = gray(db == 0 ? 1.0f : 0.4f);
        panel.rect({ middle - 22, y - 1, 44, 2 }, color);
        panel.rect({ METER_X[0] - 14, y - 1, 7, 2 }, color);
        centered(db > 0 ? "+" + std::to_string(db) : std::to_string(db), 1141, y + 5, 0.12f);
    }

    // The meter
    const glm::vec3 green(0.15f, 0.9f, 0.25f), yellow(1.0f, 0.78f, 0.1f), red(1.0f, 0.15f, 0.1f);
    const float pitch = TRACK.h / SEGMENTS;
    for(int i = 0; i < 2; i++){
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
        centered(i == 0 ? "L" : "R", x + METER_W / 2, 634, 0.14f);
    }

    // The limiter's lamp: fully lit at 3 dB
    const float meters_w = METER_X[1] + METER_W - METER_X[0];
    bool working = limiting > 0.05f;
    draw_well(panel, { METER_X[0] - 3, 641, meters_w + 6, 12 });
    draw_segment(panel, { METER_X[0], 643, meters_w, 8 }, glm::vec3(1.0f, 0.5f, 0.05f),
                 working ? glm::min(0.35f + limiting / 4.6f, 1.0f) : 0.0f);
    char limit_text[24] = "";
    if(working){
        snprintf(limit_text, sizeof(limit_text), "Limiter -%.1f", limiting);
    }
    centered(working ? limit_text : limiter_on ? "Limiter" : "Limiter off", METER_X[0] + meters_w / 2, 669, 0.12f);

    // The fader
    draw_well(panel, { TRACK.x, TRACK.y - 6, TRACK.w, TRACK.h + 12 });
    draw_cap(panel, middle, db_to_y(fader), dragging, light);

    char text[16] = "Off";
    if(fader > BOTTOM_DB){
        bool zero = std::fabs(fader) < 0.05f;
        snprintf(text, sizeof(text), zero ? "0.0 dB" : "%+.1f dB", fader);
    }
    centered(text, middle, 660, 0.15f);
    panel.draw();
}
