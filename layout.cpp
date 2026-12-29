#include "layout.h"
#include "themes.h"

#include <cmath>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <nlohmann/json.hpp>

using nlohmann::json;
using nlohmann::ordered_json;

static const char *LAYOUT_FORMAT = "opensoundboard-layout";
static const int LAYOUT_VERSION = 2;

static const char *const PRESS_NAMES[PRESS_MODES] = { "stop", "restart", "carry on", "hold" };

static std::vector<glm::vec3> board_theme;     // empty: rainbow_color()

glm::vec3 default_button_color(int slot)
{
    return board_theme.empty() ? rainbow_color(slot) : board_theme[slot % board_theme.size()];
}

// As near as a theme file keeps them, half of 1/255
static bool same_color(const glm::vec3 &a, const glm::vec3 &b)
{
    glm::vec3 off = glm::abs(a - b);
    return off.x < 0.0021f && off.y < 0.0021f && off.z < 0.0021f;
}

void change_theme(std::vector<BUTTON> &buttons, const std::vector<glm::vec3> &colors)
{
    std::vector<int> themed;
    for(std::size_t i = 0; i < buttons.size(); i++){
        if(same_color(buttons[i].Button_Color, default_button_color(i))){
            themed.push_back(i);
        }
    }
    board_theme = colors;
    for(int i : themed){
        buttons[i].Button_Color = default_button_color(i);
        buttons[i].init_button();
    }
    gRenderQuad = true;
}

std::vector<glm::vec3> theme_palette(int slot, std::size_t most)
{
    std::vector<glm::vec3> palette = { default_button_color(slot) };
    for(const glm::vec3 &color : board_theme){
        bool had = false;
        for(const glm::vec3 &other : palette){
            had = had || same_color(color, other);
        }
        if(!had && palette.size() < most){
            palette.push_back(color);
        }
    }
    return palette;
}

std::string default_button_label(int slot)
{
    return "Unused " + std::to_string(slot + 1);
}

