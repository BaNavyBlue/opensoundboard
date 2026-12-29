#include "settings.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <tuple>
#include <nlohmann/json.hpp>

using nlohmann::json;
using nlohmann::ordered_json;
namespace fs = std::filesystem;

static std::string settings_folder()
{
    const char *config = getenv("XDG_CONFIG_HOME");
    if(config != NULL && fs::path(config).is_absolute()){
        return std::string(config) + "/opensoundboard";
    }
    const char *home = getenv("APPDATA");
    return std::string(home != NULL ? home : ".") + "/opensoundboard";
}

static auto all(const SETTINGS &s)
{
    return std::tie(s.latency, s.glow, s.glow_size, s.glow_lag, s.meter_fall,
                    s.reopen_layout, s.show_info, s.master, s.theme, s.background,
                    s.background_light, s.button_solid, s.limiter, s.ceiling,
                    s.label_color, s.text_color, s.mic_level, s.mic_boost, s.mic_hear, s.mic_input, s.voice, s.echo,
                    s.triggers, s.last_layout);
}

bool operator==(const SETTINGS &a, const SETTINGS &b)
{
    return all(a) == all(b);
}

static void read(const json &doc, const char *name, float &value, float low, float high)
{
    if(doc.contains(name) && doc[name].is_number()){
        value = std::min(std::max(doc[name].get<float>(), low), high);
    }
}

static void read(const json &doc, const char *name, bool &value)
{
    if(doc.contains(name) && doc[name].is_boolean()){
        value = doc[name].get<bool>();
    }
}

// Colors are kept as "#rrggbb"
static void read(const json &doc, const char *name, glm::vec3 &value)
{
    if(doc.contains(name) && doc[name].is_string()){
        read_color(doc[name].get<std::string>(), value);
    }
}

// The keys and pads that aren't the usual ones: {"7": "F5", "stop": ""}
template<typename Read, typename Set>
static void read_triggers(const json &doc, const char *name, Read read_one, Set set)
{
    if(!doc.contains(name) || !doc[name].is_object()){
        return;
    }
    // Take away first, so one that moved isn't taken from its new place
    for(bool none : { true, false }){
        for(const auto &[slot_name, item] : doc[name].items()){
            int slot = slot_name == "stop" ? STOP_ALL : atoi(slot_name.c_str()) - 1, value;
            if(slot < 0 || slot > STOP_ALL || (slot == STOP_ALL && slot_name != "stop") || !item.is_string() ||
               !read_one(item.template get<std::string>(), value)){
                if(none) printf("Settings: can't use %s \"%s\": %s\n", name, slot_name.c_str(), item.dump().c_str());
            } else if(item.template get<std::string>().empty() == none){
                set(slot, value);
            }
        }
    }
}

template<typename Text>
static ordered_json write_triggers(const std::array<int, BUTTON_COUNT + 1> &now, const std::array<int, BUTTON_COUNT + 1> &usual, Text text)
{
    ordered_json out = ordered_json::object();
    for(int i = 0; i <= STOP_ALL; i++){
        if(now[i] != usual[i]){
            out[i == STOP_ALL ? "stop" : std::to_string(i + 1)] = text(now[i]);
        }
    }
    return out;
}

