/*
    Button colors taken from the background picture, for the theme
    THEME_PICTURE (themes.h).

    A plain average doesn't do: most of a picture is often one dull color, and
    it's the small bright things in it that people see.  So this looks for
    colors that differ, counting vivid ones for more than their share of the
    picture, and darkens them to what suits a button (see themes.h).
*/

#ifndef PICTURE_THEME_H
#define PICTURE_THEME_H

#include <glm/glm.hpp>
#include <vector>

// A small copy of a picture, enough to tell its colors by.  pixels has three
// bytes for each: red, green and blue.
std::vector<glm::vec3> shrink_picture(const unsigned char *pixels, int width, int height);

// Up to six colors for the buttons from a small copy, the one that stands out
// most first.  Fewer if it doesn't have six that differ, and none without a picture.
std::vector<glm::vec3> picture_theme(const std::vector<glm::vec3> &small);

#endif // PICTURE_THEME_H
