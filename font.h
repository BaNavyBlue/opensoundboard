/*
    The lettering: a texture for every character, and drawing lines with them.
*/

#ifndef FONT_H
#define FONT_H

#include "My_Headers.h"

extern std::map<char, Character> Characters;    // by Latin-1 code

// Call once, when there's a GL context.  Returns false if it can't.
bool load_font();

// render line of text
void RenderText(Shader *shader, std::string text, float x, float y, float scale, glm::vec3 color);

#endif // FONT_H
