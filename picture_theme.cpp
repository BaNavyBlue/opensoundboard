#include "picture_theme.h"

#include <cmath>
#include <map>
#include <tuple>

namespace {

const std::size_t MOST = 6;         // a row of buttons
const int ACROSS = 160, DOWN = 90;  // the small copy, at most

// Oklab (bottosson.github.io/posts/oklab): x is how light a color looks, from
// 0 to 1, and y and z its tint, 0 for grey.  Colors as far apart in it look
// about as different, which isn't so for red, green and blue.
glm::vec3 to_lab(const glm::vec3 &color)
{
    glm::vec3 c;
    for(int i = 0; i < 3; i++){
        c[i] = color[i] <= 0.04045f ? color[i] / 12.92f : std::pow((color[i] + 0.055f) / 1.055f, 2.4f);
    }
    float l = std::cbrt(0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b);
    float m = std::cbrt(0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b);
    float s = std::cbrt(0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b);
    return glm::vec3(0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
                     1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
                     0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s);
}

glm::vec3 to_rgb(const glm::vec3 &lab)
{
    float l = lab.x + 0.3963377774f * lab.y + 0.2158037573f * lab.z;
    float m = lab.x - 0.1055613458f * lab.y - 0.0638541728f * lab.z;
    float s = lab.x - 0.0894841775f * lab.y - 1.2914855480f * lab.z;
    l = l * l * l, m = m * m * m, s = s * s * s;
    glm::vec3 c( 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
                -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
                -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s);
    for(int i = 0; i < 3; i++){
        c[i] = c[i] <= 0.0031308f ? c[i] * 12.92f : 1.055f * std::pow(c[i], 1.0f / 2.4f) - 0.055f;
    }
    return c;
}

float tint(const glm::vec3 &lab)
{
    return std::hypot(lab.y, lab.z);
}

// Dark enough for a button, with light colors still lighter than dark ones
glm::vec3 for_button(glm::vec3 lab)
{
    lab.x = 0.30f + 0.20f * lab.x;
    // The most a theme's red, green and blue should be is 0.7.  Less tint
    // gets there without changing which color it is.
    for(int i = 0; i < 100; i++){
        glm::vec3 c = to_rgb(lab);
        if(glm::min(c.r, glm::min(c.g, c.b)) >= 0.0f && glm::max(c.r, glm::max(c.g, c.b)) <= 0.7f){
            break;
        }
        lab.y *= 0.95f;
        lab.z *= 0.95f;
    }
    return lab;
}

struct Found { glm::vec3 lab; float weight; };

} // namespace

std::vector<glm::vec3> shrink_picture(const unsigned char *pixels, int width, int height)
{
    int across = glm::min(width, ACROSS), down = glm::min(height, DOWN);
    std::vector<glm::vec3> small(across * down, glm::vec3(0.0f));
    std::vector<int> count(small.size(), 0);
    for(int y = 0; y < height; y++){
        int row = (long long)y * down / height * across;
        for(int x = 0; x < width; x++, pixels += 3){
            int i = row + (long long)x * across / width;
            small[i] += glm::vec3(pixels[0], pixels[1], pixels[2]);
            count[i]++;
        }
    }
    for(std::size_t i = 0; i < small.size(); i++){
        small[i] /= 255.0f * count[i];
    }
    return small;
}

std::vector<glm::vec3> picture_theme(const std::vector<glm::vec3> &small)
{
    // Put the colors that look alike together
    std::map<std::tuple<int, int, int>, std::pair<glm::vec3, int>> groups;
    for(const glm::vec3 &color : small){
        glm::vec3 lab = to_lab(color);
        auto &[sum, count] = groups[{ std::lround(lab.x / 0.10f), std::lround(lab.y / 0.05f), std::lround(lab.z / 0.05f) }];
        sum += lab;
        count++;
    }
    std::vector<Found> found;
    for(const auto &[where, group] : groups){
        const auto &[sum, count] = group;
        float share = (float)count / small.size();
        if(share < 0.0005f){
            continue;               // a speck
        }
        glm::vec3 lab = sum / (float)count;
        // The square root lets small things count next to a big background
        found.push_back({ for_button(lab), std::sqrt(share) * (0.15f + 4.0f * tint(lab)) });
    }
    // Take the one with the most weight, then each time the one with the most
    // that isn't much like those before
    std::vector<glm::vec3> taken, colors;
    while(taken.size() < MOST){
        const Found *best = NULL;
        float most = 0.0f;
        for(const Found &f : found){
            float away = 0.15f;     // farther than this is no better
            for(const glm::vec3 &other : taken){
                away = glm::min(away, glm::distance(f.lab, other));
            }
            if(away >= 0.04f && f.weight * away > most){
                most = f.weight * away;
                best = &f;
            }
        }
        if(best == NULL){
            break;
        }
        taken.push_back(best->lab);
        colors.push_back(glm::clamp(to_rgb(best->lab), 0.0f, 1.0f));
    }
    return colors;
}