SETTINGS load_settings()
{
    SETTINGS settings;
    std::string path = settings_folder() + "/settings.json";
    std::ifstream in(path, std::ios::binary);
    if(!in){
        return settings;
    }
    json doc = json::parse(in, nullptr, false, true);
    if(!doc.is_object()){
        printf("%s isn't valid; using the default settings\n", path.c_str());
        std::error_code error; fs::rename(path, path + ".bad", error);
        return settings;
    }
    float latency = settings.latency;
    read(doc, "latency", latency, 0, 4096);
    settings.latency = (int)latency;
    read(doc, "glow", settings.glow, 0.0f, 1.5f);
    read(doc, "glow_size", settings.glow_size, 0.5f, 2.0f);
    read(doc, "glow_lag", settings.glow_lag, 0.0f, 0.2f);
    read(doc, "meter_fall", settings.meter_fall, 6.0f, 60.0f);
    read(doc, "reopen_layout", settings.reopen_layout);
    read(doc, "show_info", settings.show_info);
    read(doc, "master", settings.master, -60.0f, 6.0f);
    if(doc.contains("theme") && doc["theme"].is_string()){
        settings.theme = doc["theme"].get<std::string>();
    }
    if(doc.contains("background") && doc["background"].is_string()){
        settings.background = doc["background"].get<std::string>();
    }
    read(doc, "background_light", settings.background_light, 0.0f, 1.0f);
    read(doc, "button_opacity", settings.button_solid, 0.0f, 1.0f);
    read(doc, "limiter", settings.limiter);
    read(doc, "ceiling", settings.ceiling, -12.0f, 0.0f);
    read(doc, "mic_level", settings.mic_level, -60.0f, 6.0f);
    read(doc, "mic_boost", settings.mic_boost, 0.0f, 30.0f);
    read(doc, "mic_hear", settings.mic_hear);
    if(doc.contains("mic_input") && doc["mic_input"].is_string()){
        settings.mic_input = doc["mic_input"].get<std::string>();
    }
    read(doc, "voice_effects", settings.voice.on);
    read(doc, "voice_low_cut", settings.voice.low_cut, 20.0f, 300.0f);
    read(doc, "voice_gate", settings.voice.gate, VOICE_GATE_OFF, -20.0f);
    read(doc, "voice_bass", settings.voice.bass, -12.0f, 12.0f);
    read(doc, "voice_mid", settings.voice.mid, -12.0f, 12.0f);
    read(doc, "voice_treble", settings.voice.treble, -12.0f, 12.0f);
    read(doc, "voice_compressor", settings.voice.squeeze, 0.0f, 1.0f);
    read(doc, "voice_pitch", settings.voice.pitch, -12.0f, 12.0f);
    read(doc, "voice_robot", settings.voice.robot);
    read(doc, "voice_robot_note", settings.voice.robot_note, 50.0f, 300.0f);
    read(doc, "voice_echo", settings.voice.echo, 0.0f, 1.0f);
    read(doc, "voice_reverb", settings.voice.reverb, 0.0f, 1.0f);
    read(doc, "echo_time", settings.echo.echo_time, 0.05f, ECHO_LONGEST);
    read(doc, "echo_repeats", settings.echo.echo_repeats, 0.0f, 0.85f);
    read(doc, "reverb_time", settings.echo.reverb_time, 0.3f, 6.0f);
    read(doc, "label_color", settings.label_color);
    read(doc, "text_color", settings.text_color);
    read(doc, "velocity", settings.triggers.velocity);
    read_triggers(doc, "keys", read_key, [&](int slot, int key){ settings.triggers.set_key(slot, key); });
    read_triggers(doc, "pads", read_pad, [&](int slot, int pad){ settings.triggers.set_pad(slot, pad); });
    if(doc.contains("last_layout") && doc["last_layout"].is_string()){
        settings.last_layout = doc["last_layout"].get<std::string>();
    }
    return settings;
}

bool save_settings(const SETTINGS &settings)
{
    auto tidy = [](float value){ return std::round(value * 1000.0) / 1000.0; };
    ordered_json doc;
    doc["latency"] = settings.latency;
    doc["glow"] = tidy(settings.glow);
    doc["glow_size"] = tidy(settings.glow_size);
    doc["glow_lag"] = tidy(settings.glow_lag);
    doc["meter_fall"] = tidy(settings.meter_fall);
    doc["reopen_layout"] = settings.reopen_layout;
    doc["show_info"] = settings.show_info;
    doc["master"] = tidy(settings.master);
    doc["theme"] = settings.theme;
    doc["background"] = settings.background;
    doc["background_light"] = tidy(settings.background_light);
    doc["button_opacity"] = tidy(settings.button_solid);
    doc["limiter"] = settings.limiter;
    doc["ceiling"] = tidy(settings.ceiling);
    doc["mic_level"] = tidy(settings.mic_level);
    doc["mic_boost"] = tidy(settings.mic_boost);
    doc["mic_hear"] = settings.mic_hear;
    doc["mic_input"] = settings.mic_input;
    doc["voice_effects"] = settings.voice.on;
    doc["voice_low_cut"] = tidy(settings.voice.low_cut);
    doc["voice_gate"] = tidy(settings.voice.gate);
    doc["voice_bass"] = tidy(settings.voice.bass);
    doc["voice_mid"] = tidy(settings.voice.mid);
    doc["voice_treble"] = tidy(settings.voice.treble);
    doc["voice_compressor"] = tidy(settings.voice.squeeze);
    doc["voice_pitch"] = tidy(settings.voice.pitch);
    doc["voice_robot"] = settings.voice.robot;
    doc["voice_robot_note"] = tidy(settings.voice.robot_note);
    doc["voice_echo"] = tidy(settings.voice.echo);
    doc["voice_reverb"] = tidy(settings.voice.reverb);
    doc["echo_time"] = tidy(settings.echo.echo_time);
    doc["echo_repeats"] = tidy(settings.echo.echo_repeats);
    doc["reverb_time"] = tidy(settings.echo.reverb_time);
    doc["label_color"] = color_text(settings.label_color);
    doc["text_color"] = color_text(settings.text_color);
    const TRIGGERS usual;
    doc["velocity"] = settings.triggers.velocity;
    doc["keys"] = write_triggers(settings.triggers.keys, usual.keys, key_text);
    doc["pads"] = write_triggers(settings.triggers.pads, usual.pads, pad_text);
    doc["last_layout"] = settings.last_layout;

    std::string folder = settings_folder();
    std::error_code error;
    fs::create_directories(folder, error);
    // Swap it in, so a failed save leaves the old settings
    std::string path = folder + "/settings.json", temp = path + ".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << doc.dump(2, ' ', false, json::error_handler_t::replace) << "\n";
    out.close();
    if(!out || (fs::rename(temp, path, error), error)){
        printf("Can't save the settings to %s: %s\n", path.c_str(), strerror(errno));
        return false;
    }
    return true;
}
