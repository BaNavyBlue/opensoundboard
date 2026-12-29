#include "themes.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

using nlohmann::json;

static const char *THEME_FORMAT = "opensoundboard-theme";
static const int ROW = 6;       // buttons across the board

glm::vec3 rainbow_color(int slot)
{
    switch(slot % 6){
        case 0:  return glm::vec3(0.3f, 0.0f, 0.3f); // Purple
        case 1:  return glm::vec3(0.0f, 0.0f, 0.3f); // Blue
        case 2:  return glm::vec3(0.0f, 0.3f, 0.3f); // Teal/Cyan
        case 3:  return glm::vec3(0.0f, 0.3f, 0.0f); // Green
        case 4:  return glm::vec3(0.3f, 0.3f, 0.0f); // Yellow
        default: return glm::vec3(0.3f, 0.0f, 0.0f); // Red
    }
}

bool read_color(const std::string &text, glm::vec3 &color)
{
    if(text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos){
        return false;
    }
    unsigned int r, g, b;
    sscanf(text.c_str(), "#%2x%2x%2x", &r, &g, &b);
    color = glm::vec3(r, g, b) / 255.0f;
    return true;
}

std::string color_text(const glm::vec3 &color)
{
    glm::ivec3 c = glm::round(glm::clamp(color, 0.0f, 1.0f) * 255.0f);
    char text[32];
    snprintf(text, sizeof(text), "#%02x%02x%02x", c.r, c.g, c.b);
    return text;
}

std::string theme_name(const std::string &path)
{
    std::string name = path.substr(path.find_last_of('/') + 1);
    size_t end = name.size() < 5 ? std::string::npos : name.size() - 5;
    return end != std::string::npos && end > 0 && name.compare(end, 5, ".json") == 0 ? name.substr(0, end) : name;
}

bool load_theme(const std::string &path, std::vector<glm::vec3> &colors, std::string &message)
{
    std::string name = path.substr(path.find_last_of('/') + 1);
    std::ifstream in(path, std::ios::binary);
    if(!in){
        message = "Can't open the theme " + name + ": " + strerror(errno);
        return false;
    }
    json doc = json::parse(in, nullptr, false, true);   // comments are allowed
    if(doc.is_discarded()){
        message = name + " isn't valid JSON";
        return false;
    }
    if(!doc.is_object() || (doc.contains("format") && doc["format"] != THEME_FORMAT) ||
       !doc.contains("colors") || !doc["colors"].is_array() || doc["colors"].empty()){
        message = name + " isn't a button theme";
        return false;
    }
    std::vector<glm::vec3> read;
    for(const json &item : doc["colors"]){
        glm::vec3 color;
        if(!item.is_string() || !read_color(item.get<std::string>(), color)){
            message = "Can't use " + name + ": color " + std::to_string(read.size() + 1) + " isn't like \"#4d004d\"";
            return false;
        }
        read.push_back(color);
    }
    colors = read;
    message = "Button theme: " + theme_name(path);
    return true;
}

bool save_theme(const std::string &path, const std::vector<glm::vec3> &colors, std::string &message)
{
    std::string name = path.substr(path.find_last_of('/') + 1);
    std::string text = "{\n  \"format\": \"" + std::string(THEME_FORMAT) + "\",\n  \"version\": 1,\n  \"colors\": [\n";
    for(std::size_t i = 0; i < colors.size(); i++){
        text += i % ROW == 0 ? "    " : " ";
        text += "\"" + color_text(colors[i]) + "\"";
        text += i + 1 < colors.size() ? "," : "";
        text += i % ROW == ROW - 1 || i + 1 == colors.size() ? "\n" : "";
    }
    text += "  ]\n}\n";

    // Swap it in, so a failed save leaves the old one
    std::string temp = path + ".tmp";
    errno = 0;
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    std::error_code error;
    if(!out){
        error.assign(errno != 0 ? errno : EIO, std::generic_category());
    } else {
        std::filesystem::rename(temp, path, error);     // replaces it on Windows too
    }
    if(error){
        message = "Can't save the theme " + name + ": " + error.message();
        std::remove(temp.c_str());
        return false;
    }
    message = "Saved the button theme " + theme_name(path);
    return true;
}
