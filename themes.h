/*
    Button themes: files with a color for every button, picked in SETTINGS.
    They look like this, six colors to a line, so a line is a row of buttons:

    {
      "format": "opensoundboard-theme",
      "version": 1,
      "colors": [
        "#4d004d", "#00004d", "#004d4d", "#004d00", "#4d4d00", "#4d0000",
        ...
      ]
    }

    With fewer colors than buttons they repeat: a single line of six gives
    every row the same ones.  The buttons are lit, so they look brighter than
    the file's colors.  Up to about "b3" for each of red, green and blue
    leaves room for one that's playing to light up.

    The theme belongs to the board, not to a layout, and a button given a
    color of its own keeps it (see layout.h).
*/

#ifndef THEMES_H
#define THEMES_H

#include <glm/glm.hpp>
#include <string>
#include <vector>

const char *const THEME_DEFAULT = "themes/rainbow.json";
// What SETTINGS::theme is instead of a file when the colors come from the
// background picture (picture_theme.h)
const char *const THEME_PICTURE = "picture";

// The colors in themes/rainbow.json: for when there's no theme to be had, and
// what layouts from before there were themes started with
glm::vec3 rainbow_color(int slot);

// Read a theme's colors.  If it can't, colors is left as it was and this
// returns false; message says what happened either way.
bool load_theme(const std::string &path, std::vector<glm::vec3> &colors, std::string &message);
// Write one.
bool save_theme(const std::string &path, const std::vector<glm::vec3> &colors, std::string &message);

// What to call it on the board: the file's name without its folder or .json
std::string theme_name(const std::string &path);

// Colors as "#rrggbb".  Returns false if the text isn't one.
bool read_color(const std::string &text, glm::vec3 &color);
std::string color_text(const glm::vec3 &color);

#endif // THEMES_H