// The file name without its folder, for messages.
static std::string file_name(const std::string &path)
{
    size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static std::string latin1_to_utf8(const std::string &text)
{
    std::string out;
    for(unsigned char c : text){
        if(c < 0x80){
            out += (char)c;
        } else {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

std::string utf8_to_latin1(const std::string &text)
{
    std::string out;
    size_t i = 0;
    while(i < text.size()){
        unsigned char c = text[i];
        unsigned int code;
        size_t len;
        if(c < 0x80){
            code = c; len = 1;
        } else if((c & 0xE0) == 0xC0){
            code = c & 0x1F; len = 2;
        } else if((c & 0xF0) == 0xE0){
            code = c & 0x0F; len = 3;
        } else if((c & 0xF8) == 0xF0){
            code = c & 0x07; len = 4;
        } else {
            out += '?';     // not the start of a character
            i++;
            continue;
        }
        if(i + len > text.size()){
            out += '?';     // cut off at the end
            break;
        }
        bool ok = true;
        for(size_t k = 1; k < len; k++){
            unsigned char cont = text[i + k];
            if((cont & 0xC0) != 0x80){
                ok = false;
                break;
            }
            code = (code << 6) | (cont & 0x3F);
        }
        if(!ok){
            out += '?';
            i++;
            continue;
        }
        i += len;
        // The font has glyphs for 32 to 254, but 127 to 159 are control codes.
        if((code >= 0x20 && code < 0x7F) || (code >= 0xA0 && code <= 0xFE)){
            out += (char)code;
        } else {
            out += '?';
        }
    }
    return out;
}

// Colors go in the file to 3 decimals: 0.3, not 0.30000001192092896.
static double tidy(float value)
{
    return std::round(value * 1000.0) / 1000.0;
}

void clear_button(BUTTON &button, int slot)
{
    button.clear_sample();
    button.label = default_button_label(slot);
    button.Button_Color = default_button_color(slot);
    button.set_volume(1.0f);
    button.set_pitch(0);
    button.set_sends(0.0f, 0.0f);
    button.set_press_mode(PRESS_STOP);
    button.init_button();
    gRenderQuad = true;
}

void clear_layout(std::vector<BUTTON> &buttons)
{
    for(std::size_t i = 0; i < buttons.size(); i++){
        clear_button(buttons[i], i);
    }
}

bool save_layout(const std::vector<BUTTON> &buttons, const std::string &path, std::string &message)
{
    std::string name = file_name(path);

    // Written by hand around the buttons so each button is one line.
    std::string text = "{\n";
    text += "  \"format\": \"" + std::string(LAYOUT_FORMAT) + "\",\n";
    text += "  \"version\": " + std::to_string(LAYOUT_VERSION) + ",\n";
    text += "  \"buttons\": [\n";
    for(std::size_t i = 0; i < buttons.size(); i++){
        const BUTTON &button = buttons[i];
        ordered_json entry;
        entry["slot"] = i + 1;
        entry["label"] = latin1_to_utf8(button.label);
        entry["sample"] = button.samplePath;
        if(!same_color(button.Button_Color, default_button_color(i))){
            entry["color"] = ordered_json::array({ tidy(button.Button_Color.x),
                                                   tidy(button.Button_Color.y),
                                                   tidy(button.Button_Color.z) });
        }
        entry["volume"] = tidy(button.volume);
        entry["pitch"] = button.pitch;
        entry["echo"] = tidy(button.echo);
        entry["reverb"] = tidy(button.reverb);
        entry["press"] = PRESS_NAMES[button.press_mode];
        // replace: a path that isn't UTF-8 gets U+FFFD instead of an exception
        text += "    " + entry.dump(-1, ' ', false, json::error_handler_t::replace);
        text += (i + 1 < buttons.size()) ? ",\n" : "\n";
    }
    text += "  ]\n}\n";

    // Write a temporary file next to it, then swap it in, so a failed save
    // never leaves half a layout behind.
    std::string temp = path + ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if(!out){
            message = "Can't save " + name + ": " + strerror(errno);
            printf("Can't write %s: %s\n", temp.c_str(), strerror(errno));
            return false;
        }
        out << text;
        out.close();
        if(!out){
            message = "Can't save " + name + ": write failed";
            printf("Writing %s failed\n", temp.c_str());
            std::remove(temp.c_str());
            return false;
        }
    }
    // Not std::rename(): on Windows that won't replace a file
    std::error_code error;
    std::filesystem::rename(temp, path, error);
    if(error){
        message = "Can't save " + name + ": " + error.message();
        printf("Can't rename %s to %s: %s\n", temp.c_str(), path.c_str(), error.message().c_str());
        std::remove(temp.c_str());
        return false;
    }

    message = "Saved " + name;
    printf("Saved layout to %s\n", path.c_str());
    return true;
}

namespace {
struct LayoutEntry {
    int slot;
    std::string label;
    std::string sample;
    glm::vec3 color;
    float volume = 1.0f;
    int pitch = 0;
    float echo = 0.0f, reverb = 0.0f;
    PRESS_MODE press = PRESS_STOP;
};
}

// Checks the whole file before anything on the board changes.  On a problem,
// returns false with problem saying what is wrong.
static bool read_entries(const json &doc, std::size_t slots, std::vector<LayoutEntry> &entries, std::string &problem)
{
    if(!doc.is_object()){
        problem = "it isn't a layout";
        return false;
    }
    if(doc.contains("format") && doc["format"] != LAYOUT_FORMAT){
        problem = "it isn't a sound board layout";
        return false;
    }
    if(doc.contains("version") && doc["version"].is_number() && doc["version"].get<double>() > LAYOUT_VERSION){
        printf("Layout is version %s; this board reads version %d.  Trying anyway.\n",
               doc["version"].dump().c_str(), LAYOUT_VERSION);
    }
    bool before_themes = !doc.contains("version") || !doc["version"].is_number() || doc["version"].get<double>() < 2;
    if(!doc.contains("buttons") || !doc["buttons"].is_array()){
        problem = "it has no \"buttons\" list";
        return false;
    }

    std::set<int> seen;
    const json &list = doc["buttons"];
    for(std::size_t k = 0; k < list.size(); k++){
        const json &item = list[k];
        std::string where = "button entry " + std::to_string(k + 1);
        if(!item.is_object()){
            problem = where + " isn't an object";
            return false;
        }
        if(!item.contains("slot") || !item["slot"].is_number_integer()){
            problem = where + " has no slot number";
            return false;
        }
        long long slot = item["slot"].get<long long>();
        if(slot < 1 || slot > (long long)slots){
            problem = where + ": slot " + std::to_string(slot) + " isn't between 1 and " + std::to_string(slots);
            return false;
        }
        where = "slot " + std::to_string(slot);
        if(!seen.insert((int)slot).second){
            problem = where + " is listed twice";
            return false;
        }

        LayoutEntry entry;
        entry.slot = (int)slot - 1;
        entry.label = default_button_label(entry.slot);
        entry.color = default_button_color(entry.slot);

        if(item.contains("label")){
            if(!item["label"].is_string()){
                problem = where + ": label isn't text";
                return false;
            }
            entry.label = utf8_to_latin1(item["label"].get<std::string>());
        }
        if(item.contains("sample")){
            if(!item["sample"].is_string()){
                problem = where + ": sample isn't a path";
                return false;
            }
            entry.sample = item["sample"].get<std::string>();
        }
        if(item.contains("color")){
            const json &color = item["color"];
            if(!color.is_array() || color.size() != 3 ||
               !color[0].is_number() || !color[1].is_number() || !color[2].is_number()){
                problem = where + ": color isn't three numbers";
                return false;
            }
            for(int c = 0; c < 3; c++){
                entry.color[c] = glm::clamp(color[c].get<float>(), 0.0f, 1.0f);
            }
            if(before_themes && same_color(entry.color, rainbow_color(entry.slot))){
                entry.color = default_button_color(entry.slot);
            }
        }
        if(item.contains("volume")){
            if(!item["volume"].is_number()){
                problem = where + ": volume isn't a number";
                return false;
            }
            entry.volume = glm::clamp(item["volume"].get<float>(), 0.0f, 1.0f);
        }
        if(item.contains("pitch")){
            if(!item["pitch"].is_number()){
                problem = where + ": pitch isn't a number";
                return false;
            }
            entry.pitch = (int)std::lround(glm::clamp(item["pitch"].get<float>(), -12.0f, 12.0f));
        }
        for(auto [name, value] : { std::pair("echo", &entry.echo), std::pair("reverb", &entry.reverb) }){
            if(item.contains(name)){
                if(!item[name].is_number()){
                    problem = where + ": " + name + " isn't a number";
                    return false;
                }
                *value = glm::clamp(item[name].get<float>(), 0.0f, 1.0f);
            }
        }
        if(item.contains("press")){
            int mode = 0;
            while(mode < PRESS_MODES && item["press"] != PRESS_NAMES[mode]){
                mode++;
            }
            if(mode == PRESS_MODES){
                problem = where + ": press isn't stop, restart, carry on or hold";
                return false;
            }
            entry.press = (PRESS_MODE)mode;
        }
        entries.push_back(entry);
    }
    return true;
}

bool load_layout(std::vector<BUTTON> &buttons, const std::string &path, std::string &message)
{
    std::string name = file_name(path);

    std::ifstream in(path, std::ios::binary);
    if(!in){
        message = "Can't open " + name + ": " + strerror(errno);
        printf("Can't open %s: %s\n", path.c_str(), strerror(errno));
        return false;
    }

    json doc;
    try{
        // Comments are allowed, for anyone editing a layout by hand.
        doc = json::parse(in, nullptr, true, true);
    } catch(const json::parse_error &e){
        // what() reads "[json.exception.parse_error.101] parse error at
        // line 3, column 5: ..."; keep the line and column for the status line.
        std::string what = e.what();
        size_t at = what.find("at line ");
        size_t colon = (at == std::string::npos) ? std::string::npos : what.find(':', at);
        message = name + " isn't valid JSON";
        if(colon != std::string::npos){
            message += " (" + what.substr(at + 3, colon - at - 3) + ")";
        }
        printf("Can't load %s: %s\n", path.c_str(), e.what());
        return false;
    }

    std::vector<LayoutEntry> entries;
    std::string problem;
    if(!read_entries(doc, buttons.size(), entries, problem)){
        message = "Can't load " + name + ": " + problem;
        printf("Can't load %s: %s\n", path.c_str(), problem.c_str());
        return false;
    }

    clear_layout(buttons);
    int missing = 0;
    for(const LayoutEntry &entry : entries){
        BUTTON &button = buttons[entry.slot];
        button.label = entry.label;
        button.Button_Color = entry.color;
        button.set_volume(entry.volume);
        button.set_pitch(entry.pitch);
        button.set_sends(entry.echo, entry.reverb);
        button.set_press_mode(entry.press);
        if(!entry.sample.empty() && !button.set_sample(entry.sample)){
            missing++;
        }
        button.init_button();
    }
    gRenderQuad = true;

    message = "Loaded " + name;
    if(missing == 1){
        message += " (1 sound couldn't be loaded)";
    } else if(missing > 1){
        message += " (" + std::to_string(missing) + " sounds couldn't be loaded)";
    }
    printf("Loaded layout from %s: %zu buttons, %d sounds missing\n", path.c_str(), entries.size(), missing);
    return true;
}
